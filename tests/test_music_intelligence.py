"""Automated tests for music intelligence state transitions and hysteresis."""

from shared.vyra_types import AudioFeatures, MusicState, StereoAnalysis
from simulator.music_intelligence import MusicIntelligenceEngine


def test_music_state_silence_and_bass_dominant():
    intel = MusicIntelligenceEngine(min_state_duration_ms=400)

    silent = AudioFeatures(timestamp_ms=0, stereo=StereoAnalysis(is_silent=True), combined_energy=0.0)
    assert intel.update(silent) == MusicState.SILENCE

    bass_feat = AudioFeatures(
        timestamp_ms=600,
        stereo=StereoAnalysis(left_rms=0.6, right_rms=0.6, is_silent=False),
        combined_energy=0.6,
        sub_bass=0.8,
        bass=0.75,
        mid=0.15,
        treble=0.1,
    )
    assert intel.update(bass_feat) == MusicState.BASS_DOMINANT


def test_hysteresis_prevents_rapid_flicker():
    intel = MusicIntelligenceEngine(min_state_duration_ms=500)
    calm = AudioFeatures(
        timestamp_ms=500,
        stereo=StereoAnalysis(left_rms=0.08, right_rms=0.08, is_silent=False),
        combined_energy=0.08,
    )
    assert intel.update(calm) == MusicState.CALM

    # Transition attempted too early (< 500 ms) should hold CALM
    high_early = AudioFeatures(
        timestamp_ms=650,
        stereo=StereoAnalysis(left_rms=0.8, right_rms=0.8, is_silent=False),
        combined_energy=0.85,
    )
    assert intel.update(high_early) == MusicState.CALM
