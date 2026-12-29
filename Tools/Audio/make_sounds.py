"""Makes the app's sounds as WAV files in the wav folder beside this script.
Every sound is computed here, so nothing is sampled or downloaded and no licence applies.

python make_sounds.py                       all sounds (needs numpy)
python make_sounds.py ENG_Ship SFX_Sonar    only these
Then run import_sounds.py to bring the files into the Unreal project.

The cues and the music share the key of D major, because the app can play a cue over the music
and can play Success and Unlock together.
"""
import os
import sys
import wave

import numpy as np

RATE = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wav")
rng = np.random.default_rng(1934)

# Note frequencies in Hz.
N = {n: 440.0 * 2 ** ((m - 69) / 12) for n, m in {
    "D2": 38, "G2": 43, "A2": 45, "B2": 47, "D3": 50, "E3": 52, "Fs3": 54, "G3": 55, "A3": 57, "B3": 59,
    "Cs4": 61, "D4": 62, "E4": 64, "Fs4": 66, "G4": 67, "A4": 69, "B4": 71, "D5": 74, "E5": 76, "Fs5": 78,
    "A5": 81, "D6": 86}.items()}


def tone(freq, seconds, partials, decay, attack=0.004):
    """partials: (frequency ratio, level, how much faster than the note it fades)."""
    t = np.arange(int(seconds * RATE)) / RATE
    out = sum(level * np.sin(2 * np.pi * freq * ratio * t) * np.exp(-t * faster / decay)
              for ratio, level, faster in partials)
    out *= np.minimum(t / attack, 1.0)
    tail = int(0.03 * RATE)
    out[-tail:] *= np.linspace(1, 0, tail)
    return out


# A small ship's bell: a clear note with a short metallic edge.
BELL = [(1, 1.0, 1.0), (2, 0.45, 1.6), (2.76, 0.22, 3.0), (4.07, 0.10, 5.0), (5.4, 0.05, 8.0)]
SOFT = [(1, 1.0, 1.0), (2, 0.35, 1.5), (3, 0.18, 2.2), (4, 0.06, 3.0)]


def place(buffer, sound, start, level=1.0):
    i = int(start * RATE)
    n = min(len(sound), len(buffer) - i)
    buffer[i:i + n] += level * sound[:n]


def room(x, seconds=0.5, level=0.18):
    """A short, soft echo so the cues do not sound dry."""
    n = int(seconds * RATE)
    tail = rng.standard_normal(n) * np.exp(-np.arange(n) / RATE * 7 / seconds)
    tail = np.convolve(tail, np.ones(12) / 12, "same")
    tail /= np.sqrt(np.sum(tail ** 2))
    size = len(x) + n
    wet = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(tail, size), size)[:len(x)]
    return x + level * wet


def fade_end(x, seconds=0.08):
    n = int(seconds * RATE)
    x[-n:] *= np.linspace(1, 0, n) ** 2
    return x


def louder(x, drive, lift):
    """Makes a sound louder on a phone. Its small speaker hardly plays anything below 400 Hz, so lift raises what lies
    above that (in dB) and the deep end, which only uses up room, comes down. drive then pushes the whole sound (in dB)
    against a limiter, which turns the level down smoothly around each peak instead of cutting the peak off.
    Everything is computed on a circle, so loops stay seamless."""
    stereo = x if x.ndim == 2 else x[:, None]
    n = len(stereo)
    f = np.maximum(np.fft.rfftfreq(n, 1 / RATE), 1.0)
    db = lift / (1 + (420 / f) ** 2) - 8 / (1 + (f / 90) ** 2) - lift * 0.7 / (1 + (7000 / f) ** 2)
    y = np.fft.irfft(np.fft.rfft(stereo, axis=0) * (10 ** (db / 20))[:, None], n, axis=0)
    y *= 10 ** (drive / 20) / np.max(np.abs(y))
    hop = 64
    blocks = int(np.ceil(n / hop))
    level = np.max(np.abs(y), axis=1)
    peaks = np.array([level[i * hop:(i + 1) * hop].max() for i in range(blocks)])
    reach = 14  # blocks to each side, about 20 ms
    held = np.max([np.roll(peaks, k) for k in range(-reach - 1, reach + 2)], axis=0)
    gain = np.mean([np.roll(1 / np.maximum(held, 1.0), k) for k in range(-reach, reach + 1)], axis=0)
    y *= np.interp(np.arange(n), (np.arange(blocks) + 0.5) * hop, gain, period=blocks * hop)[:, None]
    return y if x.ndim == 2 else y[:, 0]


