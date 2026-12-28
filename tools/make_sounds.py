# Synthesises every sound in assets/sounds (standard library only). Run: python tools/make_sounds.py
import math
import os
import random
import struct
import wave

RATE = 22050
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "sounds")
rng = random.Random(3)


def write(name, samples):
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s)) * 30000)) for s in samples))


def tone(seconds, freq, volume=0.6, decay=4.0, shape="sine", end_freq=None):
    out, phase = [], 0.0
    n = int(seconds * RATE)
    for i in range(n):
        t = i / n
        f = freq if end_freq is None else freq + (end_freq - freq) * t
        phase += f / RATE
        s = math.sin(math.tau * phase)
        if shape == "square":
            s = 0.5 if s > 0 else -0.5
        envelope = math.exp(-decay * t) * min(1.0, i / (RATE * 0.004)) * min(1.0, (n - i) / (RATE * 0.01))
        out.append(s * volume * envelope)
    return out


def noise(seconds, volume=0.6, decay=4.0, smooth=0.5):
    out, last = [], 0.0
    n = int(seconds * RATE)
    for i in range(n):
        last = last * smooth + rng.uniform(-1, 1) * (1 - smooth)
        envelope = math.exp(-decay * i / n) * min(1.0, i / (RATE * 0.004)) * min(1.0, (n - i) / (RATE * 0.01))
        out.append(last * volume * envelope)
    return out


def mix(*tracks):
    n = max(len(t) for t in tracks)
    return [sum(t[i] for t in tracks if i < len(t)) for i in range(n)]


def silence(seconds):
    return [0.0] * int(seconds * RATE)


def main():
    os.makedirs(OUT, exist_ok=True)
    write("grab", tone(0.08, 420, 0.4, 3, end_freq=640))
    write("throw", noise(0.22, 0.8, 3, 0.8))
    write("thud", mix(tone(0.25, 90, 0.9, 6, end_freq=45), noise(0.12, 0.6, 6, 0.85)))
    write("splash", mix(noise(0.35, 0.7, 4, 0.35), tone(0.2, 500, 0.2, 5, end_freq=160)))
    write("pour", noise(0.9, 0.6, 1.5, 0.88))
    write("ding", mix(tone(0.9, 1180, 0.4, 5), tone(0.9, 1770, 0.2, 6)))
    write("clunk", mix(tone(0.3, 170, 0.6, 8, "square"), noise(0.1, 0.5, 5, 0.6), tone(0.3, 80, 0.7, 5)))
    write("squeak", tone(0.14, 1500, 0.35, 2, end_freq=2300) + silence(0.03) + tone(0.1, 1900, 0.3, 3, end_freq=1400))
    write("click", tone(0.05, 900, 0.4, 5, "square"))
    write("jump", tone(0.16, 260, 0.35, 3, end_freq=520))
    write("tamp", noise(0.14, 0.7, 7, 0.9))
    write("splat", mix(noise(0.3, 0.9, 5, 0.55), tone(0.25, 150, 0.7, 6, end_freq=40)))
    write("dig", mix(noise(0.45, 0.8, 3, 0.7), tone(0.3, 70, 0.4, 4, end_freq=50)))
    write("engine", mix(tone(0.5, 60, 0.6, 2, "square", 95), noise(0.4, 0.3, 3, 0.9)))
    write("horn", mix(tone(0.7, 311, 0.3, 0.8, "square"), tone(0.7, 392, 0.3, 0.8, "square")))
    write("buzzer", tone(0.5, 130, 0.5, 1, "square", 115))
    fanfare = []
    for f, d in ((392, 0.16), (392, 0.16), (523, 0.18), (659, 0.18), (784, 0.7)):
        fanfare += mix(tone(d, f, 0.35, 1.5, "square"), tone(d, f / 2, 0.3, 1.5))
    write("fanfare", fanfare)
    # loops: whole periods so they repeat without a click
    mixer = []
    for i in range(RATE):
        t = i / RATE
        churn = 0.6 + 0.4 * math.sin(math.tau * 3 * t)
        mixer.append(0.16 * math.sin(math.tau * 55 * t) + 0.1 * math.sin(math.tau * 110 * t)
                     + 0.16 * churn * rng.uniform(-1, 1) * 0.6)
    write("mixer_loop", mixer)
    hiss, last = [], 0.0
    for i in range(RATE // 2):
        value = rng.uniform(-1, 1)
        hiss.append((value - last) * 0.14)
        last = value
    write("steam_loop", hiss)
    crane = [0.12 * math.sin(math.tau * 70 * i / RATE) + 0.05 * (1 if math.sin(math.tau * 140 * i / RATE) > 0 else -1)
             for i in range(RATE // 2)]
    write("crane_loop", crane)
    motor = []
    for i in range(RATE):
        t = i / RATE
        beat = 0.55 + 0.45 * math.sin(math.tau * 22 * t)
        motor.append(0.2 * beat * math.sin(math.tau * 44 * t) + 0.08 * (1 if math.sin(math.tau * 88 * t) > 0 else -1) * beat)
    write("motor_loop", motor)
    print("sounds written:", len(os.listdir(OUT)))


main()
