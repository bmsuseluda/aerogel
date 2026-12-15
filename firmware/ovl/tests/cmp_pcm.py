"""Compare an overlay's int32 output with a reference decode (ffmpeg s32le).

usage: cmp_pcm.py OUT.raw REF.raw CHANNELS [--offset FRAMES] [--lossy]

Lossless: requires bit-exact equality (after --offset frames of the reference
are skipped, for seek tests). Lossy: reports the best alignment (searching
+-4096 frames) and the SNR against the reference; passes at >= 40 dB.
"""
import sys
import numpy as np

a = np.fromfile(sys.argv[1], dtype="<i4").astype(np.int64)
b = np.fromfile(sys.argv[2], dtype="<i4").astype(np.int64)
ch = int(sys.argv[3])
off = 0
if "--offset" in sys.argv:
    off = int(sys.argv[sys.argv.index("--offset") + 1])
lossy = "--lossy" in sys.argv
a = a.reshape(-1, ch)
b = b.reshape(-1, ch)[off:]
if not lossy:
    n = min(len(a), len(b))
    diff = np.count_nonzero(a[:n] != b[:n])
    ok = diff == 0 and abs(len(a) - len(b)) == 0
    print(f"frames out {len(a)} ref {len(b)}  differing samples {diff}  -> {'PASS' if ok else 'FAIL'}")
    if diff:
        i = int(np.argmax((a[:n] != b[:n]).any(axis=1)))
        print("first diff at frame", i, a[i], b[i])
    sys.exit(0 if ok else 1)
x = a[:, 0].astype(np.float64) / 2**31
y = b[:, 0].astype(np.float64) / 2**31
L = min(len(x), len(y), 262144)
X = np.fft.rfft(x[:L], 2 * L)
Y = np.fft.rfft(y[:L], 2 * L)
cc = np.fft.irfft(X * np.conj(Y), 2 * L)
lags = np.concatenate([np.arange(0, 4097), np.arange(-4096, 0)])
idx = np.concatenate([np.arange(0, 4097), np.arange(2 * L - 4096, 2 * L)])
lag = int(lags[np.argmax(cc[idx])])
if lag >= 0:
    xs, ys = x[lag:], y
else:
    xs, ys = x, y[-lag:]
n = min(len(xs), len(ys))
xs, ys = xs[2048:n - 2048], ys[2048:n - 2048]
snr = 10 * np.log10(np.sum(ys**2) / max(np.sum((xs - ys)**2), 1e-30))
ok = snr >= 40
print(f"frames out {len(a)} ref {len(b)}  lag {lag}  SNR {snr:.1f} dB -> {'PASS' if ok else 'FAIL'}")
sys.exit(0 if ok else 1)
