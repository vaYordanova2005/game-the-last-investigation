"""
Bakes the horror moments' own sounds, from nothing but arithmetic: no samples, no licences.

    python Tools/make_horror_sounds.py        (numpy + scipy)
    Saved/run_art.ps1 -Stage sounds           (imports them to /Game/Sounds)

    horror_music_box   Lily's room, the first time: a slow little waltz of our own on a music box
                       that is running down. Loops.
    horror_face        the notebook closed on her face: everything at once, for a second, and cut off.

Written to Art/Source/Audio/Game/.
"""
import os
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, fftconvolve, sosfilt

RATE = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art", "Source", "Audio", "Game")
rng = np.random.default_rng(330)


def hz(midi):
    return 440.0 * 2.0 ** ((midi - 69) / 12.0)


def tine(midi, level):
    """One tooth of the comb: a struck steel bar's partials, the high ones gone almost at once, the
    pin's click in front, and the tooth a few cents out of tune, as an old comb is."""
    n = int(RATE * 3.2)
    t = np.arange(n) / RATE
    f = hz(midi) * 2.0 ** (rng.normal(0, 7) / 1200.0)
    out = np.zeros(n)
    for ratio, amp, decay in ((1.0, 1.0, 1.5), (2.003, 0.20, 0.9), (3.98, 0.12, 0.40), (6.27, 0.16, 0.16), (11.1, 0.05, 0.05)):
        if f * ratio < RATE * 0.45:
            out += amp * np.exp(-t / decay) * np.sin(2 * np.pi * f * ratio * t + rng.uniform(0, 6.28))
    out += 0.22 * rng.normal(0, 1, n) * np.exp(-t / 0.0025)
    return out * np.minimum(t / 0.0012, 1.0) * level


def room(x, seconds, wet, seed):
    n = int(RATE * seconds)
    ir = np.random.default_rng(seed).normal(0, 1, n) * np.exp(-6.0 * np.arange(n) / n)
    ir = sosfilt(butter(2, [250, 4200], "band", fs=RATE, output="sos"), ir)
    tail = fftconvolve(x, ir / np.sqrt((ir ** 2).sum()))
    out = np.zeros(len(tail))
    out[:len(x)] = x
    return out + wet * tail


def save(name, x, peak):
    os.makedirs(OUT, exist_ok=True)
    x = x / np.abs(x).max() * peak
    wavfile.write(os.path.join(OUT, name + ".wav"), RATE, (x * 32767).astype(np.int16))
    print("wrote", name, round(len(x) / RATE, 1), "s")


def music_box():
    # Eight bars of three, A minor, (beat, note): a tune that keeps climbing to the same note and
    # falls back from it; the seventh bar sticks on its G sharp and the eighth comes home late.
    tune = [(0, 76), (1, 81), (2, 84), (3, 83), (5, 81), (6, 80), (7, 81), (8, 83), (9, 76),
            (12, 77), (13, 81), (14, 86), (15, 84), (17, 83), (18, 80), (19, 80), (20, 80), (21.5, 81)]
    bass = [(0, 57), (3, 57), (6, 52), (9, 57), (12, 62), (15, 57), (18, 52), (21.5, 57)]
    inner = [(b + o, n) for b, chord in ((0, (64, 69)), (3, (64, 72)), (6, (64, 68)), (9, (64, 72)),
                                         (12, (65, 69)), (15, (64, 69)), (18, (64, 68))) for o, n in zip((1, 2), chord)]
    beats = 24.0
    # The spring is running down: each beat is a little longer than the last, then it catches.
    def when(beat):
        return 0.50 * beat + 0.0042 * beat * beat
    length = int(when(beats) * RATE)
    dry = np.zeros(length + RATE * 6)
    for notes, level in ((tune, 1.0), (bass, 0.5), (inner, 0.30)):
        for beat, note in notes:
            at = int((when(beat) + max(rng.normal(0, 0.010), -0.004 if beat else 0.0)) * RATE)
            at = max(at, 0)
            s = tine(note, level * rng.uniform(0.82, 1.0))
            dry[at:at + len(s)] += s[:len(dry) - at]
    wet = room(dry, 1.6, 0.30, 5)
    # Everything past the end is folded onto the start, so the loop has no seam.
    loop = np.zeros(length)
    for start in range(0, len(wet), length):
        part = wet[start:start + length]
        loop[:len(part)] += part
    save("horror_music_box", loop, 0.7)


def face():
    """A blow, and a cluster of strings scraped upwards over it; no build-up and no fade: it is
    there on the first sample and it stops when the face does."""
    n = int(RATE * 1.0)
    t = np.arange(n) / RATE
    x = np.zeros(n)
    for midi in (83, 84, 85, 86.5, 88, 89, 91, 92.4, 95, 96):
        for _ in range(3):
            f = hz(midi + rng.normal(0, 0.18)) * (1.0 + 0.10 * t + 0.010 * np.sin(2 * np.pi * rng.uniform(6, 11) * t))
            phase = 2 * np.pi * np.cumsum(f) / RATE + rng.uniform(0, 6)
            x += sum(np.sin(k * phase) / k for k in range(1, 6))
    x /= np.abs(x).max()
    scrape = sosfilt(butter(2, [1800, 7500], "band", fs=RATE, output="sos"), rng.normal(0, 1, n))
    x += 0.45 * scrape / np.abs(scrape).max() * (0.6 + 0.4 * np.sin(2 * np.pi * 31 * t))
    blow = np.sin(2 * np.pi * (46 * t + 34 * (1 - np.exp(-t * 22)) / 22)) * np.exp(-t / 0.28)
    crack = rng.normal(0, 1, n) * np.exp(-t / 0.018)
    x = np.tanh(1.5 * (0.75 * x + 1.1 * blow + 0.5 * crack))
    x *= np.minimum(t / 0.002, 1.0) * np.minimum((1.0 - t) / 0.012, 1.0)
    save("horror_face", room(x, 1.3, 0.16, 21), 0.95)


if __name__ == "__main__":
    music_box()
    face()
