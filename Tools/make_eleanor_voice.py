"""
The finale's lines, Eleanor's "What have you done?", Lily's "Daddy" and the detective's two, spoken by Chatterbox (MIT) on this machine;
nothing is sent anywhere. Like the opening's voices (make_opening_voices.py) she starts from a made voice,
no real person's: the opening's two references, raised to a woman's pitch and throat, and to a child's.

    %LOCALAPPDATA%/Programs/chatterbox/venv/Scripts/python Tools/make_eleanor_voice.py refs
    ...                                                    takes     every reading of READINGS, a few of each
    ...                                                    audition  Saved/Eleanor/<number>.wav, as in the scene
    ...                                                    his       the detective, in the same way
    ...                                                    daddy     Saved/Lily/<number>.wav, the same for Lily

USER-CHOSEN (12-26): 3_0, the shout, exactly as audition made it; kept as Art/Source/Audio/Finale/eleanor.wav.
Its first word comes 0.9 s in, after the room has swelled up to it.

Files: Art/Source/Audio/Finale/refs, Art/Source/Audio/Finale/takes/<number>_<seed>.wav.
"""
import os
import sys
import time

import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AUDIO = os.path.join(ROOT, "Art", "Source", "Audio")
REFS = os.path.join(AUDIO, "Finale", "refs")
TAKES = os.path.join(AUDIO, "Finale", "takes")
OUT = os.path.join(ROOT, "Saved", "Eleanor")
MODEL = os.path.join(os.environ["LOCALAPPDATA"], "Programs", "chatterbox", "model")

# From which of the opening's voices, how much higher the pitch, how much shorter the throat.
REFERENCES = {"warm": ("he", 1.85, 1.17), "clear": ("office", 1.52, 1.16),
              "child": ("office", 2.15, 1.34)}
# Which reference, how much feeling, how closely it is held to the text (lower: slower), the words as given.
READINGS = {
    1: ("warm", 0.5, 0.4, "What have you done?"),
    2: ("warm", 0.9, 0.3, "What... have you done?"),
    3: ("warm", 1.4, 0.3, "WHAT HAVE YOU DONE?!"),
    4: ("clear", 0.5, 0.4, "What have you done?"),
    5: ("clear", 0.9, 0.3, "What... have you done?"),
    6: ("clear", 1.4, 0.3, "WHAT HAVE YOU DONE?!"),
    # Lily, frightened. Twice over: a single word on its own comes out with syllables of the model's own.
    13: ("child", 1.0, 0.3, "Daddy... Daddy?"),
    15: ("child", 1.4, 0.35, "Daddy...? Daddy?!"),
    16: ("child", 0.7, 0.5, "Daddy. Daddy?"),
    # The detective, in the opening's own voice (He 4): in front of the body, and in front of the mirror.
    21: ("he", 0.85, 0.3, "This can't be... This... this..."),
    22: ("he", 1.2, 0.3, "This... can't be. This... this..."),
    23: ("he", 0.85, 0.3, "Me? ... Me?"),
    24: ("he", 1.3, 0.3, "...Me?! ... Me?!"),
    # Again (the user, 12-27: the voice itself is a robot's; and it is to be quiet, in disbelief). The opening's references
    # are a machine's reading themselves, so these start from the model's own voice, which was a man's recording.
    # "Me?" is cut out of a question, where it is said as one.
    51: (None, 0.35, 0.3, "This can't be... This... this..."),
    52: (None, 0.5, 0.3, "No... this can't be. This... this..."),
    53: (None, 0.6, 0.2, "This... can't be... this... this..."),
    61: (None, 0.4, 0.3, "Is that... me?"),
    62: (None, 0.6, 0.3, "Wait... that's me?"),
}
SEEDS = 1
SEEDS_OF = {21: 2, 22: 2, 23: 2, 24: 2, 51: 3, 52: 2, 53: 2, 61: 3, 62: 2}


