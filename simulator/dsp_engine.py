"""Real-time modular DSP engine for VYRA (stereo preservation, FFT, onset, BPM)."""

from __future__ import annotations

import math
from collections import deque
from typing import Deque, List, Tuple

import numpy as np

from shared.vyra_types import DEFAULT_BAND_EDGES_HZ, AudioFeatures, StereoAnalysis


class VyraDspEngine:
    """Processes stereo PCM blocks into normalized AudioFeatures at ~43 Hz."""

    def __init__(
        self,
        sample_rate: int = 44100,
        fft_size: int = 512,
        noise_gate: float = 0.008,
        adaptive_gain: bool = True,
        sensitivity: float = 1.0,
        stereo_smoothing: float = 0.65,
    ) -> None:
        self.sample_rate = sample_rate
        self.fft_size = fft_size
        self.noise_gate = noise_gate
        self.adaptive_gain = adaptive_gain
        self.sensitivity = sensitivity
        self.stereo_smoothing = stereo_smoothing

        # Downsample 2:1 for ~22.05 kHz analysis bandwidth (matching ESP32 target)
        self.analysis_rate = sample_rate // 2 if sample_rate >= 40000 else sample_rate
        self.downsample_factor = 2 if sample_rate >= 40000 else 1

        self.window = np.hanning(self.fft_size).astype(np.float32)
        self.window_norm = float(np.sum(self.window)) / 2.0
        self.ring_l = np.zeros(self.fft_size, dtype=np.float32)
        self.ring_r = np.zeros(self.fft_size, dtype=np.float32)

        self.prev_magnitudes = np.zeros(self.fft_size // 2 + 1, dtype=np.float32)
        self.prev_balance = 0.0
        self.prev_left_rms = 0.0
        self.prev_right_rms = 0.0
        self.smoothed_bands = np.zeros(16, dtype=np.float32)

        self.gain_level = 1.0
        self.energy_ema = 0.1
        self.flux_history: Deque[float] = deque(maxlen=43)
        self.beat_timestamps_ms: Deque[int] = deque(maxlen=12)
        self.last_beat_ms = -1000
        self.current_bpm = 120.0

        self._freqs = np.fft.rfftfreq(self.fft_size, d=1.0 / float(self.analysis_rate))
        self._band_masks = self._build_band_masks(DEFAULT_BAND_EDGES_HZ)

    def _build_band_masks(self, edges: List[Tuple[float, float]]) -> List[np.ndarray]:
        masks = []
        for low_hz, high_hz in edges:
            mask = (self._freqs >= low_hz) & (self._freqs < high_hz)
            if not np.any(mask):
                nearest = int(np.argmin(np.abs(self._freqs - 0.5 * (low_hz + high_hz))))
                mask[nearest] = True
            masks.append(mask)
        return masks

    def _anti_alias_and_decimate(self, samples: np.ndarray) -> np.ndarray:
        """Simple 3-tap FIR lowpass [0.25, 0.5, 0.25] before 2:1 decimation."""
        if self.downsample_factor == 1 or len(samples) < 4:
            return samples
        padded = np.pad(samples, (1, 1), mode="edge")
        filtered = 0.25 * padded[:-2] + 0.5 * padded[1:-1] + 0.25 * padded[2:]
        return filtered[::2]

    def process(self, stereo_pcm: np.ndarray, timestamp_ms: int = 0) -> AudioFeatures:
        """Analyze stereo float32 PCM of shape (N, 2) without mutating playback audio."""
        if stereo_pcm.ndim != 2 or stereo_pcm.shape[1] != 2 or stereo_pcm.shape[0] == 0:
            return AudioFeatures(timestamp_ms=timestamp_ms, sample_rate_hz=self.sample_rate)

        left_raw = stereo_pcm[:, 0].astype(np.float32, copy=False)
        right_raw = stereo_pcm[:, 1].astype(np.float32, copy=False)

        # DC offset removal on analysis copy
        left_ac = left_raw - float(np.mean(left_raw))
        right_ac = right_raw - float(np.mean(right_raw))

        # Independent L/R RMS & Peak before any combination
        left_rms = float(np.sqrt(np.mean(left_ac * left_ac)))
        right_rms = float(np.sqrt(np.mean(right_ac * right_ac)))
        left_peak = float(np.max(np.abs(left_ac)))
        right_peak = float(np.max(np.abs(right_ac)))

        max_rms = max(left_rms, right_rms)
        is_silent = max_rms < self.noise_gate

        if is_silent:
            left_rms_gated = 0.0
            right_rms_gated = 0.0
            raw_balance = 0.0
        else:
            left_rms_gated = max(0.0, left_rms - self.noise_gate * 0.5)
            right_rms_gated = max(0.0, right_rms - self.noise_gate * 0.5)
            raw_balance = (right_rms_gated - left_rms_gated) / (right_rms_gated + left_rms_gated + 1e-6)

        alpha = float(np.clip(self.stereo_smoothing, 0.0, 0.95))
        balance = alpha * self.prev_balance + (1.0 - alpha) * raw_balance
        if is_silent and abs(balance) < 0.02:
            balance = 0.0
        pan_velocity = (balance - self.prev_balance) * 43.0
        self.prev_balance = balance

        left_onset = (left_rms_gated > self.prev_left_rms * 1.45 + 0.02) and not is_silent
        right_onset = (right_rms_gated > self.prev_right_rms * 1.45 + 0.02) and not is_silent
        self.prev_left_rms = 0.7 * self.prev_left_rms + 0.3 * left_rms_gated
        self.prev_right_rms = 0.7 * self.prev_right_rms + 0.3 * right_rms_gated

        # Avoid mono cancellation: combine per-channel energy rather than L+R waveform sum
        combined_energy = math.sqrt(0.5 * (left_rms_gated ** 2 + right_rms_gated ** 2))

        # Adaptive gain (analysis only)
        if self.adaptive_gain and not is_silent:
            self.energy_ema = 0.98 * self.energy_ema + 0.02 * combined_energy
            target_gain = 0.35 / max(self.energy_ema, 0.04)
            target_gain = float(np.clip(target_gain, 0.4, 4.0))
            self.gain_level = 0.92 * self.gain_level + 0.08 * target_gain
        elif is_silent:
            self.gain_level = 0.95 * self.gain_level + 0.05 * 1.0

        effective_gain = self.gain_level * self.sensitivity

        # Decimate & push into ring buffers
        dec_l = self._anti_alias_and_decimate(left_ac)
        dec_r = self._anti_alias_and_decimate(right_ac)
        n = min(len(dec_l), self.fft_size)
        if n > 0:
            self.ring_l = np.roll(self.ring_l, -n)
            self.ring_r = np.roll(self.ring_r, -n)
            self.ring_l[-n:] = dec_l[-n:]
            self.ring_r[-n:] = dec_r[-n:]

        # Independent stereo FFT power spectrum combined without phase cancellation
        spec_l = np.abs(np.fft.rfft(self.ring_l * self.window)) / max(self.window_norm, 1e-6)
        spec_r = np.abs(np.fft.rfft(self.ring_r * self.window)) / max(self.window_norm, 1e-6)
        magnitudes = np.sqrt(0.5 * (spec_l ** 2 + spec_r ** 2))

        # High-frequency compensation (gentle tilt +3 dB/octave above 1 kHz)
        tilt = np.clip(1.0 + 0.12 * np.log2(np.maximum(self._freqs, 250.0) / 250.0), 1.0, 2.2)
        compensated = magnitudes * tilt * effective_gain

        raw_bands = np.zeros(16, dtype=np.float32)
        if not is_silent:
            for i, mask in enumerate(self._band_masks):
                val = float(np.sqrt(np.mean(compensated[mask] ** 2)))
                raw_bands[i] = float(np.clip(val * 2.2, 0.0, 1.0))

        # Attack/release smoothing on bands
        for i in range(16):
            coeff = 0.45 if raw_bands[i] > self.smoothed_bands[i] else 0.18
            self.smoothed_bands[i] = (1.0 - coeff) * self.smoothed_bands[i] + coeff * raw_bands[i]

        # Spectral flux & onset detection
        flux = float(np.sum(np.maximum(0.0, magnitudes - self.prev_magnitudes))) * effective_gain
        self.prev_magnitudes = magnitudes
        self.flux_history.append(flux)

        flux_mean = float(np.mean(self.flux_history)) if self.flux_history else 0.0
        flux_std = float(np.std(self.flux_history)) if len(self.flux_history) > 4 else 0.05
        onset_thresh = max(0.08, flux_mean + 1.35 * flux_std)
        onset_detected = (flux > onset_thresh) and not is_silent

        # Beat detection (low-band emphasis + minimum 240 ms refractory period)
        bass_energy = float(np.mean(self.smoothed_bands[0:4]))
        beat_detected = False
        if onset_detected and (bass_energy > 0.22 or flux > flux_mean + 2.0 * flux_std):
            if timestamp_ms - self.last_beat_ms >= 240:
                beat_detected = True
                if self.last_beat_ms >= 0:
                    interval = timestamp_ms - self.last_beat_ms
                    if 250 <= interval <= 2000:
                        self.beat_timestamps_ms.append(timestamp_ms)
                        if len(self.beat_timestamps_ms) >= 3:
                            diffs = np.diff(list(self.beat_timestamps_ms))
                            median_ms = float(np.median(diffs))
                            if median_ms > 0:
                                self.current_bpm = float(np.clip(60000.0 / median_ms, 55.0, 210.0))
                self.last_beat_ms = timestamp_ms

        bands_list = [float(x) for x in self.smoothed_bands]
        stereo = StereoAnalysis(
            left_rms=float(np.clip(left_rms_gated * effective_gain, 0.0, 1.0)),
            right_rms=float(np.clip(right_rms_gated * effective_gain, 0.0, 1.0)),
            left_peak=float(np.clip(left_peak, 0.0, 1.0)),
            right_peak=float(np.clip(right_peak, 0.0, 1.0)),
            balance=float(np.clip(balance, -1.0, 1.0)),
            pan_velocity=float(pan_velocity),
            left_onset=left_onset,
            right_onset=right_onset,
            is_silent=is_silent,
        )

        return AudioFeatures(
            timestamp_ms=timestamp_ms,
            sample_rate_hz=self.sample_rate,
            stereo=stereo,
            combined_energy=float(np.clip(combined_energy * effective_gain, 0.0, 1.0)),
            gain_applied=effective_gain,
            bands_16=bands_list,
            sub_bass=float(np.mean(bands_list[0:2])),
            bass=float(np.mean(bands_list[2:4])),
            low_mid=float(np.mean(bands_list[4:6])),
            mid=float(np.mean(bands_list[6:9])),
            upper_mid=float(np.mean(bands_list[9:11])),
            presence=float(np.mean(bands_list[11:13])),
            treble=float(np.mean(bands_list[13:16])),
            spectral_flux=flux,
            onset_detected=onset_detected,
            beat_detected=beat_detected,
            bpm=self.current_bpm if not is_silent else 0.0,
        )
