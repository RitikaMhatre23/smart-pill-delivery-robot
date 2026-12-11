"""Feature extraction shared by training and live classification.

A window of ultrasonic distance readings (20 Hz) is summarised into
features that separate static obstacles (flat signal) from dynamic ones
(people moving: changing distance, higher variance).
"""
import numpy as np

WINDOW = 20  # 1 second at 20 Hz

FEATURE_NAMES = ["mean", "std", "slope", "range", "mean_abs_diff", "min"]


def extract_features(window):
    d = np.asarray(window, dtype=float)
    t = np.arange(len(d))
    slope = np.polyfit(t, d, 1)[0] if len(d) > 1 else 0.0
    return [
        d.mean(),
        d.std(),
        slope,
        d.max() - d.min(),
        np.abs(np.diff(d)).mean() if len(d) > 1 else 0.0,
        d.min(),
    ]
