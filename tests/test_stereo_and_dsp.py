"""Automated tests for stereo preservation, balance accuracy, and FFT bands."""

from simulator.dsp_engine import VyraDspEngine
from simulator.signal_generator import SyntheticSignalGenerator, TestSignalType


def test_left_only_right_only_and_equal_stereo():
    gen = SyntheticSignalGenerator(44100)
    dsp = VyraDspEngine(44100, stereo_smoothing=0.0)

    gen.set_signal_type(TestSignalType.LEFT_ONLY)
    feat_l = dsp.process(gen.next_block(1024), timestamp_ms=25)
    assert feat_l.stereo.left_rms > 0.1
    assert feat_l.stereo.right_rms == 0.0
    assert feat_l.stereo.balance < -0.95

    gen.set_signal_type(TestSignalType.RIGHT_ONLY)
    feat_r = dsp.process(gen.next_block(1024), timestamp_ms=50)
    assert feat_r.stereo.right_rms > 0.1
    assert feat_r.stereo.left_rms == 0.0
    assert feat_r.stereo.balance > 0.95

    gen.set_signal_type(TestSignalType.EQUAL_STEREO)
    feat_eq = dsp.process(gen.next_block(1024), timestamp_ms=75)
    assert abs(feat_eq.stereo.balance) < 0.05


def test_silence_noise_gating():
    gen = SyntheticSignalGenerator(44100)
    dsp = VyraDspEngine(44100)
    gen.set_signal_type(TestSignalType.SILENCE)
    for i in range(10):
        feat = dsp.process(gen.next_block(1024), timestamp_ms=i * 23)
    assert feat.stereo.is_silent is True
    assert feat.combined_energy == 0.0
    assert feat.stereo.balance == 0.0
    assert all(b == 0.0 for b in feat.bands_16)


def test_frequency_band_separation():
    gen = SyntheticSignalGenerator(44100)
    dsp = VyraDspEngine(44100)

    gen.set_signal_type(TestSignalType.BASS_TONE)
    for i in range(12):
        f_bass = dsp.process(gen.next_block(1024), timestamp_ms=i * 23)
    assert (f_bass.sub_bass + f_bass.bass) > f_bass.treble * 2.0

    dsp_treb = VyraDspEngine(44100)
    gen.set_signal_type(TestSignalType.TREBLE_TONE)
    for i in range(12):
        f_treb = dsp_treb.process(gen.next_block(1024), timestamp_ms=i * 23)
    assert f_treb.treble > f_treb.bass * 2.0


def test_stereo_panning_direction():
    gen = SyntheticSignalGenerator(44100)
    dsp = VyraDspEngine(44100, stereo_smoothing=0.2)
    gen.set_signal_type(TestSignalType.PAN_LEFT_TO_RIGHT)
    balances = []
    # 4 seconds = ~172 blocks of 1024 samples
    for i in range(160):
        f = dsp.process(gen.next_block(1024), timestamp_ms=i * 23)
        if i in (5, 80, 155):
            balances.append(f.stereo.balance)
    assert balances[0] < -0.5
    assert abs(balances[1]) < 0.35
    assert balances[2] > 0.5
