"""
The sound of the finale's film: Saved/finale_flow.wav, laid in by Tools/make_finale_flow.py.

    python Tools/make_finale_sound.py       (numpy + scipy)

USER-CHOSEN (12-26): a beat of his heart at every blink, his steps (quiet), his breath and the storm, no music.
From the lantern put down on the bed his heart goes faster, louder and louder, and as he looks up there is SILENCE.
"PERFECT", all of it but the lantern, which came last: do not touch the rest. The lantern is a recorded one (the
game's own sound was "collecting XP in Minecraft"); the rope has no sound (its creak was a "burp"). The
heart, the breath, the steps and the thunder are recordings (CC0, Art/CREDITS.md); the rain is the
house's own. The shots are read out of make_finale_flow.py's CUT, so the two cannot drift apart.
"""
import ast
import os
import re

import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, resample_poly, sosfilt

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAVED = os.path.join(ROOT, "Saved")
GAME = os.path.join(ROOT, "Art", "Source", "Audio", "Game")
TAKES = os.path.join(ROOT, "Art", "Source", "Audio", "Reference")
OUT = os.path.join(SAVED, "finale_flow.wav")
RATE, FPS = 48000, 24
TAIL = 1.5                      # silence over the black after the last shot: make_finale_flow.py holds it as long
NEWS_AT = 0.9                   # when the recording starts in the report's own seconds (make_finale_video.TUNE)

# His feet in the game's shots, in the scene's own seconds (the footfalls the game logged as it was filmed).
STAIRS = (11.79, 12.29, 12.83, 13.33, 13.83, 14.375)
CORRIDOR = (23.54, 24.08, 24.58, 25.08, 25.625, 26.125)
# Where a foot comes down in the recording of the boots.
FEET = (1.89, 2.70, 3.46, 5.23, 6.10, 6.98)
# The breaths in the recording: from, to. In and out by turns.
OUT_1, IN_1, OUT_2, IN_2, OUT_3 = (0.02, 0.85), (0.95, 1.85), (2.1, 3.1), (3.4, 4.45), (4.5, 5.6)


def shots():
    """The start and the length of every shot, in seconds, as make_finale_flow.py lays them."""
    text = open(os.path.join(ROOT, "Tools", "make_finale_flow.py"), encoding="utf-8").read()
    cut = ast.literal_eval(re.search(r"^CUT = (\[.*?^\])", text, re.S | re.M).group(1))
    at, out = 0, []
    for name, start, end, _ in cut:
        n = int((end - start) * FPS) if name.endswith(".mp4") else round((end - start) * FPS)
        out.append((at / FPS, n / FPS, start))
        at += n
    return out, at / FPS


def load(*path):
    rate, x = wavfile.read(os.path.join(*path))
    x = x.astype(np.float64) / (np.iinfo(x.dtype).max if x.dtype.kind == "i" else 1.0)
    return x if rate == RATE else resample_poly(x, RATE, rate, axis=0)


def mono(x):
    return x.mean(1) if x.ndim > 1 else x


def band(x, low, high, order=2):
    if low:
        x = sosfilt(butter(order, low, "high", fs=RATE, output="sos"), x, axis=0)
    return sosfilt(butter(order, high, "low", fs=RATE, output="sos"), x, axis=0) if high else x


def ends(x, up, down):
    x = x.copy()
    a, b = int(up * RATE), int(down * RATE)
    x[:a] = (x[:a].T * np.linspace(0, 1, a) ** 2).T
    x[-b:] = (x[-b:].T * np.linspace(1, 0, b) ** 2).T
    return x


def loud(x, peak):
    return x * peak / np.abs(x).max()


def in_room(x, wet, long, dull, seed):
    """With the room's answer behind it."""
    n = int(long * 5 * RATE)
    tail = np.random.default_rng(seed).standard_normal(n) * np.exp(-np.arange(n) / (long * RATE))
    tail = band(tail, 120, dull, 1)
    tail[:int(0.012 * RATE)] = 0.0
    tail /= np.sqrt((tail ** 2).sum())
    size = 1 << int(np.ceil(np.log2(len(x) + n)))
    echo = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(tail, size), size)[:len(x) + n]
    return np.pad(x, (0, n)) + wet * echo


