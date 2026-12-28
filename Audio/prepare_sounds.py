"""Cuts, levels and loops the generated takes, ready for Content/Python/setup_sounds.py.

    python Audio/prepare_sounds.py C:/path/to/takes Saved/Sounds

Needs numpy and ffmpeg. takes.csv says what to keep: "3:380-1560" is take 3 from 380 to
1560 ms. A take is named <Id>_0000<take>.mp3; wav, flac and ogg work as well.
"""

import csv
import glob
import os
import subprocess
import sys
import wave

import numpy as np

RATE = 44100
POSITIONAL = ("impact_", "ricochet_", "enemy_", "bullet_")  # mono, so that Unreal can place them


def read(path, channels):
    raw = subprocess.run(
        ["ffmpeg", "-v", "error", "-i", path, "-f", "f32le", "-ac", str(channels), "-ar", str(RATE), "-"],
        capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).reshape(-1, channels).astype(np.float64)


def envelope(sound, step):
    count = len(sound) // step
    return np.sqrt((sound[:count * step] ** 2).reshape(count, -1).mean(1))


def level(sound, target_db):
    """Matches the loudest 50 ms to the target without letting the peaks clip."""
    loudest = envelope(sound, RATE // 20).max() if len(sound) >= RATE // 20 else np.sqrt((sound ** 2).mean())
    gain = 10 ** (target_db / 20) / max(loudest, 1e-9)
    return sound * min(gain, 0.89 / max(np.abs(sound).max(), 1e-9))


def fade(sound):
    sound = sound.copy()
    start = min(len(sound), RATE // 500)
    end = max(RATE // 100, len(sound) * 2 // 5)
    sound[:start] *= np.linspace(0, 1, start)[:, None]
    sound[-end:] *= (np.cos(np.linspace(0, np.pi, end)) * 0.5 + 0.5)[:, None]
    return sound


def loop(sound):
    """Fades the end into the start, at the length where the rhythm of the two matches best."""
    step = RATE // 100
    env = envelope(sound, step)
    mix = 100  # steps: 1 s
    start = env[:mix] - env[:mix].mean()

    def match(length):
        end = env[length:length + mix] - env[length:length + mix].mean()
        return (start * end).sum() / max(np.sqrt((start ** 2).sum() * (end ** 2).sum()), 1e-12)

    length = max(range(len(env) * 3 // 5, len(env) - mix), key=match)
    a, b = length * step, mix * step
    curve = np.linspace(0, np.pi / 2, b)[:, None]
    result = sound[:a].copy()
    result[:b] = sound[:b] * np.sin(curve) + sound[a:a + b] * np.cos(curve)
    return result


def main(takes, output):
    os.makedirs(output, exist_ok=True)
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "takes.csv"), encoding="utf-8") as file:
        rows = list(csv.DictReader(file))
    written = 0
    for row in rows:
        name = row["Id"]
        channels = 1 if name.startswith(POSITIONAL) else 2
        for number, cut in enumerate(row["Cuts"].split(), 1):
            take, span = cut.split(":")
            start, end = (int(ms) * RATE // 1000 for ms in span.split("-"))
            found = [p for p in glob.glob(os.path.join(takes, f"{name}_*"))
                     if os.path.splitext(p)[0].endswith(f"{name}_{int(take):05d}")]
            if not found:
                sys.exit(f"take {take} of {name} is missing in {takes}")
            sound = read(found[0], channels)[start:end]
            sound = level(loop(sound), -20) if name.endswith("_loop") else level(fade(sound), -10)
            with wave.open(os.path.join(output, f"{name}_{number}.wav"), "wb") as file:
                file.setnchannels(channels)
                file.setsampwidth(2)
                file.setframerate(RATE)
                file.writeframes((np.clip(sound, -1, 1) * 32767).astype("<i2").tobytes())
            written += 1
    print(f"{written} sounds for {len(rows)} ids written to {output}")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
