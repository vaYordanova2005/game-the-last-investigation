"""
The sound of the opening scene, start to end, and when everything in it happens.

    python Tools/make_opening_sound.py [thunder [scream [gasp [name]]]]       (numpy + scipy)

Writes Saved/OpeningFilm/opening.wav (stereo). Computed, but for the voices, which are
the user's own (Art/Source/Audio/Opening/call.wav), and the recordings below. SCENE and LINES are the scene's one timetable: Tools/make_opening_film.py
reads them too. Seconds from the first black.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Saved", "OpeningFilm")
VOICES = os.path.join(HERE, "..", "Art", "Source", "Audio", "Opening")

DRIVE = 3.0                 # the picture comes up out of the black
SKIP = 74                   # and at this frame of the drive: from the first one the wait after the last line was too long (USER, 12-28)
STRIKE = DRIVE + (480 - SKIP) / 24      # make_opening_film.EVENT, FPS
BLACK = STRIKE + 1.0
IMPACT = BLACK + 0.75       # the brakes are heard only in the black
END = IMPACT + 4.0          # black and nothing: the waking comes straight after (USER: no shot of the wreck)
RAIN = 0.14                 # the user, 12-24: at 1 it was terribly loud, at 0.30 still too much
WIPE, WIPE_AT = 0.9, 0.1    # the wipers' round, and when in the drive one starts

# When, for how long, who, what (the user's lines, 12-28).
LINES = (
    (DRIVE + 3.5, 2.0, "Office", "Detective, are you at the house yet?"),
    (DRIVE + 5.8, 2.1, "He", "Almost. Who found him?"),
    (DRIVE + 8.3, 3.8, "Office", "A neighbour. Hanged in his own bedroom. Looks like suicide."),
    (DRIVE + 13.5, 2.0, "He", "It always does."),
)
# USER'S OWN (12-28): the call out of a clip she made, call.wav. Where each line is in it, in seconds.
CALL = ((0.0, 1.56), (1.80, 3.36), (3.43, 6.70), (6.88, 7.84))


# USER-CHOSEN (12-24): 574412. The recordings of the strike, and where in each the crack is looked for, in seconds.
THUNDERS = {"574412": (2.3, 3.2), "721072": (0.6, 1.1), "840628": (0.4, 1.0)}


def heard(x, who, rate):
    """A clean recording of a voice as it is heard in the car, at its level in the scene."""
    import numpy as np
    from scipy.signal import butter, sosfilt

    low, high, order = (380, 3100, 4) if who == "Office" else (90, 7500, 2)
    x = sosfilt(butter(order, low, "high", fs=rate, output="sos"), x)
    x = sosfilt(butter(order, high, "low", fs=rate, output="sos"), x)
    # By how loud it is where he is speaking, not by its highest peak: voices differ in that by 5 dB.
    loud = np.sqrt(np.convolve(x ** 2, np.ones(rate // 20) / (rate // 20), "same"))
    x = x / np.sqrt((x[loud > 0.2 * loud.max()] ** 2).mean())
    if who == "Office":
        # The loudspeaker of a telephone, turned up: it is driven a little too hard.
        return 0.19 * np.tanh(0.55 * x) / 0.55
    # The glass and the roof give his voice back at once: without them he is in a studio.
    out = np.pad(x, (0, int(0.05 * rate)))
    for late, level in ((0.0031, 0.22), (0.0057, 0.16), (0.0093, 0.10), (0.0148, 0.06)):
        i = int(late * rate)
        out[i:i + len(x)] += level * x
    return 0.5 * np.tanh(0.165 * out / 0.5)


def call_line(number, rate):
    """One line of the call at its level in the scene. The telephone and the inside of a car are in the
    recording already; its own rain is no louder than the scene's and is left: cleaned, the words went too."""
    import numpy as np
    from scipy.io import wavfile
    from scipy.signal import butter, resample_poly, sosfiltfilt

    r, x = wavfile.read(os.path.join(VOICES, "call.wav"))
    x = resample_poly(x.astype(float).mean(axis=1) / 32768.0, rate, r)
    who = LINES[number][2]
    x = sosfiltfilt(butter(2, 150 if who == "Office" else 85, "high", fs=rate, output="sos"), x)
    first, last = (int(e * rate) for e in CALL[number])
    x = x[first:last]
    rise, fall = int(0.03 * rate), int(0.10 * rate)
    x[:rise] *= np.linspace(0, 1, rise)
    x[-fall:] *= np.linspace(1, 0, fall)
    loud = np.sqrt(np.convolve(x ** 2, np.ones(rate // 20) / (rate // 20), "same"))
    x = x / np.sqrt((x[loud > 0.2 * loud.max()] ** 2).mean())
    return 0.5 * np.tanh((0.19 if who == "Office" else 0.165) * x / 0.5)


# USER-CHOSEN (12-25), recordings too (freesound.org, CC0): the woman's scream, and his breath caught.
SCREAM, SCREAM_AT = "261419", STRIKE + 0.62     # it goes on into the black, and the blow cuts it off
GASP, GASP_AT = "344407", STRIKE + 0.20
# USER-CHOSEN (12-28), CC0 too: he sighs, tired, before his last line. Only the breath out of it: from, to in the recording, when, how loud.
SIGH = ("336540", 2.26, 3.70, 15.35, 0.085)


def main(thunder="574412", scream=SCREAM, gasp=GASP, name="opening"):
    import numpy as np
    from scipy.io import wavfile
    from scipy.signal import butter, resample_poly, sosfilt, sosfiltfilt

    rate = 44100
    n = int(END * rate)
    t = np.arange(n) / rate
    rng = np.random.default_rng(1110)

    def band(x, low, high, order=2):
        if low:
            x = sosfilt(butter(order, low, "high", fs=rate, output="sos"), x)
        return sosfilt(butter(order, high, "low", fs=rate, output="sos"), x) if high else x

    def noise(m, low, high):
        x = band(rng.normal(0, 1, m), low, high)
        return x / x.std()

    def slow(m, every, low, high):
        """Something that wanders between low and high, a new place every so many seconds."""
        knots = rng.uniform(low, high, int(m / rate / every) + 4)
        at = np.arange(m) / rate / every
        k, f = at.astype(int), at % 1.0
        f = f * f * (3 - 2 * f)
        return knots[k] * (1 - f) + knots[k + 1] * f

    def ramp(points):
        return np.interp(t, [p[0] for p in points], [p[1] for p in points])

    mix = np.zeros((n, 2))

    def lay(x, at, level, pan=0.0):
        i = int(at * rate)
        x = x[: n - i] * level
        mix[i:i + len(x), 0] += x * min(1.0, 1.0 - pan)
        mix[i:i + len(x), 1] += x * min(1.0, 1.0 + pan)

    # Rain on the roof of a car: the soft roar, and close over his head thousands of dull taps.
    inside = ramp(((0, 0), (1.8, 1), (IMPACT - 0.01, 1), (IMPACT, 0.0), (END, 0.0)))
    for side in (0, 1):
        roar = noise(n, 170, 900) + 0.55 * noise(n, 900, 3800)
        taps = np.zeros(n)
        count = int(END * 700)
        np.add.at(taps, rng.integers(n, size=count), rng.exponential(1.0, count) ** 1.5)
        env = np.convolve(taps, np.exp(-np.arange(int(rate * 0.014)) / (rate * 0.003)), "same")
        patter = noise(n, 260, 2300) * env
        mix[:, side] += RAIN * (0.060 * roar * slow(n, 1.7, 0.8, 1.15) + 0.050 * patter / patter.std()) * inside

    # The engine, held at one speed, under the wet road going by.
    turn = np.cumsum(58.0 * slow(n, 2.3, 0.985, 1.015)) / rate
    engine = sum(a * np.sin(2 * np.pi * h * turn + p) for h, a, p in ((1, 0.5, 0.0), (2, 0.9, 1.1), (3, 0.55, 2.0), (4, 0.42, 0.4), (6, 0.18, 2.9)))
    engine = engine * slow(n, 0.11, 0.8, 1.1) + 0.5 * noise(n, 90, 340)
    mix += (0.020 * engine * ramp(((0, 0), (2.6, 1), (BLACK, 1), (IMPACT, 0.45), (IMPACT + 0.02, 0), (END, 0))))[:, None]
    for side in (0, 1):
        mix[:, side] += 0.005 * noise(n, 500, 3000) * slow(n, 0.8, 0.7, 1.1) * ramp(((0, 0), (2.8, 1), (BLACK, 1), (BLACK + 0.1, 0), (END, 0)))

    # The wipers: rubber over wet glass each way, and a soft knock where they turn.
    k, start = 0, (DRIVE + WIPE_AT - SKIP / 24) % WIPE
    while start + k * WIPE / 2 < BLACK:
        m = int(rate * WIPE / 2)
        u = np.arange(m) / m
        at = start + k * WIPE / 2
        swish = noise(m, 380, 1500 if k % 2 else 1150) * np.sin(np.pi * u) ** 1.4 * (0.8 + 0.2 * np.sin(2 * np.pi * 31 * u))
        lay(swish, at, 0.017 * rng.uniform(0.85, 1.15) * min(1.0, 0.3 + at / 3), 0.25 * (1 if k % 2 else -1))
        m = int(rate * 0.07)
        lay(noise(m, 130, 520) * np.exp(-np.arange(m) / (rate * 0.011)), at, 0.026 if k % 2 == 0 else 0.015, 0.1)
        k += 1

    # The line is open on the loudspeaker: a thin hiss, a little more of it while the other end talks.
    line = noise(n, 700, 3000)
    crackle = np.zeros(n)
    for at in np.sort(rng.uniform(DRIVE, STRIKE, 34)):
        i, m = int(at * rate), int(rate * rng.uniform(0.002, 0.012))
        crackle[i:i + m] += rng.normal(0, 1, m) * rng.uniform(0.3, 1.0)
    level = ramp(((0, 0), (DRIVE - 0.4, 0), (DRIVE, 1), (STRIKE, 1), (STRIKE + 0.02, 4), (STRIKE + 0.5, 2), (BLACK, 2), (IMPACT, 0), (END, 0)))
    for at, long, who, _ in LINES:
        if who == "Office":
            level += 1.3 * ((t > at - 0.15) & (t < at + long + 0.1))
    level = sosfiltfilt(butter(1, 30, "low", fs=rate, output="sos"), level)
    phone = 0.0032 * line * level + 0.018 * band(crackle, 700, 3000)
    mix += phone[:, None] * np.array([1.0, 0.75])

    for i, (at, long, who, _) in enumerate(LINES):
        lay(call_line(i, rate), at, 1.0, -0.15 if who == "Office" else 0.0)

    number, first, last, at, loud = SIGH
    r, x = wavfile.read(os.path.join(HERE, "..", "Art", "Source", "Audio", "Reference", "freesound_sigh", number + ".wav"))
    x = x.astype(float)
    x = band(resample_poly(x.mean(axis=1) if x.ndim > 1 else x, rate, r), 110, 7500)[int(first * rate):int(last * rate)]
    x[:rate // 50] *= np.linspace(0, 1, rate // 50)
    x[-(rate // 4):] *= np.linspace(1, 0, rate // 4)
    lay(x * loud / np.sqrt(np.convolve(x ** 2, np.ones(rate // 20) / (rate // 20), "same")).max(), at, 1.0)

    # The strike: a recording (freesound.org, CC0: Art/CREDITS.md). Two that were computed were turned
    # down (12-24), the first of them as drums. No brakes: computed, they were a drift.
    r, x = wavfile.read(os.path.join(HERE, "..", "Art", "Source", "Audio", "Reference", "freesound_thunder", thunder + ".wav"))
    x = x.astype(float) / 32768.0
    first, last = (int(e * r) for e in THUNDERS[thunder])
    loud = np.abs(x[first:last]).max(axis=1)
    x = x[max(0, first + int(np.argmax(loud > 0.25 * loud.max())) - int(0.004 * r)):]
    x = x * (0.125 / np.sqrt((x[:r] ** 2).mean()))
    x[: int(0.003 * r)] *= np.linspace(0, 1, int(0.003 * r))[:, None]
    i = int(STRIKE * rate)
    x = x[: n - i]
    mix[i:i + len(x)] += np.tanh(x)

    def recorded(number, loud):
        """One of the voices from where it is first really heard, so loud where it is loudest."""
        r, x = wavfile.read(os.path.join(HERE, "..", "Art", "Source", "Audio", "Reference", "freesound_voices", number + ".wav"))
        x = x.astype(float)
        x = resample_poly(x.mean(axis=1) if x.ndim > 1 else x, rate, r)
        e = np.sqrt(np.convolve(x ** 2, np.ones(rate // 20) / (rate // 20), "same"))
        return x[max(0, int(np.argmax(e > 0.2 * e.max())) - rate // 100):] * loud / e.max()

    lay(np.tanh(recorded(gasp, 0.20)), GASP_AT, 1.0)
    # She is outside, through the glass and the rain, and close.
    x = band(recorded(scream, 0.24), 250, 5200)[: int((IMPACT - SCREAM_AT) * rate)]
    x[-int(0.004 * rate):] *= np.linspace(1, 0, int(0.004 * rate))
    lay(np.tanh(x), SCREAM_AT, 1.0, -0.1)

    # The impact: a body blow, metal folding in lumps, glass thrown over everything, then nothing.
    m = int(rate * 3.4)
    s = np.arange(m) / rate
    blow = noise(m, 70, 330) * np.exp(-s / 0.20) * 1.8 + noise(m, 200, 2600) * np.exp(-s / 0.11) * 1.6
    metal = np.zeros(m)
    for at in np.sort(rng.exponential(0.16, 26)):
        if at > 0.9:
            continue
        i, long = int(at * rate), rng.uniform(0.05, 0.20)
        e = np.exp(-s[: m - i] / long) * rng.uniform(0.3, 1.0) * np.exp(-at / 0.4)
        low = rng.uniform(240, 900)
        metal[i:] += band(rng.normal(0, 1, m - i), low, low * rng.uniform(2.0, 4.0)) * e * 1.7
    glass = np.zeros(m)
    for at in 0.03 + rng.gamma(1.4, 0.26, 420):
        i = int(at * rate)
        long = int(rate * 0.05)
        if i + long >= m:
            continue
        u = np.arange(long) / rate
        f = rng.uniform(2600, 9000)
        glass[i:i + long] += rng.exponential(0.10) * np.exp(-at / 0.6) * np.exp(-u / rng.uniform(0.002, 0.011)) * (np.sin(2 * np.pi * f * u) + 0.8 * rng.normal(0, 1, long))
    crash = np.tanh(1.3 * (blow + metal)) + 2.2 * glass
    lay(crash / np.abs(crash).max(), IMPACT, 1.6)

    # And then nothing at all, for a breath: the thunder is gone with everything else.
    mix *= ramp(((0, 1), (IMPACT + 1.1, 1), (IMPACT + 1.9, 0.05), (END, 0.0)))[:, None]

    mix = np.tanh(mix * 1.05)
    mix *= min(1.0, 0.92 / np.abs(mix).max())
    os.makedirs(OUT, exist_ok=True)
    wavfile.write(os.path.join(OUT, name + ".wav"), rate, (mix * 32767).astype(np.int16))
    print("wrote {}.wav, {:.1f} s, peak {:.2f}".format(name, END, np.abs(mix).max()))
    for name, a, b in (("black", 1.8, DRIVE), ("drive", DRIVE, STRIKE), ("strike", STRIKE, BLACK), ("before", BLACK + 0.1, IMPACT),
                       ("impact", IMPACT, IMPACT + 0.3), ("glass", IMPACT + 0.4, IMPACT + 1.2), ("silence", IMPACT + 2.0, IMPACT + 2.6)):
        x = mix[int(a * rate): int(b * rate)].mean(axis=1)
        p = np.abs(np.fft.rfft(x)) ** 2
        f = np.fft.rfftfreq(len(x), 1 / rate)
        print("{:8s} {:6.2f}-{:5.2f} s  {:6.1f} dB  middle {:5.0f} Hz  under 150 Hz {:3.0f}%".format(
            name, a, b, 20 * np.log10(x.std() + 1e-9), f[np.searchsorted(np.cumsum(p), p.sum() / 2)], 100 * p[f < 150].sum() / p.sum()))


if __name__ == "__main__":
    main(*sys.argv[1:5])
