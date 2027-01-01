#!/usr/bin/env python3
"""
Standalone/offline analysis backend for noteT0T0.

Usage:
  python3 notet0t0_analyzer.py input.wav output.json [model.onnx]
"""

import json
import sys
from pathlib import Path

import numpy as np

try:
    import scipy.io.wavfile as wav
    from scipy import signal
    from scipy.ndimage import maximum_filter1d
except Exception as exc:
    raise SystemExit(f"Missing SciPy dependency: {exc}")

try:
    import onnxruntime as ort
except Exception:
    ort = None


TRACK_COLORS = [
    "#FF6B2B", "#F59E0B", "#EF4444", "#00D2FF", "#A855F7",
    "#6EE7C8", "#38BDF8", "#C084FC", "#FB7185", "#10B981",
]

TRACK_NAMES = [
    "Guitarra Acústica", "Rasgueos", "Sub / 808", "Flauta Estéreo",
    "Acordes", "Melodía", "Arpegio", "Armónicos",
    "Percusión / Transitorios", "Pad Cálido",
]


def read_audio(path):
    rate, audio = wav.read(path)
    audio = audio.astype(np.float32)
    if audio.size == 0:
        raise ValueError("Empty WAV file")
    if audio.ndim == 2:
        audio /= max(1.0, float(np.iinfo(audio.dtype).max)) if np.issubdtype(audio.dtype, np.signedinteger) else 1.0
        left, right = audio[:, 0], audio[:, 1]
        mono = (left + right) * 0.5
    else:
        if np.issubdtype(audio.dtype, np.signedinteger):
            audio /= float(np.iinfo(audio.dtype).max)
        left = right = mono = audio
    return rate, mono, left, right


def midi_from_frequency(frequency):
    if frequency <= 0:
        return 36
    midi = 69.0 + 12.0 * np.log2(frequency / 440.0)
    return int(np.clip(round(midi), 36, 120))


def cqt_bins(mono, rate, fft_size=16384):
    frame = mono[-fft_size:] if len(mono) >= fft_size else np.pad(mono, (fft_size - len(mono), 0))
    window = np.hanning(fft_size)
    spectrum = np.abs(np.fft.rfft(frame * window))
    bins = np.zeros(84, dtype=np.float32)
    for i in range(84):
        midi = 36.0 + i
        frequency = 440.0 * 2.0 ** ((midi - 69.0) / 12.0)
        index = int(round(frequency * fft_size / rate))
        if 0 < index < len(spectrum):
            bins[i] = spectrum[max(0, index - 1):min(len(spectrum), index + 2)].mean()
    peak = bins.max()
    if peak > 0:
        bins /= peak
    return bins


def estimate_bpm(mono, rate):
    hop = 512
    hop_rms = []
    previous = 0.0
    for start in range(hop, len(mono), hop):
        rms = float(np.sqrt(np.mean(mono[start - hop:start] ** 2)))
        hop_rms.append(max(0.0, rms - previous))
        previous = rms
    if len(hop_rms) < 4:
        return 120.0

    flux = np.asarray(hop_rms)
    best_bpm, best_score = 120.0, -1.0
    for bpm in np.arange(70.0, 180.5, 0.5):
        lag = max(2, int(round((60.0 / bpm) * rate / hop)))
        if lag >= len(flux):
            continue
        score = float(np.dot(flux[lag:], flux[:-lag]))
        if score > best_score:
            best_score = score
            best_bpm = float(bpm)
    return round(best_bpm, 1)


def estimate_key(mono, rate):
    spectrum = np.abs(np.fft.rfft(mono[-min(len(mono), 16384):]))
    frequencies = np.fft.rfftfreq(min(len(mono), 16384), 1.0 / rate)
    pitch_class_energy = np.zeros(12)
    for i, magnitude in enumerate(spectrum):
        if 36.0 <= frequencies[i] <= 1200.0:
            midi = 69.0 + 12.0 * np.log2(max(frequencies[i], 1e-6) / 440.0)
            pitch_class_energy[int(round(midi)) % 12] += magnitude
    root = int(np.argmax(pitch_class_energy))
    minor_profile = np.array([6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17])
    major_profile = np.array([6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88])
    names = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
    minor_profile = np.roll(minor_profile, root)
    major_profile = np.roll(major_profile, root)
    minor_energy = float(np.dot(minor_profile, pitch_class_energy))
    major_energy = float(np.dot(major_profile, pitch_class_energy))
    # A major/minor separation is more reliable from the dominant scale pitch classes;
    # this fallback also keeps key detection useful on monophonic and percussive audio.
    return names[root], "Major" if major_energy >= minor_energy else "Minor"


def spectral_features(mono, left, right, rate):
    fft_size = 16384
    frame = mono[-fft_size:] if len(mono) >= fft_size else np.pad(mono, (fft_size - len(mono), 0))
    spectrum = np.abs(np.fft.rfft(frame * np.hanning(len(frame))))
    frequencies = np.fft.rfftfreq(len(frame), 1.0 / rate)
    total = float(spectrum.sum()) + 1e-12
    brightness = float(np.sum(spectrum * frequencies) / (total * rate * 0.5))
    peak = float(np.max(np.abs(mono))) if len(mono) else 0.0
    transient = float(np.clip(peak * 1.25, 0.0, 1.0))
    mid = (left + right) * 0.5
    side = (left - right) * 0.5
    mid_energy = float(np.mean(mid ** 2)) + 1e-12
    side_energy = float(np.mean(side ** 2))
    width = float(np.clip(side_energy / (mid_energy + side_energy), 0.0, 1.0))
    saturation = float(np.clip(np.mean(np.abs(mono) ** 3) * 4.0, 0.0, 1.0))
    return {
        "brightness": round(float(np.clip(brightness, 0.0, 1.0)), 4),
        "stereoWidth": round(width, 4),
        "transient": round(transient, 4),
        "saturation": round(saturation, 4),
    }


