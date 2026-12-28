"""
The trailer's sound: Saved/trailer.wav, laid in by Tools/make_trailer_film.py.

    python Tools/make_trailer_sound.py       (numpy + scipy)

Her script's own words on it: rain and a thunder in the black; the brakes, a blow and silence but for the piano; only the house's
sounds through the rooms; whispers in the fast cuts; the flame dies and there is ABSOLUTE silence; under the title
nothing but a far thunder. Under it all, from the wreck on, the ground of the finale (USER, 12-27; approved as it
is in Art/Source/Audio/Finale/bed.wav: only cut and levelled here). No music but the piano before the house and Lily's
music box. Everything is the game's own
(Tools/make_house_sounds.py, make_horror_sounds.py) or CC0 (Art/Source/Audio/Trailer/LICENSES.md, Art/CREDITS.md).
Every time comes from make_trailer_film.CUT and from the moment in Tools/trailer_shots.txt.
"""
import os

import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly

from make_finale_sound import GAME, RATE, ROOT, SAVED, TAKES, band, ends, in_room, load, loud, mono
from make_trailer_film import BRAKES, CUT, FPS, TITLE_WHOLE, times

SOUNDS = os.path.join(ROOT, "Art", "Source", "Audio", "Trailer")
OUT = os.path.join(SAVED, "trailer.wav")
# Where the blow is in the opening scene's own sound (make_opening_sound.IMPACT).
BLOW = 24.68
# USER (12-28): under the piano everything else steps back; not her scream and not the blow.
UNDER_PIANO = 0.58
# Where in the piano's piece the trailer begins.
PIANO = 72.2


