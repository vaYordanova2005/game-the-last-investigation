"""
Bakes the horror moments' own sounds, from nothing but arithmetic: no samples, no licences.

    python Tools/make_horror_sounds.py        (numpy + scipy)
    Saved/run_art.ps1 -Stage sounds           (imports them to /Game/Sounds)

    horror_music_box   Lily's room, the first time: a slow little waltz of our own on a music box
                       that is running down. Loops.
    horror_book        the library: a book slides off its shelf and lands flat on the boards.
    horror_ladder      the library: the ladder rolls along its rail and stops dead.
    horror_door_slam   the cellar: the door at the head of the stair, shut from above.
    horror_lamp_pop    the darkroom: the safelight's bulb goes out and catches again.
    horror_chair       the study: a heavy leather chair drags itself round on the parquet.
    horror_thunder     the corridor: the strike the hanged one is seen in, right over the house.
    horror_rope        the corridor: after it, in the dark, a rope with a weight on it.
    horror_duck, horror_kitchen_chair, horror_cello, horror_bottle, horror_washer
                       the quiet ones, one for each of UHorrorStirComponent's.
    horror_face        the inventory closed on her face: everything at once, for a second, and cut off.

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


def band(x, low, high):
    return sosfilt(butter(2, [low, high], "band", fs=RATE, output="sos"), x)


def knock(n, at, modes, noise, decay):
    """Something struck at `at` seconds: wood's few short modes (hz, level, decay) and the slap of it."""
    out = np.zeros(n)
    i = int(at * RATE)
    t = np.arange(n - i) / RATE
    for f, level, d in modes:
        out[i:] += level * np.exp(-t / d) * np.sin(2 * np.pi * f * t + rng.uniform(0, 6.28))
    slap = band(rng.normal(0, 1, n - i), 180, 5200)
    out[i:] += noise * slap / np.abs(slap).max() * np.exp(-t / decay)
    return out


# The book's times are ALibraryActor's (BookSlide, BookFall): it lands when it is heard to.
BOOK_SLIDE = 0.40
BOOK_FALL = 0.71
# ALibraryActor::LadderSeconds.
LADDER_SECONDS = 2.2


def book():
    n = int(RATE * 1.9)
    t = np.arange(n) / RATE
    scrape = band(rng.normal(0, 1, n), 900, 5000)
    x = 0.10 * scrape / np.abs(scrape).max() * np.where(t < BOOK_SLIDE, np.sin(np.pi * np.clip(t / BOOK_SLIDE, 0, 1)) ** 2, 0)
    land = BOOK_SLIDE + BOOK_FALL
    x += knock(n, land, ((92, 1.0, 0.075), (171, 0.7, 0.05), (318, 0.4, 0.03)), 0.9, 0.022)
    x += knock(n, land + 0.17, ((110, 0.25, 0.05), (205, 0.2, 0.03)), 0.22, 0.02)
    save("horror_book", room(x, 1.3, 0.28, 31), 0.85)


def ladder():
    n = int(RATE * (LADDER_SECONDS + 0.8))
    t = np.arange(n) / RATE
    u = np.clip(t / LADDER_SECONDS, 0, 1)
    speed = 6 * u * (1 - u) / 1.5
    rumble = band(rng.normal(0, 1, n), 70, 420)
    x = 0.55 * rumble / np.abs(rumble).max() * speed
    # The wheels over the joints of the boards, and a dry axle.
    way = 3 * u ** 2 - 2 * u ** 3
    for k in range(1, 12):
        x += knock(n, float(np.interp(k / 12, way, t)), ((140, 0.18, 0.03), (390, 0.10, 0.02)), 0.12, 0.012)
    pitch = 620 + 130 * way + 25 * np.sin(2 * np.pi * 5.1 * t)
    x += 0.10 * speed ** 2 * np.sin(2 * np.pi * np.cumsum(pitch) / RATE) * (0.6 + 0.4 * np.sin(2 * np.pi * 23 * t))
    x += knock(n, LADDER_SECONDS, ((118, 0.9, 0.09), (264, 0.5, 0.05), (1480, 0.12, 0.12)), 0.5, 0.02)
    save("horror_ladder", room(x, 1.4, 0.28, 33), 0.8)


def door_slam():
    n = int(RATE * 1.2)
    x = knock(n, 0.0, ((58, 1.0, 0.16), (97, 0.9, 0.12), (183, 0.6, 0.07), (331, 0.35, 0.04)), 1.3, 0.035)
    # The latch, and the leaf shivering against its stop.
    for at, level in ((0.045, 0.5), (0.11, 0.28), (0.19, 0.14)):
        x += level * knock(n, at, ((143, 0.6, 0.04), (890, 0.3, 0.05)), 0.6, 0.012)
    save("horror_door_slam", room(np.tanh(1.6 * x), 2.6, 0.45, 35), 0.95)


