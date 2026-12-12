"""Step 3: render the music of the show.

Everything is synthesised here from the score - no samples, no recordings:
  bowed strings   additive saw through the resonances of a cello body, with vibrato and bow noise
  plucks          decaying harmonics of a string plucked near its end, plus a round wooden tone
  bowls           struck-metal partials that beat slowly against each other
  blossoms        small glass bells
  pads, a soft boom and a breath of noise for the turns of the form
and a synthetic hall (band-limited decaying noise) to put them in one room.

Outputs (Tools/build/audio): Harmony_Show.wav and Pluck_00..07.wav (interactive notes).
"""
import os
import wave

import numpy as np
from scipy import signal

import score as sc
from harmony_common import BUILD

SR = 48000
OUT = os.path.join(BUILD, "audio")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(7)


# --------------------------------------------------------------------------
# helpers
# --------------------------------------------------------------------------

def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0 + 1e-9), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def body_gain(f):
    """Rough frequency response of a cello body: air and wood modes, then the bridge hill."""
    def g(c, w):
        return np.exp(-0.5 * ((f - c) / w) ** 2)
    r = 0.34 + 1.0 * g(185, 45) + 0.9 * g(285, 60) + 0.62 * g(470, 110) + 0.46 * g(900, 260) + 0.50 * g(2300, 900)
    return r / (1.0 + (f / 4200.0) ** 4)


def lowpass_noise(n, cutoff, order=2):
    sos = signal.butter(order, cutoff, btype="low", fs=SR, output="sos")
    return signal.sosfilt(sos, rng.standard_normal(n))


def band_noise(n, lo, hi, order=2):
    sos = signal.butter(order, [lo, hi], btype="band", fs=SR, output="sos")
    return signal.sosfilt(sos, rng.standard_normal(n))


def pan_gains(pan):
    """Equal-power pan, pan in [-1, 1]."""
    a = (np.clip(pan, -1, 1) + 1) * 0.25 * np.pi
    return np.cos(a), np.sin(a)


class Mix:
    def __init__(self, seconds):
        self.n = int(seconds * SR)
        self.dry = np.zeros((self.n, 2))
        self.send = np.zeros((self.n, 2))

    def add(self, mono, t0, pan=0.0, dry=1.0, wet=0.3):
        i0 = int(round(t0 * SR))
        if i0 >= self.n:
            return
        if i0 < 0:
            mono = mono[-i0:]
            i0 = 0
        m = mono[: self.n - i0]
        gl, gr = pan_gains(pan)
        self.dry[i0:i0 + len(m), 0] += m * gl * dry
        self.dry[i0:i0 + len(m), 1] += m * gr * dry
        self.send[i0:i0 + len(m), 0] += m * gl * wet
        self.send[i0:i0 + len(m), 1] += m * gr * wet

    def add_stereo(self, st, t0, dry=1.0, wet=0.3):
        i0 = int(round(t0 * SR))
        if i0 < 0:
            st = st[-i0:]
            i0 = 0
        m = st[: self.n - i0]
        self.dry[i0:i0 + len(m)] += m * dry
        self.send[i0:i0 + len(m)] += m * wet


def make_hall(rt60=3.1, length=4.2, seed=11):
    r = np.random.default_rng(seed)
    n = int(length * SR)
    t = np.arange(n) / SR
    ir = np.zeros((n, 2))
    for lo, hi, k in ((70, 350, 1.18), (350, 1400, 1.0), (1400, 3800, 0.66), (3800, 9000, 0.36)):
        sos = signal.butter(2, [lo, hi], btype="band", fs=SR, output="sos")
        nz = signal.sosfilt(sos, r.standard_normal((n, 2)), axis=0)
        ir += nz * np.exp(-6.91 * t / (rt60 * k))[:, None]
    ir *= (1.0 - np.exp(-t / 0.010))[:, None]
    pre = int(0.022 * SR)
    ir = np.concatenate([np.zeros((pre, 2)), ir])
    return ir / np.sqrt((ir ** 2).sum(0).mean())


HALL = make_hall()


