"""
The ground under the finale's second part: the echo and the whisper round Eleanor's and Lily's lines
(make_eleanor_voice.in_the_fog), alone and without a word in it (USER, 12-26: "that uuuooo, no words").

    %LOCALAPPDATA%/Programs/chatterbox/venv/Scripts/python Tools/make_finale_voices_bed.py

Their voices are never laid in themselves, only what a long room gives back of them, forwards and backwards, so
that nothing is left of a syllable. Writes Art/Source/Audio/Finale/bed.wav: a minute, thin at first and closing in.
USER-APPROVED (12-26) as it is.
"""
import os

import librosa
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

AUDIO = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Art", "Source", "Audio", "Finale")
RATE, LONG, TAIL = 24000, 60.0, 6.0
ELEANOR, LILY = ("1_0", "1_1", "1_2", "2_0", "2_1", "3_0"), ("13_0", "15_0")

rng = np.random.default_rng(330)


def band(x, low, high, order=2):
    return sosfilt(butter(order, [low, high], "band", fs=RATE, output="sos"), x)


def convolve(x, y):
    size = 1 << int(np.ceil(np.log2(len(x) + len(y))))
    return np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(y, size), size)[:len(x) + len(y)]


def cloud(rise, fall, low, high):
    """A room that swells up for one time and dies away over another: no attack anywhere, so no syllable."""
    a, b = int(rise * RATE), int(fall * RATE)
    shape = np.concatenate((np.sin(np.linspace(0, np.pi / 2, a)) ** 2, np.exp(-np.linspace(0, 5, b)) * np.linspace(1, 0, b)))
    x = band(rng.standard_normal(len(shape)), low, high, 1) * shape
    return x / np.sqrt((x ** 2).sum())


def breath_of(x):
    """The colour of a voice with air in place of its sound, and its mouth moving too slowly to say anything."""
    mag = np.abs(librosa.stft(x.astype(np.float32), n_fft=512, hop_length=128))
    c = np.fft.irfft(np.log(mag + 1e-4), axis=0)
    c[18:-17] = 0.0
    shape = np.exp(np.fft.rfft(c, axis=0).real)
    n = 60                                                  # a third of a second
    smooth = np.apply_along_axis(lambda r: np.convolve(np.pad(r, n), np.hanning(n) / np.hanning(n).sum(), "same"), 1, shape)
    air = librosa.stft(rng.standard_normal(smooth.shape[1] * 128).astype(np.float32), n_fft=512, hop_length=128)
    m = min(air.shape[1], smooth.shape[1])
    return librosa.istft(air[:, :m] * smooth[:, :m], hop_length=128).astype(np.float64)


def main():
    def take(name):
        rate, x = wavfile.read(os.path.join(AUDIO, "takes", name + ".wav"))
        x = band(x / 32768.0, 140, 9000)
        return x / np.sqrt((x ** 2).mean())

    voices = {name: take(name) for name in ELEANOR + LILY}
    out = np.zeros((int((LONG + TAIL) * RATE), 2))
    t = np.arange(len(out)) / RATE

    def lay(sides, at, level):
        i = int(at * RATE)
        for side, x in enumerate(sides):
            n = min(len(x), len(out) - i)
            out[i:i + n, side] += level * x[:n]

    # The voices, given back by the room: the "uuuooo". Lower as it goes on, and more of them.
    at = 0.0
    while at < LONG - 4:
        far = at / LONG
        child = rng.random() < 0.22
        name = (LILY if child else ELEANOR)[rng.integers(len(LILY if child else ELEANOR))]
        drop = rng.choice((1.0, 0.84, 0.75, 0.56, 0.5), p=(0.34, 0.2, 0.2, 0.14, 0.12)) * (0.75 if child else 1.0)
        x = voices[name][::rng.choice((1, -1))]
        x = np.interp(np.arange(0, len(x) - 1, drop), np.arange(len(x)), x)
        rise, fall, high = rng.uniform(1.4, 2.6), rng.uniform(3.0, 5.0), rng.uniform(1500, 2600)
        pan = rng.uniform(0.35, 1.0, 2)
        sides = [convolve(x, cloud(rise, fall, 170, high)) * p for p in pan]
        power = np.sqrt(np.mean([(s ** 2).mean() for s in sides]))
        lay([s / power for s in sides], at, 0.040 * (0.45 + 0.75 * far) * rng.uniform(0.7, 1.15))
        at += rng.uniform(1.3, 2.4) * (1.25 - 0.6 * far)

    # The whisper: air that passes from one side to the other, close.
    at = 1.5
    while at < LONG - 3:
        far = at / LONG
        x = breath_of(voices[ELEANOR[rng.integers(len(ELEANOR))]][::rng.choice((1, -1))])
        x = np.interp(np.arange(0, len(x) - 1, rng.uniform(0.6, 0.85)), np.arange(len(x)), x)
        x = band(convolve(x, cloud(0.35, 0.8, 500, 5000)), 600, 7000)
        s = np.linspace(0, 1, len(x)) if rng.random() < 0.5 else np.linspace(1, 0, len(x))
        x /= np.sqrt((x ** 2).mean())
        lay([x * np.cos(s * np.pi / 2), x * np.sin(s * np.pi / 2)], at, 0.017 * (0.5 + 0.8 * far) * rng.uniform(0.6, 1.2))
        at += rng.uniform(1.2, 3.0) * (1.3 - 0.75 * far)

    # It breathes: three long waves, each higher than the last, and it is thin to begin with.
    wave = np.interp(t, (0, 3, 14, 19, 22, 33, 38, 41, 55, 60, LONG + TAIL),
                     (0, 1.10, 1.00, 1.45, 0.85, 0.95, 1.40, 0.80, 1.7, 1.7, 0.0))
    coarse = np.interp(np.arange(0, t[-1], 0.05), t, wave)
    coarse = np.convolve(np.pad(coarse, 30, "edge"), np.hanning(31) / np.hanning(31).sum(), "same")[30:-30]
    wave = np.interp(t, np.arange(len(coarse)) * 0.05, coarse)
    out *= wave[:, None]
    out *= 0.80 / np.abs(out).max()
    out = np.tanh(1.4 * out) / np.tanh(1.4) * 0.85
    out[-int(2 * RATE):] *= np.linspace(1, 0, int(2 * RATE))[:, None] ** 2
    wavfile.write(os.path.join(AUDIO, "bed.wav"), RATE, (out * 32767).astype(np.int16))
    print("bed", round(len(out) / RATE, 1), "s, peak", round(float(np.abs(out).max()), 2))


if __name__ == "__main__":
    main()
