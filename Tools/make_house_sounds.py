"""
Bakes the house's ordinary sounds, from arithmetic, except the running (run_*), the laughs and the thunder, cut from CC0 recordings. The horror
moments' own are make_horror_sounds.py's, whose helpers these use.

    python Tools/make_house_sounds.py [name ...]     (numpy + scipy)
    build_art.py -ArtStage=sounds                    (imports them to /Game/Sounds)

    house_rain, house_wind          the storm from indoors, stereo loops without a seam
    thunder_near_*, thunder_far_*   a strike to ground; a discharge up in the cloud
    menu_thunder_*                  the main menu's, by its film's strikes (recorded)
    step_wood_*, step_stone_*, step_carpet_*      his own
    run_wood_*, run_stone_*                       somebody else's (recorded)
    door_creak_*, door_latch, door_shut, door_locked, lock_key
    drawer_slide_*, drawer_shut, cupboard_creak_*, cupboard_shut
    lock_dial, lock_wrong, lock_open, lock_drop
    horror_laugh_far, horror_laugh_near     a child, twice in the whole game
    horror_scream                   Eleanor, in the darkroom (recorded)
    item_key, item_lift, item_put, lantern_light, lantern_out, lantern_lift

Nothing that matters is under 150 Hz: small speakers do not play it (the horror sounds' lesson, 12-22).

Every sound has its own random stream, seeded by its name: adding one moves none of the others.
AHouseSoundActor plays them; how many there are of each is counted there from the assets.
"""
import os
import sys
import zlib
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, resample_poly, sosfilt
import make_horror_sounds as H
from make_horror_sounds import RATE, OUT, band, knock, stick_slip, room, save

BAKES = {}


def sound(name, count=1):
    def keep(make):
        for k in range(count):
            BAKES[name if count == 1 else "{}_{}".format(name, k + 1)] = (make, k)
        return make
    return keep


def silence(seconds):
    n = int(RATE * seconds)
    return n, np.arange(n) / RATE


def noise(n, low, high):
    x = band(H.rng.normal(0, 1, n), low, high)
    return x / np.abs(x).max()


def bump(t, at, long, power=1.0):
    return np.sin(np.pi * np.clip((t - at) / long, 0, 1)) ** power


def fade_out(x, seconds):
    n = int(seconds * RATE)
    x[-n:] *= np.linspace(1, 0, n) ** 2
    return x


# ---- the storm -------------------------------------------------------------------------------

def periodic_noise(n, shape):
    """Noise that repeats exactly every n samples: white in the spectrum, shaped there."""
    f = np.fft.rfftfreq(n, 1 / RATE)
    x = np.fft.irfft(shape(f) * np.exp(1j * H.rng.uniform(0, 2 * np.pi, len(f))), n)
    return x / x.std()


def slow(n, cycles, low, high):
    """A slow level between low and high that comes round to where it began."""
    u = np.arange(n) / n
    x = sum(np.sin(2 * np.pi * (k * u + H.rng.uniform())) / np.sqrt(k) for k in range(1, cycles + 1))
    return np.interp(x, (x.min(), x.max()), (low, high))


def save_stereo(name, left, right, rms, peak=0.9):
    x = np.stack([left, right], axis=1)
    x *= rms / x.std()
    x = np.tanh(x / peak) * peak
    wavfile.write(os.path.join(OUT, name + ".wav"), RATE, (x * 32767).astype(np.int16))
    print("wrote", name, round(len(x) / RATE, 1), "s, stereo")


