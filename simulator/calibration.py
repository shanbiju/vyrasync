"""Live strip length calibration, colour test, and current-limiting helpers."""

from __future__ import annotations

import time
from typing import Tuple

import numpy as np

from shared.vyra_types import RGB, CalibrationState, OutputConfig


def estimate_strip_current_ma(pixels: np.ndarray, ma_per_channel_full: float = 18.0) -> float:
    """Estimate WS2812B/WS2815 draw in mA (~54 mA max per RGB pixel + ~1 mA idle)."""
    if pixels.size == 0:
        return 0.0
    idle_ma = len(pixels) * 0.8
    active_ma = float(np.sum(pixels.astype(np.float32) / 255.0)) * ma_per_channel_full
    return idle_ma + active_ma


def apply_current_limit(pixels: np.ndarray, max_current_ma: int) -> np.ndarray:
    """Scale pixel buffer proportionally if estimated current exceeds max_current_ma."""
    est = estimate_strip_current_ma(pixels)
    if est <= max_current_ma or est <= 1.0:
        return pixels
    idle_ma = len(pixels) * 0.8
    active_ma = max(1.0, est - idle_ma)
    avail_active_ma = max(0.0, float(max_current_ma) - idle_ma)
    scale = avail_active_ma / active_ma
    return np.clip(np.floor(pixels.astype(np.float32) * scale), 0, 255).astype(np.uint8)


class LiveCalibrationController:
    """Implements visual assisted LED length calibration with black-pixel clearing."""

    MAX_PIXELS = 900
    MIN_UPDATE_INTERVAL_S = 0.035  # ~28 Hz rate limit

    def __init__(self) -> None:
        self.state = CalibrationState()
        self._last_update_ts = 0.0
        self._moving_cursor = 0

    def start(self, output: OutputConfig) -> CalibrationState:
        self.state = CalibrationState(
            active=True,
            output_id=output.output_id,
            target_pixels=output.pixel_count,
            previous_pixels=output.pixel_count,
            endpoint_marker=True,
            test_color=(34, 197, 94),
            test_brightness=96,
            individual_pixel=-1,
            moving_pixel=False,
        )
        return self.state

    def set_length(self, pixel_count: int, force: bool = False) -> bool:
        """Update target pixel count (RAM only, rate-limited). Never writes to flash."""
        now = time.monotonic()
        if not force and (now - self._last_update_ts) < self.MIN_UPDATE_INTERVAL_S:
            # Still update target value so final position is preserved
            self.state.target_pixels = max(1, min(self.MAX_PIXELS, int(pixel_count)))
            return False
        self._last_update_ts = now
        self.state.target_pixels = max(1, min(self.MAX_PIXELS, int(pixel_count)))
        self.state.individual_pixel = -1
        self.state.moving_pixel = False
        return True

    def set_test_color(self, color: RGB) -> None:
        self.state.test_color = color
        self.state.individual_pixel = -1

    def set_individual_pixel(self, index: int, moving: bool = False) -> None:
        self.state.individual_pixel = max(0, min(self.MAX_PIXELS - 1, index))
        self.state.moving_pixel = moving
        self._moving_cursor = self.state.individual_pixel

    def render_calibration_buffer(self, buffer_capacity: int = 300, max_current_ma: int = 1500) -> np.ndarray:
        """Render full calibration buffer including trailing black pixels to clear excess LEDs."""
        cap = max(self.state.target_pixels, self.state.previous_pixels, buffer_capacity)
        cap = min(cap, self.MAX_PIXELS)
        buf = np.zeros((cap, 3), dtype=np.uint8)
        scale = self.state.test_brightness / 255.0

        if self.state.moving_pixel:
            idx = self._moving_cursor % max(1, self.state.target_pixels)
            buf[idx] = (int(34 * scale * 2.0), int(211 * scale * 2.0), int(238 * scale * 2.0))
            self._moving_cursor += 1
        elif self.state.individual_pixel >= 0:
            if self.state.individual_pixel < cap:
                buf[self.state.individual_pixel] = (245, 245, 250)
        else:
            count = min(self.state.target_pixels, cap)
            fill = np.array([
                int(self.state.test_color[0] * scale),
                int(self.state.test_color[1] * scale),
                int(self.state.test_color[2] * scale),
            ], dtype=np.uint8)
            if count > 0:
                buf[:count] = fill
                if self.state.endpoint_marker:
                    buf[count - 1] = (int(239 * scale * 1.4), int(40 * scale), int(40 * scale))

        return apply_current_limit(buf, max_current_ma)

    def save(self, output: OutputConfig) -> int:
        output.pixel_count = self.state.target_pixels
        self.state.active = False
        return output.pixel_count

    def cancel(self, output: OutputConfig) -> int:
        output.pixel_count = self.state.previous_pixels
        self.state.target_pixels = self.state.previous_pixels
        self.state.active = False
        return output.pixel_count