def save(name, x, peak, drive=0.0, lift=0.0):
    if drive or lift:
        x = louder(x, drive, lift)
    x = x / np.max(np.abs(x)) * peak
    data = np.round(x * 32767).astype("<i2")
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as f:
        f.setnchannels(1 if x.ndim == 1 else x.shape[1])
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(data.tobytes())
    print(f"{name}: {len(x) / RATE:.2f} s")


def success():
    """Two rising bell notes."""
    b = np.zeros(int(0.9 * RATE))
    place(b, tone(N["A4"], 0.7, BELL, 0.22), 0.0, 0.8)
    place(b, tone(N["D5"], 0.78, BELL, 0.28), 0.11)
    save("SFX_Success", fade_end(room(b)), 0.89, 11, 5)


def failure():
    """Two low falling notes, soft, because a wrong answer costs the visitor nothing."""
    b = np.zeros(int(0.75 * RATE))
    place(b, tone(N["E4"], 0.4, SOFT, 0.13, 0.010), 0.0, 0.9)
    place(b, tone(N["B3"], 0.55, SOFT, 0.19, 0.010), 0.15)
    save("SFX_Failure", fade_end(room(b, level=0.10)), 0.89, 10, 13)


def unlock():
    """A rising D major chord with a bright top."""
    b = np.zeros(int(1.9 * RATE))
    for i, n in enumerate(["D4", "Fs4", "A4", "D5"]):
        place(b, tone(N[n], 1.4, BELL, 0.45), i * 0.10, 0.7 + 0.1 * i)
    for i, n in enumerate(["Fs5", "A5", "D6"]):
        place(b, tone(N[n], 1.2, SOFT, 0.30), 0.42 + i * 0.07, 0.22)
    save("SFX_Unlock", fade_end(room(b, 0.9, 0.25), 0.25), 0.89, 10, 6)


def reveal():
    """A sonar ping with one fainter echo."""
    b = np.zeros(int(0.95 * RATE))
    ping = tone(N["A5"], 0.6, [(1, 1.0, 1.0), (1.003, 0.5, 1.0), (2, 0.10, 3.0)], 0.16, 0.006)
    place(b, ping, 0.0)
    place(b, ping, 0.30, 0.28)
    save("SFX_Reveal", fade_end(room(b, 0.6, 0.30), 0.15), 0.89, 6, 1)


