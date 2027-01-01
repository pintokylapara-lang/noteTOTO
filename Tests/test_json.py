import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Python"))

from notet0t0_analyzer import cqt_bins, estimate_bpm
import numpy as np


def test_cqt_bin_count():
    rate = 48000
    t = np.arange(rate * 2) / rate
    mono = 0.5 * np.sin(2 * np.pi * 440 * t)
    bins = cqt_bins(mono, rate)
    assert bins.shape == (84,)


def test_bpm_stays_in_range():
    rate = 48000
    t = np.arange(rate * 8) / rate
    mono = np.zeros_like(t)
    for beat in np.arange(0.0, 8.0, 0.5):
        i = int(beat * rate)
        mono[i:i + 200] = 1.0
    bpm = estimate_bpm(mono, rate)
    assert 70.0 <= bpm <= 180.0
