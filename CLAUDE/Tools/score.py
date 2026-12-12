"""The score of "Harmony" - one source of truth for the music and for the light.

Everything is written in seconds from the moment Space is pressed. make_audio.py renders it
to sound, and export_shader_header() writes the same events to Shaders/HarmonyScore.ush so
that the picture moves exactly with what is heard.

The instrument in the painting has five strings, so the piece is built on five open strings
tuned in fifths: C2 G2 D3 A3 E4. It opens with someone tuning them and closes by plucking
them again - together they ring as one chord.
"""
import math
import os
import random

from harmony_common import SHADERS

NOTE_INDEX = {"C": 0, "C#": 1, "Db": 1, "D": 2, "D#": 3, "Eb": 3, "E": 4, "F": 5, "F#": 6,
              "Gb": 6, "G": 7, "G#": 8, "Ab": 8, "A": 9, "A#": 10, "Bb": 10, "B": 11}


def hz(name):
    pitch, octave = name[:-1], int(name[-1])
    midi = 12 * (octave + 1) + NOTE_INDEX[pitch]
    return 440.0 * 2 ** ((midi - 69) / 12)


# --------------------------------------------------------------------------
# Places in the painting (u, v in the rectified image; v is down) and radius in units of
# the painting's height.
# --------------------------------------------------------------------------
OPEN_STRINGS = ["C2", "G2", "D3", "A3", "E4"]          # left to right in the painting
STRING_U0 = 0.1362          # u of the leftmost string at v = 0
STRING_DU = 0.00605         # spacing between strings
STRING_SLOPE = 0.0522       # du / dv - the neck leans a little to the right
STRING_V_END = 0.786        # where the strings meet the tailpiece

CELLO_CENTRE = (0.190, 0.700)

FRUITS = [
    # (u, v, radius)
    (0.0236, 0.8334, 0.034),   # 0  far-left fruit
    (0.0606, 0.9005, 0.036),   # 1  left fruit
    (0.6580, 0.8340, 0.030),   # 2  plate, top
    (0.6460, 0.8710, 0.030),   # 3  plate, left
    (0.6910, 0.8690, 0.030),   # 4  plate, right
    (0.7681, 0.9356, 0.034),   # 5  fruit beside the vase
    (0.4696, 0.7012, 0.020),   # 6  small red fruit
    (0.4680, 0.5650, 0.034),   # 7  dried lotus leaf
    (0.5625, 0.8250, 0.016),   # 8  tiny fruit by the cup
    (0.5332, 0.9112, 0.022),   # 9  green berries
    (0.4908, 0.9405, 0.022),   # 10 berries, bottom
    (0.4483, 0.8807, 0.014),   # 11 berry
    (0.7658, 0.5198, 0.045),   # 12 seed pod, left of the bouquet
    (0.9555, 0.5583, 0.045),   # 13 seed pod, right of the bouquet
    (0.2989, 0.9233, 0.014),   # 14 berry by the egg
    (0.5846, 0.9242, 0.012),   # 15 berry
]
PLUCK_SPOTS = [0, 1, 2, 3, 4, 5, 6, 9]                  # fruit a live Space press may land on
PLUCK_NOTES = ["D3", "F3", "G3", "A3", "C4", "D4", "F4", "A4"]

VESSELS = [
    # (u, v of the rim centre, half width of the rim in u)
    (0.4000, 0.7610, 0.057),   # 0 small bowl
    (0.5920, 0.7140, 0.053),   # 1 cup
    (0.6740, 0.8660, 0.076),   # 2 plate
    (0.8780, 0.6100, 0.020),   # 3 vase (its mouth)
]

BLOSSOMS = [
    (0.6584, 0.2354),  # 0 lotus pod - the moon of the picture
    (0.7783, 0.3942), (0.7591, 0.4270), (0.8399, 0.4482), (0.8600, 0.4503), (0.8719, 0.4647),
    (0.8924, 0.4620), (0.9107, 0.4520), (0.9318, 0.4690), (0.8470, 0.4714), (0.9173, 0.4862),
    (0.8643, 0.5113), (0.9280, 0.5054), (0.8645, 0.5501),
]

FIGURE_CENTRE = (0.627, 0.585)
LOTUS_POD = BLOSSOMS[0]

# --------------------------------------------------------------------------
# Form
# --------------------------------------------------------------------------
ACT_TUNING = 2.0        # I   the strings are tuned, one by one
ACT_RESONANCE = 15.0    # II  the cello sings; each note is a ripple that uncovers the picture
ACT_ANSWER = 31.0       # III bowls, fruit and flowers answer
ACT_HARMONY = 47.0      # IV  everything sounds together and spills onto the wall
ACT_AFTERGLOW = 63.0    # V   the light folds back into the frame
SHOW_END = 77.0


