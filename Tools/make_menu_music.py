"""
The main menu's music, from nothing but arithmetic: no samples, no licences.

    python Tools/make_menu_music.py           (numpy + scipy)
    build_art.py -ArtStage=sounds -ArtOnly=menu_music

Seventy-two seconds that come round without a seam. Low strings holding four chords in A minor, two
notes high up that lean on each other, and twice, a long way off, the first bars of Lily's music box
(make_horror_sounds.py), slower than in her room and never finished.
"""
import os
import numpy as np
from scipy.io import wavfile
from scipy.signal import fftconvolve
import make_horror_sounds as H
from make_horror_sounds import OUT, RATE, band, hz, tine

SECONDS = 72
N = RATE * SECONDS
T = np.arange(N) / RATE
rng = np.random.default_rng(1130)


def level(start, rise, hold, fall):
    """Up, held, and down again, on the loop's own clock: past the end it comes in at the beginning."""
    t = (T - start) % SECONDS
    up = 0.5 - 0.5 * np.cos(np.pi * np.clip(t / rise, 0, 1))
    down = 0.5 + 0.5 * np.cos(np.pi * np.clip((t - rise - hold) / fall, 0, 1))
    return up * down


def bowed(midi, bright):
    """A few players on one note, none of them quite on it, the bow never quite still."""
    out = np.zeros(N)
    for _ in range(4):
        # Every frequency fits a whole number of times into the loop.
        f = round(hz(midi) * 2 ** (rng.normal(0, 6) / 1200) * SECONDS) / SECONDS
        sway = 0.0022 * np.sin(2 * np.pi * (round(rng.uniform(4.2, 5.4) * SECONDS) * T / SECONDS + rng.uniform()))
        phase = 2 * np.pi * f * T + sway * f / 5.0 * 2 * np.pi
        bow = 0.75 + 0.25 * np.sin(2 * np.pi * (rng.integers(5, 14) * T / SECONDS + rng.uniform()))
        voice = np.zeros(N)
        for k in range(1, 15):
            if f * k > 5200:
                break
            voice += np.sin(k * phase + rng.uniform(0, 6.28)) / k ** 1.15 / (1 + (f * k / bright) ** 2)
        out += voice * bow
    return out / 4


def round_the_loop(x):
    out = np.zeros(N)
    for start in range(0, len(x), N):
        out[:len(x[start:start + N])] += x[start:start + N]
    return out


def hall(x, seconds, seed):
    n = int(RATE * seconds)
    tail = band(np.random.default_rng(seed).normal(0, 1, n) * np.exp(-5.5 * np.arange(n) / n), 180, 3200)
    return round_the_loop(fftconvolve(x, tail / np.sqrt((tail ** 2).sum())))


def main():
    sides = [np.zeros(N), np.zeros(N)]
    dry = [np.zeros(N), np.zeros(N)]

    def put(x, pan, wet=0.5):
        for side, gain in zip((0, 1), (np.cos(pan * np.pi / 2), np.sin(pan * np.pi / 2))):
            sides[side] += x * gain
            dry[side] += x * gain * wet

    # Am, F over A, Dm over A, E with the F still in it.
    chords = ((45, 52, 57, 60), (45, 53, 57, 60), (45, 50, 57, 62), (40, 52, 56, 59))
    for i, chord in enumerate(chords):
        shape = level(i * 18 - 3, 6.0, 12.0, 7.0)
        for k, midi in enumerate(chord):
            put(bowed(midi, 750) * shape * (0.62 if k == 0 else 0.42), 0.25 + 0.17 * k)

    # E and F next to each other, very high and thin: under the second chord and over the last one.
    for start, a, b in ((20, 76, 77), (55, 76, 77)):
        put(bowed(a, 2600) * level(start, 7.0, 3.0, 6.0) * 0.20, 0.2, 1.2)
        put(bowed(b, 2600) * level(start + 2.5, 6.0, 1.5, 6.0) * 0.17, 0.8, 1.2)

    # The music box in another room: the tune's first bars, slower, and left where they are.
    far = np.zeros(N + RATE * 6)
    H.rng = np.random.default_rng(77)
    for start, notes in ((8.0, ((0, 76), (1, 81), (2, 84), (3, 83), (5, 81), (6, 80))),
                         (43.0, ((0, 76), (1, 81), (2, 84), (3, 83), (5.2, 80)))):
        for beat, midi in notes:
            at = int((start + 0.86 * beat + 0.02 * beat * beat) * RATE)
            struck = tine(midi, 1.0)[:len(far) - at]
            far[at:at + len(struck)] += struck
    far = round_the_loop(band(far, 350, 3800))
    put(far * 0.24, 0.66, 2.2)

    left, right = (x + 0.55 * hall(d, 4.5, seed) for x, d, seed in zip(sides, dry, (3, 4)))
    x = np.stack([left, right], axis=1)
    x *= 0.12 / x.std()
    x = np.tanh(x / 0.85) * 0.85
    wavfile.write(os.path.join(OUT, "menu_music.wav"), RATE, (x * 32767).astype(np.int16))
    mono = x.mean(axis=1)
    f = np.abs(np.fft.rfft(mono)) ** 2
    q = np.fft.rfftfreq(N, 1 / RATE)
    print("wrote menu_music", SECONDS, "s; peak %.2f; seam step %.4f (typical %.4f)" % (np.abs(x).max(), abs(mono[0] - mono[-1]), np.abs(np.diff(mono)).mean()))
    print("energy over 150 Hz: %.0f%%" % (100 * f[q > 150].sum() / f.sum()), "| loudness by 8 s:", [round(float(mono[i * RATE:(i + 8) * RATE].std()), 3) for i in range(0, SECONDS, 8)])


if __name__ == "__main__":
    main()
