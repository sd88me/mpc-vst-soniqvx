# pitch, level and stereo spread of a time window: analyse.py file.wav start end
import sys, wave, numpy as np
w = wave.open(sys.argv[1]); sr = w.getframerate(); x = np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1, 2).astype(float)
a, b = (int(float(t) * sr) for t in sys.argv[2:4]); s = x[a:b]; m = s.mean(1)
f = np.abs(np.fft.rfft(m * np.hanning(len(m)), 1 << 18)); hz = np.fft.rfftfreq(1 << 18, 1 / sr)
top = []
g = f.copy()
for _ in range(6):
    i = g.argmax(); top.append((round(hz[i], 1), round(20 * np.log10(g[i] / f.max() + 1e-9)))); g[max(0, i - 60):i + 60] = 0
print(sys.argv[1].split('/')[-1], 'rms', s.std(0).round(1), 'L-R rms', round((s[:, 0] - s[:, 1]).std(), 1), 'dc', s.mean(0).round(1), 'clipped', int((abs(s) > 32700).sum()), 'peaks', top)
