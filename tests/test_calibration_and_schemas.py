"""Automated tests for live strip length calibration, current limiting, and JSON examples."""

import json
from pathlib import Path

import numpy as np

from shared.vyra_types import OutputConfig
from simulator.calibration import LiveCalibrationController, apply_current_limit, estimate_strip_current_ma


def test_live_length_calibration_increase_decrease_save_cancel():
    out = OutputConfig(output_id=0, pixel_count=30, max_current_ma=2500)
    cal = LiveCalibrationController()
    cal.start(out)

    # Increase to 120 pixels
    cal.set_length(120, force=True)
    buf_up = cal.render_calibration_buffer(buffer_capacity=150, max_current_ma=2500)
    assert np.sum(buf_up[0]) > 0
    # Endpoint pixel (119) is red-dominant
    assert buf_up[119, 0] > buf_up[119, 1]
    assert np.sum(buf_up[120]) == 0

    # Decrease to 45 pixels: previously lit 45..119 MUST be explicitly cleared to 0
    cal.set_length(45, force=True)
    buf_dn = cal.render_calibration_buffer(buffer_capacity=150, max_current_ma=2500)
    assert buf_dn[44, 0] > buf_dn[44, 1]
    assert np.all(buf_dn[45:125] == 0)

    # Cancel restores 30
    assert cal.cancel(out) == 30
    assert out.pixel_count == 30

    # Save commits new length
    cal.start(out)
    cal.set_length(72, force=True)
    assert cal.save(out) == 72
    assert out.pixel_count == 72


def test_current_limiter_enforces_budget():
    bright_white = np.full((300, 3), 255, dtype=np.uint8)
    limited = apply_current_limit(bright_white, max_current_ma=1500)
    assert estimate_strip_current_ma(limited) <= 1550.0


def test_example_configs_and_schemas_valid_json():
    root = Path(__file__).resolve().parents[1]
    for path in list((root / "shared" / "schemas").glob("*.json")) + list((root / "examples").glob("*.json")):
        data = json.loads(path.read_text(encoding="utf-8"))
        assert isinstance(data, dict)