def refs():
    import librosa
    os.makedirs(REFS, exist_ok=True)
    for name, (source, pitch, throat) in REFERENCES.items():
        if os.path.exists(os.path.join(REFS, name + ".wav")):
            continue
        y, rate = librosa.load(os.path.join(AUDIO, "Opening", "refs", source + ".wav"), sr=24000)
        up = librosa.effects.pitch_shift(y, sr=rate, n_steps=12 * np.log2(pitch), bins_per_octave=12)
        # Raising the pitch has raised the throat with it, as far: the envelope is put back to where a woman's is.
        size, hop = 1024, 256
        a = librosa.stft(y, n_fft=size, hop_length=hop)
        b = librosa.stft(up, n_fft=size, hop_length=hop)

        def envelope(s):
            c = np.fft.irfft(np.log(np.abs(s) + 1e-5), axis=0)
            c[28:-27] = 0.0
            return np.fft.rfft(c, axis=0).real

        bins = np.arange(a.shape[0])
        want, have = envelope(a), envelope(b)
        want = np.stack([np.interp(bins / throat, bins, col) for col in want.T], 1)
        n = min(a.shape[1], b.shape[1])
        out = librosa.istft(b[:, :n] * np.exp(np.clip(want[:, :n] - have[:, :n], -4, 2.5)), hop_length=hop)
        out = sosfilt(butter(2, 120, "high", fs=rate, output="sos"), out)
        wavfile.write(os.path.join(REFS, name + ".wav"), rate, (out / np.abs(out).max() * 28000).astype(np.int16))
        f0, voiced, _ = librosa.pyin(out.astype(np.float32), fmin=80, fmax=700, sr=rate)
        print(name, "pitch", np.round(np.nanpercentile(f0[voiced], [10, 50, 90])))


