"""Shared canonical data types for VYRA simulation, desktop, and tests."""

from __future__ import annotations

from dataclasses import dataclass, field
from enum import Enum, IntEnum
from typing import Dict, List, Tuple

RGB = Tuple[int, int, int]


class MusicState(str, Enum):
    SILENCE = "SILENCE"
    CALM = "CALM"
    LOW_ENERGY = "LOW_ENERGY"
    MEDIUM_ENERGY = "MEDIUM_ENERGY"
    HIGH_ENERGY = "HIGH_ENERGY"
    BASS_DOMINANT = "BASS_DOMINANT"
    MELODY_DOMINANT = "MELODY_DOMINANT"
    PERCUSSION_DOMINANT = "PERCUSSION_DOMINANT"
    BUILDUP = "BUILDUP"
    DROP = "DROP"
    BREAKDOWN = "BREAKDOWN"


class StereoMappingMode(IntEnum):
    DUAL_OUTPUT_SPLIT = 0
    SINGLE_STRIP_ZONES = 1
    BOTH_STRIPS_ZONED = 2
    CUSTOM_GEOMETRY = 3
    COMBINED_MONO = 4
    AUTO_CHOREOGRAPHY = 5


class OperatingMode(str, Enum):
    AUTOMATIC = "automatic"
    CONCERT = "concert"
    VIBE = "vibe"
    RAVE = "rave"
    BASS = "bass"
    SPECTRUM = "spectrum"
    STEREO = "stereo"
    AMBIENT = "ambient"
    STATIC = "static"
    ANIMATED = "animated"
    SLEEP = "sleep"
    CALIBRATION = "calibration"


class BlendMode(IntEnum):
    ADD = 0
    MAX = 1
    ALPHA = 2


class MovementPattern(IntEnum):
    STATIC = 0
    LINEAR = 1
    EXPAND = 2
    CONTRACT = 3
    PING_PONG = 4
    PAN_FOLLOW = 5


@dataclass
class StereoAnalysis:
    left_rms: float = 0.0
    right_rms: float = 0.0
    left_peak: float = 0.0
    right_peak: float = 0.0
    balance: float = 0.0          # -1.0 (left) .. +1.0 (right)
    pan_velocity: float = 0.0     # rate of change of balance
    left_onset: bool = False
    right_onset: bool = False
    is_silent: bool = True


@dataclass
class AudioFeatures:
    timestamp_ms: int = 0
    sample_rate_hz: int = 44100
    stereo: StereoAnalysis = field(default_factory=StereoAnalysis)
    combined_energy: float = 0.0
    gain_applied: float = 1.0
    bands_16: List[float] = field(default_factory=lambda: [0.0] * 16)
    sub_bass: float = 0.0         # 20-60 Hz
    bass: float = 0.0             # 60-250 Hz
    low_mid: float = 0.0          # 250-500 Hz
    mid: float = 0.0              # 500-2000 Hz
    upper_mid: float = 0.0        # 2-4 kHz
    presence: float = 0.0         # 4-6 kHz
    treble: float = 0.0           # 6-10+ kHz
    spectral_flux: float = 0.0
    onset_detected: bool = False
    beat_detected: bool = False
    bpm: float = 0.0


@dataclass
class VyraCluster:
    cluster_id: int
    active: bool = False
    output_id: int = 0
    virtual_zone_id: int = 0
    position: float = 0.5          # normalized 0.0..1.0
    width: float = 0.12            # normalized 0.0..1.0
    color: RGB = (168, 85, 247)    # Electric Violet default
    brightness: float = 1.0        # 0.0..1.0
    velocity: float = 0.0          # normalized units/sec
    direction: int = 1             # +1 or -1
    age_ms: float = 0.0
    lifetime_ms: float = 650.0
    attack_ms: float = 40.0
    release_ms: float = 280.0
    frequency_band: int = 0        # 0..15
    stereo_affinity: float = 0.0   # -1.0 (L) .. 0.0 (C) .. +1.0 (R)
    priority: int = 1
    blend_mode: BlendMode = BlendMode.ADD
    pattern: MovementPattern = MovementPattern.STATIC
    min_gap: float = 0.03          # normalized dark gap hint


@dataclass
class OutputConfig:
    output_id: int = 0
    name: str = "Main Strip"
    enabled: bool = True
    gpio: int = 18
    pixel_count: int = 30
    pixels_per_meter: int = 60
    chipset: str = "WS2812B"
    color_order: str = "GRB"
    reversed: bool = False
    brightness: int = 255
    max_current_ma: int = 1500
    pixel_offset: int = 0
    grouping: int = 1
    spacing: int = 0


@dataclass
class CalibrationState:
    active: bool = False
    output_id: int = 0
    target_pixels: int = 30
    previous_pixels: int = 30
    endpoint_marker: bool = True
    test_color: RGB = (34, 197, 94)
    test_brightness: int = 96
    individual_pixel: int = -1
    moving_pixel: bool = False


@dataclass
class RoomSegment:
    segment_id: int
    output_id: int
    start_px: int
    end_px: int
    x1: float
    y1: float
    x2: float
    y2: float
    zone: str = "full"             # left, right, center, full
    reversed: bool = False


DEFAULT_BAND_EDGES_HZ: List[Tuple[float, float]] = [
    (20.0, 40.0), (40.0, 60.0),         # Sub-bass
    (60.0, 120.0), (120.0, 250.0),      # Bass
    (250.0, 375.0), (375.0, 500.0),     # Lower midrange
    (500.0, 900.0), (900.0, 1400.0),    # Midrange
    (1400.0, 2000.0), (2000.0, 2800.0), # Mid -> Upper mid
    (2800.0, 4000.0), (4000.0, 5000.0), # Upper mid -> Presence
    (5000.0, 6000.0), (6000.0, 7500.0), # Presence -> Treble
    (7500.0, 9000.0), (9000.0, 11000.0) # Treble
]

PALETTES: Dict[str, List[RGB]] = {
    "purple_cyan": [(168, 85, 247), (34, 211, 238), (245, 245, 250), (124, 58, 237)],
    "cyberpunk": [(255, 0, 128), (0, 245, 255), (168, 85, 247), (255, 215, 0)],
    "electronic": [(34, 211, 238), (59, 130, 246), (139, 92, 246), (236, 72, 153)],
    "neon": [(57, 255, 20), (0, 255, 255), (255, 20, 147), (255, 255, 0)],
    "concert": [(255, 190, 90), (245, 245, 250), (168, 85, 247), (56, 189, 248)],
    "ocean": [(14, 165, 233), (34, 211, 238), (20, 184, 166), (99, 102, 241)],
    "sunset": [(251, 146, 60), (244, 63, 94), (168, 85, 247), (253, 224, 71)],
    "warm": [(255, 147, 41), (255, 197, 143), (239, 68, 68), (250, 204, 21)],
    "minimal": [(245, 245, 250), (148, 163, 184), (34, 211, 238), (168, 85, 247)],
    "green_purple": [(34, 197, 94), (168, 85, 247), (16, 185, 129), (192, 132, 252)],
}