def string_for(freq):
    """Which of the five strings a bowed pitch is played on."""
    best = 0
    for i, name in enumerate(OPEN_STRINGS):
        if freq >= hz(name) * 0.97:
            best = i
    return best


def build():
    rng = random.Random(1931)
    bows = []      # (t, dur, note, amp, kind)  kind: 0 open-string tuning, 1 melody, 2 bass
    chimes = []    # (t, vessel, note, amp)
    fruits = []    # (t, fruit, note, amp)
    bells = []     # (t, blossom, note, amp)
    string_plucks = []  # (t, string, amp)
    pads = []      # (t, dur, [notes], amp)
    booms = []     # (t, amp)
    whooshes = []  # (t_peak, dur, amp)

    # ---- I. Tuning ----------------------------------------------------
    bows += [
        (2.0, 4.4, "A3", 0.55, 0),
        (4.6, 4.4, "D3", 0.60, 0),
        (7.2, 4.6, "G2", 0.66, 0),
        (9.8, 5.4, "C2", 0.74, 0),
        (12.2, 3.2, "E4", 0.36, 0),
    ]
    pads += [(8.0, 8.5, ["C2", "G2", "D3", "A3"], 0.10)]

    # ---- II. Resonance ------------------------------------------------
    melody = [(15.0, 2.1, "D3"), (17.0, 2.1, "F3"), (19.0, 3.1, "A3"), (22.0, 1.1, "G3"),
              (23.0, 1.1, "F3"), (24.0, 2.1, "E3"), (26.0, 1.6, "D3"), (27.5, 1.6, "C3"),
              (29.0, 3.4, "D3")]
    for t, d, n in melody:
        bows.append((t, d, n, 0.80, 1))
    pads += [(14.5, 9.0, ["D2", "A2", "D3", "F3"], 0.16),
             (22.8, 4.8, ["Bb1", "Bb2", "D3", "F3"], 0.16),
             (27.0, 2.6, ["C2", "G2", "C3", "E3"], 0.15),
             (29.0, 3.6, ["D2", "A2", "D3", "F3"], 0.17)]

    # ---- III. Answer --------------------------------------------------
    for t, d, n, a in [(31.0, 4.3, "D2", 0.62), (35.0, 4.3, "F2", 0.64),
                       (39.0, 4.3, "G2", 0.68), (43.0, 4.4, "A2", 0.74)]:
        bows.append((t, d, n, a, 2))
    pads += [(31.0, 4.4, ["D3", "F3", "A3"], 0.13), (35.0, 4.4, ["F3", "A3", "C4"], 0.14),
             (39.0, 4.4, ["G3", "Bb3", "D4"], 0.15), (43.0, 4.6, ["A3", "D4", "E4"], 0.17)]
    chimes += [(31.0, 0, "A4", 0.80), (32.6, 1, "D4", 0.80), (34.2, 2, "F4", 0.75),
               (36.6, 3, "D3", 0.85), (39.0, 0, "G4", 0.70), (41.0, 1, "D4", 0.70),
               (43.0, 2, "A4", 0.70), (45.0, 3, "E3", 0.80)]
    answer = [
        (35.0, "D4", 2), (35.5, "F4", 3), (36.0, "A4", 4), (37.0, "G4", 5), (37.5, "F4", 6),
        (38.0, "D4", 0), (39.0, "C4", 1), (39.5, "D4", 9), (40.0, "F4", 2), (40.5, "A4", 4),
        (41.0, "C5", 7), (41.5, "A4", 3), (42.0, "G4", 5), (43.0, "A4", 6), (43.25, "C5", 10),
        (43.5, "D5", 7), (44.0, "C5", 2), (44.5, "A4", 3), (45.0, "G4", 4), (45.5, "A4", 5),
        (46.0, "C5", 0), (46.25, "D5", 1), (46.5, "F5", 9), (46.75, "A5", 7),
    ]
    for i, (t, n, f) in enumerate(answer):
        fruits.append((t, f, n, 0.62 + 0.28 * (t - 35.0) / 12.0))
    bell_line = [(41.0, "D6"), (41.6, "A5"), (42.4, "C6"), (43.0, "D6"), (43.4, "F6"),
                 (44.0, "E6"), (44.5, "C6"), (45.0, "A5"), (45.33, "D6"), (45.66, "F6"),
                 (46.0, "A6"), (46.33, "G6"), (46.66, "E6")]
    for i, (t, n) in enumerate(bell_line):
        bells.append((t, 1 + (i * 5) % (len(BLOSSOMS) - 1), n, 0.55))

    # ---- IV. Harmony --------------------------------------------------
    whooshes.append((47.0, 2.4, 0.5))
    booms.append((47.0, 0.9))
    chords = [
        (47.0, ["D3", "A3", "D4", "F4", "A4", "F4", "D4", "A3"], ["D3", "F3", "A3", "D4"], "D2", ["D5", "F5", "A5", "D6", "F6", "A6"]),
        (51.0, ["Bb2", "F3", "Bb3", "D4", "F4", "D4", "Bb3", "F3"], ["Bb2", "D3", "F3", "Bb3"], "Bb2", ["D5", "F5", "Bb5", "D6", "F6"]),
        (55.0, ["F3", "C4", "F4", "A4", "C5", "A4", "F4", "C4"], ["C3", "F3", "A3", "C4"], "F2", ["C5", "F5", "A5", "C6", "F6", "A6"]),
        (59.0, ["C3", "G3", "C4", "E4", "G4", "E4", "C4", "G3"], ["C3", "E3", "G3", "C4"], "C2", ["E5", "G5", "C6", "E6", "G6"]),
    ]
    fruit_cycle = [0, 6, 2, 9, 4, 1, 3, 5, 7, 10, 2, 11, 4, 13, 3, 12]
    step = 0
    for ci, (t0, ost, pad_notes, bass, bell_set) in enumerate(chords):
        swell = 0.20 + 0.03 * ci
        pads.append((t0 - 0.3, 4.6, pad_notes, swell))
        bows.append((t0, 4.25, bass, 0.70 + 0.04 * ci, 2))
        for k, n in enumerate(ost):
            t = t0 + 0.5 * k
            fruits.append((t, fruit_cycle[step % len(fruit_cycle)], n, 0.78 + 0.05 * ci))
            step += 1
        # bells answer on the off-beats, denser every bar
        for k in range(8):
            if rng.random() < 0.55 + 0.1 * ci:
                bells.append((t0 + 0.25 + 0.5 * k, rng.randrange(len(BLOSSOMS)), rng.choice(bell_set), 0.5 + 0.06 * ci))
        chimes.append((t0, ci % 4, {0: "D4", 1: "Bb3", 2: "F4", 3: "G4"}[ci], 0.85))
        chimes.append((t0 + 2.0, (ci + 2) % 4, {0: "A4", 1: "F4", 2: "C5", 3: "E4"}[ci], 0.6))
    for t, d, n in [(47.0, 1.6, "A3"), (48.5, 2.6, "D4"), (51.0, 1.6, "F4"), (52.5, 1.1, "D4"),
                    (53.5, 1.6, "Bb3"), (55.0, 1.6, "C4"), (56.5, 1.1, "A3"), (57.5, 1.6, "F3"),
                    (59.0, 1.6, "G3"), (60.5, 2.7, "E4")]:
        bows.append((t, d, n, 0.95, 1))

    # ---- V. Afterglow -------------------------------------------------
    whooshes.append((63.0, 2.2, 0.55))
    booms.append((63.0, 1.0))
    bows.append((63.0, 5.2, "D4", 0.85, 1))
    bows.append((63.0, 5.6, "D2", 0.72, 2))
    pads.append((62.7, 6.0, ["D2", "A2", "D3", "E3", "A3"], 0.26))
    for vi, n in enumerate(["D4", "A4", "E4", "D3"]):
        chimes.append((63.0 + 0.12 * vi, vi, n, 0.9))
    for i, n in enumerate(["A6", "E6", "D6", "A5", "E5", "D5"]):
        bells.append((63.5 + 0.5 * i, (3 + i * 2) % len(BLOSSOMS), n, 0.6 - 0.05 * i))
    # the five strings, plucked from the top down: the tuning comes back as a chord
    for i, t in enumerate([67.0, 67.8, 68.6, 69.4, 70.3]):
        string_plucks.append((t, 4 - i, 0.9 - 0.05 * i))
    pads.append((67.0, 7.0, ["C2", "G2", "D3", "A3", "E4"], 0.20))
    bows.append((70.3, 4.6, "C2", 0.50, 0))
    bows.append((70.5, 4.2, "G2", 0.36, 0))

    bows.sort()
    chimes.sort()
    fruits.sort()
    bells.sort()
    return dict(bows=bows, chimes=chimes, fruits=fruits, bells=bells, string_plucks=string_plucks,
                pads=pads, booms=booms, whooshes=whooshes)