def takes(*numbers):
    import torch
    from chatterbox.tts import ChatterboxTTS
    torch.set_num_threads(4)
    start = time.time()
    model = ChatterboxTTS.from_local(MODEL, "cpu")
    own = model.conds
    print("loaded in {:.0f} s".format(time.time() - start), flush=True)
    os.makedirs(TAKES, exist_ok=True)
    for number in map(int, numbers or READINGS):
        reference, feeling, hold, words = READINGS[number]
        home = os.path.join(AUDIO, "Opening", "refs") if reference == "he" else REFS
        model.conds = own
        if reference:
            model.prepare_conditionals(os.path.join(home, reference + ".wav"), exaggeration=feeling)
        for seed in range(SEEDS_OF.get(number, SEEDS)):
            path = os.path.join(TAKES, "{}_{}.wav".format(number, seed))
            if os.path.exists(path):
                continue
            start = time.time()
            torch.manual_seed(330 + seed)
            x = model.generate(words, exaggeration=feeling, cfg_weight=hold).squeeze().numpy()
            loud = np.nonzero(np.abs(x) > 0.02 * np.abs(x).max())[0]
            x = x[max(0, loud[0] - model.sr // 50): loud[-1] + model.sr // 8]
            wavfile.write(path, model.sr, (x / np.abs(x).max() * 30000).astype(np.int16))
            print("{}_{}: {:.2f} s, made in {:.0f}".format(number, seed, len(x) / model.sr, time.time() - start), flush=True)


def in_the_fog(x, rate, seed=3, voice=0.14, air=0.040, wet=0.42, long=0.9):
    """Her voice as it is heard in the finale: close, a whisper of itself under it, and a long dark room that
    begins to answer before she speaks. Stereo, and how long before the first word it starts."""
    import librosa
    x = sosfilt(butter(2, 140, "high", fs=rate, output="sos"), x.astype(np.float64))
    x = x / np.sqrt((x[np.abs(x) > 0.05 * np.abs(x).max()] ** 2).mean()) * voice
    rng = np.random.default_rng(seed)
    # The whisper: the shape of her words with breath in place of the voice.
    mag = np.abs(librosa.stft(x.astype(np.float32), n_fft=512, hop_length=128))
    c = np.fft.irfft(np.log(mag + 1e-6), axis=0)
    c[22:-21] = 0.0
    shape = np.exp(np.fft.rfft(c, axis=0).real)
    breath = librosa.stft(rng.standard_normal(len(x)).astype(np.float32), n_fft=512, hop_length=128)
    n = min(breath.shape[1], shape.shape[1])
    whisper = librosa.istft(breath[:, :n] * shape[:, :n], hop_length=128, length=len(x)).astype(np.float64)
    whisper = sosfilt(butter(2, 900, "high", fs=rate, output="sos"), whisper)
    whisper *= air / np.sqrt((whisper ** 2).mean() + 1e-12)
    lead, tail = int(0.9 * rate), int(3.2 * rate)
    out = np.zeros((lead + len(x) + tail, 2))
    out[lead:lead + len(x)] += (np.tanh(1.3 * x) / 1.3)[:, None]
    for side, late in ((0, 0.011), (1, 0.019)):
        i = lead + int(late * rate)
        out[i:i + len(x), side] += whisper

    def room(long, high, k):
        r = rng.standard_normal(int(long * 3 * rate)) * np.exp(-np.arange(int(long * 3 * rate)) / (long * rate))
        r = sosfilt(butter(1, [180, high], "band", fs=rate, output="sos"), r)
        return r / np.sqrt((r ** 2).sum())

    size = 1 << int(np.ceil(np.log2(len(x) + 4 * rate)))
    for side in (0, 1):
        after = np.fft.irfft(np.fft.rfft(x + whisper, size) * np.fft.rfft(room(long, 2600, side), size), size)
        n = min(size, len(out) - lead)
        out[lead:lead + n, side] += wet * after[:n]
        # The room backwards, from the first word alone: it swells up to it and stops.
        word = x[:int(0.35 * rate)][::-1]
        before = np.fft.irfft(np.fft.rfft(word, size) * np.fft.rfft(room(0.35, 3200, side), size), size)[:lead + len(word)][::-1]
        ramp = np.interp(np.arange(len(before)), (0, 0.5 * lead, lead, len(before)), (0, 0.5, 1, 0))
        out[:len(before), side] += 0.5 * before * ramp
    n = int(1.0 * rate)
    out[-n:] *= np.linspace(1, 0, n)[:, None] ** 2
    return out * min(1.0, 0.92 / np.abs(out).max()), lead / rate


def audition(*chosen):
    """chosen: the takes to be heard, as <number>_<seed>; all of them without."""
    os.makedirs(OUT, exist_ok=True)
    chosen = chosen or sorted(f[:-4] for f in os.listdir(TAKES) if f.endswith(".wav"))
    for number, name in enumerate(chosen, 1):
        rate, x = wavfile.read(os.path.join(TAKES, name + ".wav"))
        y, _ = in_the_fog(x / 32768.0, rate)
        wavfile.write(os.path.join(OUT, "{}.wav".format(number)), rate, (y * 32767).astype(np.int16))
        print(number, name, round(len(y) / rate, 2), "s")


# USER-CHOSEN (12-26): 1, kept as Art/Source/Audio/Finale/lily.wav.
# Lily's word, cut out of the takes: which take, from and to in seconds, whether her voice shakes.
DADDY = {1: ("13_0", 0.91, 1.55, False), 2: ("15_0", 0.82, 1.43, False), 3: ("16_0", 1.47, 2.08, False),
         4: ("15_0", 0.82, 1.43, True), 5: ("15_0", 0.0, 1.43, False)}


def shaking(x, rate):
    """A frightened voice: its pitch and its strength tremble, more towards the end of the word."""
    t = np.arange(len(x)) / rate
    grows = np.clip(t / t[-1] * 1.4, 0.2, 1.0)
    beat = 2 * np.pi * (7.0 * t + 0.6 * t ** 2)
    late = 0.0009 * grows * np.sin(beat) * rate
    return np.interp(np.arange(len(x)) - late, np.arange(len(x)), x) * (1 - 0.30 * grows * (0.5 + 0.5 * np.sin(beat + 0.8)))


def drawn_out(x, rate, times):
    """Slower by so much with the pitch as it was: short pieces of the voice itself, each put where it fits (WSOLA)."""
    size, hop, reach = int(0.040 * rate), int(0.020 * rate), int(0.008 * rate)
    x = np.pad(np.asarray(x, np.float64), (reach, size + hop + 2 * reach))
    count = int((len(x) - size - hop - 2 * reach) * times / hop)
    out, weight, window = np.zeros(count * hop + size), np.zeros(count * hop + size), np.hanning(size)
    at = reach
    for k in range(count):
        if k:
            want, near = x[at + hop:at + hop + size], int(k * hop / times) + reach
            tries = range(max(0, near - reach), min(len(x) - size - hop, near + reach), 4)
            at = max(tries, key=lambda i: np.dot(want, x[i:i + size]) / (np.linalg.norm(x[i:i + size]) + 1e-3))
        out[k * hop:k * hop + size] += x[at:at + size] * window
        weight[k * hop:k * hop + size] += window
    return out / np.maximum(weight, 0.1)


# The detective in the finale (the user, 12-27: very quiet, and with the same whispers and drawings-out as theirs).
# USER-CHOSEN: "This can't be... this" of take 21_0 as it is ("perfect"). The model then said "this" twice more, faster:
# after a longer silence there is only the last of them, slower and nearly all breath. "one" leaves that out as well.
# Piece by piece: take, from, to, when; how much slower; the voice, the whisper, the room's own long "uuuo" of it.
FIRST = ("21_0", 0.0, 1.73, 0.0, 1.05, 0.080, 0.0672, 0.045)
HIS = {"line": (FIRST, ("21_0", 2.72, 3.46, 2.55, 1.30, 0.027, 0.046, 0.034)),
       "one": (FIRST,),
       "me": (("23_1", 1.42, 1.98, 0.0, 1.0, 0.080, 0.060, 0.045),)}


def his():
    """Art/Source/Audio/Finale/he_line.wav, he_one.wav and he_me.wav; the first word is 0.9 s in, like theirs."""
    for what, pieces in HIS.items():
        whole = np.zeros((0, 2))
        for name, start, stop, at, slower, voice, air, drag in pieces:
            rng = np.random.default_rng(11)
            rate, x = wavfile.read(os.path.join(TAKES, name + ".wav"))
            x = x[int(start * rate):int(stop * rate)] / 32768.0
            a, b = int(0.01 * rate), int(0.05 * rate)
            x[:a] *= np.linspace(0, 1, a)
            x[-b:] *= np.linspace(1, 0, b)
            x = drawn_out(x, rate, slower)
            y, lead = in_the_fog(x, rate, 3, voice, air, 0.55, 1.2)
            # What the room makes of him: no attack in it, and a fourth down as well, swelling under the words.
            for side in (0, 1):
                for drop, level in ((1.0, 1.0), (0.75, 0.7)):
                    low = np.interp(np.arange(0, len(x) - 1, drop), np.arange(len(x)), x)
                    rise, fall = int(0.5 * rate), int(1.8 * rate)
                    shape = np.concatenate((np.sin(np.linspace(0, np.pi / 2, rise)) ** 2, np.exp(-np.linspace(0, 5, fall))))
                    cloud = sosfilt(butter(1, [170, 2200], "band", fs=rate, output="sos"), rng.standard_normal(len(shape))) * shape
                    size = 1 << int(np.ceil(np.log2(len(low) + len(cloud))))
                    long = np.fft.irfft(np.fft.rfft(low, size) * np.fft.rfft(cloud, size), size)[:len(low) + len(cloud)]
                    long *= level * drag / np.sqrt((long ** 2).mean())
                    i = int((lead - 0.3) * rate)
                    n = min(len(long), len(y) - i)
                    y[i:i + n, side] += long[:n]
            y[-rate // 2:] *= np.linspace(1, 0, rate // 2)[:, None]
            i = int(at * rate)
            whole = np.pad(whole, ((0, max(0, i + len(y) - len(whole))), (0, 0)))
            whole[i:i + len(y)] += y
        whole *= min(1.0, 0.92 / np.abs(whole).max())
        wavfile.write(os.path.join(AUDIO, "Finale", "he_{}.wav".format(what)), rate, (whole * 32767).astype(np.int16))
        print(what, round(len(whole) / rate, 2), "s")


def daddy():
    out = os.path.join(ROOT, "Saved", "Lily")
    os.makedirs(out, exist_ok=True)
    for number, (name, start, stop, shakes) in DADDY.items():
        rate, x = wavfile.read(os.path.join(TAKES, name + ".wav"))
        x = x[int(start * rate):int(stop * rate)] / 32768.0
        a, b = int(0.01 * rate), int(0.05 * rate)
        x[:a] *= np.linspace(0, 1, a)
        x[-b:] *= np.linspace(1, 0, b)
        y, _ = in_the_fog(shaking(x, rate) if shakes else x, rate)
        wavfile.write(os.path.join(out, "{}.wav".format(number)), rate, (y * 32767).astype(np.int16))
        print(number, name, round(len(y) / rate, 2), "s")


if __name__ == "__main__":
    {"refs": refs, "takes": takes, "audition": audition, "daddy": daddy, "his": his}[sys.argv[1]](*sys.argv[2:])