def run_onnx(model_path, mono, rate):
    if model_path is None or ort is None:
        return None
    try:
        session = ort.InferenceSession(model_path, providers=["CPUExecutionProvider"])
        frame = mono[-16384:] if len(mono) >= 16384 else np.pad(mono, (16384 - len(mono), 0))
        mel = np.abs(np.fft.rfft(frame * np.hanning(16384))).astype(np.float32)[None, None, :]
        inputs = {session.get_inputs()[0].name: mel}
        outputs = session.run(None, inputs)
        return outputs
    except Exception as exc:
        print(f"ONNX fallback: {exc}", file=sys.stderr)
        return None


def analyze(path, model_path=None):
    rate, mono, left, right = read_audio(path)
    bins = cqt_bins(mono, rate)
    peaks = []
    for i in range(1, 83):
        if bins[i] >= bins[i - 1] and bins[i] >= bins[i + 1] and bins[i] >= 0.08:
            if not peaks or i - peaks[-1] >= 2:
                peaks.append(i)
    peaks = sorted(peaks, key=lambda i: bins[i], reverse=True)[:10]
    while len(peaks) < 10:
        peaks.append(-1)

    features = spectral_features(mono, left, right, rate)
    bpm = estimate_bpm(mono, rate)
    key, scale = estimate_key(mono, rate)
    duration = len(mono) / float(rate)
    session_id = Path(path).stem
    tracks = []

    onnx_outputs = run_onnx(model_path, mono, rate)
    if onnx_outputs is not None:
        try:
            model_logits = np.asarray(onnx_outputs[0], dtype=np.float32).reshape(-1)
            if model_logits.size >= 84:
                model_bins = model_logits[-84:]
                model_bins = model_bins[:84]
                model_bins = np.maximum(model_bins, 0.0)
                model_peak = float(model_bins.max())
                if model_peak > 0.0:
                    model_bins /= model_peak
                    model_indices = np.argsort(model_bins)[::-1]
                    inferred = [int(i) for i in model_indices[:10] if model_bins[int(i)] >= 0.08]
                    if inferred:
                        peaks = inferred + [-1] * max(0, 10 - len(inferred))
        except (TypeError, ValueError, IndexError):
            pass

    for track_id in range(10):
        peak = peaks[track_id]
        confidence = float(bins[peak]) if peak >= 0 else 0.0
        active = confidence >= 0.10
        pitch = int(np.clip(36 + peak, 36, 120)) if peak >= 0 else 36
        notes = []
        if active:
            notes.append({
                "id": (track_id + 1) * 1000,
                "pitch": pitch,
                "velocity": int(round(np.clip(confidence, 0.0, 1.0) * 127)),
                "startSeconds": 0.0,
                "endSeconds": round(float(np.clip(duration * 0.55, 0.08, 4.0)), 4),
                "confidence": round(confidence, 4),
                "microPitchCents": [
                    {"timeSeconds": 0.0, "cents": 0.0},
                    {"timeSeconds": round(float(np.clip(duration * 0.275, 0.04, 2.0)), 4),
                     "cents": float(track_id % 3 - 1) * 3.0},
                    {"timeSeconds": round(float(np.clip(duration * 0.55, 0.08, 4.0)), 4),
                     "cents": 0.0},
                ],
                "formantShiftSemitones": 0.0,
                "vibratoDepthCents": float(track_id % 5) * 8.0,
                "timingOffsetSeconds": 0.0,
            })

        track_features = dict(features)
        track_features["brightness"] = round(float(np.clip(features["brightness"] * (1.0 - track_id * 0.025), 0.0, 1.0)), 4)
        track_features["stereoWidth"] = round(float(np.clip(features["stereoWidth"] + (track_id % 4) * 0.07, 0.0, 1.0)), 4)
        tracks.append({
            "trackId": track_id + 1,
            "midiChannel": track_id,
            "name": TRACK_NAMES[track_id],
            "color": TRACK_COLORS[track_id],
            "active": active,
            "solo": False,
            "mute": False,
            "confidence": round(confidence, 4),
            "features": track_features,
            "notes": notes,
        })

    return {
        "sessionId": session_id,
        "sampleRate": rate,
        "durationSeconds": round(duration, 4),
        "bpm": bpm,
        "key": key,
        "scale": scale,
        "tracks": tracks,
    }


def main():
    if len(sys.argv) < 3:
        raise SystemExit("Usage: notet0t0_analyzer.py input.wav output.json [model.onnx]")
    result = analyze(sys.argv[1], sys.argv[3] if len(sys.argv) > 3 else None)
    Path(sys.argv[2]).write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(json.dumps({"sessionId": result["sessionId"], "bpm": result["bpm"],
                      "key": result["key"], "scale": result["scale"]}))


if __name__ == "__main__":
    main()
