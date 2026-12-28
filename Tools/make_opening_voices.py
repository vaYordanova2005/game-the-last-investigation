"""
NOT IN THE FILM ANY MORE (12-28): its call is the user's own recording (make_opening_sound.CALL).

The opening scene's four lines, spoken by Chatterbox (MIT) on this machine; nothing is sent anywhere.
It takes the timbre of a voice from ten seconds of it, and those are Kokoro's (Apache 2.0): no real
person's voice is copied. Kokoro reading the lines itself was turned down by the user (12-25).

    %LOCALAPPDATA%/Programs/kokoro/venv/Scripts/python     Tools/make_opening_voices.py refs
    %LOCALAPPDATA%/Programs/chatterbox/venv/Scripts/python Tools/make_opening_voices.py takes
    ...                                                                              audition

refs      Art/Source/Audio/Opening/refs/<who>.wav, the voices to start from
          (made; Kokoro is no longer on this machine, and only making other ones needs it again)
takes     every reading of CAST: Art/Source/Audio/Opening/takes/<who>_<number>_<line>.wav; those
          that are there are left as they are
audition  the takes one after another over the car, as they will be heard in the film:
          Saved/OpeningFilm/voices_<who>.wav, and voices_<who>.json (when each number starts)

The voice that is chosen is copied to Art/Source/Audio/Opening/voice_1.wav ... voice_4.wav, where
make_opening_sound.py finds it.
"""
import json
import os
import sys
import time

import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_opening_sound as Sound  # noqa: E402

PROGRAMS = os.path.join(os.environ["LOCALAPPDATA"], "Programs")
TAKES = os.path.join(Sound.VOICES, "takes")
REFS = os.path.join(Sound.VOICES, "refs")

# The voices to start from: blends of Kokoro's, the two the user minded least.
REFERENCES = {
    "he": ({"bm_george": 0.5, "am_onyx": 0.5}, "en-gb"),
    "office": ({"am_fenrir": 1.0}, "en-us"),
}
SAMPLE = ("I drove out there twice last month. Nobody answered the door, but there was a light on upstairs. "
          "I waited in the car for an hour, and then it went out.")
# Whose timbre (None: the voice Chatterbox comes with), how much feeling, how closely it is held to
# the text (lower: slower). The numbers are what the user hears.
CAST = {
    "He": ((None, 0.5, 0.5), (None, 0.8, 0.3), ("he", 0.5, 0.5), ("he", 0.85, 0.3)),
    "Office": (("office", 0.5, 0.5), ("office", 0.8, 0.3), (None, 0.6, 0.4)),
}
# USER-CHOSEN (12-25): He 4, Office 3.
# How long a line can honestly take, in seconds: outside it there are breaths and noises tacked on, or words missing.
LONG = {1: (0.7, 2.2), 2: (1.4, 3.6), 3: (2.0, 4.6), 4: (0.9, 2.8)}


def path_of(who, number, line):
    return os.path.join(TAKES, "{}_{}_{}.wav".format(who.lower(), number, line))


def refs():
    from kokoro_onnx import Kokoro
    home = os.path.join(PROGRAMS, "kokoro")
    kokoro = Kokoro(os.path.join(home, "kokoro-v1.0.onnx"), os.path.join(home, "voices-v1.0.bin"))
    os.makedirs(REFS, exist_ok=True)
    for name, (blend, lang) in REFERENCES.items():
        style = sum(kokoro.get_voice_style(v) * share for v, share in blend.items()).astype(np.float32)
        x, rate = kokoro.create(SAMPLE, voice=style, speed=0.95, lang=lang)
        wavfile.write(os.path.join(REFS, name + ".wav"), rate, (x / np.abs(x).max() * 28000).astype(np.int16))


def takes(only=None):
    import torch
    from chatterbox.tts import ChatterboxTTS
    start = time.time()
    torch.set_num_threads(4)
    model = ChatterboxTTS.from_local(os.path.join(PROGRAMS, "chatterbox", "model"), "cpu")
    own = model.conds
    print("loaded in {:.0f} s".format(time.time() - start), flush=True)
    os.makedirs(TAKES, exist_ok=True)
    for who, readings in CAST.items():
        for number, (reference, feeling, hold) in enumerate(readings, 1):
            ready = False
            for line, (_, _, speaker, words) in enumerate(Sound.LINES, 1):
                path = path_of(who, number, line)
                if speaker != who or os.path.exists(path):
                    continue
                if only and only != "{}_{}_{}".format(who.lower(), number, line):
                    continue
                if not ready:
                    model.conds = own
                    if reference:
                        model.prepare_conditionals(os.path.join(REFS, reference + ".wav"), exaggeration=feeling)
                    ready = True
                best = None
                for seed in range(3):
                    start = time.time()
                    torch.manual_seed(1110 + seed)
                    x = model.generate(words, exaggeration=feeling, cfg_weight=hold).squeeze().numpy()
                    loud = np.nonzero(np.abs(x) > 0.02 * np.abs(x).max())[0]
                    x = x[max(0, loud[0] - model.sr // 50): loud[-1] + model.sr // 10]
                    seconds = len(x) / model.sr
                    print("{} {} line {} seed {}: {:.2f} s, made in {:.0f}".format(who, number, line, seed, seconds, time.time() - start), flush=True)
                    off = max(LONG[line][0] - seconds, seconds - LONG[line][1], 0.0)
                    if best is None or off < best[0]:
                        best = (off, x)
                    if off == 0.0:
                        break
                wavfile.write(path, model.sr, (best[1] / np.abs(best[1]).max() * 30000).astype(np.int16))


def audition():
    # The car alone: the drive between the coming up out of the black and the first word.
    rate, film = wavfile.read(os.path.join(Sound.OUT, "opening.wav"))
    film = film.astype(float) / 32767
    bed = film[int(16.0 * rate): int(22.6 * rate)]
    fade = np.linspace(0, 1, rate // 2)[:, None]
    for who, voices in CAST.items():
        voice, starts, at = np.zeros(0), [], 0.8
        for number in range(1, len(voices) + 1):
            starts.append(round(at - 0.4, 2))
            for line, (_, _, speaker, _) in enumerate(Sound.LINES, 1):
                if speaker != who:
                    continue
                r, x = wavfile.read(path_of(who, number, line))
                x = Sound.heard(resample_poly(x.astype(float), rate, r), who, rate)
                end = int(at * rate) + len(x)
                voice = np.pad(voice, (0, max(0, end - len(voice))))
                voice[end - len(x): end] += x
                at = end / rate + 0.8
            at += 0.9
        n = len(voice) + rate
        ground = bed.copy()
        while len(ground) < n:
            ground[-len(fade):] = ground[-len(fade):] * (1 - fade) + bed[:len(fade)] * fade
            ground = np.concatenate((ground, bed[len(fade):]))
        mix = np.tanh(ground[:n] + np.pad(voice, (0, n - len(voice)))[:, None])
        name = os.path.join(Sound.OUT, "voices_" + who.lower())
        wavfile.write(name + ".wav", rate, (mix * 32767).astype(np.int16))
        with open(name + ".json", "w") as f:
            json.dump({"starts": starts, "seconds": n / rate}, f)
        print(who, starts, round(n / rate, 1), "s")


if __name__ == "__main__":
    {"refs": refs, "takes": takes, "audition": audition}[sys.argv[1]](*sys.argv[2:])
