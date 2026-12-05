"""Synthetic stereo audio test signal generator for VYRA simulation and verification."""

from __future__ import annotations

import math
from enum import Enum
from typing import Tuple

import numpy as np


class TestSignalType(str, Enum):
    LEFT_ONLY = "left_only"
    RIGHT_ONLY = "right_only"
    EQUAL_STEREO = "equal_stereo"
    PAN_LEFT_TO_RIGHT = "pan_left_to_right"
    PAN_RIGHT_TO_LEFT = "pan_right_to_left"
    ALTERNATING_PULSES = "alternating_pulses"
    FREQUENCY_SWEEP = "frequency_sweep"
    BASS_TONE = "bass_tone"
    MID_TONE = "mid_tone"
    TREBLE_TONE = "treble_tone"
    SILENCE = "silence"
    SUDDEN_ENERGY_CHANGE = "sudden_energy_change"


class SyntheticSignalGenerator:
    """Generates phase-continuous stereo float32 PCM chunks in [-1.0, 1.0]."""

    def __init__(self, sample_rate: int = 44100) -> None:
        self.sample_rate = sample_rate
        self.signal_type = TestSignalType.ALTERNATING_PULSES
        self.sample_index = 0
        self.amplitude = 0.65

    def set_signal_type(self, signal_type: TestSignalType) -> None:
        if signal_type != self.signal_type:
            self.signal_type = signal_type
            self.sample_index = 0

    def reset(self) -> None:
        self.sample_index = 0

    def next_block(self, num_frames: int = 1024) -> np.ndarray:
        """Return stereo PCM float32 array of shape (num_frames, 2)."""
        idx = np.arange(self.sample_index, self.sample_index + num_frames, dtype=np.float64)
        t = idx / float(self.sample_rate)
        self.sample_index += num_frames

        amp = self.amplitude
        left = np.zeros(num_frames, dtype=np.float64)
        right = np.zeros(num_frames, dtype=np.float64)

        sig = self.signal_type
        if sig == TestSignalType.SILENCE:
            pass
        elif sig == TestSignalType.LEFT_ONLY:
            tone = amp * np.sin(2.0 * math.pi * 220.0 * t)
            left = tone
        elif sig == TestSignalType.RIGHT_ONLY:
            tone = amp * np.sin(2.0 * math.pi * 220.0 * t)
            right = tone
        elif sig == TestSignalType.EQUAL_STEREO:
            beat_env = 0.35 + 0.65 * np.maximum(0.0, np.sin(2.0 * math.pi * 2.0 * t)) ** 4
            tone = amp * beat_env * (0.6 * np.sin(2.0 * math.pi * 90.0 * t) + 0.4 * np.sin(2.0 * math.pi * 880.0 * t))
            left = tone
            right = tone
        elif sig == TestSignalType.PAN_LEFT_TO_RIGHT:
            cycle = (t % 4.0) / 4.0  # 0 -> 1 over 4 seconds
            angle = cycle * (math.pi / 2.0)
            tone = amp * np.sin(2.0 * math.pi * 330.0 * t)
            left = tone * np.cos(angle)
            right = tone * np.sin(angle)
        elif sig == TestSignalType.PAN_RIGHT_TO_LEFT:
            cycle = (t % 4.0) / 4.0
            angle = (1.0 - cycle) * (math.pi / 2.0)
            tone = amp * np.sin(2.0 * math.pi * 330.0 * t)
            left = tone * np.cos(angle)
            right = tone * np.sin(angle)
        elif sig == TestSignalType.ALTERNATING_PULSES:
            # 120 BPM (0.5s period): even beats left, odd beats right
            beat_idx = np.floor(t * 2.0).astype(np.int64)
            phase = (t * 2.0) - beat_idx
            env = np.exp(-phase * 7.0)
            carrier = amp * env * (0.7 * np.sin(2.0 * math.pi * 110.0 * t) + 0.3 * np.sin(2.0 * math.pi * 1200.0 * t))
            is_left = (beat_idx % 2) == 0
            left = np.where(is_left, carrier, 0.0)
            right = np.where(~is_left, carrier, 0.0)
        elif sig == TestSignalType.FREQUENCY_SWEEP:
            # 4-second logarithmic sweep 30 Hz -> 9500 Hz
            cycle = (t % 4.0) / 4.0
            f0, f1 = 30.0, 9500.0
            k = (f1 / f0) ** cycle
            inst_phase = 2.0 * math.pi * f0 * 4.0 / math.log(f1 / f0) * (k - 1.0)
            tone = amp * np.sin(inst_phase)
            left = tone
            right = tone
        elif sig == TestSignalType.BASS_TONE:
            pulse = 0.4 + 0.6 * (np.sin(2.0 * math.pi * 2.1 * t) > 0.3)
            tone = amp * pulse * (0.65 * np.sin(2.0 * math.pi * 55.0 * t) + 0.35 * np.sin(2.0 * math.pi * 110.0 * t))
            left = tone
            right = tone
        elif sig == TestSignalType.MID_TONE:
            tone = amp * np.sin(2.0 * math.pi * 1000.0 * t)
            left = tone
            right = tone
        elif sig == TestSignalType.TREBLE_TONE:
            tone = amp * np.sin(2.0 * math.pi * 7500.0 * t)
            left = tone
            right = tone
        elif sig == TestSignalType.SUDDEN_ENERGY_CHANGE:
            cycle = t % 6.0
            tone = np.sin(2.0 * math.pi * 80.0 * t) + 0.5 * np.sin(2.0 * math.pi * 1500.0 * t)
            env = np.where(cycle < 2.0, 0.08, np.where(cycle < 4.5, 0.9, 0.0))
            left = amp * env * tone * 0.7
            right = amp * env * tone * 0.7

        stereo = np.stack([left, right], axis=-1).astype(np.float32)
        return np.clip(stereo, -1.0, 1.0)
