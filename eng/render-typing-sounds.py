"""Synthesize the typewriter sounds that are embedded in NeNeNib.exe (Issue #2515, ADR 0211).

The 18 WAV files in src/adapters/win32/sounds are made here from scratch: sine partials and shaped
noise from fixed seeds, no recording and no outside material. They are under the repository's MIT
License like the rest.

  python -B eng/render-typing-sounds.py --check       render twice and compare with the committed files
  python -B eng/render-typing-sounds.py --write DIR   write the 18 files to DIR

Neither the gate nor CI runs this: it needs numpy, and the same bytes are promised only for the
version they were checked with (numpy 2.5.2, Python 3.12.10, x64). Another numpy may round a sample
differently. What the gate checks is the SHA-256 of the committed files (CNF-018). After a change of
the sound on purpose, write to the sounds folder and rewrite typingSoundDigests in
eng/conformance-rules.json.
"""

import argparse
import io
import struct
import sys
import wave
from pathlib import Path
from typing import NamedTuple

import numpy as np

SOUNDS = Path(__file__).resolve().parents[1] / "src/adapters/win32/sounds"
RATE = 48_000
SEED = 20261226
ROLES = ("key-1", "key-2", "key-3", "key-4", "erase", "break")
PEAK_DB = {"key": -14, "erase": -14, "break": -8}
MAX_MS = {"key": 150, "erase": 120, "break": 1500}


class Machine(NamedTuple):
    seeds: tuple               # 打鍵・消し・改行の雑音の固定シード
    lengths: tuple             # 打鍵・消し・改行の長さ (ms)
    travel: float              # 活字が紙に当たるまで (ms)
    release: float             # 戻り始め (ms)
    body: tuple                # 胴のモード (Hz, 振幅, 1/e 減衰時間 ms)
    steel: tuple               # リンク・活字棒のモード (同上)
    mix: tuple                 # 胴、金属、打撃雑音、戻り、電動機構
    feed: tuple                # 紙送りの歯数、移動時間 ms、ベルの基音 Hz、強さ


MACHINES = {
    "portable": Machine(
        (82, 83, 82), (111, 79, 880), 12.4, 52,
        ((384, .53, 8), (685, .47, 6), (1053, .31, 4.8)),
        ((1295, .41, 10), (1784, .25, 8), (3260, .15, 4), (6890, .10, 3)),
        (.70, .85, 1.04, .32, 0), (7, 191, 1378, .24)),
    "office": Machine(
        (272, 274, 272), (146, 106, 1110), 18.8, 69,
        ((178, .66, 19), (293, .52, 15), (487, .38, 11), (808, .24, 8)),
        ((864, .46, 14), (1383, .28, 11), (2351, .14, 7), (5927, .16, 5)),
        (1.19, .89, .86, .46, 0), (10, 282, 1096, .21)),
    "electric": Machine(
        (93, 95, 96), (95, 73, 819), 6.7, 36,
        ((262, .45, 9), (529, .50, 7), (954, .32, 5)),
        ((1123, .50, 8), (1631, .32, 6), (2772, .26, 4), (7450, .12, 2)),
        (.91, .99, 1.14, .29, .34), (9, 155, 1244, .22)),
}

# 活字ごとのピッチ比、打撃時刻差・戻り時刻差 (ms)、雑音と戻りの倍率
KEYS = (
    (1.000, 0, 0, 1.00, 1.00),
    (1.025, .9, 4.1, 1.05, .94),
    (.975, -.6, -2.7, .94, 1.08),
    (1.012, .3, 1.9, .98, 1.04),
)

# 雑音帯域 (中心 Hz, 標準偏差 Hz)。上の帯域ほど早く消える。
BANDS = ((510, 222), (1340, 516), (3420, 1160), (7300, 1770))
# 部品ごとの胴、金属、4 帯域の雑音、雑音の減衰時間 ms
PARTS = {
    "cap":    (.42, .18, (.23, .45, .24, .20), 2.7),
    "link":   (.14, .43, (.16, .40, .29, .32), 2.0),
    "strike": (1.0, .78, (.47, .68, .44, .45), 4.6),
    "stop":   (.63, .56, (.34, .56, .25, .26), 3.2),
    "pawl":   (.15, .68, (.11, .38, .24, .34), 1.8),
    "roller": (.97, .31, (.73, .56, .31, .21), 6.2),
}
# ベル (周波数比、振幅、1/e 減衰時間 ms)
BELL = ((1, .74, 131), (1.014, .16, 79), (1.593, .35, 90),
        (2.672, .30, 61), (4.131, .15, 38), (5.498, .08, 24))
ERASE = (1., .35, .19, 3.2)  # 爪・リンク・戻りの強さ、ダンパーの減衰時間 ms
EQ_HZ = (0, 55, 130, 1200, 1800, 2200, 3300, 4900, 6200, 9000, 14000, 24000)
# ベルの EQ（EQ_HZ の点ごとの dB）
BELL_EQ_DB = (-90, -21, 0, 0, -3, -9, -12, -9, -4, -6, -19, -90)