@sound("house_rain")
def rain(name, _):
    """Heavy rain on a roof and a wood, from indoors: a broad soft roar and nothing in it that rings.
    Drops with a pitch of their own (the first version) add up to a trickle of water into water."""
    n = RATE * 14
    swell = slow(n, 4, 0.85, 1.1)
    sides = []
    for _ in range(2):
        roar = periodic_noise(n, lambda f: (f / 260) ** 2 / (1 + (f / 260) ** 2) / (1 + (f / 650) ** 2) ** 0.75 / (1 + (f / 5000) ** 4))
        # The patter: the same noise, let through in thousands of tiny dull taps.
        taps = np.zeros(n)
        taps[H.rng.integers(n, size=14 * 420)] = H.rng.exponential(1.0, 14 * 420)
        t = np.arange(int(RATE * 0.02)) / RATE
        env = np.fft.irfft(np.fft.rfft(taps) * np.fft.rfft(np.exp(-t / 0.004), n), n)
        patter = periodic_noise(n, lambda f: (f > 300) / (1 + (f / 1100) ** 2) / (1 + (f / 4000) ** 4)) * env
        sides.append((roar + 0.35 * patter / patter.std()) * swell)
    save_stereo(name, sides[0], sides[1], 0.10)


@sound("house_wind")
def wind(name, _):
    n = RATE * 19
    u = np.arange(n) / n
    sides = []
    gust = slow(n, 6, 0.25, 1.0)
    for _ in range(2):
        body = periodic_noise(n, lambda f: (f > 70) / (1 + (f / 330) ** 2))
        x = 0.8 * body * gust
        # The whistle under a sash: narrow noise, two voices, each coming and going.
        for centre, width, level in ((410, 28, 0.30), (655, 34, 0.16)):
            voice = periodic_noise(n, lambda f: np.exp(-((f - centre) / width) ** 2))
            x += level * voice * slow(n, 7, 0.0, 1.0) ** 2 * gust
        sides.append(x)
    save_stereo(name, sides[0], sides[1], 0.10)


