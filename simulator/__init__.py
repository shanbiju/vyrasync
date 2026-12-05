"""Portable VYRA simulation & reference DSP/choreography package."""

from .calibration import LiveCalibrationController, apply_current_limit, estimate_strip_current_ma
from .cluster_engine import DynamicClusterEngine, PaletteEngine, make_room_preset
from .dsp_engine import VyraDspEngine
from .music_intelligence import MusicIntelligenceEngine
from .signal_generator import SyntheticSignalGenerator, TestSignalType

__all__ = [
    "SyntheticSignalGenerator",
    "TestSignalType",
    "VyraDspEngine",
    "MusicIntelligenceEngine",
    "DynamicClusterEngine",
    "PaletteEngine",
    "make_room_preset",
    "LiveCalibrationController",
    "apply_current_limit",
    "estimate_strip_current_ma",
]
