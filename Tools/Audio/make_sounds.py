"""Makes the app's five sounds as WAV files in the wav folder beside this script.
Every sound is computed here, so nothing is sampled or downloaded and no licence applies.

python make_sounds.py        (needs numpy)
Then run import_sounds.py to bring the files into the Unreal project.

All sounds share the key of D major, because the app can play a cue over the music
and can play Success and Unlock together.
"""
import os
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


def save(name, x, peak):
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
    save("SFX_Success", fade_end(room(b)), 0.7)


def failure():
    """Two low falling notes, soft, because a wrong answer costs the visitor nothing."""
    b = np.zeros(int(0.75 * RATE))
    place(b, tone(N["E4"], 0.4, SOFT, 0.13, 0.010), 0.0, 0.9)
    place(b, tone(N["B3"], 0.55, SOFT, 0.19, 0.010), 0.15)
    save("SFX_Failure", fade_end(room(b, level=0.10)), 0.6)


def unlock():
    """A rising D major chord with a bright top."""
    b = np.zeros(int(1.9 * RATE))
    for i, n in enumerate(["D4", "Fs4", "A4", "D5"]):
        place(b, tone(N[n], 1.4, BELL, 0.45), i * 0.10, 0.7 + 0.1 * i)
    for i, n in enumerate(["Fs5", "A5", "D6"]):
        place(b, tone(N[n], 1.2, SOFT, 0.30), 0.42 + i * 0.07, 0.22)
    save("SFX_Unlock", fade_end(room(b, 0.9, 0.25), 0.25), 0.75)


def reveal():
    """A sonar ping with one fainter echo."""
    b = np.zeros(int(0.95 * RATE))
    ping = tone(N["A5"], 0.6, [(1, 1.0, 1.0), (1.003, 0.5, 1.0), (2, 0.10, 3.0)], 0.16, 0.006)
    place(b, ping, 0.0)
    place(b, ping, 0.30, 0.28)
    save("SFX_Reveal", fade_end(room(b, 0.6, 0.30), 0.15), 0.6)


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
    save("MUS_Ambient", np.stack([left, right], axis=1), 0.55)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    success()
    failure()
    unlock()
    reveal()
    ambient()