def main():
    cuts, end = shots()
    out = np.zeros((int((end + TAIL) * RATE), 2))

    def lay(x, at, side=0.0):
        """side: -1 left to 1 right."""
        i = int(at * RATE)
        n = min(len(x), len(out) - i)
        both = x if x.ndim > 1 else np.stack([x * (1 - max(side, 0) * 0.5), x * (1 + min(side, 0) * 0.5)], 1)
        out[i:i + n] += both[:n]

    report, sofa, stairs, corridor, lantern, bed, rope = cuts
    strike = sofa[0]
    blinks = [s[0] - 0.07 for s in (stairs, corridor, lantern, bed)]
    # The lantern stands on the bed; his head goes up to the rope.
    stands, looks_up = bed[0] + 1.3, rope[0] + 2.95

    # The report, cut off in the middle of its sound by the strike. The snow after it is silent (USER, 12-22).
    news = load(SAVED, "news.wav") * 0.95
    first = int((report[2] - NEWS_AT) * RATE)
    lay(ends(news[first:first + int(strike * RATE)], 0.05, 0.02), 0.0)

    # The strike, a hand's breadth from the house; it rolls away under the sofa and is gone before the stairs.
    crack = mono(load(TAKES, "freesound_thunder", "574412.wav"))
    onset = int(2.3 * RATE) + np.argmax(np.abs(crack[int(2.3 * RATE):int(3.2 * RATE)]) > 0.3)
    crack = loud(ends(crack[onset - int(0.01 * RATE):onset + int(8.0 * RATE)], 0.005, 5.0), 1.0)
    lay(crack * 0.95, strike)

    # The rain: as in the room under the report; after the strike as if his ears had gone.
    rain = load(GAME, "house_rain.wav")
    rain = np.tile(rain, (len(out) // len(rain) + 1, 1))[:len(out)]
    t = np.arange(len(out)) / RATE
    near = np.interp(t, (strike, strike + 0.1), (1.0, 0.0))[:, None]
    deaf = np.interp(t, (strike, strike + 0.8, strike + 6), (0.0, 0.35, 1.0))[:, None]
    out += band(rain, 0, 1400) * 0.10 * near + band(rain, 0, 480) * 0.20 * deaf

    # His breath, a little slower and lower than it was recorded.
    take = load(TAKES, "freesound_finale", "554906.wav")
    take = band(mono(take), 110, 7500)

    def breath(part, at, peak):
        x = resample_poly(take[int(part[0] * RATE):int(part[1] * RATE)], 7, 6)
        lay(in_room(loud(ends(x, 0.06, 0.12), peak), 0.18, 0.07, 3000, 5), at)

    for part, at, peak in ((IN_1, 2.3, 0.13), (OUT_2, 3.45, 0.20), (IN_2, 4.95, 0.15), (OUT_3, 6.2, 0.20)):
        breath(part, sofa[0] + at, peak)
    breath(OUT_1, lantern[0] + 1.9, 0.12)

    # His steps: slow, in his own shoes, and well under everything else.
    boots = band(mono(load(TAKES, "red_library_footsteps", "boots_wood.wav")), 70, 7000)

    def step(k, at, peak, wet, long, dull):
        # In the black there is only his heart.
        if any(-0.3 < at - beat < 0.5 for beat in blinks):
            return
        i = int((FEET[k % 6] - 0.06) * RATE)
        near = np.abs(boots[i:i + int(0.16 * RATE)])
        i += np.argmax(near > 0.15 * near.max()) - int(0.006 * RATE)
        foot = loud(ends(boots[i:i + int(0.42 * RATE)], 0.005, 0.15), peak)
        lay(in_room(band(foot, 0, dull), wet, long, dull * 0.6, 100 + k), at - 0.006)

    # A high hall round him on the stairs, the narrow corridor after it; every one is a little nearer.
    for k, at in enumerate(STAIRS):
        step(k, stairs[0] + at - stairs[2], 0.075 + 0.005 * k, 0.75, 0.22, 2600)
    for k, at in enumerate(CORRIDOR):
        step(k + 3, corridor[0] + at - corridor[2], 0.115 - 0.008 * k, 0.40, 0.10, 3000)

    # The lantern put down on the bed: a weight on a mattress, no more.
    i = int(FEET[3] * RATE)
    lay(loud(band(ends(boots[i:i + int(0.3 * RATE)], 0.01, 0.2), 0, 260), 0.12), stands - 0.05, -0.2)

    # The lantern itself: it squeaks and clanks off its hook, rattles as he brings it down, touches the bed, and the
    # wire falls over as he lets go of it. A little slower than recorded, for a heavier one.
    tin = band(mono(load(TAKES, "freesound_finale", "411530.wav")), 160, 9000)
    tin = tin / np.abs(tin).max()
    for start, stop, at, peak in ((2.20, 2.95, lantern[0] + 0.78, 0.34), (4.08, 4.76, lantern[0] + 1.62, 0.13),
                                  (5.08, 5.60, lantern[0] + 2.40, 0.10), (5.36, 5.62, stands - 0.14, 0.17),
                                  (6.30, 6.66, bed[0] + 3.28, 0.09)):
        x = resample_poly(tin[int(start * RATE):int(stop * RATE)], 8, 7)
        lay(in_room(loud(ends(x, 0.02, 0.10), peak), 0.22, 0.09, 4500, int(100 * start)), at, -0.25)

    # His heart. The recording's beats run into each other: its two cleanest knocks, each let die away. A heart is
    # nearly all under 100 Hz, where a laptop plays nothing (the user heard no heart at all), so the
    # knocks are raised a little and driven hard, for the sound of them an octave or three higher.
    take = mono(load(TAKES, "freesound_finale", "701100.wav"))

    def knock(start, long, dies):
        x = resample_poly(take[int(start * RATE):int((start + long) * RATE)], 3, 4)
        x = loud(ends(x, 0.008, 0.05) * np.exp(-np.arange(len(x)) / (dies * RATE)), 1.0)
        body = loud(band(x, 35, 220), 1.0)
        up = loud(band(np.tanh(9.0 * x), 170, 750) * np.exp(-np.arange(len(x)) / (0.06 * RATE)), 1.0)
        return loud(0.75 * np.tanh(1.6 * body) + 0.9 * up, 1.0)

    first, second = knock(1.12, 0.26, 0.12), 0.7 * knock(1.95, 0.24, 0.08)

    def beat(at, apart, level):
        for x, late in ((first, 0.0), (second, apart)):
            lay(level * x, at - 0.03 + late)

    for k, at in enumerate(blinks):
        beat(at, 0.30, 0.68 + 0.06 * k)
    # Faster and faster, and louder and louder to the very end (USER: this is the climax). A knock cannot be louder
    # than full scale, so it is also driven harder, rings longer and rises a little as he nears the rope.
    at, beats = stands + 0.1, 0
    while at < looks_up - 0.12:
        far = (at - stands) / (looks_up - stands)
        every = 0.92 - 0.62 * far ** 0.8
        apart = min(0.30, 0.42 * every)
        for x, late, level in ((first, 0.0, 1.0), (second, apart, 0.75 + 0.25 * far)):
            x = resample_poly(x, 100, int(100 + 22 * far))
            x = np.tanh((1.0 + 6.0 * far ** 1.5) * x) * np.exp(-np.arange(len(x)) / (0.25 * RATE))
            lay(loud(ends(x, 0.004, 0.04), level * 0.40 * 2.35 ** far), at - 0.03 + late)
        at, beats = at + every, beats + 1
    print("beats", beats, "the last", round(at - every, 2), "silence from", round(looks_up, 2))

    # He looks up: nothing.
    i, n = int(looks_up * RATE), int(0.03 * RATE)
    out[i - n:i] *= np.linspace(1, 0, n)[:, None]
    out[i:] = 0.0

    peak = np.abs(out).max()
    out = np.where(np.abs(out) > 0.8, np.sign(out) * (0.8 + 0.18 * np.tanh((np.abs(out) - 0.8) / 0.18)), out)
    out[-int(0.05 * RATE):] *= np.linspace(1, 0, int(0.05 * RATE))[:, None]
    wavfile.write(OUT, RATE, (out * 32767).astype(np.int16))
    print("wrote", OUT, round(len(out) / RATE, 2), "s, peak before the limit", round(float(peak), 2))


if __name__ == "__main__":
    main()
