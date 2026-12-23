#!/usr/bin/env python3
"""A report on a WAV dump from a script (A6 S4: `audio-dump <name>`, port/audio_out.h): to judge the sound without
listening to it. Needs numpy. Usage: audio_report.py <file.wav> [window seconds, default 5] [--compare other.wav]

Prints the length and SHA-1 of the samples (as the port's log does), then per window: RMS and peak (dBFS) for left
and right; then the longest silences (peak below -80 dBFS), clicks (sample-to-sample steps over 12000), DC, energy by
band, and a rough beat period from the onsets. Times are shown in seconds and in retraces (735 samples a retrace, the
scripts' fixed clock), so they line up with the script's log. --compare prints where two dumps first differ.
"""
import hashlib
import sys
import wave

import numpy as np

RETRACE = 735


def load(path):
    with wave.open(path, "rb") as w:
        assert w.getnchannels() == 2 and w.getsampwidth() == 2, "16-bit stereo expected"
        rate = w.getframerate()
        raw = w.readframes(w.getnframes())
    return rate, raw, np.frombuffer(raw, dtype="<i2").reshape(-1, 2).astype(np.float64)


def db(x):
    return 20 * np.log10(max(x, 1e-9) / 32768.0) if x >= 1 else -99.0


def when(i, rate):
    return f"{i / rate:7.2f} s (retrace {i // RETRACE:5d})"


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    path = args[0]
    win = float(args[1]) if len(args) > 1 else 5.0
    rate, raw, a = load(path)
    n = len(a)
    print(f"{path}: {n} samples, {n / rate:.2f} s at {rate} Hz, SHA-1 {hashlib.sha1(raw).hexdigest()}")

    if "--compare" in sys.argv:
        other = sys.argv[sys.argv.index("--compare") + 1]
        _, raw2, b = load(other)
        m = min(len(a), len(b))
        diff = np.nonzero(np.any(a[:m] != b[:m], axis=1))[0]
        if len(diff) == 0 and len(a) == len(b):
            print(f"compare: identical to {other}")
        elif len(diff) == 0:
            print(f"compare: the same for {m} samples; lengths {len(a)} and {len(b)}")
        else:
            print(f"compare: first differs at {when(diff[0], rate)}; {len(diff)} samples differ")
        return

    print("\nlevels (dBFS)           RMS L   RMS R  peak L  peak R")
    step = int(win * rate)
    for s in range(0, n, step):
        seg = a[s:s + step]
        rms = np.sqrt((seg ** 2).mean(axis=0))
        pk = np.abs(seg).max(axis=0)
        print(f"  {when(s, rate)}  {db(rms[0]):6.1f}  {db(rms[1]):6.1f}  {db(pk[0]):6.1f}  {db(pk[1]):6.1f}")

    # silences: 10 ms blocks whose peak is below -80 dBFS (|sample| < 4)
    blk = rate // 100
    peaks = np.abs(a[: n // blk * blk]).max(axis=1).reshape(-1, blk).max(axis=1)
    quiet = peaks < 4
    runs, start = [], None
    for i, q in enumerate(list(quiet) + [False]):
        if q and start is None:
            start = i
        elif not q and start is not None:
            runs.append((i - start, start))
            start = None
    runs.sort(reverse=True)
    print("\nlongest silences (peak below -80 dBFS):")
    for length, s in runs[:5]:
        if length >= 10:
            print(f"  {length / 100:6.2f} s from {when(s * blk, rate)}")
    if not runs or runs[0][0] < 10:
        print("  none of 0.1 s or more")

    d = np.abs(np.diff(a, axis=0)).max(axis=1)
    clicks = np.nonzero(d > 12000)[0]
    print(f"\nlargest step between samples: {d.max():.0f} at {when(int(d.argmax()), rate)}; steps over 12000: {len(clicks)}")
    for c in clicks[:5]:
        print(f"  at {when(int(c), rate)}: {d[c]:.0f}")
    print(f"DC: left {a[:, 0].mean():.1f}, right {a[:, 1].mean():.1f}; left/right correlation "
          f"{np.corrcoef(a[:, 0], a[:, 1])[0, 1]:.3f}" if a.std() > 0 else "DC: silent throughout")

    mono = a.mean(axis=1)
    if mono.std() > 0:
        sp = np.abs(np.fft.rfft(mono)) ** 2
        f = np.fft.rfftfreq(len(mono), 1 / rate)
        total = sp.sum()
        print("\nenergy by band:")
        for lo, hi in [(20, 250), (250, 1000), (1000, 4000), (4000, 11000), (11000, rate / 2)]:
            sel = (f >= lo) & (f < hi)
            print(f"  {lo:5.0f}-{hi:5.0f} Hz: {100 * sp[sel].sum() / total:5.1f}%")
        env = np.sqrt(np.convolve(mono ** 2, np.ones(441) / 441, "same"))[::441]   # 100 a second
        on = np.maximum(np.diff(env), 0)
        on -= on.mean()
        ac = np.correlate(on, on, "full")[len(on) - 1:]
        lag = int(np.argmax(ac[25:300])) + 25
        print(f"beat period from the onsets: {lag / 100:.2f} s ({6000 / lag:.0f} a minute; rough)")


if __name__ == "__main__":
    main()