def thunder(name, start, long, rise, high, slower, held, level):
    """A cut of the opening scene's thunder, the recording the user chose (freesound 574412, CC0). The
    computed ones were drums, first in the menu and then in the house (12-25). start is in the
    recording: its crack is at 2.4 s, and after that there is only the roll. held brings the roll up
    towards the crack; level is the loudest half second, in dB."""
    rate, x = wavfile.read(os.path.join(os.path.dirname(OUT), "Reference", "freesound_thunder", "574412.wav"))
    assert rate == RATE
    x = x.astype(float).mean(axis=1) / 32768 if x.ndim > 1 else x / 32768.0
    x = resample_poly(x[int(start * RATE):int((start + long) * RATE)], slower, 20)
    x = sosfilt(butter(2, [60, high], "band", fs=RATE, output="sos"), x)
    n = int(rise * RATE)
    x[:n] *= np.linspace(0, 1, n) ** 1.3
    x = np.tanh(held * x / np.abs(x).max())
    half = RATE // 2
    x *= 10 ** (level / 20) / max(x[i:i + half].std() for i in range(0, len(x) - half, half // 4))
    save(name, fade_out(x, 3.0), min(np.abs(x).max(), 0.9))


@sound("menu_thunder", 3)
def menu_thunder(name, k):
    """The main menu's: 1 and 3 far off, 2 near."""
    thunder(name, *((2.75, 9.0, 0.9, 1100, 20, 2.6, -14), (2.40, 10.0, 0.004, 9000, 20, 1.8, -10), (3.1, 9.0, 1.1, 800, 23, 2.6, -15))[k])


@sound("thunder_near", 3)
def thunder_near(name, k):
    """Through the walls: the crack without its edge. At three speeds, so that no two are the same."""
    thunder(name, *((2.40, 9.0, 0.004, 5000, 20, 1.8, -11), (2.36, 9.0, 0.010, 4000, 22, 2.0, -11), (2.42, 9.0, 0.004, 4500, 18, 1.6, -11))[k])


@sound("thunder_far", 4)
def thunder_far(name, k):
    thunder(name, *((2.75, 8.5, 0.9, 1000, 20, 2.6, -15), (3.10, 8.5, 1.1, 750, 23, 2.6, -15), (3.60, 8.5, 0.8, 850, 21, 2.2, -16), (2.90, 8.0, 1.4, 650, 25, 2.8, -15))[k])


# ---- his feet --------------------------------------------------------------------------------

@sound("step_wood", 6)
def step_wood(name, k):
    n, t = silence(0.55)
    f = H.rng.uniform(0.88, 1.14)
    x = knock(n, 0.004, ((126 * f, 0.8, 0.036), (238 * f, 0.8, 0.026), (455 * f, 0.40, 0.015)), 0.50, 0.010)
    x += H.rng.uniform(0.35, 0.55) * knock(n, H.rng.uniform(0.085, 0.115), ((165 * f, 0.6, 0.028), (340 * f, 0.5, 0.016)), 0.50, 0.012)
    x += 0.05 * noise(n, 1200, 5000) * bump(t, 0.03, 0.12)
    if k in (1, 4):
        # An old board gives under him now and then.
        c = stick_slip(n, 60 + 50 * bump(t, 0.08, 0.30), ((330, 1.0, 0.012), (760, 0.6, 0.007), (1450, 0.25, 0.004)), 700 + k)
        x += 0.16 * c / np.abs(c).max() * bump(t, 0.08, 0.30, 1.4)
    save(name, fade_out(room(x, 0.5, 0.10, 701)[:n], 0.1), 0.6)


@sound("step_stone", 6)
def step_stone(name, k):
    n, t = silence(0.6)
    f = H.rng.uniform(0.9, 1.12)
    x = knock(n, 0.004, ((128 * f, 0.7, 0.018), (690 * f, 0.35, 0.007), (1720 * f, 0.22, 0.004)), 0.7, 0.006)
    x += H.rng.uniform(0.3, 0.5) * knock(n, H.rng.uniform(0.08, 0.11), ((180 * f, 0.4, 0.012), (980 * f, 0.2, 0.005)), 0.6, 0.008)
    x += 0.10 * noise(n, 1800, 7000) * bump(t, 0.02, 0.13)
    save(name, fade_out(room(x, 0.9, 0.20, 703)[:n], 0.2), 0.55)


@sound("step_carpet", 5)
def step_carpet(name, k):
    n, t = silence(0.4)
    f = H.rng.uniform(0.9, 1.1)
    x = knock(n, 0.006, ((118 * f, 0.7, 0.032), (205 * f, 0.7, 0.024)), 0.0, 0.010)
    x += 0.45 * noise(n, 200, 1100) * bump(t, 0.0, 0.09) + 0.18 * noise(n, 500, 2200) * bump(t, 0.05, 0.16)
    save(name, fade_out(x, 0.1), 0.45)


@sound("step_grass", 6)
def step_grass(name, k):
    """Outside, in the rain: long wet grass brushed and trodden down, and the ground giving under it."""
    n, t = silence(0.5)
    x = 0.55 * noise(n, 150, 700) * bump(t, 0.0, 0.10) + 0.30 * noise(n, 600, 3200) * bump(t, 0.01, H.rng.uniform(0.17, 0.23))
    x += 0.16 * noise(n, 2200, 6500) * bump(t, 0.06, H.rng.uniform(0.24, 0.34))
    save(name, fade_out(x, 0.12), 0.42)


@sound("step_gravel", 6)
def step_gravel(name, k):
    """The drive: a few dozen stones shifting against each other, more as his weight comes on."""
    n, t = silence(0.5)
    x = 0.35 * noise(n, 180, 900) * bump(t, 0.0, 0.10)
    for at in np.concatenate([H.rng.uniform(0.005, 0.12, 26), H.rng.uniform(0.12, 0.27, 16)]):
        i, long = int(at * RATE), int(H.rng.uniform(0.004, 0.016) * RATE)
        low = H.rng.uniform(700, 2600)
        grain = noise(n, low, low * 2.4)[:long] * np.exp(-np.linspace(0, 5, long))
        x[i:i + long] += H.rng.uniform(0.15, 0.5) * grain
    save(name, fade_out(x, 0.1), 0.45)


# Whoever runs up behind him (AHorrorDirectorActor::TickSteps). Recorded, not computed: computed twice,
# it was drums and then a plank being split (the user, 12-23). Feet cut one by one out of "Quick Steps
# on Wooden Floor", Red Library: Footsteps 1, archive.org, CC0 (Art/CREDITS.md).

RUN_TAKE = os.path.join(os.path.dirname(OUT), "Reference", "red_library_footsteps", "quick_steps_wood.wav")
# Where each foot comes down in it, seconds: the clean ones, with nothing else in the next third of a second.
RUN_FEET = (5.07, 5.48, 6.27, 6.64, 7.34, 8.22)


def recorded_foot(name, k, low, bright):
    rate, x = wavfile.read(RUN_TAKE)
    x = x / 2.0 ** 31
    x = resample_poly(x, RATE, rate) if rate != RATE else x
    x = sosfilt(butter(2, low, "high", fs=RATE, output="sos"), x)
    x = x + bright * sosfilt(butter(1, 1500, "high", fs=RATE, output="sos"), x)
    near = x[int((RUN_FEET[k] - 0.08) * RATE):int((RUN_FEET[k] + 0.10) * RATE)]
    # From a few milliseconds before it is a fifth of the way up.
    start = int((RUN_FEET[k] - 0.08) * RATE) + np.argmax(np.abs(near) > 0.2 * np.abs(near).max()) - int(0.004 * RATE)
    foot = x[start:start + int(0.27 * RATE)].copy()
    foot[:int(0.003 * RATE)] *= np.linspace(0, 1, int(0.003 * RATE))
    # All six as loud as each other over the first tenth, the odd spike rounded off.
    foot *= 0.22 / foot[:int(0.1 * RATE)].std()
    save(name, fade_out(np.tanh(foot), 0.1), 0.9)


@sound("run_wood", 6)
def run_wood(name, k):
    recorded_foot(name, k, 90, 0.4)


@sound("run_stone", 6)
def run_stone(name, k):
    # The same shoes with the boards' hollow taken out from under them.
    recorded_foot(name, k, 260, 1.0)


# ---- doors, drawers, locks -------------------------------------------------------------------

# AHallDoorActor's swing, seconds; ADoorActor's is over in about the same.
DOOR_SECONDS = 2.2


@sound("door_creak", 3)
def door_creak(name, k):
    n, t = silence(DOOR_SECONDS + 0.3)
    u = np.clip(t / DOOR_SECONDS, 0, 1)
    speed = 4 * u * (1 - u)
    f = (1.0, 1.18, 0.87)[k]
    body = ((285 * f, 1.0, 0.022), (560 * f, 0.8, 0.013), (1130 * f, 0.45, 0.008), (2050 * f, 0.18, 0.004))
    # Dry hinges speak in stretches, not the whole way round.
    talk = np.clip(np.interp(t, np.linspace(0, DOOR_SECONDS, 9), np.r_[0.1, H.rng.uniform(0.0, 1.0, 7), 0]) * 1.3, 0, 1)
    talk = np.maximum(talk, bump(t, 0.25 + 0.2 * k, 0.8))
    c = stick_slip(n, 26 + 95 * speed * (0.6 + 0.4 * talk), body, 710 + k)
    x = c / np.abs(c).max() * talk * speed ** 0.5 + 0.05 * noise(n, 120, 900) * speed
    save(name, fade_out(room(x, 1.2, 0.25, 711)[:n], 0.25), 0.6)


@sound("door_latch")
def door_latch(name, _):
    n, t = silence(0.5)
    x = knock(n, 0.01, ((1240, 0.35, 0.012), (2600, 0.2, 0.007)), 0.5, 0.005)
    x += knock(n, 0.12, ((190, 0.7, 0.025), (840, 0.45, 0.018), (2150, 0.2, 0.010)), 0.7, 0.007)
    save(name, fade_out(room(x, 0.7, 0.16, 713)[:n], 0.15), 0.55)


@sound("door_shut")
def door_shut(name, _):
    n, t = silence(1.0)
    x = knock(n, 0.0, ((68, 1.0, 0.09), (121, 0.8, 0.06), (243, 0.4, 0.035)), 0.55, 0.020)
    x += 0.5 * knock(n, 0.05, ((820, 0.4, 0.018), (2100, 0.2, 0.010)), 0.5, 0.006)
    save(name, fade_out(room(x, 1.2, 0.25, 715)[:n], 0.3), 0.75)


@sound("door_locked")
def door_locked(name, _):
    n, t = silence(0.8)
    x = knock(n, 0.0, ((1180, 0.3, 0.012),), 0.3, 0.005)
    for at, level in ((0.06, 1.0), (0.19, 0.75), (0.33, 0.4)):
        x += level * knock(n, at, ((104, 0.8, 0.040), (228, 0.6, 0.025), (930, 0.3, 0.014)), 0.6, 0.010)
    save(name, fade_out(room(x, 0.9, 0.18, 717)[:n], 0.2), 0.65)


@sound("lock_key")
def lock_key(name, _):
    n, t = silence(1.0)
    x = 0.18 * noise(n, 1800, 6500) * bump(t, 0.0, 0.16)
    for at, level in ((0.05, 0.3), (0.10, 0.25), (0.15, 0.4)):
        x += level * knock(n, at, ((2900, 0.4, 0.010), (4700, 0.3, 0.006)), 0.5, 0.003)
    x += 0.10 * noise(n, 700, 2800) * bump(t, 0.30, 0.22)
    x += knock(n, 0.52, ((310, 0.8, 0.028), (1080, 0.6, 0.022), (2450, 0.3, 0.012)), 0.9, 0.007)
    save(name, fade_out(room(x, 0.7, 0.16, 719)[:n], 0.2), 0.6)


@sound("drawer_slide", 3)
def drawer_slide(name, k):
    n, t = silence(0.75)
    env = bump(t, 0.0, 0.62, 0.8)
    c = stick_slip(n, 70 + 90 * env, ((240, 1.0, 0.012), (520, 0.7, 0.008), (1150, 0.35, 0.005)), 720 + k)
    x = (0.30 * c / np.abs(c).max() + 0.55 * noise(n, 220, 2400) * np.interp(t, np.linspace(0, 0.75, 12), H.rng.uniform(0.6, 1, 12))) * env
    x += 0.35 * knock(n, 0.60, ((170, 0.6, 0.025), (410, 0.4, 0.015)), 0.4, 0.008)
    save(name, fade_out(room(x, 0.6, 0.12, 721)[:n], 0.1), 0.5)


@sound("drawer_shut")
def drawer_shut(name, _):
    n, t = silence(0.45)
    x = knock(n, 0.0, ((142, 1.0, 0.032), (296, 0.6, 0.020), (610, 0.3, 0.012)), 0.5, 0.008)
    save(name, fade_out(room(x, 0.6, 0.14, 723)[:n], 0.15), 0.55)


@sound("cupboard_creak", 3)
def cupboard_creak(name, k):
    n, t = silence(0.95)
    env = bump(t, 0.0, 0.85)
    f = (1.0, 1.15, 0.9)[k]
    c = stick_slip(n, 45 + 120 * env, ((520 * f, 1.0, 0.010), (980 * f, 0.8, 0.007), (1900 * f, 0.4, 0.004)), 730 + k)
    x = c / np.abs(c).max() * env * bump(t, 0.05 + 0.1 * k, 0.6, 0.7) + 0.06 * noise(n, 200, 1200) * env
    x += 0.4 * knock(n, 0.0, ((420, 0.4, 0.012), (1300, 0.3, 0.008)), 0.4, 0.005)
    save(name, fade_out(room(x, 0.8, 0.18, 731)[:n], 0.1), 0.45)


@sound("cupboard_shut")
def cupboard_shut(name, _):
    n, t = silence(0.5)
    x = knock(n, 0.0, ((116, 1.0, 0.040), (232, 0.7, 0.025), (505, 0.35, 0.014)), 0.5, 0.010)
    x += 0.35 * knock(n, 0.035, ((1500, 0.4, 0.010),), 0.4, 0.004)
    save(name, fade_out(room(x, 0.7, 0.16, 733)[:n], 0.15), 0.55)


@sound("lock_dial", 3)
def lock_dial(name, k):
    n, t = silence(0.10)
    f = H.rng.uniform(0.92, 1.08)
    x = knock(n, 0.001, ((2350 * f, 0.6, 0.006), (4100 * f, 0.4, 0.004), (760 * f, 0.3, 0.006)), 0.6, 0.0025)
    save(name, fade_out(x, 0.03), 0.35)


@sound("lock_wrong")
def lock_wrong(name, _):
    n, t = silence(0.5)
    x = np.zeros(n)
    for at, level in ((0.0, 1.0), (0.10, 0.7), (0.21, 0.35)):
        x += level * knock(n, at, ((640, 0.6, 0.020), (1510, 0.5, 0.016), (3150, 0.3, 0.010)), 0.6, 0.005)
    save(name, fade_out(room(x, 0.6, 0.12, 735)[:n], 0.15), 0.5)


@sound("lock_open")
def lock_open(name, _):
    n, t = silence(0.6)
    x = knock(n, 0.0, ((880, 0.8, 0.030), (2200, 0.5, 0.024), (3900, 0.25, 0.014)), 0.9, 0.005)
    x += 0.5 * knock(n, 0.07, ((540, 0.6, 0.030), (1750, 0.4, 0.020)), 0.5, 0.005)
    save(name, fade_out(room(x, 0.7, 0.16, 737)[:n], 0.2), 0.6)


@sound("lock_drop")
def lock_drop(name, _):
    n, t = silence(0.8)
    x = np.zeros(n)
    for at, level in ((0.0, 1.0), (0.13, 0.35), (0.20, 0.18), (0.25, 0.08)):
        x += level * knock(n, at, ((410, 0.6, 0.022), (1320, 0.6, 0.030), (2780, 0.4, 0.022), (4600, 0.2, 0.012)), 0.8, 0.004)
    save(name, fade_out(room(x, 1.0, 0.22, 739)[:n], 0.2), 0.7)


# ---- what he handles -------------------------------------------------------------------------

@sound("item_key", 2)
def item_key(name, k):
    n, t = silence(0.55)
    x = np.zeros(n)
    at = 0.0
    for level in (0.9, 0.5, 0.35, 0.2):
        f = H.rng.uniform(0.85, 1.2)
        x += level * knock(n, at, ((2650 * f, 0.6, 0.045), (4350 * f, 0.5, 0.030), (6900 * f, 0.25, 0.015)), 0.25, 0.002)
        at += H.rng.uniform(0.04, 0.09)
    save(name, fade_out(room(x, 0.5, 0.10, 741)[:n], 0.2), 0.32)


@sound("item_lift", 3)
def item_lift(name, k):
    n, t = silence(0.45)
    x = noise(n, 700, 5200) * (bump(t, 0.0, 0.22) + 0.5 * bump(t, 0.14 + 0.03 * k, 0.24)) * np.interp(t, np.linspace(0, 0.45, 30), H.rng.uniform(0.25, 1, 30))
    save(name, fade_out(x, 0.1), 0.18)


@sound("item_put", 2)
def item_put(name, k):
    n, t = silence(0.35)
    f = (1.0, 1.13)[k]
    x = knock(n, 0.0, ((210 * f, 0.8, 0.020), (470 * f, 0.4, 0.012)), 0.4, 0.006)
    x += 0.10 * noise(n, 900, 4500) * bump(t, 0.0, 0.18)
    save(name, fade_out(x, 0.1), 0.35)


@sound("lantern_light")
def lantern_light(name, _):
    n, t = silence(1.3)
    # The head dragged over the box, the flare, and the wick taking.
    x = 0.7 * noise(n, 2200, 9000) * bump(t, 0.0, 0.17, 0.6) * np.interp(t, np.linspace(0, 0.2, 40), H.rng.uniform(0.3, 1, 40))
    flare = np.where(t > 0.14, np.minimum((t - 0.14) / 0.03, 1) * np.exp(-np.clip(t - 0.14, 0, None) / 0.22), 0)
    x += (0.8 * noise(n, 500, 6000) + 0.5 * noise(n, 90, 500)) * flare
    x += 0.10 * noise(n, 100, 700) * bump(t, 0.45, 0.8)
    save(name, fade_out(x, 0.3), 0.45)


@sound("lantern_out")
def lantern_out(name, _):
    n, t = silence(0.6)
    x = noise(n, 250, 2600) * np.minimum(t / 0.05, 1) * np.exp(-t / 0.11) + 0.4 * noise(n, 70, 260) * bump(t, 0.05, 0.25)
    save(name, fade_out(x, 0.2), 0.35)


@sound("lantern_lift")
def lantern_lift(name, _):
    n, t = silence(0.9)
    x = np.zeros(n)
    for at, level in ((0.0, 0.6), (0.11, 1.0), (0.30, 0.4), (0.47, 0.22)):
        f = H.rng.uniform(0.92, 1.1)
        x += level * knock(n, at, ((930 * f, 0.5, 0.050), (1870 * f, 0.5, 0.040), (3420 * f, 0.3, 0.020)), 0.3, 0.004)
    save(name, fade_out(room(x, 0.6, 0.12, 743)[:n], 0.3), 0.4)


# ---- a child, laughing ---------------------------------------------------------------------------
# Two of the horror moments' (AHorrorDirectorActor::TickLaughs). Recorded: a voice built from harmonics
# sounded "strange" (the user, 12-23). Both from freesound.org, CC0 (Art/CREDITS.md); the .wav beside
# each .mp3 is the same thing decoded, since nothing here reads mp3.

LAUGH_TAKES = os.path.join(os.path.dirname(OUT), "Reference", "freesound_laughs")


def laugh_take(file, start, end, low, high):
    rate, x = wavfile.read(os.path.join(LAUGH_TAKES, file))
    assert rate == RATE
    x = x[int(start * RATE):int(end * RATE)] / 32768
    x = sosfilt(butter(2, [low, high], "band", fs=RATE, output="sos"), x)
    n = int(0.01 * RATE)
    x[:n] *= np.linspace(0, 1, n)
    x = fade_out(x, 0.15)
    # The loudest of it held down a little, so that the rest is heard.
    return np.tanh(1.6 * x / np.abs(x).max())


@sound("horror_laugh_far")
def laugh_far(name, _):
    """From the corridor upstairs, down the length of the house."""
    # The first burst of it only: all four seconds were far too long (the user, 12-23).
    x = laugh_take("childs_laugh.wav", 1.97, 3.58, 220, 3400)
    save(name, fade_out(room(x, 1.6, 0.55, 801), 0.5), 0.75)


@sound("horror_laugh_near")
def laugh_near(name, _):
    """At his shoulder: a breath and a giggle. The recording's second one only (the user, 12-23)."""
    x = laugh_take("little_girl_giggle.wav", 3.74, 5.05, 180, 14000)
    save(name, fade_out(room(x, 0.7, 0.10, 803), 0.4), 0.6)


@sound("horror_scream")
def scream(name, _):
    """Eleanor behind him in the darkroom (the user, 12-29): the opening film's scream, so that it is the same
    voice, but right in his face, without the glass and the rain. It goes with the lights: what is left in the
    dark is the brick room."""
    rate, x = wavfile.read(os.path.join(os.path.dirname(OUT), "Reference", "freesound_voices", "261419.wav"))
    x = x.astype(float)
    x = resample_poly(x.mean(axis=1) if x.ndim > 1 else x, RATE, rate)
    e = np.sqrt(np.convolve(x ** 2, np.ones(RATE // 20) / (RATE // 20), "same"))
    # In at full voice: a scream that swells is one he hears coming.
    start = int(np.argmax(e > 0.55 * e.max()))
    x = band(x[start:start + int(1.05 * RATE)], 220, 12000)
    x[:int(0.004 * RATE)] *= np.linspace(0, 1, int(0.004 * RATE))
    x = fade_out(x, 0.09)
    save(name, fade_out(room(np.tanh(2.2 * x / np.abs(x).max()), 0.9, 0.16, 805), 0.4), 0.95)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    wanted = set(sys.argv[1:])
    for bake, (make, index) in BAKES.items():
        if not wanted or bake in wanted:
            H.rng = np.random.default_rng(zlib.crc32(bake.encode()))
            make(bake, index)