def lamp_pop():
    n = int(RATE * 0.9)
    t = np.arange(n) / RATE
    hum = np.sin(2 * np.pi * 100 * t) + 0.5 * np.sin(2 * np.pi * 300 * t)
    x = knock(n, 0.0, ((2100, 0.5, 0.012), (640, 0.4, 0.02)), 0.9, 0.006)
    x += 0.5 * knock(n, 0.55, ((1700, 0.4, 0.010),), 0.7, 0.005)
    x += 0.10 * hum * np.where(t > 0.55, np.exp(-(t - 0.55) / 0.12), 0)
    save("horror_lamp_pop", room(x, 0.7, 0.18, 37), 0.7)


# AStudyActor::ChairSeconds.
CHAIR_SECONDS = 1.8


def stick_slip(n, rate, body, seed):
    """Something held and let go `rate` times a second (an array), each slip ringing the body's modes."""
    r = np.random.default_rng(seed)
    phase = np.cumsum(rate * (1 + 0.25 * np.interp(np.arange(n), np.linspace(0, n, 40), r.normal(0, 1, 40)))) / RATE
    slips = np.zeros(n)
    at = np.flatnonzero(np.diff(np.floor(phase)) > 0)
    slips[at] = r.uniform(0.5, 1.0, len(at))
    t = np.arange(int(RATE * 0.12)) / RATE
    ring = sum(a * np.exp(-t / d) * np.sin(2 * np.pi * f * t) for f, a, d in body)
    return fftconvolve(slips, ring)[:n]


def chair():
    n = int(RATE * (CHAIR_SECONDS + 0.5))
    t = np.arange(n) / RATE
    u = np.clip(t / CHAIR_SECONDS, 0, 1)
    speed = 4 * u * (1 - u)
    groan = stick_slip(n, 38 + 75 * speed, ((165, 1.0, 0.030), (342, 0.8, 0.020), (720, 0.45, 0.012), (1650, 0.2, 0.006)), 41)
    grit = band(rng.normal(0, 1, n), 300, 3200)
    x = (groan / np.abs(groan).max() + 0.22 * grit / np.abs(grit).max()) * speed ** 0.6
    x += knock(n, CHAIR_SECONDS - 0.03, ((104, 0.9, 0.08), (231, 0.5, 0.05)), 0.5, 0.02)
    save("horror_chair", room(x, 1.4, 0.26, 43), 0.85)


def thunder():
    n = int(RATE * 5.0)
    t = np.arange(n) / RATE
    x = np.zeros(n)
    # The crack: a handful of tears close together, then the roll going away.
    for at, level in ((0.0, 1.0), (0.05, 0.7), (0.13, 0.9), (0.24, 0.5), (0.41, 0.6)):
        i = int(at * RATE)
        x[i:] += level * band(rng.normal(0, 1, n - i), 160, 7000) * np.exp(-t[:n - i] / 0.055)
    x /= np.abs(x).max()
    roll = band(rng.normal(0, 1, n), 45, 380)
    swell = np.interp(t, np.linspace(0, 5, 26), rng.uniform(0.35, 1.0, 26))
    x += 1.3 * roll / np.abs(roll).max() * swell * np.exp(-t / 1.5) * np.minimum(t / 0.04, 1)
    save("horror_thunder", np.tanh(1.7 * x) * np.minimum((5.0 - t) / 0.8, 1.0), 0.95)


def rope():
    n = int(RATE * 4.6)
    t = np.arange(n) / RATE
    x = np.zeros(n)
    body = ((410, 1.0, 0.016), (930, 0.7, 0.010), (1720, 0.35, 0.006), (215, 0.5, 0.03))
    for k, (at, long, level) in enumerate(((0.35, 0.75, 1.0), (1.75, 0.70, 0.75), (3.10, 0.65, 0.5))):
        env = np.sin(np.pi * np.clip((t - at) / long, 0, 1)) ** 1.5
        c = stick_slip(n, 24 + 46 * env, body, 50 + k)
        x += level * c / np.abs(c).max() * env
    save("horror_rope", room(x, 1.5, 0.30, 47), 0.75)