# ベルだけに掛ける PCM への倍率。紙送りの頂点を揃えた後に足すので、ベルの大きさは紙送りに依らない。
BELL_SCALE = {"portable": 6752.146361026366, "office": 6589.542299586447,
              "electric": 5890.942732445378}


# 乾いた音にする調整。胴と金属の減衰時間の倍率、立ち上がりの時定数 ms、打鍵・消し・紙送りの EQ。
BODY_DECAY = .46
STEEL_DECAY = .72
ATTACK = .075
EQ_DB = (-90, -21, -7, -3, -1, -1, 0, 0, -1, -9, -25, -90)
# 活字と金具が当たる瞬間の短い共鳴の強さと、部分音 (Hz, 振幅, 1/e 減衰時間 ms)。振幅の符号で初期位相を反転。
EDGE_LEVEL = {"portable": .93, "office": .38, "electric": 1.05}
EDGE = {
    "portable": ((2660, -.47, 3.6), (4370, .56, 2.8), (5610, .80, 2.1), (6660, -.54, 1.6)),
    "office": ((2160, .46, 4.4), (3370, -.55, 3.5), (4780, .81, 2.9), (6220, -.54, 2.1)),
    "electric": ((3190, .49, 3.1), (4560, -.58, 2.6), (5370, .81, 2.0), (6840, -.58, 1.5)),
}


def frames(ms):
    return round(ms * RATE / 1000)


def noise(rng, n, center, width):
    """滑らかな帯域特性の雑音。包絡を掛ける前の分散を揃える。"""
    freq = np.fft.rfftfreq(n, 1 / RATE)
    shape = np.exp(-.5 * ((freq - center) / width) ** 2)
    raw = np.fft.irfft(np.fft.rfft(rng.standard_normal(n)) * shape, n)
    return raw / np.std(raw)


def modes(t, table, pitch, duration=1.):
    return sum(amp * np.exp(-t / (decay * duration)) * np.sin(2 * np.pi * hz * pitch * t / 1000)
               for hz, amp, decay in table)


def synth(name, role):
    m = MACHINES[name]
    kind = role.split("-")[0]
    index = ("key", "erase", "break").index(kind)
    rng = np.random.default_rng([SEED, m.seeds[index], ROLES.index(role)])
    n = frames(m.lengths[index])
    x = np.zeros(n)
    body, steel, grit, rebound, drive = m.mix

    def hit(part, at, level, pitch=1., texture=1.):
        b, s, weights, tau = PARTS[part]
        i = frames(at)
        dst = x[i:i + frames(123)]
        t = np.arange(len(dst)) * 1000 / RATE
        # 同じ筐体の周波数は固定し、当たる金具と打撃の質感だけ変える。
        tap = b * body * modes(t, m.body, 1., BODY_DECAY)
        tap += s * steel * modes(t, m.steel, pitch, STEEL_DECAY)
        edge = EDGE_LEVEL[name] * (.55 if kind == "erase" else 1.)
        tap += s * edge * modes(t, EDGE[name], pitch)
        for j, ((hz, width), weight) in enumerate(zip(BANDS, weights)):
            burst = noise(rng, len(t), hz * pitch, width)
            tap += grit * texture * weight * burst * np.exp(-t * (1 + .48*j) / tau)
        if kind == "erase":
            tap *= np.exp(-t / ERASE[3])
        dst += level * tap * (1 - np.exp(-t / ATTACK)) * np.clip((123 - t) / 6, 0, 1)

    def friction(at, length, level, hz, width):
        i = frames(at)
        dst = x[i:i + frames(length)]
        u = np.arange(len(dst)) / (len(dst) - 1)
        dst += level * np.sin(np.pi * u) ** 1.4 * noise(rng, len(dst), hz, width)

    if kind == "key":
        pitch, dt, dr, texture, ret = KEYS[ROLES.index(role)]
        strike = m.travel + dt
        back = m.release + dr
        hit("cap", 0, .69, pitch)
        hit("link", strike * .53, .43, pitch * .93)
        hit("strike", strike, 1., pitch, texture)
        hit("pawl", strike + 4.4, .38, 1.06 * pitch)
        hit("stop", back, rebound * ret, .96)
        hit("link", back + 5.7, .54 * rebound, pitch)
        if drive:
            # 凸輪とクラッチがかみ合い、活字を戻すまでの短い摺動音。
            friction(2, back + 5, drive * .36, 830, 355)
            for j, offset in enumerate((1.8, 5.2, 9.1, 13.6, 18.8)):
                hit("link", strike + offset, drive * (.9 - j * .12), 1.08)
    elif kind == "erase":
        # 逆送りの爪だけが動く。紙を打たない。
        hit("pawl", 0, ERASE[0], 1.12)
        hit("link", m.travel * .85, ERASE[1], .94)
        hit("cap", m.release * .63, ERASE[2], 1.03)
    else:
        teeth, span, _, _ = m.feed
        hit("stop", 0, .89)
        hit("roller", 14, 1.04)
        friction(10, span, .116, 985, 635)
        friction(15, span - 10, .037, 5760, 2000)
        for j, u in enumerate(np.linspace(0, 1, teeth)):
            at = 26 + (span - 43) * (.76*u + .24*u*u) + rng.uniform(-1.5, 1.5)
            hit("pawl", at, rng.uniform(.36, .66), rng.uniform(.94, 1.06))
            hit("link", at + 3.3, .21, .91)
        hit("roller", span, 1.21)
        hit("stop", span + 9, .61)
        hit("pawl", span + 46, .13, 1.1)

    x = finish(x, kind, EQ_DB)
    x *= 32768 * 10 ** (PEAK_DB[kind] / 20) / np.max(np.abs(x))
    if kind == "break":
        bell = bell_only(name)
        x[-len(bell):] += bell
    return pcm16(x)


