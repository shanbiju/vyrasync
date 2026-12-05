"""Rule-based music intelligence engine with adaptive thresholds and hysteresis."""

from __future__ import annotations

from collections import deque
from typing import Deque

import numpy as np

from shared.vyra_types import AudioFeatures, MusicState


class MusicIntelligenceEngine:
    """Classifies musical passages over short and long feature histories."""

    def __init__(self, min_state_duration_ms: int = 500) -> None:
        self.min_state_duration_ms = min_state_duration_ms
        self.current_state = MusicState.SILENCE
        self.state_entered_ms = 0

        self.short_energy: Deque[float] = deque(maxlen=15)   # ~0.35s
        self.long_energy: Deque[float] = deque(maxlen=170)   # ~4.0s
        self.flux_hist: Deque[float] = deque(maxlen=40)
        self.onset_density: Deque[int] = deque(maxlen=43)

    def update(self, features: AudioFeatures) -> MusicState:
        ts = features.timestamp_ms
        energy = features.combined_energy

        self.short_energy.append(energy)
        self.long_energy.append(energy)
        self.flux_hist.append(features.spectral_flux)
        self.onset_density.append(1 if features.onset_detected else 0)

        if features.stereo.is_silent and energy < 0.02:
            if ts - self.state_entered_ms >= 350 or self.current_state == MusicState.SILENCE:
                return self._transition(MusicState.SILENCE, ts)
            return self.current_state

        short_avg = float(np.mean(self.short_energy))
        long_avg = float(np.mean(self.long_energy))
        onset_rate = float(np.sum(self.onset_density))

        # Detect dramatic dynamic events first
        bass_total = 0.5 * (features.sub_bass + features.bass)
        mid_total = 0.5 * (features.low_mid + features.mid)
        high_total = 0.5 * (features.upper_mid + features.presence + features.treble)

        candidate = self.current_state

        if long_avg > 0.12 and short_avg > long_avg * 1.55 and bass_total > 0.45 and features.beat_detected:
            candidate = MusicState.DROP
        elif long_avg > 0.25 and short_avg < long_avg * 0.45 and short_avg > 0.05:
            candidate = MusicState.BREAKDOWN
        elif len(self.short_energy) >= 12 and self._is_rising(self.short_energy) and onset_rate >= 4:
            candidate = MusicState.BUILDUP
        elif bass_total > max(mid_total, high_total) * 1.45 and bass_total > 0.30:
            candidate = MusicState.BASS_DOMINANT
        elif onset_rate >= 7 and high_total > 0.22:
            candidate = MusicState.PERCUSSION_DOMINANT
        elif mid_total > bass_total * 1.25 and mid_total > 0.22:
            candidate = MusicState.MELODY_DOMINANT
        elif short_avg < 0.12:
            candidate = MusicState.CALM
        elif short_avg < 0.28:
            candidate = MusicState.LOW_ENERGY
        elif short_avg < 0.55:
            candidate = MusicState.MEDIUM_ENERGY
        else:
            candidate = MusicState.HIGH_ENERGY

        # Hysteresis: avoid jittering on every frame
        if candidate != self.current_state:
            required_hold = 180 if candidate in (MusicState.DROP, MusicState.BREAKDOWN) else self.min_state_duration_ms
            if ts - self.state_entered_ms >= required_hold:
                return self._transition(candidate, ts)
        return self.current_state

    def _transition(self, new_state: MusicState, ts: int) -> MusicState:
        if new_state != self.current_state:
            self.current_state = new_state
            self.state_entered_ms = ts
        return self.current_state

    @staticmethod
    def _is_rising(values: Deque[float]) -> bool:
        arr = list(values)
        mid = len(arr) // 2
        return float(np.mean(arr[mid:])) > float(np.mean(arr[:mid])) * 1.18 + 0.04