# --------------------------------------------------------------------------
# Shader export
# --------------------------------------------------------------------------

def _array(name, rows, width=4):
    body = ",\n".join("\tfloat%d(%s)" % (width, ", ".join("%.5f" % x for x in r)) for r in rows)
    return "static const int %s_COUNT = %d;\nstatic const float%d %s[%d] = {\n%s\n};\n" % (
        name, len(rows), width, name, len(rows), body)


def export_shader_header(score=None):
    score = score or build()
    out = ["// Generated by Tools/score.py - do not edit by hand.",
           "// The score of the show: the same events the audio is rendered from.", ""]
    out.append("#define HM_ACT_TUNING %.3f" % ACT_TUNING)
    out.append("#define HM_ACT_RESONANCE %.3f" % ACT_RESONANCE)
    out.append("#define HM_ACT_ANSWER %.3f" % ACT_ANSWER)
    out.append("#define HM_ACT_HARMONY %.3f" % ACT_HARMONY)
    out.append("#define HM_ACT_AFTERGLOW %.3f" % ACT_AFTERGLOW)
    out.append("#define HM_SHOW_END %.3f" % SHOW_END)
    out.append("#define HM_STRING_U0 %.5f" % STRING_U0)
    out.append("#define HM_STRING_DU %.5f" % STRING_DU)
    out.append("#define HM_STRING_SLOPE %.5f" % STRING_SLOPE)
    out.append("#define HM_STRING_V_END %.5f" % STRING_V_END)
    out.append("#define HM_CELLO_CENTRE float2(%.4f, %.4f)" % CELLO_CENTRE)
    out.append("#define HM_FIGURE_CENTRE float2(%.4f, %.4f)" % FIGURE_CENTRE)
    out.append("#define HM_LOTUS_POD float2(%.4f, %.4f)" % LOTUS_POD)
    out.append("")
    out.append(_array("HM_FRUIT", [(u, v, r, 0.0) for u, v, r in FRUITS]))
    out.append(_array("HM_PLUCK_SPOT", [(float(i), 0, 0, 0) for i in PLUCK_SPOTS]))
    out.append(_array("HM_VESSEL", [(u, v, w, 0.0) for u, v, w in VESSELS]))
    out.append(_array("HM_BLOSSOM", [(u, v, 0.0, 0.0) for u, v in BLOSSOMS]))

    # Bowed notes: (start, duration, string, amplitude) + kind in a second array.
    bow_rows, bow_kind = [], []
    for t, d, n, a, kind in score["bows"]:
        bow_rows.append((t, d, float(string_for(hz(n))), a))
        bow_kind.append((float(kind), math.log2(hz(n) / 65.41), 0.0, 0.0))
    out.append(_array("HM_BOW", bow_rows))
    out.append(_array("HM_BOW_INFO", bow_kind))
    out.append(_array("HM_CHIME", [(t, float(v), a, math.log2(hz(n) / 146.83)) for t, v, n, a in score["chimes"]]))
    out.append(_array("HM_FRUIT_NOTE", [(t, float(f), a, math.log2(hz(n) / 146.83)) for t, f, n, a in score["fruits"]]))
    out.append(_array("HM_BELL", [(t, float(b), a, math.log2(hz(n) / 880.0)) for t, b, n, a in score["bells"]]))
    out.append(_array("HM_STRING_PLUCK", [(t, float(s), a, 0.0) for t, s, a in score["string_plucks"]]))
    out.append(_array("HM_BOOM", [(t, a, 0.0, 0.0) for t, a in score["booms"]]))
    path = os.path.join(SHADERS, "HarmonyScore.ush")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    export_cpp_header("\n".join(out))
    return path