def duck():
    n = int(RATE * 0.7)
    t = np.arange(n) / RATE
    x = np.zeros(n)
    for at, long, low, high, level in ((0.0, 0.17, 620, 1180, 1.0), (0.25, 0.13, 980, 560, 0.5)):
        u = np.clip((t - at) / long, 0, 1)
        f = low + (high - low) * u + 40 * np.sin(2 * np.pi * 47 * t)
        phase = 2 * np.pi * np.cumsum(f) / RATE
        x += level * np.sin(np.pi * u) ** 0.7 * (np.sin(phase) + 0.6 * np.sin(2 * phase) + 0.35 * np.sin(3 * phase))
    save("horror_duck", room(x, 1.2, 0.35, 61), 0.5)


def kitchen_chair():
    long = 0.9
    n = int(RATE * 1.4)
    t = np.arange(n) / RATE
    u = np.clip(t / long, 0, 1)
    speed = 4 * u * (1 - u)
    x = stick_slip(n, 90 + 150 * speed, ((290, 1.0, 0.014), (610, 0.9, 0.010), (1340, 0.6, 0.006), (2700, 0.3, 0.003)), 63)
    x = x / np.abs(x).max() * speed ** 0.6
    x += knock(n, long, ((210, 0.35, 0.03), (520, 0.2, 0.02)), 0.25, 0.01)
    save("horror_kitchen_chair", room(x, 1.3, 0.30, 65), 0.75)


def cello():
    """The open C string, bowed once: a sawtooth's partials through the body's resonances, the bow
    biting, wavering and giving out."""
    n = int(RATE * 4.2)
    t = np.arange(n) / RATE
    f = 65.4 * (1 + 0.0035 * np.sin(2 * np.pi * 4.6 * t) * np.clip(t - 0.8, 0, 1) - 0.012 * np.clip(t - 3.0, 0, 1.2))
    phase = 2 * np.pi * np.cumsum(f) / RATE
    x = np.zeros(n)
    for k in range(1, 40):
        h = 65.4 * k
        body = 0.25 + sum(a * np.exp(-((h - c) / w) ** 2) for c, w, a in ((105, 40, 0.8), (190, 50, 1.0), (390, 110, 0.8), (1100, 380, 0.5), (2200, 500, 0.3)))
        x += body / k * np.sin(k * phase + rng.uniform(0, 6.28)) * (1 + 0.15 * np.sin(2 * np.pi * rng.uniform(2, 7) * t))
    rosin = band(rng.normal(0, 1, n), 900, 5000)
    x = x / np.abs(x).max() + 0.05 * rosin / np.abs(rosin).max()
    x *= np.minimum(t / 0.22, 1) ** 1.5 * np.clip((3.7 - t) / 1.1, 0, 1) ** 0.8
    save("horror_cello", room(x, 2.4, 0.35, 67), 0.8)


# The bottle's time (AWineCellarActor: Stir.Seconds).
BOTTLE_SECONDS = 3.2


def bottle():
    n = int(RATE * (BOTTLE_SECONDS + 0.5))
    t = np.arange(n) / RATE
    u = np.clip(t / BOTTLE_SECONDS, 0, 1)
    speed = 1 - u
    grind = band(rng.normal(0, 1, n), 500, 3600)
    x = 0.35 * grind / np.abs(grind).max() * speed * (0.7 + 0.3 * np.sin(2 * np.pi * np.cumsum(9 * speed + 0.5) / RATE))
    # Glass over the joints between the flags.
    way = 1 - (1 - u) ** 2
    for k in range(1, 15):
        x += knock(n, float(np.interp(k / 15, way, t)), ((1650, 0.30, 0.05), (2870, 0.22, 0.035), (4400, 0.10, 0.02)), 0.10, 0.003) * rng.uniform(0.5, 1.0)
    save("horror_bottle", room(x, 1.8, 0.32, 69), 0.75)


def washer():
    n = int(RATE * 1.1)
    at = 0.13
    x = knock(n, at, ((88, 1.0, 0.13), (152, 0.8, 0.10), (311, 0.6, 0.12), (742, 0.35, 0.16), (1290, 0.2, 0.12)), 1.0, 0.02)
    x += 0.3 * knock(n, at + 0.16, ((311, 0.5, 0.06), (980, 0.3, 0.06)), 0.5, 0.01)
    save("horror_washer", room(np.tanh(1.5 * x), 1.6, 0.35, 71), 0.9)


if __name__ == "__main__":
    music_box()
    face()
    book()
    ladder()
    door_slam()
    lamp_pop()
    # New ones go last: they share one random stream, and the ones before them are approved.
    chair()
    thunder()
    rope()
    duck()
    kitchen_chair()
    cello()
    bottle()
    washer()
