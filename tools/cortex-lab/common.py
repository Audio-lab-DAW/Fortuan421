# for: task CX-L1 (15 Dec 2026)
# Shared constants and small helpers of the Cortex lab. Every number here is part of the contract with the engine
# (docs/cortex-dsp.md); change it only together with that document and a new `arch` string.
import json, os, struct, wave
import numpy as np

LAB = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(LAB, '..', '..'))
WORK = os.environ.get('CX_WORK', '/tmp/cortex-work')   # renders, datasets, checkpoints (never committed)

FEAT_SR = 16000          # the feature extractor works on the input resampled to 16 kHz
FRAME_RATE = 250         # control frames per second (4 ms)
FEAT_HOP = FEAT_SR // FRAME_RATE   # 64 samples at 16 kHz
TRAIN_SR = 24000         # the lab synthesises and compares at 24 kHz
TRAIN_HOP = TRAIN_SR // FRAME_RATE  # 96
BAND_HZ = 12000.0        # harmonics and noise exist only below this (the training Nyquist)
N_HARM = 64
N_NOISE = 64
F0_MIN, F0_MAX = 50.0, 2000.0
N_IN = 5                 # f0, loudness, breath, bright, has_timbre


def hz_to_midi(f):
    return 69.0 + 12.0 * np.log2(np.maximum(f, 1e-6) / 440.0)


def midi_to_hz(m):
    return 440.0 * 2.0 ** ((np.asarray(m, np.float64) - 69.0) / 12.0)


def write_wav(path, x, sr):
    """16-bit PCM mono, peak-safe (no normalisation: levels are part of what we listen to)"""
    y = np.clip(np.asarray(x, np.float64), -1, 1)
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(int(sr))
        w.writeframes((y * 32767).astype('<i2').tobytes())


def read_wav(path):
    with wave.open(path, 'rb') as w:
        sr = w.getframerate(); n = w.getnframes(); ch = w.getnchannels(); sw = w.getsampwidth()
        b = w.readframes(n)
    if sw == 2:
        x = np.frombuffer(b, '<i2').astype(np.float64) / 32768.0
    elif sw == 4:
        x = np.frombuffer(b, '<i4').astype(np.float64) / 2147483648.0
    else:
        raise ValueError('unsupported wav width %d' % sw)
    return x.reshape(-1, ch).mean(1), sr


def resample(x, sr_in, sr_out):
    """polyphase resampler (scipy); the engine uses its own (lane N's) resampler: the features tolerate the difference"""
    if sr_in == sr_out:
        return np.asarray(x, np.float64)
    from math import gcd
    from scipy.signal import resample_poly
    g = gcd(int(sr_in), int(sr_out))
    return resample_poly(np.asarray(x, np.float64), int(sr_out) // g, int(sr_in) // g)