def export_cpp_header(shader_text):
    """The same score for the C++ simulations (Source/Harmony/HarmonyScoreData.h)."""
    import re
    lines = ["// Generated by Tools/score.py - do not edit by hand.", "#pragma once", "", "namespace HmScore", "{"]
    for m in re.finditer(r"#define (HM_\w+) ([-0-9.]+)\n", shader_text):
        lines.append("\tconstexpr float %s = %sf;" % (m.group(1)[3:], m.group(2)))
    for m in re.finditer(r"static const float4 (HM_\w+)\[(\d+)\] = \{\n(.*?)\n\};", shader_text, re.S):
        rows = re.findall(r"float4\(([^)]*)\)", m.group(3))
        lines.append("\tconstexpr int %s_COUNT = %s;" % (m.group(1)[3:], m.group(2)))
        lines.append("\tstatic const float %s[%s][4] = {" % (m.group(1)[3:], m.group(2)))
        for r in rows:
            lines.append("\t\t{ %s }," % ", ".join(v.strip() + "f" for v in r.split(",")))
        lines.append("\t};")
    lines.append("}")
    with open(os.path.join(SHADERS, "..", "Source", "Harmony", "HarmonyScoreData.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    s = build()
    print({k: len(v) for k, v in s.items()})
    print("header ->", export_shader_header(s))
