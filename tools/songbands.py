# What the phoenix keeps to a song by (SongSound): its bass, mids and highs, 100 a second, as Ear measures them:
#   python tools/songbands.py <song as 48 kHz mono float32> egg/phoenix/song1.bin
# See tools/filmbands.py for the filters.
import struct, sys
import numpy as np
song, out = sys.argv[1:3]
x = np.fromfile(song, 'f4').astype('f8'); sr = 48000; N = len(x)
X = np.fft.rfft(x); w = 2 * np.pi * np.arange(len(X)) / N
def H(c): a = 1 - np.exp(-2 * np.pi * c / sr); return a / (1 - (1 - a) * np.exp(-1j * w))
n = N // 480
def rms(G): y = np.fft.irfft(X * G, N); return np.sqrt((y[:n * 480].reshape(n, 480) ** 2).mean(1)).astype('<f4')
open(out, 'wb').write(b'BND3' + struct.pack('<i', n) + b''.join(rms(G).tobytes() for G in (H(150) ** 2, H(2500) ** 2 - H(150) ** 2, 1 - H(5000))))
print(out, n)
