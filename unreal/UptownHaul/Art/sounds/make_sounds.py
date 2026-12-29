"""Makes all sounds from formulas (needs numpy). No recordings, no licences."""
import os, wave
import numpy as np
R = 44100; rng = np.random.default_rng(3); HERE = os.path.dirname(os.path.abspath(__file__)); t = lambda s: np.arange(int(R * s)) / R
def band(n, lo, hi, loop=True):
    f = np.fft.rfft(rng.normal(size=n)); q = np.fft.rfftfreq(n, 1 / R); f *= 1 / (1 + (q / hi) ** 4) * (q / lo) ** 2 / (1 + (q / lo) ** 2); x = np.fft.irfft(f, n); return x / np.abs(x).max()      # made in frequency space, so it loops without a click
def save(name, x, peak=.8):
    x = x / np.abs(x).max() * peak
    with wave.open(os.path.join(HERE, f'S_{name}.wav'), 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((x * 32767).astype('<i2').tobytes())
def fade(x, a=.005, b=.05): n = len(x); e = np.minimum(1, np.arange(n) / (a * R)) * np.minimum(1, (n - np.arange(n)) / (b * R)); return x * e
T = t(2); saw = lambda f, p=0: 2 * ((T * f + p) % 1) - 1                                                                       # whole periods in 2 s: loops
e = sum(saw(f, p) * g for f, p, g in ((41, 0, 1), (41.5, .3, .8), (82, .1, .7), (20.5, .5, .9))); f = np.fft.rfft(np.tanh(e * 1.1)); q = np.fft.rfftfreq(len(T), 1 / R); save('Engine', np.fft.irfft(f / (1 + (q / 520) ** 2), len(T)) + .10 * band(len(T), 300, 1500) * (1 + saw(41)) / 2)
T4 = t(4); save('Wind', band(len(T4), 180, 700) * (1 + .25 * np.sin(2 * np.pi * T4 * .5)), .6)
x = t(.35); save('Thump', fade(np.sin(2 * np.pi * (70 * x + 25 * (1 - np.exp(-x * 18)) / 18)) * np.exp(-x * 14) + .35 * band(len(x), 80, 900) * np.exp(-x * 40)))
x = t(1.5); p = 1 - .5 * np.abs(x / 1.5 - .35) ** 1.2; f0 = 118 * p * (1 + .012 * np.sin(2 * np.pi * 5.2 * x)); ph = np.cumsum(f0) / R; moo = np.zeros_like(x); op = np.clip(np.sin(np.pi * x / 1.5) * 1.5, 0, 1)
for k in range(1, 28): F = k * f0; moo += np.sin(2 * np.pi * ph * k) / k ** .7 * (np.exp(-((F - 300) / 110) ** 2) + op * (.8 * np.exp(-((F - 620) / 150) ** 2) + .22 * np.exp(-((F - 2000) / 350) ** 2)) + .05)
save('Moo', fade(moo * (.6 + .4 * op) + .02 * band(len(x), 300, 2500), .09, .35))
x = t(.8); save('Crash', fade(band(len(x), 90, 3500) * np.exp(-x * 9) + .8 * np.sin(2 * np.pi * 62 * x) * np.exp(-x * 10) + sum(.18 * np.sin(2 * np.pi * f * x) * np.exp(-x * d) for f, d in ((417, 9), (893, 12), (1371, 15), (2210, 20)))))
x = t(.9); fr = 190 + 90 * np.sin(2 * np.pi * 1.4 * x); g = (np.cumsum(fr * .25) / R % 1) < .12; save('Creak', fade((np.sin(2 * np.pi * np.cumsum(fr * 2.2) / R) * .5 + band(len(x), 400, 1800)) * np.convolve(g, np.exp(-np.arange(400) / 90), 'same') / 90, .05, .2))
x = t(1.3); save('Paid', fade(sum(np.where(x > s, np.sin(2 * np.pi * f * (x - s)) * np.exp(-(x - s) * 5) + .3 * np.sin(2 * np.pi * f * 2.76 * (x - s)) * np.exp(-(x - s) * 11), 0) for f, s in ((784, 0), (988, .11), (1175, .22), (1568, .33)))), .6)