def ambient():
    """Slow warm chords, a few distant bell notes and a quiet sea. 72 s, and the end runs into the start."""
    bar = 9.0
    chords = [
        ["D3", "A3", "D4", "Fs4"], ["B2", "Fs3", "B3", "D4"], ["G2", "D3", "B3", "D4"], ["A2", "E3", "A3", "Cs4"],
        ["D3", "A3", "Fs4", "A4"], ["G2", "D3", "G3", "B3"], ["E3", "B3", "E4", "G4"], ["A2", "E3", "Cs4", "E4"],
    ]
    total = int(bar * len(chords) * RATE)
    left, right = np.zeros(total), np.zeros(total)

    def wrap(sound, start, l, r):
        # Notes that pass the end carry on at the start, which is what makes the loop seamless.
        idx = (int(start * RATE) + np.arange(len(sound))) % total
        left[idx] += l * sound
        right[idx] += r * sound

    length = bar + 5.0
    t = np.arange(int(length * RATE)) / RATE
    swell = np.sin(np.pi * np.clip(t / length, 0, 1)) ** 1.5
    for i, chord in enumerate(chords):
        for j, n in enumerate(chord):
            for detune, l, r in ((0.9985, 1.0, 0.45), (1.0015, 0.45, 1.0)):
                f = N[n] * detune
                ph = rng.uniform(0, 2 * np.pi)
                note = sum(a * np.sin(2 * np.pi * f * k * t + ph * k)
                           for k, a in ((1, 1.0), (2, 0.42), (3, 0.20), (4, 0.07)))
                level = 0.16 if j == 0 else 0.12
                wrap(note * swell, i * bar - 2.5, level * l, level * r)

    bells = [(3.0, "A4"), (7.5, "D5"), (14.0, "Fs4"), (22.0, "B4"), (25.0, "D5"), (32.0, "E5"),
             (39.0, "A4"), (43.0, "Fs5"), (49.0, "D5"), (57.0, "G4"), (60.0, "B4"), (67.0, "E5")]
    for i, (start, n) in enumerate(bells):
        note = tone(N[n], 5.0, [(1, 1.0, 1.0), (2, 0.25, 1.8), (3, 0.06, 3.0)], 1.3, 0.03)
        pan = 0.35 + 0.3 * (i % 2)
        for k in range(4):  # fading repeats, as if across water
            wrap(note, start + 0.75 * k, 0.11 * 0.45 ** k * (1 - pan), 0.11 * 0.45 ** k * pan)

    # Sea: noise shaped in the frequency domain is periodic, so it loops too.
    freqs = np.fft.rfftfreq(total, 1 / RATE)
    shape = 1 / (1 + (freqs / 500) ** 2) * (freqs / (freqs + 120))
    clock = np.arange(total) / total
    waves = 0.55 + 0.30 * np.sin(2 * np.pi * 8 * clock) + 0.15 * np.sin(2 * np.pi * 13 * clock + 1.0)
    for ch in (left, right):
        sea = np.fft.irfft(np.fft.rfft(rng.standard_normal(total)) * shape, total)
        ch += 0.045 * sea / np.std(sea) * waves
    save("MUS_Ambient", np.stack([left, right], axis=1), 0.75, 6, 11)


def sonar():
    """The patrol vessel's sonar: a longer, lower ping than SFX_Reveal, with echoes that sink away."""
    b = np.zeros(int(2.2 * RATE))
    t = np.arange(int(1.1 * RATE)) / RATE
    sweep = np.sin(2 * np.pi * (620 * t - 18 * t ** 2)) * np.minimum(t / 0.01, 1) * np.exp(-t / 0.28)
    sweep[-2000:] *= np.linspace(1, 0, 2000)
    for k, start in enumerate((0.0, 0.55, 1.05)):
        place(b, sweep, start, 0.30 ** k)
    save("SFX_Sonar", fade_end(room(b, 1.0, 0.35), 0.3), 0.89, 6, 3)


# ---- Engines ----------------------------------------------------------------
# Each engine is a loop recorded "at cruise". The app raises and lowers its pitch and volume with the throttle.
# Everything is built on a circular buffer, so the end always runs into the start.
LOOP = 8 * RATE


def shaped(x, curve):
    """Filters a circular buffer. curve takes frequencies in Hz and returns levels."""
    return np.fft.irfft(np.fft.rfft(x) * curve(np.fft.rfftfreq(len(x), 1 / RATE)), len(x))


def bumps(*peaks):
    """A curve made of (centre Hz, width in octaves, level) bumps."""
    def curve(f):
        octave = np.log2(np.maximum(f, 1.0))
        return sum(level * np.exp(-((octave - np.log2(c)) / w) ** 2) for c, w, level in peaks)
    return curve


