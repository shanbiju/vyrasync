"""Dynamic lighting cluster engine, colour palettes, and stereo spatial mapper."""

from __future__ import annotations

import math
from typing import Dict, List, Optional, Tuple

import numpy as np

from shared.vyra_types import (
    PALETTES,
    RGB,
    AudioFeatures,
    BlendMode,
    MovementPattern,
    MusicState,
    OperatingMode,
    OutputConfig,
    RoomSegment,
    StereoMappingMode,
    VyraCluster,
)


def make_room_preset(preset: str, px_out0: int, px_out1: int) -> List[RoomSegment]:
    """Generate normalized 2D room coordinates for layout presets."""
    if preset == "tv_rectangle":
        half = max(1, px_out0 // 2)
        q = max(1, px_out0 // 4)
        return [
            RoomSegment(0, 0, 0, q, 0.2, 0.8, 0.2, 0.2, zone="left"),
            RoomSegment(1, 0, q, half + q, 0.2, 0.2, 0.8, 0.2, zone="center"),
            RoomSegment(2, 0, half + q, px_out0, 0.8, 0.2, 0.8, 0.8, zone="right"),
        ]
    if preset == "u_shaped_wall":
        t = max(1, px_out0 // 3)
        return [
            RoomSegment(0, 0, 0, t, 0.15, 0.85, 0.15, 0.2, zone="left"),
            RoomSegment(1, 0, t, 2 * t, 0.15, 0.2, 0.85, 0.2, zone="center"),
            RoomSegment(2, 0, 2 * t, px_out0, 0.85, 0.2, 0.85, 0.85, zone="right"),
        ]
    if preset == "vertical_strips":
        return [
            RoomSegment(0, 0, 0, px_out0, 0.25, 0.9, 0.25, 0.1, zone="left"),
            RoomSegment(1, 1, 0, px_out1, 0.75, 0.9, 0.75, 0.1, zone="right"),
        ]
    # Default: two separate horizontal strips (Output 0 left/top, Output 1 right/bottom)
    return [
        RoomSegment(0, 0, 0, px_out0, 0.08, 0.35, 0.92, 0.35, zone="left"),
        RoomSegment(1, 1, 0, px_out1, 0.08, 0.65, 0.92, 0.65, zone="right"),
    ]


class PaletteEngine:
    """Coordinated colour palette manager with smooth colour interpolation."""

    def __init__(self, palette_name: str = "purple_cyan") -> None:
        self.palette_name = palette_name if palette_name in PALETTES else "purple_cyan"
        self.auto_palette = True
        self.phase = 0.0

    def set_palette(self, name: str) -> None:
        if name in PALETTES:
            self.palette_name = name

    def pick_auto_palette(self, state: MusicState) -> None:
        if not self.auto_palette:
            return
        mapping = {
            MusicState.CALM: "ocean",
            MusicState.LOW_ENERGY: "purple_cyan",
            MusicState.MEDIUM_ENERGY: "electronic",
            MusicState.HIGH_ENERGY: "cyberpunk",
            MusicState.BASS_DOMINANT: "sunset",
            MusicState.PERCUSSION_DOMINANT: "neon",
            MusicState.BUILDUP: "concert",
            MusicState.DROP: "cyberpunk",
            MusicState.BREAKDOWN: "minimal",
        }
        if state in mapping:
            self.palette_name = mapping[state]

    def sample(self, index_norm: float) -> RGB:
        colors = PALETTES[self.palette_name]
        n = len(colors)
        pos = (index_norm % 1.0) * n
        i0 = int(pos) % n
        i1 = (i0 + 1) % n
        frac = pos - int(pos)
        c0 = colors[i0]
        c1 = colors[i1]
        return (
            int(c0[0] + (c1[0] - c0[0]) * frac),
            int(c0[1] + (c1[1] - c0[1]) * frac),
            int(c0[2] + (c1[2] - c0[2]) * frac),
        )


class DynamicClusterEngine:
    """Preallocated pool of dynamic clusters with normalized coordinate rendering."""

    POOL_SIZE = 16

    def __init__(self) -> None:
        self.pool: List[VyraCluster] = [VyraCluster(cluster_id=i) for i in range(self.POOL_SIZE)]
        self.palette = PaletteEngine("purple_cyan")
        self.operating_mode = OperatingMode.AUTOMATIC
        self.stereo_mode = StereoMappingMode.AUTO_CHOREOGRAPHY
        self.stereo_enabled = True
        self.stereo_separation = 0.85
        self.swap_lr = False
        self.reduced_flashing = False
        self.intensity = 0.85
        self.static_color: RGB = (168, 85, 247)
        self._ambient_phase = 0.0
        self._color_cursor = 0.0
        self._spawn_cooldown_ms = 0.0

    def active_clusters(self) -> List[VyraCluster]:
        return [c for c in self.pool if c.active]

    def _allocate_cluster(self) -> VyraCluster:
        for c in self.pool:
            if not c.active:
                return c
        # Replace oldest lowest-priority cluster
        return max(self.pool, key=lambda c: (c.age_ms / max(c.lifetime_ms, 1.0)) - c.priority * 0.2)

    def spawn_cluster(
        self,
        output_id: int,
        position: float,
        width: float,
        color: RGB,
        brightness: float = 1.0,
        velocity: float = 0.0,
        lifetime_ms: float = 650.0,
        attack_ms: float = 40.0,
        release_ms: float = 300.0,
        frequency_band: int = 0,
        stereo_affinity: float = 0.0,
        pattern: MovementPattern = MovementPattern.STATIC,
        blend_mode: BlendMode = BlendMode.ADD,
    ) -> VyraCluster:
        c = self._allocate_cluster()
        c.active = True
        c.output_id = output_id
        c.position = float(np.clip(position, 0.0, 1.0))
        c.width = float(np.clip(width, 0.03, 0.85))
        c.color = color
        c.brightness = float(np.clip(brightness, 0.0, 1.0))
        c.velocity = velocity
        c.direction = 1 if velocity >= 0 else -1
        c.age_ms = 0.0
        c.lifetime_ms = max(120.0, lifetime_ms)
        c.attack_ms = 90.0 if self.reduced_flashing else attack_ms
        c.release_ms = max(150.0, release_ms)
        c.frequency_band = frequency_band
        c.stereo_affinity = stereo_affinity
        c.pattern = pattern
        c.blend_mode = blend_mode
        return c

    def step(
        self,
        dt_ms: float,
        features: AudioFeatures,
        state: MusicState,
        outputs: List[OutputConfig],
    ) -> Dict[int, np.ndarray]:
        """Advance choreography by dt_ms and render RGB buffers for each enabled output."""
        self._ambient_phase = (self._ambient_phase + dt_ms * 0.0004) % 1.0
        self._spawn_cooldown_ms = max(0.0, self._spawn_cooldown_ms - dt_ms)
        self.palette.pick_auto_palette(state)

        # Update existing clusters
        for c in self.pool:
            if not c.active:
                continue
            c.age_ms += dt_ms
            if c.age_ms >= c.lifetime_ms:
                c.active = False
                continue
            dt_s = dt_ms * 0.001
            if c.pattern == MovementPattern.LINEAR:
                c.position += c.velocity * dt_s
            elif c.pattern == MovementPattern.PING_PONG:
                c.position += c.velocity * dt_s
                if c.position <= 0.05 or c.position >= 0.95:
                    c.velocity = -c.velocity
                    c.position = float(np.clip(c.position, 0.05, 0.95))
            elif c.pattern == MovementPattern.EXPAND:
                c.width = float(np.clip(c.width + 0.35 * dt_s, 0.04, 0.75))
            elif c.pattern == MovementPattern.CONTRACT:
                c.width = float(np.clip(c.width - 0.30 * dt_s, 0.04, 0.75))
            elif c.pattern == MovementPattern.PAN_FOLLOW and self.stereo_enabled:
                bal = -features.stereo.balance if self.swap_lr else features.stereo.balance
                target = 0.5 + 0.42 * bal * self.stereo_separation
                c.position += (target - c.position) * min(1.0, dt_s * 10.0)

        # Spawn intelligent choreography clusters
        if self.operating_mode == OperatingMode.SLEEP:
            for c in self.pool:
                c.active = False
        elif self.operating_mode == OperatingMode.AMBIENT:
            self._step_ambient(outputs)
        elif self.operating_mode != OperatingMode.STATIC:
            self._step_music_choreography(features, state, outputs)

        return self.render_outputs(features, outputs)

    def _step_ambient(self, outputs: List[OutputConfig]) -> None:
        if len(self.active_clusters()) < 3:
            for out in outputs:
                if not out.enabled:
                    continue
                self.spawn_cluster(
                    output_id=out.output_id,
                    position=0.2 + 0.6 * ((self._ambient_phase + out.output_id * 0.37) % 1.0),
                    width=0.22,
                    color=self.palette.sample(self._ambient_phase),
                    brightness=0.55,
                    velocity=0.06 if out.output_id % 2 == 0 else -0.06,
                    lifetime_ms=2600.0,
                    attack_ms=600.0,
                    release_ms=900.0,
                    pattern=MovementPattern.PING_PONG,
                )

    def _step_music_choreography(
        self,
        features: AudioFeatures,
        state: MusicState,
        outputs: List[OutputConfig],
    ) -> None:
        if state == MusicState.SILENCE:
            return

        bal = -features.stereo.balance if self.swap_lr else features.stereo.balance
        left_e = features.stereo.right_rms if self.swap_lr else features.stereo.left_rms
        right_e = features.stereo.left_rms if self.swap_lr else features.stereo.right_rms
        left_on = features.stereo.right_onset if self.swap_lr else features.stereo.left_onset
        right_on = features.stereo.left_onset if self.swap_lr else features.stereo.right_onset

        num_out = len([o for o in outputs if o.enabled])
        if num_out == 0:
            return

        trigger_beat = features.beat_detected or features.onset_detected or left_on or right_on
        if not trigger_beat and len(self.active_clusters()) >= 2:
            return
        if self._spawn_cooldown_ms > 0 and not features.beat_detected:
            return

        self._spawn_cooldown_ms = 110.0 if self.reduced_flashing else 55.0
        self._color_cursor = (self._color_cursor + 0.17) % 1.0
        base_color = self.palette.sample(self._color_cursor)
        sec_color = self.palette.sample(self._color_cursor + 0.35)

        mode = self.stereo_mode
        if not self.stereo_enabled:
            mode = StereoMappingMode.COMBINED_MONO

        # 1. Dual output split: Output 0 = Left audio, Output 1 = Right audio
        if mode == StereoMappingMode.DUAL_OUTPUT_SPLIT and num_out >= 2:
            if left_e > 0.03:
                self.spawn_cluster(
                    0, 0.5, 0.25 + 0.45 * left_e, base_color,
                    brightness=min(1.0, 0.4 + left_e * self.intensity),
                    lifetime_ms=520.0, pattern=MovementPattern.EXPAND, stereo_affinity=-1.0,
                )
            if right_e > 0.03:
                self.spawn_cluster(
                    1, 0.5, 0.25 + 0.45 * right_e, sec_color,
                    brightness=min(1.0, 0.4 + right_e * self.intensity),
                    lifetime_ms=520.0, pattern=MovementPattern.EXPAND, stereo_affinity=1.0,
                )
            return

        # 2. Single strip / Both strips zoned: L -> [0.0..0.48], R -> [0.52..1.0]
        if mode in (StereoMappingMode.SINGLE_STRIP_ZONES, StereoMappingMode.BOTH_STRIPS_ZONED):
            target_outs = [outputs[0]] if mode == StereoMappingMode.SINGLE_STRIP_ZONES else outputs
            for out in target_outs:
                if not out.enabled:
                    continue
                if left_e > 0.03:
                    self.spawn_cluster(
                        out.output_id, 0.22, 0.16 + 0.18 * left_e, base_color,
                        brightness=min(1.0, 0.45 + left_e * self.intensity),
                        velocity=-0.12, lifetime_ms=480.0, stereo_affinity=-1.0,
                    )
                if right_e > 0.03:
                    self.spawn_cluster(
                        out.output_id, 0.78, 0.16 + 0.18 * right_e, sec_color,
                        brightness=min(1.0, 0.45 + right_e * self.intensity),
                        velocity=0.12, lifetime_ms=480.0, stereo_affinity=1.0,
                    )
            return

        # 3. Auto choreography / Pan follow / Combined mono
        # Position follows stereo balance when stereo is active, leaving intentional dark gaps
        pan_pos = 0.5 + 0.38 * bal * self.stereo_separation if mode != StereoMappingMode.COMBINED_MONO else 0.5
        width = 0.12 + 0.22 * features.bass if state in (MusicState.DROP, MusicState.BASS_DOMINANT) else 0.10 + 0.14 * features.combined_energy
        pattern = MovementPattern.PAN_FOLLOW if abs(features.stereo.pan_velocity) > 0.25 else MovementPattern.EXPAND

        for out in outputs:
            if not out.enabled:
                continue
            self.spawn_cluster(
                output_id=out.output_id,
                position=pan_pos,
                width=width,
                color=base_color if out.output_id == 0 else sec_color,
                brightness=min(1.0, 0.45 + features.combined_energy * self.intensity),
                velocity=0.28 * (1 if bal >= 0 else -1) if state == MusicState.HIGH_ENERGY else 0.0,
                lifetime_ms=680.0 if state == MusicState.CALM else 460.0,
                pattern=pattern,
                stereo_affinity=bal,
            )

    def render_outputs(
        self,
        features: AudioFeatures,
        outputs: List[OutputConfig],
    ) -> Dict[int, np.ndarray]:
        """Rasterize active normalized clusters onto each output's pixel buffer."""
        rendered: Dict[int, np.ndarray] = {}
        for out in outputs:
            n = max(1, int(out.pixel_count))
            buf = np.zeros((n, 3), dtype=np.float32)
            if not out.enabled or self.operating_mode == OperatingMode.SLEEP:
                rendered[out.output_id] = buf.astype(np.uint8)
                continue

            if self.operating_mode == OperatingMode.STATIC:
                scale = out.brightness / 255.0
                buf[:, 0] = self.static_color[0] * scale
                buf[:, 1] = self.static_color[1] * scale
                buf[:, 2] = self.static_color[2] * scale
                rendered[out.output_id] = np.clip(buf, 0, 255).astype(np.uint8)
                continue

            for c in self.pool:
                if not c.active or c.output_id != out.output_id:
                    continue
                env = self._envelope(c) * c.brightness * (out.brightness / 255.0)
                if env <= 0.005:
                    continue

                # Automatic strip-length scaling via normalized coordinates
                center_px = c.position * (n - 1)
                width_px = max(1.0, round(c.width * n))
                half_w = width_px * 0.5
                start_px = max(0, int(math.floor(center_px - half_w)))
                end_px = min(n - 1, int(math.ceil(center_px + half_w)))

                for px in range(start_px, end_px + 1):
                    dist = abs(px - center_px) / max(half_w, 0.5)
                    if dist > 1.0:
                        continue
                    falloff = 1.0 - (dist ** 2) * 0.65
                    w = env * falloff
                    r_val = c.color[0] * w
                    g_val = c.color[1] * w
                    b_val = c.color[2] * w

                    if c.blend_mode == BlendMode.ADD:
                        buf[px, 0] += r_val
                        buf[px, 1] += g_val
                        buf[px, 2] += b_val
                    elif c.blend_mode == BlendMode.MAX:
                        buf[px, 0] = max(buf[px, 0], r_val)
                        buf[px, 1] = max(buf[px, 1], g_val)
                        buf[px, 2] = max(buf[px, 2], b_val)
                    else:
                        buf[px, 0] = buf[px, 0] * (1.0 - w) + r_val
                        buf[px, 1] = buf[px, 1] * (1.0 - w) + g_val
                        buf[px, 2] = buf[px, 2] * (1.0 - w) + b_val

            if out.reversed:
                buf = buf[::-1]

            rendered[out.output_id] = np.clip(buf, 0, 255).astype(np.uint8)
        return rendered

    @staticmethod
    def _envelope(c: VyraCluster) -> float:
        if c.age_ms < c.attack_ms and c.attack_ms > 0:
            return 0.25 + 0.75 * (c.age_ms / c.attack_ms)
        rem = c.lifetime_ms - c.age_ms
        if rem < c.release_ms and c.release_ms > 0:
            return max(0.0, rem / c.release_ms)
        return 1.0