def main():
    cut, total = times()
    length = total / FPS
    out = np.zeros((int(length * RATE), 2))
    at = {}
    for i, (name, first, n, start, how) in enumerate(cut):
        key = name or "black%d" % i
        at[key if key not in at else key + "_again"] = first / FPS
    blacks = [first / FPS for name, first, *_ in cut if not name]
    # The film's start; the brakes and the blow; the wreck; the house; the rooms; the flame; the hanged one; two between the
    # strikes on the stairs; after the last of them; the end.
    _, brakes, after_wreck, after_house, before_fast, dark, after_hanged, _, _, last_dark, _ = blacks
    silence = brakes + BRAKES

    def lay(x, when, level=1.0, pan=0.0):
        i = int(when * RATE)
        if i < 0:
            x, i = x[-i:], 0
        x = x[:max(0, len(out) - i)]
        both = x if x.ndim > 1 else np.stack([x * (1 - max(pan, 0) * 0.6), x * (1 + min(pan, 0) * 0.6)], 1)
        out[i:i + len(x)] += level * both

    def game(name):
        return load(GAME, name + ".wav")

    def take(name):
        folder = os.path.join(SOUNDS, os.path.dirname(name))
        return load(folder, next(f for f in sorted(os.listdir(folder)) if f.startswith(os.path.basename(name)) and f.endswith(".wav")))

    def part(x, start, seconds, up=0.01, down=0.2, peak=1.0):
        return loud(ends(x[int(start * RATE):int((start + seconds) * RATE)], min(up, seconds / 2), min(down, seconds / 2)), peak)

    def bed(x, start, stop, level, up=0.5, down=0.5):
        """A sound looped from start to stop, all of it at one level (its loudness, not its peak)."""
        n = int((stop - start) * RATE)
        x = np.tile(x, (n // len(x) + 1,) + (1,) * (x.ndim - 1))[:n]
        lay(ends(x * level / (np.sqrt((x ** 2).mean()) + 1e-9), up, down), start)

    def swell(x, start, stop, low, high, down=0.02):
        n = int((stop - start) * RATE)
        x = np.tile(x, (n // len(x) + 1,) + (1,) * (x.ndim - 1))[:n]
        x = x / (np.sqrt((x ** 2).mean()) + 1e-9)
        curve = low * (high / low) ** (np.linspace(0, 1, n) ** 1.3)
        lay(ends((x.T * curve).T, 0.3, down), start)

    rain, wind = game("house_rain"), game("house_wind")
    thunder = load(TAKES, "freesound_thunder", "574412.wav")
    crack_at = int(2.3 * RATE) + int(np.argmax(np.abs(mono(thunder)[int(2.3 * RATE):int(3.2 * RATE)]) > 0.3))

    def crack(when, level, seconds=5.0, high=None):
        x = ends(thunder[crack_at - int(0.01 * RATE):crack_at + int(seconds * RATE)], 0.004, seconds * 0.7)
        lay(loud(band(x, 0, high), 1.0) if high else loud(x, 1.0), when, level)

    # ---- The black, and the wheel.
    hiss = np.random.default_rng(3).normal(0, 1, (int(8 * RATE), 2))
    bed(rain, 0.0, silence, 0.060, 1.0, 0.004)
    bed(band(wind, 0, 900), 0.0, silence, 0.022, 1.2, 0.004)
    crack(0.75, 0.60, 5.0)
    # Water off a tyre is noise that comes and goes; the road under it grows to the blow.
    wash = band(hiss, 500, 5200)
    wash = (wash.T * np.interp(np.arange(len(wash)) / RATE, np.arange(0, 9, 0.11), np.random.default_rng(5).uniform(0.6, 1.0, 82))).T
    bed(wash, at["wheel"], silence, 0.055, 0.05, 0.004)
    n = int((silence - at["wheel"]) * RATE)
    road = band(hiss[:n], 110, 1600)
    lay(ends((road.T * np.linspace(0.028, 0.075, n) / np.sqrt((road ** 2).mean())).T, 0.05, 0.004), at["wheel"])
    swell(take("drones/tension_rising")[int(150 * RATE):int(160 * RATE)], at["wheel"], silence, 0.008, 0.095, 0.004)
    out[:int(silence * RATE)] *= UNDER_PIANO
    # The brakes (USER, 12-28), as the picture is cut to black: the tyres bite and squeal louder and louder, she
    # screams over them (the opening scene's own scream), and the blow cuts them both off.
    n = int(BRAKES * RATE)
    squeal = loud(band(mono(take("car/tire_squeal"))[int(5.6 * RATE):][:n], 350, 7500), 1.0)
    squeal = squeal * np.interp(np.arange(n) / RATE, (0, 0.10, 0.55, 0.72, BRAKES), (0.0, 0.55, 1.0, 0.55, 0.75))
    lay(ends(squeal, 0.006, 0.004), silence - BRAKES, 0.44, 0.15)
    bite = loud(band(mono(take("car/tires_squeaking"))[int(0.04 * RATE):][:n], 350, 7500), 1.0)
    lay(ends(bite, 0.004, 0.35), silence - BRAKES, 0.24, -0.25)
    scream = band(mono(load(TAKES, "freesound_voices", "261419.wav")), 250, 6000)[:int(0.86 * RATE)]
    lay(in_room(loud(ends(scream, 0.01, 0.004), 1.0), 0.25, 0.10, 3500, 31)[:len(scream)], silence - len(scream) / RATE, 0.78, -0.15)
    # The blow, and not a sound of the road. Its first twentieth of a second is only the lead-in: that lies under the scream.
    lay(part(load(SAVED, "OpeningFilm", "opening.wav"), BLOW, 1.15, 0.002, 0.75), silence - 0.05, 0.95)
    out[int((silence + 1.15) * RATE):] = 0.0

    # ---- What is left of the car. The rain comes back, the steam, the tin as it cools.
    wreck = at["wreck"]
    bed(band(rain, 0, 5200), wreck, after_wreck + 0.05, 0.050, 1.4, 0.06)
    bed(band(hiss, 2200, 6500), wreck, after_wreck + 0.05, 0.007, 1.6, 0.06)
    tin = band(mono(load(TAKES, "freesound_finale", "411530.wav")), 160, 9000)
    for when, cutting, level, pan in ((1.15, 4.08, 0.10, -0.4), (2.35, 2.20, 0.07, 0.3), (3.25, 4.08, 0.06, -0.2)):
        lay(in_room(part(tin, cutting, 0.30, 0.004, 0.2), 0.3, 0.12, 4500, 7), wreck + when, level, pan)

    # The sirens of the lights behind it (USER, 12-28): far off through the rain, one rise and fall, and gone
    # in the black before the house.
    n = int((after_wreck + 0.72 - wreck - 0.25) * RATE)
    siren = band(take("car/sirens_distant")[int(6.0 * RATE):][:n], 350, 4200)
    lay(ends(siren * 0.050 / np.sqrt((siren ** 2).mean()), 0.7, 1.5), wreck + 0.25)

    # ---- The house, in one strike.
    bed(rain, at["house"], after_house, 0.075, 0.25, 0.10)
    bed(wind, at["house"], after_house, 0.030, 0.25, 0.10)
    crack(at["house"] + 0.38, 0.85, 4.0)

    span = np.arange(int(wreck * RATE), len(out)) / RATE
    out[int(wreck * RATE):] *= np.interp(span, (at["house"], at["house"] + 0.38, at["hall"] - 0.6), (UNDER_PIANO, 0.80, 1.0))[:, None]

    # ---- The piano (USER, 12-28: hers, from 1:12 of the piece, up to the house's lantern), from the first black and
    # through all of it: its low chord comes with the brakes, and after the blow there is nothing but it.
    stop = at["hall"] - 0.2
    piano = band(take("piano/slow_music"), 70, None)[int(PIANO * RATE):int((PIANO + stop) * RATE)]
    # The piece grows louder by itself: even before the blow and after it, a little lower over the wreck.
    before, after = (level / np.sqrt((piano[int(a * RATE):int(b * RATE)] ** 2).mean())
                     for level, a, b in ((0.160, 0.0, silence), (0.108, wreck, stop)))
    span = np.arange(len(piano)) / RATE
    lay(ends(piano * np.interp(span, (silence, wreck), (before, after))[:, None], 0.5, 1.9), 0.0)

    # ---- In it: the flame catches; the rain is out there now.
    bed(band(rain, 0, 900), at["hall"] - 0.6, dark - 0.4, 0.024, 0.8, 0.4)
    bed(band(wind, 0, 700), at["hall"] - 0.6, dark, 0.016, 0.8, 0.02)
    lay(loud(game("lantern_light"), 1.0), at["hall"] + 0.0, 0.32)
    breath = mono(take("people/scared_male"))
    lay(part(band(breath, 110, 7000), 12.0, 1.9, 0.2, 0.6), at["hall"] + 0.45, 0.15)

    # ---- The rooms: his steps, the boards, one small thing of each room's own.
    rng = np.random.default_rng(11)
    shots = ["hall", "library", "music", "wine", "darkroom", "kitchen"]
    for k, name in enumerate(shots):
        end = at[shots[k + 1]] if k + 1 < len(shots) else at["lily"]
        kind = "stone" if name in ("hall", "wine", "darkroom", "kitchen") else "wood"
        when, foot = at[name] + 0.14, 1
        while when < end - 0.25:
            step = mono(game("step_%s_%d" % (kind, 1 + (k + foot) % 6)))
            wide = name in ("hall", "wine")
            lay(in_room(loud(step, 1.0), 0.45 if wide else 0.2, 0.2 if wide else 0.08, 2600, foot), when, 0.11, 0.15 * (-1) ** foot)
            when += 0.62 + rng.uniform(-0.03, 0.03)
            foot += 1
    box = mono(game("horror_music_box"))
    lay(in_room(loud(mono(game("cupboard_creak_1")), 1.0), 0.4, 0.2, 2600, 22), at["library"] + 0.35, 0.12, -0.6)
    lay(in_room(loud(mono(game("cupboard_creak_2")), 1.0), 0.5, 0.3, 2400, 24), at["music"] + 0.4, 0.10, 0.5)
    # Her melody, from another room at first, and cut off in the middle of a note as she bends her head.
    lay(part(band(box, 250, 3000), 0.0, 0.9, 0.3, 0.02), at["lily"] - 0.9, 0.07)
    lay(part(box, 0.9, before_fast - at["lily"], 0.02, 0.006), at["lily"], 0.30)
    lay(part(band(breath, 110, 7000), 20.0, 0.9, 0.05, 0.4), at["lily"] + 0.8, 0.12)
    lay(in_room(loud(mono(game("lock_dial_1")), 1.0), 0.8, 0.4, 2600, 23), at["wine"] + 0.55, 0.06, 0.5)
    # The red lamp hums.
    t = np.arange(int((at["kitchen"] - at["darkroom"]) * RATE)) / RATE
    hum = sum(np.sin(2 * np.pi * f * t + f) / k for k, f in enumerate((100, 200, 300, 500, 700), 1))
    lay(ends(hum, 0.05, 0.05) * 0.016, at["darkroom"])
    lay(in_room(loud(mono(game("cupboard_creak_3")), 1.0), 0.3, 0.15, 3000, 25), at["kitchen"] + 0.35, 0.14, -0.4)
    for when, which, level in ((at["hall"] + 1.0, 1, 0.20), (at["library"] + 0.27, 3, 0.13), (at["music"] + 0.27, 2, 0.15)):
        lay(loud(game("thunder_far_%d" % which), 1.0), when, level)

    # ---- The ground of the finale, from the wreck to the flame, hardly there under the piano and closing in.
    ground = load(ROOT, "Art", "Source", "Audio", "Finale", "bed.wav")
    out_at = at["dying"] + 0.93 * 5.0
    under = ground[:int((out_at + 0.02 - wreck) * RATE)]
    under = under / np.sqrt((under[len(under) // 2:] ** 2).mean())
    marks = [0.0] + [x - wreck for x in (after_house, at["wine"], before_fast, at["dying"], at["dying"] + 2.0, out_at)]
    curve = np.interp(np.arange(len(under)) / RATE, marks, (0.016, 0.052, 0.072, 0.090, 0.120, 0.080, 0.030))
    lay(ends((under.T * curve).T, 1.0, 0.03), wreck)

    # ---- Fast: every one on its own frame.
    swell(take("drones/tension_rising")[int(200 * RATE):int(210 * RATE)], before_fast, at["dying"], 0.014, 0.10, 0.01)
    slam = game("horror_door_slam")
    lay(game("door_creak_2")[int(1.0 * RATE):int(1.45 * RATE)], at["slam"], 0.20)
    lay(slam, at["slam"] + 0.41, 0.85)
    lay(part(tin, 2.20, 0.4, 0.004, 0.2), at["picture"] + 0.02, 0.18)
    lay(part(mono(game("horror_book")), 1.08, 0.9, 0.003, 0.5), at["picture"] + 0.66, 0.60)
    lay(part(mono(take("crash_tv/two_car_crash")), 5.4, 0.5, 0.01, 0.35), at["picture"] + 0.67, 0.16)
    lay(slam, at["slam3"] + 0.35, 0.80, -0.3)
    lay(part(band(breath, 110, 7000), 20.0, 0.8, 0.03, 0.2), at["turn"], 0.34)
    lay(part(band(hiss[:, 0], 200, 1400), 0.0, 0.6, 0.25, 0.3), at["turn"] + 0.05, 0.12)
    lay(slam, at["slam2"] + 0.31, 0.85, 0.3)
    lay(part(band(breath, 110, 7000), 26.0, at["dying"] - at["run"], 0.05, 0.10), at["run"], 0.40)
    foot = 0
    for name, kind, end in (("run", "wood", at["slam2"]), ("run2", "stone", at["run3"]), ("run3", "stone", at["dying"])):
        when = at[name] + 0.06
        while when < end - 0.03:
            step = loud(mono(game("run_%s_%d" % (kind, 1 + foot % 6))), 1.0)
            lay(in_room(step, 0.35, 0.15, 2600, foot) if name == "run3" else step, when, 0.40, 0.2 * (-1) ** foot)
            when, foot = when + 0.27, foot + 1

    # ---- The flame goes, and everything with it.
    dying = at["dying"]
    lay(part(band(breath, 110, 7000), 24.0, out_at - dying - 0.2, 0.3, 0.5), dying + 0.10, 0.24)
    flame = band(np.random.default_rng(8).normal(0, 1, int(5 * RATE)), 60, 900)
    t = np.arange(len(flame)) / RATE
    flutter = np.clip(np.interp(t, np.arange(0, 5.2, 0.07), np.random.default_rng(9).uniform(-0.6, 1.0, 75)), 0, 1)
    lay(ends(flame * flutter * np.interp(t, (0, 4.4), (0.15, 1.0)), 0.3, 0.3) * 0.05, dying)
    lay(loud(game("lantern_out"), 1.0), out_at - 0.05, 0.40)
    out[int((out_at + 0.45) * RATE):] = 0.0

    # ---- The strike, and who hangs in it. The finale's ground is at its height now, and does not let go again.
    hanged, end = at["hanged"], last_dark
    late = ground[int(49.2 * RATE):int((49.2 + end - hanged) * RATE)]
    late = late / np.sqrt((late ** 2).mean())
    lay(ends((late.T * np.interp(np.arange(len(late)) / RATE, (0, end - hanged), (0.050, 0.150))).T, 0.6, 0.004), hanged)
    lay(ends(game("horror_thunder")[:int(2.4 * RATE)], 0.002, 1.5), hanged - 0.01, 0.95)
    lay(part(take("stings/horror_stinger"), 0.98, 1.6, 0.003, 1.2), hanged, 0.50)
    # ---- On the stairs, a strike at a time.
    for name, level, seconds in (("stairs0", 0.55, 1.2), ("stairs1", 0.75, 1.1), ("stairs2", 0.95, 1.0)):
        crack(at[name] + 0.0, level, seconds)
    lay(part(take("stings/impact_017"), 0.0, 1.0, 0.002, 0.6), at["stairs1"], 0.45)
    lay(part(take("stings/impact_001"), 0.25, 1.5, 0.002, 0.4), at["stairs2"], 0.75)
    lay(part(band(breath, 110, 7000), 20.0, 0.8, 0.05, 0.2), at["stairs0"] + 0.75, 0.22)
    out[int(end * RATE):] = 0.0

    # ---- The title: a far thunder, and nothing else.
    title = at["title"]
    lay(band(loud(game("thunder_far_2"), 1.0), 0, 500), title + 0.2, 0.16)
    lay(loud(game("thunder_far_1"), 1.0), title + TITLE_WHOLE + 0.35, 0.42)

    peak = np.abs(out).max()
    out = np.where(np.abs(out) > 0.8, np.sign(out) * (0.8 + 0.18 * np.tanh((np.abs(out) - 0.8) / 0.18)), out)
    n = int(0.6 * RATE)
    out[-n:] *= np.linspace(1, 0, n)[:, None]
    wavfile.write(OUT, RATE, (out * 32767).astype(np.int16))
    print("wrote", OUT, round(length, 2), "s, peak before the limit", round(float(peak), 2))
    heard = band(mono(out), 150, None)
    for a in range(0, int(length), 10):
        print("%2d s" % a, [int(round(20 * np.log10(np.sqrt((heard[int(s * RATE):int((s + 1) * RATE)] ** 2).mean()) + 1e-6))) for s in range(a, min(a + 10, int(length)))])


if __name__ == "__main__":
    main()