def firing(r, per_second, pattern, jitter):
    """Engine strokes. pattern holds the strength of each cylinder, so the engine has its own rhythm."""
    x = np.zeros(LOOP)
    count = int(round(per_second * LOOP / RATE / len(pattern))) * len(pattern)
    at = (np.arange(count) + r.normal(0, jitter, count)) * LOOP / count
    np.add.at(x, np.round(at).astype(int) % LOOP, np.tile(pattern, count // len(pattern)) * r.uniform(0.85, 1.15, count))
    return x


def unit(x):
    return x / np.sqrt(np.mean(x ** 2))


def engine_ship():
    """Marine diesels under the deck, with water along the hull."""
    r = np.random.default_rng(101)
    a = firing(r, 44, [1.0, 0.7, 0.9, 0.75, 1.05, 0.65], 0.03)
    b = firing(r, 45.5, [0.9, 0.8, 1.0, 0.7, 0.85, 0.75], 0.03)
    diesel = unit(shaped(a + 0.8 * b, bumps((95, 0.7, 1.0), (260, 0.6, 0.7), (620, 0.5, 0.30), (1500, 0.6, 0.08))))
    clock = np.arange(LOOP) / LOOP
    wash = unit(shaped(r.standard_normal(LOOP), bumps((700, 1.3, 1.0), (2400, 0.8, 0.35))))
    wash *= 0.75 + 0.18 * np.sin(2 * np.pi * 3 * clock) + 0.07 * np.sin(2 * np.pi * 7 * clock + 2)
    save("ENG_Ship", np.tanh(0.75 * diesel) + 0.22 * wash, 0.89, 6, 8)


def engine_helicopter():
    """Rotor blades beating the air, a turbine whine and a thin tail rotor buzz."""
    r = np.random.default_rng(102)
    t = np.arange(LOOP) / RATE
    beat = 18.0  # blade passes per second, a whole number of times per loop
    phase = (t * beat) % 1.0
    chop = np.exp(-((phase - 0.35) / 0.13) ** 2)
    blade = np.tile([1.0, 0.86, 0.95, 0.82], int(beat * 8 / 4))[(t * beat).astype(int) % int(beat * 8)]
    air = unit(shaped(r.standard_normal(LOOP), bumps((330, 0.9, 1.0), (900, 0.8, 0.45), (120, 0.6, 0.8))))
    thump = unit(shaped(chop * blade - np.mean(chop * blade), bumps((70, 1.0, 1.0), (180, 0.7, 0.6))))
    wobble = 0.002 * np.sin(2 * np.pi * 0.5 * t)
    whine = sum(l * np.sin(2 * np.pi * f * t + f * wobble) for f, l in ((1180, 1.0), (1186, 0.5), (2360, 0.30), (3125, 0.18)))
    tail = sum(np.sin(2 * np.pi * 96 * k * t) / k for k in range(1, 9))
    hiss = unit(shaped(r.standard_normal(LOOP), bumps((3200, 0.8, 1.0))))
    x = air * (0.18 + 1.25 * chop * blade) + 0.8 * thump + 0.085 * whine + 0.12 * tail + 0.05 * hiss
    save("ENG_Helicopter", np.tanh(0.8 * x), 0.89, 5, 6)


def engine_plane():
    """Two nine-cylinder radial engines, slightly out of step, which gives the slow throb of a twin."""
    r = np.random.default_rng(103)
    cylinders_a = [1.0, 0.78, 0.92, 0.85, 1.05, 0.74, 0.96, 0.88, 0.80]
    cylinders_b = [0.90, 1.02, 0.76, 0.94, 0.82, 1.0, 0.86, 0.72, 0.98]
    body = bumps((150, 0.6, 1.0), (320, 0.6, 0.75), (700, 0.6, 0.38), (1600, 0.7, 0.12))
    a = unit(shaped(firing(r, 144, cylinders_a, 0.05), body))
    b = unit(shaped(firing(r, 145.125, cylinders_b, 0.05), body))
    t = np.arange(LOOP) / RATE
    props = sum(np.sin(2 * np.pi * f * k * t) / k ** 1.2 for f in (48.0, 48.375) for k in range(1, 8))
    air = unit(shaped(r.standard_normal(LOOP), bumps((900, 1.2, 1.0))))
    save("ENG_Plane", np.tanh(0.7 * (0.8 * a + 0.7 * b + 0.22 * props)) + 0.10 * air, 0.89, 5, 7)


SOUNDS = {
    "SFX_Success": success, "SFX_Failure": failure, "SFX_Unlock": unlock, "SFX_Reveal": reveal,
    "MUS_Ambient": ambient, "SFX_Sonar": sonar,
    "ENG_Ship": engine_ship, "ENG_Helicopter": engine_helicopter, "ENG_Plane": engine_plane,
}

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for name in sys.argv[1:] or SOUNDS:
        SOUNDS[name]()
