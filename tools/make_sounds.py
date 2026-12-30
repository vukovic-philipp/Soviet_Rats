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


# --- vehicles ------------------------------------------------------------------------------------
# Loops are built on a ring: whatever rings past the end continues at the start, so they repeat without a seam.
def add_ring(ring, at, samples, volume=1.0):
    n, k = len(ring), int(at * RATE)
    for i, s in enumerate(samples):
        ring[(k + i) % n] += s * volume


def ring_noise(n, smooth):
    """Low-passed noise that closes on itself."""
    raw, out, last = [rng.uniform(-1, 1) for _ in range(n)], [0.0] * n, 0.0
    for i in range(-2000, n):
        last = last * smooth + raw[i % n] * (1 - smooth)
        if i >= 0:
            out[i] = last
    return out


def level(samples, loudness, drive=1.0):
    """Soft-clips and brings a sound to a given loudness (RMS)."""
    rms = math.sqrt(sum(s * s for s in samples) / len(samples)) or 1.0
    out = [math.tanh(s / rms * 0.5 * drive) for s in samples]
    rms = math.sqrt(sum(s * s for s in out) / len(out))
    gain = min(loudness / rms, 0.95 / max(abs(s) for s in out))
    return [s * gain for s in out]


def firing(body, exhaust, clatter):
    """One cylinder going off: a thump in the block, a bark from the exhaust, a diesel's knock."""
    out, last, low = [], 0.0, 0.0
    for i in range(int(0.13 * RATE)):
        t = i / RATE
        value = rng.uniform(-1, 1)
        low = low * 0.6 + value * 0.4
        knock, last = low - last, low
        out.append(min(1.0, t / 0.0015) * (math.sin(math.tau * body * t) * math.exp(-t * 32)
                   + 0.55 * math.sin(math.tau * exhaust * t + 0.6) * math.exp(-t * 48)
                   + 0.3 * math.sin(math.tau * exhaust * 2.3 * t) * math.exp(-t * 80)
                   + 0.25 * low * math.exp(-t * 38) + clatter * knock * math.exp(-t * 130)))
    return out


def motor(seconds, rate, cylinders, body, exhaust, clatter, uneven):
    """An engine idling: `rate` firings a second. The cylinders differ a little, which makes it lope."""
    ring = [0.0] * int(seconds * RATE)
    shots = [(firing(body * rng.uniform(0.95, 1.05), exhaust * rng.uniform(0.92, 1.08), clatter),
              1 + rng.uniform(-uneven, uneven), rng.uniform(-uneven, uneven) * 0.12 / rate) for _ in range(cylinders)]
    count = round(seconds * rate)
    assert count % cylinders == 0, "the loop must hold whole turns of the engine"
    for k in range(count):
        shot, volume, late = shots[k % cylinders]
        add_ring(ring, max(0.0, k / rate + late), shot, volume * rng.uniform(0.94, 1.06))
    breath = ring_noise(len(ring), 0.93)             # intake and fan
    return level([a + 0.5 * b for a, b in zip(ring, breath)], 0.2, 1.3)


