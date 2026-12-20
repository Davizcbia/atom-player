# A drum of 120 a minute for 30 s, about 54 dB below full: too quiet to hear, to test the listener.
import struct, math, wave, io, winsound, sys
amp = float(sys.argv[1]) if len(sys.argv) > 1 else 0.002
rate = 48000; out = bytearray()
for i in range(rate * 30):
    t = i / rate; k = t % 0.5
    part = 0 if 13 <= t < 14.5 else (0.35 if t < 6 else 1)
    v = part * (0.8 * math.sin(6.2832 * 55 * k) * math.exp(-k * 14) + 0.12 * math.sin(6.2832 * 700 * t))
    out += struct.pack('<h', int(v * amp * 32767))
b = io.BytesIO(); w = wave.open(b, 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate); w.writeframes(bytes(out)); w.close()
winsound.PlaySound(b.getvalue(), winsound.SND_MEMORY)