def master(mix, peak=0.89):
    wet = np.stack([signal.fftconvolve(mix.send[:, c], HALL[:, c])[: mix.n] for c in range(2)], -1)
    out = mix.dry + wet * 0.34
    # gentle high-pass so the low strings do not rumble through a small projector speaker
    sos = signal.butter(2, 32, btype="high", fs=SR, output="sos")
    out = signal.sosfilt(sos, out, axis=0)
    out = out / np.max(np.abs(out)) * 1.25
    out = np.tanh(out) / np.tanh(1.25) * peak
    return out


def write_wav(path, stereo):
    data = np.clip(stereo, -1, 1)
    # triangular dither
    d = (rng.random(data.shape) - rng.random(data.shape)) / 32768.0
    pcm = np.round((data + d) * 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())


# --------------------------------------------------------------------------
# voices
# --------------------------------------------------------------------------

def bowed(freq, dur, amp, attack=0.45, release=0.9, vib=0.0055, vib_delay=0.55, soft=False):
    n = int((dur + release) * SR)
    t = np.arange(n) / SR
    env = np.sin(0.5 * np.pi * np.clip(t / attack, 0, 1)) ** 2
    env *= 0.86 + 0.14 * np.sin(np.pi * np.clip(t / dur, 0, 1))
    env *= np.cos(0.5 * np.pi * np.clip((t - dur) / release, 0, 1)) ** 2
    env *= 1.0 + 0.04 * lowpass_noise(n, 6.0) / 0.02 * 0.02

    ph0 = rng.uniform(0, 2 * np.pi)
    rate = 5.2 + 0.35 * np.sin(2 * np.pi * 0.21 * t + ph0)
    vibrato = vib * smooth(vib_delay, vib_delay + 0.9, t) * np.sin(2 * np.pi * np.cumsum(rate) / SR + ph0)
    jitter = 0.0012 * lowpass_noise(n, 9.0) / 0.02 * 0.02
    f_inst = freq * (1.0 + vibrato + jitter)
    phase = 2 * np.pi * np.cumsum(f_inst) / SR

    nh = int(min(44, 9500 // freq))
    out = np.zeros(n)
    norm = 0.0
    tilt = 1.25 if soft else 1.0
    for h in range(1, nh + 1):
        a = body_gain(h * f_inst) / h ** tilt
        a = a * env ** (0.32 * np.sqrt(h - 1.0))
        out += a * np.sin(h * phase + (0.0 if h < 3 else rng.uniform(0, 0.6)))
        norm += float(body_gain(h * freq)) / h ** tilt
    out = out / norm * env
    bow = band_noise(n, 900, 5200) * env * (0.035 if not soft else 0.05)
    return (out + bow) * amp


def plucked(freq, amp, dur=3.0, wood=0.0, bright=1.0):
    n = int(dur * SR)
    t = np.arange(n) / SR
    tau1 = float(np.clip(1.5 * (196.0 / freq) ** 0.5, 0.35, 2.4))
    nh = int(min(28, 9000 // freq))
    out = np.zeros(n)
    norm = 0.0
    for h in range(1, nh + 1):
        a = abs(np.sin(h * np.pi * 0.17)) / h ** (1.55 / bright) * float(body_gain(h * freq)) ** 0.6
        tau = tau1 / (1.0 + 0.33 * (h - 1))
        fh = h * freq * np.sqrt(1 + 9e-5 * h * h)
        out += a * np.exp(-t / tau) * np.sin(2 * np.pi * fh * t)
        norm += a
    out /= norm
    if wood > 0:
        out += wood * (0.7 * np.exp(-t / (tau1 * 1.2)) * np.sin(2 * np.pi * freq * t)
                       + 0.10 * np.exp(-t / 0.12) * np.sin(2 * np.pi * 4.0 * freq * t))
    click = lowpass_noise(n, 1800) * np.exp(-t / 0.004) * 0.6
    out = (out + click) * (1 - np.exp(-t / 0.0015))
    fade = np.cos(0.5 * np.pi * np.clip((t - (dur - 0.3)) / 0.3, 0, 1)) ** 2
    return out * fade * amp


def bowl(freq, amp, dur=7.0):
    n = int(dur * SR)
    t = np.arange(n) / SR
    out = np.zeros(n)
    for ratio, a, tau, beat in ((1.0, 1.0, 4.6, 0.7), (2.76, 0.42, 2.9, 1.3), (5.40, 0.20, 1.5, 2.1), (8.93, 0.08, 0.8, 3.0)):
        f = freq * ratio
        if f > 12000:
            continue
        out += a * np.exp(-t / tau) * (np.sin(2 * np.pi * f * t) + 0.8 * np.sin(2 * np.pi * (f + beat) * t + 1.0)) * 0.55
    out *= (1 - np.exp(-t / 0.012))
    fade = np.cos(0.5 * np.pi * np.clip((t - (dur - 0.5)) / 0.5, 0, 1)) ** 2
    return out * fade * amp


def glass(freq, amp, dur=2.6):
    n = int(dur * SR)
    t = np.arange(n) / SR
    out = np.zeros(n)
    for ratio, a, tau in ((1.0, 1.0, 1.5), (2.0, 0.34, 0.9), (3.01, 0.2, 0.55), (4.2, 0.11, 0.32), (5.43, 0.05, 0.2)):
        f = freq * ratio
        if f > 15000:
            continue
        out += a * np.exp(-t / tau) * np.sin(2 * np.pi * f * t + rng.uniform(0, 6.28))
    out *= (1 - np.exp(-t / 0.002))
    return out * amp


def pad(notes, dur, amp, attack=2.2, release=3.2):
    n = int((dur + release) * SR)
    t = np.arange(n) / SR
    env = smooth(0, attack, t) * (1 - smooth(dur, dur + release, t))
    st = np.zeros((n, 2))
    for name in notes:
        f = sc.hz(name)
        for ch, dets in ((0, (-0.0031, 0.0017)), (1, (0.0029, -0.0013))):
            for det in dets:
                ph = rng.uniform(0, 6.28)
                lfo = 1.0 + 0.18 * np.sin(2 * np.pi * rng.uniform(0.07, 0.19) * t + ph)
                v = np.zeros(n)
                for h, a in ((1, 1.0), (2, 0.42), (3, 0.20), (4, 0.09), (5, 0.05)):
                    if h * f < 2400:
                        v += a * np.sin(2 * np.pi * h * f * (1 + det) * t + ph * h)
                st[:, ch] += v * lfo
    st *= env[:, None] / max(1, len(notes)) * 0.5
    return st * amp


def boom(amp):
    n = int(3.5 * SR)
    t = np.arange(n) / SR
    f = 44 + 40 * np.exp(-t / 0.12)
    out = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.95) * (1 - np.exp(-t / 0.006))
    out += lowpass_noise(n, 160) * np.exp(-t / 0.25) * 2.0
    return out * amp * 0.55


def whoosh(dur, amp):
    n = int((dur + 1.2) * SR)
    t = np.arange(n) / SR
    env = np.where(t < dur, (t / dur) ** 3, np.exp(-(t - dur) / 0.35))
    st = np.stack([band_noise(n, 350, 3200), band_noise(n, 350, 3200)], -1)
    air = np.stack([band_noise(n, 3000, 9000), band_noise(n, 3000, 9000)], -1) * 0.5
    return (st + air * env[:, None]) * env[:, None] * amp * 0.5


def u_pan(u):
    return float(np.clip((u - 0.5) * 1.3, -0.75, 0.75))


# --------------------------------------------------------------------------
# render
# --------------------------------------------------------------------------

def render_show():
    s = sc.build()
    mix = Mix(sc.SHOW_END + 0.4)
    cello_pan = u_pan(sc.CELLO_CENTRE[0])

    # a breath of air while the room goes dark
    n = int(4.0 * SR)
    t = np.arange(n) / SR
    air = np.stack([band_noise(n, 300, 1600), band_noise(n, 300, 1600)], -1) * (np.sin(np.pi * t / 4.0) ** 2)[:, None]
    mix.add_stereo(air * 0.05, 0.0, wet=0.4)

    for t0, dur, note, amp, kind in s["bows"]:
        f = sc.hz(note)
        if kind == 0:      # open string, no vibrato, a patient tuning stroke
            v = bowed(f, dur, amp * 0.55, attack=0.9, release=1.6, vib=0.0, soft=(note == "E4"))
            mix.add(v, t0, pan=cello_pan, dry=0.9, wet=0.42)
        elif kind == 1:    # the singing line
            v = bowed(f, dur, amp * 0.62, attack=0.28, release=0.75, vib=0.0062)
            mix.add(v, t0, pan=cello_pan * 0.6, dry=1.0, wet=0.40)
        else:              # bass
            v = bowed(f, dur, amp * 0.50, attack=0.6, release=1.2, vib=0.003)
            mix.add(v, t0, pan=cello_pan * 0.3, dry=0.9, wet=0.30)

    for t0, vessel, note, amp in s["chimes"]:
        mix.add(bowl(sc.hz(note), amp * 0.30), t0, pan=u_pan(sc.VESSELS[vessel][0]), dry=0.8, wet=0.55)

    for t0, fruit, note, amp in s["fruits"]:
        mix.add(plucked(sc.hz(note), amp * 0.40, dur=2.6, wood=0.55), t0, pan=u_pan(sc.FRUITS[fruit][0]), dry=1.0, wet=0.34)

    for t0, blossom, note, amp in s["bells"]:
        mix.add(glass(sc.hz(note), amp * 0.105), t0, pan=u_pan(sc.BLOSSOMS[blossom][0]) + 0.1, dry=0.7, wet=0.7)

    for t0, string, amp in s["string_plucks"]:
        mix.add(plucked(sc.hz(sc.OPEN_STRINGS[string]), amp * 0.62, dur=4.5, wood=0.15, bright=1.15), t0, pan=cello_pan, dry=1.0, wet=0.5)

    for t0, dur, notes, amp in s["pads"]:
        mix.add_stereo(pad(notes, dur, amp), t0, dry=0.8, wet=0.5)

    for t0, amp in s["booms"]:
        mix.add(boom(amp), t0, pan=0.0, dry=1.0, wet=0.25)

    for t_peak, dur, amp in s["whooshes"]:
        mix.add_stereo(whoosh(dur, amp * 0.16), t_peak - dur, dry=0.8, wet=0.5)

    out = master(mix)
    # make sure the file ends in silence
    tail = int(0.5 * SR)
    out[-tail:] *= np.linspace(1, 0, tail)[:, None]
    write_wav(os.path.join(OUT, "Harmony_Show.wav"), out)
    return out


def render_plucks():
    for i, note in enumerate(sc.PLUCK_NOTES):
        mix = Mix(4.2)
        f = sc.hz(note)
        mix.add(plucked(f, 0.5, dur=2.8, wood=0.6), 0.0, pan=0.0, dry=1.0, wet=0.4)
        mix.add(glass(f * 4.0, 0.05, dur=2.0), 0.005, pan=0.2, dry=0.6, wet=0.8)
        out = master(mix, peak=0.62)
        tail = int(0.4 * SR)
        out[-tail:] *= np.linspace(1, 0, tail)[:, None]
        write_wav(os.path.join(OUT, "Pluck_%02d.wav" % i), out)


def report(out):
    rms = np.sqrt((out ** 2).mean())
    print("show: %.1f s  peak %.2f  rms %.3f (%.1f dBFS)" % (len(out) / SR, np.abs(out).max(), rms, 20 * np.log10(rms)))
    win = int(SR * 4)
    line = []
    for i in range(0, len(out), win):
        seg = out[i:i + win]
        line.append("%4.0f" % (20 * np.log10(np.sqrt((seg ** 2).mean()) + 1e-6)))
    print("rms per 4 s (dBFS):", " ".join(line))


if __name__ == "__main__":
    print("header ->", sc.export_shader_header())
    report(render_show())
    render_plucks()
    print("audio ->", OUT)