def vehicles():
    write("motor_crane", motor(2.0, 30, 6, 68, 165, 1.6, 0.16))
    write("motor_truck", motor(3.0, 28, 6, 60, 145, 1.8, 0.2))
    write("motor_digger", motor(2.0, 34, 4, 84, 215, 2.4, 0.14))
    write("motor_cargo", motor(2.0, 32, 8, 72, 125, 0.7, 0.42))      # an old one, and not quite in tune

    # starter motor, then the engine catches and settles
    start = [0.0] * int(1.5 * RATE)
    for i in range(int(0.6 * RATE)):
        t = i / RATE
        strain = 0.65 + 0.35 * math.sin(math.tau * 9 * t)
        fade = min(1.0, t / 0.03) * min(1.0, (0.6 - t) / 0.05)
        f = 210 + 26 * strain
        start[i] += fade * strain * (0.3 * math.sin(math.tau * f * t) + 0.16 * math.sin(math.tau * f * 2.02 * t) + 0.22 * rng.uniform(-1, 1))
    t = 0.55
    while t < 1.36:
        after = t - 0.55
        fade = min(1.0, (1.42 - t) / 0.3)
        for i, s in enumerate(firing(66, 160, 1.6)):
            if int(t * RATE) + i < len(start):
                start[int(t * RATE) + i] += s * 1.2 * fade
        t += 1 / (30 + 32 * math.exp(-((after - 0.22) / 0.2) ** 2))
    write("engine", level(start, 0.19))

    # two-tone air horn: reeds rich in overtones, blown a little off pitch at first
    horn = []
    n = int(0.9 * RATE)
    p = [0.0, 0.0]
    for i in range(n):
        t = i / RATE
        blow = min(1.0, t / 0.05) * min(1.0, (0.9 - t) / 0.12)
        s = 0.0
        for k, f in enumerate((233.0, 294.0)):
            p[k] += f * (1 - 0.05 * math.exp(-t * 30) + 0.002 * math.sin(math.tau * 5.5 * t)) / RATE
            s += sum(math.sin(math.tau * p[k] * h) / h ** 0.8 for h in range(1, 10))
        horn.append(blow * (s + 0.25 * rng.uniform(-1, 1)))
    write("horn", [a * min(1.0, i / 1000, (n - i) / 2400) for i, a in enumerate(level(horn, 0.24))])

    # compressed air leaving the brakes
    air, last = [], 0.0
    for i in range(int(0.55 * RATE)):
        t = i / RATE
        value = rng.uniform(-1, 1)
        last = last * 0.35 + value * 0.65
        air.append((value - last * 0.6) * min(1.0, t / 0.008) * (math.exp(-t * 9) + 0.3 * math.exp(-((t - 0.3) / 0.05) ** 2)))
    write("airbrake", [s * 0.45 for s in air])

    # tyres on packed earth: a low rumble with stones in it
    n = 2 * RATE
    roll = [3.0 * a + 0.35 * b for a, b in zip(ring_noise(n, 0.97), ring_noise(n, 0.5))]
    for _ in range(130):
        f, v = rng.uniform(700, 2600), rng.uniform(0.1, 0.5)
        add_ring(roll, rng.uniform(0, 2), [math.sin(math.tau * f * i / RATE) * math.exp(-i / RATE * 260) for i in range(400)], v)
    write("roll_loop", level(roll, 0.14))

    # crawler tracks: links dropping on the sprocket, now and then a dry pin
    tracks = [1.6 * a for a in ring_noise(n, 0.96)]
    for k in range(20):
        f = rng.uniform(0.94, 1.06)
        link = [(math.sin(math.tau * 640 * f * i / RATE) + 0.7 * math.sin(math.tau * 1130 * f * i / RATE)
                 + 0.4 * math.sin(math.tau * 1870 * f * i / RATE)) * math.exp(-i / RATE * 55) + rng.uniform(-1, 1) * math.exp(-i / RATE * 160)
                for i in range(1800)]
        add_ring(tracks, k / 10 + rng.uniform(0, 0.008), link, rng.uniform(0.3, 0.5))
    for at in (0.35, 1.27):
        add_ring(tracks, at, [math.sin(math.tau * (1250 + 90 * math.sin(i / 900)) * i / RATE) * math.sin(math.pi * i / 3300) for i in range(3300)], 0.12)
    write("tracks_loop", level(tracks, 0.13))

    # reversing alarm: half a second on, half a second off
    beep = [0.0] * RATE
    for i in range(RATE // 2):
        t = i / RATE
        beep[i] = min(1.0, t / 0.004, (0.5 - t) / 0.004) * (0.2 * math.sin(math.tau * 1240 * t) + 0.05 * math.sin(math.tau * 3720 * t))
    write("reverse_loop", beep)

    # hydraulics: a pump whining under load, oil rushing through the valves
    oil = ring_noise(n, 0.75)
    pump = []
    for i in range(n):
        t = i / RATE
        load = 1 + 0.12 * math.sin(math.tau * 3 * t)
        pump.append(load * (0.5 * math.sin(math.tau * 236 * t + 0.4 * math.sin(math.tau * 6 * t)) + 0.35 * math.sin(math.tau * 472 * t)
                            + 0.2 * math.sin(math.tau * 708 * t) + 0.12 * math.sin(math.tau * 1416 * t)) + 0.9 * oil[i])
    write("crane_loop", level(pump, 0.09))

    # the drum: wet gravel lifted by the blades and falling back, over the drive's hum
    n = 3 * RATE
    wet, low = ring_noise(n, 0.82), ring_noise(n, 0.97)
    drum = []
    for i in range(n):
        t = i / RATE
        fall = 0.35 + 0.65 * max(0.0, math.sin(math.tau * 4 / 3 * t)) ** 2
        drum.append(1.5 * fall * wet[i] + 2.0 * low[i] + 0.1 * math.sin(math.tau * 52 * t) + 0.05 * math.sin(math.tau * 156 * t))
    for _ in range(150):
        at = rng.uniform(0, 3)
        fall = max(0.0, math.sin(math.tau * 4 / 3 * at)) ** 2
        f = rng.uniform(380, 1500)
        add_ring(drum, at, [math.sin(math.tau * f * i / RATE) * math.exp(-i / RATE * 140) for i in range(800)], 0.5 * fall * rng.uniform(0.3, 1))
    write("mixer_loop", level(drum, 0.13))


def surroundings():
    # wind that comes and goes over the hills, with a few birds in it
    seconds = 12
    n = seconds * RATE
    low, high = ring_noise(n, 0.985), ring_noise(n, 0.9)
    air = []
    for i in range(n):
        t = i / n * math.tau
        gust = 0.55 + 0.25 * math.sin(t) + 0.2 * math.sin(3 * t + 1.3)
        air.append(4.0 * gust * low[i] + 0.35 * gust * gust * high[i])
    rms = math.sqrt(sum(s * s for s in air) / n)
    air = [s * 0.05 / rms for s in air]
    for at, pitch, notes in ((1.2, 3100, 4), (3.9, 2500, 2), (6.1, 3400, 5), (8.4, 2500, 2), (10.3, 2900, 3)):
        for k in range(notes):
            f, length = pitch * rng.uniform(0.94, 1.08), rng.uniform(0.07, 0.13)
            m, phase, note = int(length * RATE), 0.0, []
            for i in range(m):
                phase += f * (1 + 0.16 * math.sin(math.pi * i / m)) / RATE
                note.append(math.sin(math.tau * phase) * math.sin(math.pi * i / m) ** 2)
            add_ring(air, at + k * 0.19, note, rng.uniform(0.025, 0.06))
    write("ambient_loop", air)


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
    write("buzzer", tone(0.5, 130, 0.5, 1, "square", 115))
    fanfare = []
    for f, d in ((392, 0.16), (392, 0.16), (523, 0.18), (659, 0.18), (784, 0.7)):
        fanfare += mix(tone(d, f, 0.35, 1.5, "square"), tone(d, f / 2, 0.3, 1.5))
    write("fanfare", fanfare)
    hiss, last = [], 0.0
    for i in range(RATE // 2):
        value = rng.uniform(-1, 1)
        hiss.append((value - last) * 0.14)
        last = value
    write("steam_loop", hiss)
    vehicles()
    surroundings()
    # a rat's cough: two short barks, a rush of air with a bit of voice in it
    bark = [mix(noise(d, v, 4.5, 0.55), tone(d, f, 0.3 * v, 5, "square", f * 0.6)) for d, v, f in ((0.17, 1.0, 520), (0.24, 0.8, 430))]
    write("cough", level(bark[0] + silence(0.07) + bark[1], 0.16))
    # new ones go to the end: all of them share one random generator
    write("slap", mix(noise(0.16, 0.9, 6, 0.75), tone(0.12, 210, 0.6, 5, end_freq=70)))
    write("zap", [a * (0.35 + 0.65 * (int(i / 260) % 2)) for i, a in enumerate(mix(noise(0.5, 0.6, 2, 0.2), tone(0.5, 118, 0.6, 2, "square", 96)))])
    # the drill: a whining motor and grit, whole periods so that it loops
    n = RATE
    grit = ring_noise(n, 0.6)
    write("drill_loop", level([0.5 * math.sin(math.tau * 176 * i / RATE) + 0.35 * math.sin(math.tau * 704 * i / RATE + 0.6 * math.sin(math.tau * 22 * i / RATE))
                               + 0.6 * grit[i] * (0.7 + 0.3 * math.sin(math.tau * 44 * i / RATE)) for i in range(n)], 0.12))
    write("motor_titan", motor(2.0, 28, 8, 50, 108, 1.3, 0.24))      # eight big cylinders
    print("sounds written:", len(os.listdir(OUT)))


main()
