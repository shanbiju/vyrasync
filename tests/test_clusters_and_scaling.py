"""Automated tests for dynamic clusters, dark gaps, stereo zones, and strip scaling."""

import numpy as np

from shared.vyra_types import AudioFeatures, MusicState, OutputConfig, StereoAnalysis, StereoMappingMode
from simulator.cluster_engine import DynamicClusterEngine


def test_dark_gaps_and_automatic_length_scaling():
    engine = DynamicClusterEngine()
    engine.spawn_cluster(
        output_id=0,
        position=0.5,
        width=0.15,
        color=(168, 85, 247),
        brightness=1.0,
        lifetime_ms=1000.0,
    )
    feat = AudioFeatures()
    outputs = [
        OutputConfig(output_id=0, pixel_count=20),
        OutputConfig(output_id=1, pixel_count=200),
    ]
    # Spawn identical proportional cluster on output 1
    engine.spawn_cluster(
        output_id=1,
        position=0.5,
        width=0.15,
        color=(168, 85, 247),
        brightness=1.0,
        lifetime_ms=1000.0,
    )
    engine.pool[0].age_ms = 100.0
    engine.pool[1].age_ms = 100.0

    rendered = engine.render_outputs(feat, outputs)
    buf20 = rendered[0]
    buf200 = rendered[1]

    # Edges should be dark (intentional dark gaps) while center glows
    assert np.sum(buf20[0]) == 0 and np.sum(buf20[-1]) == 0
    assert np.sum(buf200[0]) == 0 and np.sum(buf200[-1]) == 0
    assert np.sum(buf20[10]) > 100
    assert np.sum(buf200[100]) > 100

    lit20 = int(np.sum(np.sum(buf20, axis=1) > 10))
    lit200 = int(np.sum(np.sum(buf200, axis=1) > 10))
    assert 2 <= lit20 <= 6
    assert 20 <= lit200 <= 50


def test_dual_output_stereo_split_left_only():
    engine = DynamicClusterEngine()
    engine.stereo_mode = StereoMappingMode.DUAL_OUTPUT_SPLIT
    outputs = [OutputConfig(output_id=0, pixel_count=30), OutputConfig(output_id=1, pixel_count=30)]
    feat = AudioFeatures(
        timestamp_ms=100,
        stereo=StereoAnalysis(left_rms=0.8, right_rms=0.0, balance=-1.0, left_onset=True, is_silent=False),
        combined_energy=0.6,
        beat_detected=True,
    )
    bufs = engine.step(50.0, feat, MusicState.HIGH_ENERGY, outputs)
    assert np.sum(bufs[0]) > 0
    assert np.sum(bufs[1]) == 0