def pcm16(x):
    if not np.all(np.isfinite(x)) or np.max(np.abs(x)) >= 32766.5:
        raise ValueError("PCM の範囲外")
    return np.rint(x).astype("<i2")


def bell_only(name):
    m = MACHINES[name]
    _, span, hz, level = m.feed
    start = frames(span + 46)
    x = np.zeros(frames(m.lengths[2]))
    t = np.arange(len(x) - start) * 1000 / RATE
    x[start:] = level * (1 - np.exp(-t / .65)) * modes(t, BELL, hz)
    # フィルタの立ち上がりを 1 ms 残す。
    y = finish(x, "break", BELL_EQ_DB)[start - frames(1):] * BELL_SCALE[name]
    y[:24] *= np.sin(np.linspace(0, np.pi/2, 24)) ** 2
    return pcm16(y)


def finish(x, kind, eq):
    n = len(x)

    # 前後に余白を置き、イコライザーの応答が音の反対側へ回り込むのを防ぐ。
    pad = frames(30)
    padded = np.pad(x, pad)
    f = np.fft.rfftfreq(len(padded), 1 / RATE)
    gain = 10 ** (np.interp(f, EQ_HZ, eq) / 20)
    x = np.fft.irfft(np.fft.rfft(padded) * gain, len(padded))[pad:pad+n]
    window = np.ones(n)
    window[:8] = np.sin(np.linspace(0, np.pi/2, 8)) ** 2
    fade = frames(48 if kind == "break" else 14)
    window[-fade:] = np.cos(np.linspace(0, np.pi/2, fade)) ** 2
    return (x - np.average(x, weights=window)) * window


def wav_bytes(pcm):
    buf = io.BytesIO()
    with wave.open(buf, "wb") as out:
        out.setparams((1, 2, RATE, 0, "NONE", ""))
        out.writeframes(pcm.tobytes())
    return buf.getvalue()


def render():
    return {f"{name}-{role}.wav": wav_bytes(synth(name, role)) for name in MACHINES for role in ROLES}


def db(value):
    return 20 * np.log10(value) if value else -np.inf


def problems(data, kind):
    """What of the sound's conditions (docs/design/2026-12-25-typewriter-sound.md, 4.2) a WAV breaks."""
    size = len(data) - 44
    header = struct.pack("<4sI4s4sIHHIIHH4sI", b"RIFF", size + 36, b"WAVE", b"fmt ", 16, 1, 1, RATE,
                         RATE * 2, 2, 16, b"data", size)
    if size <= 0 or size % 2 or data[:44] != header:
        return ["not a plain 16-bit 48 kHz mono PCM file"]
    pcm = np.frombuffer(data, dtype="<i2", offset=44).astype(np.int32)
    level = np.abs(pcm) / 32768
    checks = {
        "too long": len(pcm) <= frames(MAX_MS[kind]),
        "more than 2 ms of silence at the start": np.flatnonzero(level >= level.max() * .01)[0] <= frames(2),
        "does not end in silence": db(level[-48:].max()) <= -60 and pcm[-1] == 0,
        "peak is off": abs(db(level.max()) - PEAK_DB[kind]) <= .2,
        "direct current": db(abs(pcm.mean()) / 32768) <= -60,
    }
    return [name for name, held in checks.items() if not held]


def check():
    first, second = render(), render()
    committed = {path.name: path.read_bytes() for path in SOUNDS.iterdir()}
    found = [f"{name}: in only one of the folder and the script" for name in sorted(committed.keys() ^ first.keys())]
    for name in sorted(committed.keys() & first.keys()):
        if not first[name] == second[name] == committed[name]:
            found.append(f"{name}: the rendered bytes differ")
        found += [f"{name}: {problem}" for problem in problems(committed[name], name.split("-")[1].split(".")[0])]
    for line in found:
        print(line, file=sys.stderr)
    print(f"Typing sounds: {len(committed)} files, {len(found)} problem(s), numpy {np.__version__}")
    return int(bool(found))


def main():
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--write", type=Path, metavar="DIR")
    args = parser.parse_args()
    if args.check:
        return check()
    args.write.mkdir(parents=True, exist_ok=True)
    for name, data in render().items():
        (args.write / name).write_bytes(data)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
