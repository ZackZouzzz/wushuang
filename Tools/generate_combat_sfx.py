#!/usr/bin/env python3
"""
Synthesize 8 realistic cold-steel & armor combat Foley WAVs (44100 Hz, 16-bit mono PCM)
into Tools/GeneratedSFX/ using only the Python standard library.
Zero tonal sine sweeps or electronic 'wah-wah' artifacts.
"""

import math
import os
import random
import struct
import wave

SAMPLE_RATE = 44100
TWO_PI = 2.0 * math.pi


def clamp(val: float, lo: float = -1.0, hi: float = 1.0) -> float:
    return lo if val < lo else (hi if val > hi else val)


def soft_clip(x: float, drive: float = 1.0) -> float:
    return math.tanh(x * drive)


def one_pole_lowpass(samples, cutoff_hz: float, sr: int = SAMPLE_RATE):
    rc = 1.0 / (TWO_PI * max(1.0, cutoff_hz))
    dt = 1.0 / sr
    alpha = dt / (rc + dt)
    out = [0.0] * len(samples)
    y = 0.0
    for i, x in enumerate(samples):
        y += alpha * (x - y)
        out[i] = y
    return out


def one_pole_highpass(samples, cutoff_hz: float, sr: int = SAMPLE_RATE):
    rc = 1.0 / (TWO_PI * max(1.0, cutoff_hz))
    dt = 1.0 / sr
    alpha = rc / (rc + dt)
    out = [0.0] * len(samples)
    y = 0.0
    prev_x = 0.0
    for i, x in enumerate(samples):
        y = alpha * (y + x - prev_x)
        prev_x = x
        out[i] = y
    return out


def one_pole_lowpass_varying(samples, cutoff_fn, sr: int = SAMPLE_RATE):
    """Smooth time-varying one-pole lowpass filter with zero resonance."""
    out = [0.0] * len(samples)
    y = 0.0
    dt = 1.0 / sr
    for i, x in enumerate(samples):
        t = i / sr
        cutoff = clamp(cutoff_fn(t), 25.0, sr * 0.42)
        rc = 1.0 / (TWO_PI * cutoff)
        alpha = dt / (rc + dt)
        y += alpha * (x - y)
        out[i] = y
    return out


def biquad_bandpass_varying(noise, freq_fn, q: float = 0.85, sr: int = SAMPLE_RATE):
    """Time-varying constant-skirt-gain biquad bandpass filter (low Q = natural air, no whine)."""
    out = [0.0] * len(noise)
    x1 = x2 = y1 = y2 = 0.0
    for i, x0 in enumerate(noise):
        t = i / sr
        f0 = clamp(freq_fn(t), 40.0, sr * 0.45)
        w0 = TWO_PI * f0 / sr
        cos_w0 = math.cos(w0)
        alpha = math.sin(w0) / (2.0 * max(0.25, q))

        b0 = alpha
        b1 = 0.0
        b2 = -alpha
        a0 = 1.0 + alpha
        a1 = -2.0 * cos_w0
        a2 = 1.0 - alpha

        inv_a0 = 1.0 / a0
        y0 = (b0 * x0 + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) * inv_a0
        x2, x1 = x1, x0
        y2, y1 = y1, y0
        out[i] = y0
    return out


def white_noise(num_samples: int, seed: int):
    rng = random.Random(seed)
    return [rng.uniform(-1.0, 1.0) for _ in range(num_samples)]


def normalize_and_write_wav(
    filepath: str,
    samples,
    peak: float = 0.92,
    sr: int = SAMPLE_RATE,
    fade_in_sec: float = 0.0005,
):
    n = len(samples)
    if n == 0:
        raise ValueError(f"Empty sample buffer for {filepath}")

    # Remove DC offset
    mean = sum(samples) / n
    centered = [s - mean for s in samples]

    # Short anti-click fade in / fade out (0.5ms default preserves crisp 6ms impact transients)
    fade_in = min(int(fade_in_sec * sr), n // 8)
    fade_out = min(int(0.008 * sr), n // 4)
    for i in range(fade_in):
        centered[i] *= i / max(1, fade_in)
    for i in range(fade_out):
        idx = n - 1 - i
        centered[idx] *= i / max(1, fade_out)

    max_abs = max(abs(s) for s in centered)
    scale = (peak / max_abs) if max_abs > 1e-9 else 1.0

    pcm_frames = bytearray(n * 2)
    for i, s in enumerate(centered):
        val = int(round(clamp(s * scale, -1.0, 1.0) * 32767.0))
        struct.pack_into("<h", pcm_frames, i * 2, val)

    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    with wave.open(filepath, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(pcm_frames)


def synth_blade_swing():
    """~0.24s: natural low-mid filtered noise air-cut whoosh (180-750Hz), zero tonal sine whine."""
    dur = 0.24
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=101)
    noise_edge = white_noise(n, seed=102)

    def whoosh_freq(t):
        u = t / dur
        bell = math.sin(math.pi * (u ** 0.80))
        return 185.0 + 545.0 * (bell ** 1.15)  # 185 -> 730 -> 185 Hz

    # Low-Q bandpass + one-pole lowpass smoothing: pure rushing air, no whistling resonance
    whoosh = one_pole_lowpass(biquad_bandpass_varying(noise, whoosh_freq, q=0.78), 880.0)
    air_low = one_pole_highpass(one_pole_lowpass(noise, 340.0), 90.0)
    # Subtle broadband blade-edge air slice around apex (pure noise, no sine)
    edge_hiss = one_pole_lowpass(one_pole_highpass(noise_edge, 1400.0), 4200.0)

    out = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur
        env = math.sin(math.pi * (u ** 0.78)) ** 1.35
        apex_env = math.exp(-((u - 0.36) / 0.16) ** 2)

        s = (
            whoosh[i] * 2.6 * env
            + air_low[i] * 1.15 * env
            + edge_hiss[i] * 0.24 * apex_env
        )
        out[i] = soft_clip(s, 1.15)
    return out


def synth_flesh_hit():
    """~0.18s (Hit_Light): crisp 6ms armor crack + damped 92Hz sub thump + short inharmonic steel ring."""
    dur = 0.18
    n = int(dur * SAMPLE_RATE)
    noise_crack = white_noise(n, seed=202)
    noise_body = white_noise(n, seed=203)

    crack = one_pole_highpass(one_pole_lowpass(noise_crack, 6800.0), 1100.0)
    armor_thud = one_pole_lowpass(noise_body, 480.0)

    # Short inharmonic steel blade ring (40-65ms decay)
    steel_modes = [
        (1480.0, 0.22, 0.055),
        (2310.0, 0.16, 0.046),
        (3790.0, 0.10, 0.040),
    ]

    out = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE

        # Crisp 6ms white-noise armor crack
        crack_sig = crack[i] * math.exp(-t / 0.006) * 1.45

        # Deep damped sub-bass thump (fixed 92Hz + 68Hz, ZERO pitch-gliding sine sweeps)
        sub = (
            math.sin(TWO_PI * 92.0 * t) * math.exp(-t / 0.030) * 0.95
            + math.sin(TWO_PI * 68.0 * t + 0.3) * math.exp(-t / 0.042) * 0.50
        )

        # Organic low-passed impact thud noise
        thud = armor_thud[i] * math.exp(-t / 0.024) * 0.85

        # Short inharmonic cold-steel blade ring
        ring = 0.0
        for freq, amp, tau in steel_modes:
            ring += amp * math.sin(TWO_PI * freq * t) * math.exp(-t / tau)

        s = crack_sig + sub + thud + ring
        out[i] = soft_clip(s, 1.45)
    return out


def synth_heavy_hit():
    """~0.30s (Hit_Heavy): crisp 6ms armor crack + deep damped 72Hz sub thump + inharmonic steel ring."""
    dur = 0.30
    n = int(dur * SAMPLE_RATE)
    noise_crack = white_noise(n, seed=303)
    noise_crunch = white_noise(n, seed=304)

    crack = one_pole_highpass(one_pole_lowpass(noise_crack, 7500.0), 1350.0)
    crunch = one_pole_highpass(one_pole_lowpass(noise_crunch, 1950.0), 140.0)
    sub_rumble = one_pole_lowpass(noise_crunch, 260.0)

    # Inharmonic steel cleave ring (50-85ms decay)
    steel_modes = [
        (1480.0, 0.28, 0.085),
        (2310.0, 0.20, 0.068),
        (3790.0, 0.13, 0.050),
    ]

    out = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE

        # Crisp 6ms armor/plate crack
        crack_sig = crack[i] * math.exp(-t / 0.006) * 1.55

        # Deep damped sub-bass thump (fixed 70Hz + 102Hz, ZERO pitch-gliding sweeps)
        sub = (
            math.sin(TWO_PI * 70.0 * t) * math.exp(-t / 0.068) * 1.25
            + math.sin(TWO_PI * 102.0 * t + 0.25) * math.exp(-t / 0.036) * 0.45
        )

        # Heavy armor crunch & low-end impact body
        body = (
            crunch[i] * math.exp(-t / 0.044) * 0.90
            + sub_rumble[i] * math.exp(-t / 0.075) * 0.75
        )

        # Cold-steel ring
        ring = 0.0
        for freq, amp, tau in steel_modes:
            ring += amp * math.sin(TWO_PI * freq * t) * math.exp(-t / tau)

        s = crack_sig + sub + body + ring
        out[i] = soft_clip(s, 1.60)
    return out


def synth_shield_clang():
    """~0.30s: authentic iron shield strike (crisp transient + damped 82Hz wood/iron body + inharmonic plate modes)."""
    dur = 0.30
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=404)
    strike = one_pole_highpass(noise, 1800.0)
    body_noise = one_pole_lowpass(noise, 520.0)

    # Inharmonic iron-rimmed shield partials
    partials = [
        (790.0, 0.44, 0.085),
        (796.5, 0.16, 0.075),
        (1270.0, 0.40, 0.070),
        (1940.0, 0.36, 0.056),
        (2890.0, 0.28, 0.042),
        (4120.0, 0.16, 0.028),
    ]

    out = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE
        metal = 0.0
        for freq, amp, tau in partials:
            metal += amp * math.sin(TWO_PI * freq * t) * math.exp(-t / tau)

        # Fixed damped shield thud (no pitch sweep)
        thud = math.sin(TWO_PI * 82.0 * t) * math.exp(-t / 0.028) * 0.55
        trans = strike[i] * math.exp(-t / 0.006) * 1.25 + body_noise[i] * math.exp(-t / 0.022) * 0.45

        s = metal + thud + trans
        out[i] = soft_clip(s, 1.35)
    return out


def synth_guard_break():
    """~0.44s: heavy shield-splinter noise crack + metallic crunch + deep 60Hz impact drop."""
    dur = 0.44
    n = int(dur * SAMPLE_RATE)
    noise_splinter = white_noise(n, seed=505)
    noise_crunch = white_noise(n, seed=506)

    splinter_hi = one_pole_highpass(noise_splinter, 1900.0)
    splinter_mid = one_pole_highpass(one_pole_lowpass(noise_crunch, 2200.0), 320.0)
    debris_low = one_pole_lowpass(noise_crunch, 480.0)

    # Deterministic shield-splinter micro-cracks across 0.00..0.20s
    rng = random.Random(507)
    bursts = [(0.000, 1.25, 0.008), (0.009, 0.95, 0.011)]
    for k in range(11):
        t0 = 0.018 + k * 0.017 + rng.uniform(-0.004, 0.005)
        amp = rng.uniform(0.40, 0.92) * math.exp(-t0 / 0.13)
        tau = rng.uniform(0.004, 0.011)
        bursts.append((t0, amp, tau))

    # Metallic buckle/rim crunch partials
    crunch_modes = [
        (1120.0, 0.24, 0.072),
        (1790.0, 0.20, 0.055),
        (2680.0, 0.15, 0.042),
        (3910.0, 0.10, 0.030),
    ]

    out = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE

        # Deep 60Hz impact drop (fixed damped sub-bass + low 44Hz weight, ZERO pitch-sweep whine)
        sub_drop = (
            math.sin(TWO_PI * 60.0 * t) * math.exp(-t / 0.115) * 1.25
            + math.sin(TWO_PI * 44.0 * t + 0.4) * math.exp(-t / 0.150) * 0.65
        )

        # Sum shield-splinter cracks
        splinter_env = 0.0
        for t0, amp, tau in bursts:
            dt = t - t0
            if 0.0 <= dt < tau * 6.0:
                splinter_env += amp * math.exp(-dt / tau)

        # Metallic crunch modes
        metal_crunch = 0.0
        for freq, amp, tau in crunch_modes:
            metal_crunch += amp * math.sin(TWO_PI * freq * t) * math.exp(-t / tau)

        s = (
            sub_drop
            + splinter_hi[i] * splinter_env * 1.05
            + splinter_mid[i] * (0.55 * splinter_env + 0.65 * math.exp(-t / 0.060))
            + debris_low[i] * math.exp(-t / 0.095) * 0.70
            + metal_crunch
        )
        out[i] = soft_clip(s, 1.60)
    return out


def synth_parry_ring():
    """~0.52s: authentic steel-on-steel clash (1850/2940/4620/6100Hz inharmonic modes, 180ms ring + crisp transient)."""
    dur = 0.52
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=606)
    spark = one_pole_highpass(noise, 2400.0)
    click = one_pole_highpass(one_pole_lowpass(noise, 6500.0), 1200.0)

    # Authentic cold-steel inharmonic modes with subtle blade-beating pairs (no synthetic LFO)
    partials = [
        (1850.0, 0.56, 0.180),
        (1857.5, 0.22, 0.165),
        (2940.0, 0.48, 0.145),
        (2949.0, 0.16, 0.130),
        (4620.0, 0.34, 0.098),
        (6100.0, 0.24, 0.068),
    ]

    out = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE

        ring = 0.0
        for freq, amp, tau in partials:
            ring += amp * math.sin(TWO_PI * freq * t) * math.exp(-t / tau)

        # Crisp initial steel-on-steel clash transient
        clash_spark = spark[i] * math.exp(-t / 0.006) * 1.35
        clash_click = click[i] * math.exp(-t / 0.003) * 0.95
        # Brief hilt shock (fixed 118Hz, fast 18ms decay)
        hilt_shock = math.sin(TWO_PI * 118.0 * t) * math.exp(-t / 0.018) * 0.30

        s = ring + clash_spark + clash_click + hilt_shock
        out[i] = soft_clip(s, 1.30)
    return out


def synth_oil_explosion():
    """~0.75s: realistic low-passed fire-jar boom + crackling ember noise tail."""
    dur = 0.75
    n = int(dur * SAMPLE_RATE)
    noise_boom = white_noise(n, seed=707)
    noise_ember = white_noise(n, seed=708)

    crack_src = one_pole_highpass(noise_boom, 1500.0)
    ember_src = one_pole_highpass(noise_ember, 2400.0)

    # Time-varying low-passed fire blast roar (1650Hz -> 220Hz, zero resonance)
    roar = one_pole_lowpass_varying(
        noise_boom,
        lambda t: 220.0 + 1430.0 * math.exp(-t / 0.19),
    )

    # Sparse deterministic crackling ember pops across 0.06..0.70s
    rng = random.Random(709)
    embers = []
    for _ in range(38):
        t0 = rng.uniform(0.05, 0.68)
        amp = rng.uniform(0.20, 0.75) * math.exp(-t0 / 0.42)
        tau = rng.uniform(0.0018, 0.0045)
        embers.append((t0, amp, tau))

    out = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE

        # Deep damped sub-bass fire-jar boom (fixed 48Hz + 74Hz, ZERO pitch-sweep)
        sub = (
            math.sin(TWO_PI * 48.0 * t) * math.exp(-t / 0.21) * 1.35
            + math.sin(TWO_PI * 74.0 * t + 0.5) * math.exp(-t / 0.12) * 0.55
        )

        # Smooth expanding fire-roar envelope (no artificial sine LFO)
        attack = 1.0 - math.exp(-t / 0.008)
        flame_env = attack * math.exp(-t / 0.27)

        # Sharp jar-ignition crack at t=0
        ignition = crack_src[i] * math.exp(-t / 0.010) * 1.10

        # Crackling ember tail
        ember_env = 0.0
        for t0, amp, tau in embers:
            dt = t - t0
            if 0.0 <= dt < tau * 5.0:
                ember_env += amp * math.exp(-dt / tau)

        s = sub + roar[i] * flame_env * 1.85 + ignition + ember_src[i] * ember_env * 0.75
        out[i] = soft_clip(s, 1.65)
    return out


def synth_musou_roar():
    """~0.72s: massive 52Hz war-drum sub boom + roaring filtered wind surge + brassy bronze gong resonance."""
    dur = 0.72
    n = int(dur * SAMPLE_RATE)
    noise_wind = white_noise(n, seed=808)
    noise_drum = white_noise(n, seed=809)

    # Low-Q roaring filtered wind surge (160 -> 640 -> 240Hz, pure rushing air)
    def wind_freq(t):
        u = t / dur
        return 160.0 + 480.0 * (math.sin(math.pi * (u ** 0.72)) ** 1.1)

    wind_surge = one_pole_lowpass(biquad_bandpass_varying(noise_wind, wind_freq, q=0.72), 950.0)
    drum_slap = one_pole_lowpass(noise_drum, 380.0)

    # Brassy bronze war-gong inharmonic resonance (with natural beating pairs)
    gong_modes = [
        (220.0, 0.38, 0.38),
        (222.6, 0.22, 0.36),
        (342.0, 0.34, 0.32),
        (345.2, 0.18, 0.30),
        (518.0, 0.28, 0.26),
        (795.0, 0.22, 0.21),
        (1180.0, 0.16, 0.16),
        (1690.0, 0.10, 0.11),
    ]

    out = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur

        # Massive war-drum sub-bass boom (fixed 52Hz skin fundamental + 78Hz rim overtone, NO sine sweep)
        drum = (
            math.sin(TWO_PI * 52.0 * t) * math.exp(-t / 0.24) * 1.40
            + math.sin(TWO_PI * 78.0 * t + 0.35) * math.exp(-t / 0.13) * 0.50
            + drum_slap[i] * math.exp(-t / 0.025) * 0.95
        )

        # Deep roaring filtered wind surge
        wind_env = (math.sin(math.pi * min(1.0, u / 0.95)) ** 0.95) * (0.45 + 0.55 * math.exp(-((u - 0.35) / 0.35) ** 2))
        wind = wind_surge[i] * wind_env * 1.95

        # Brassy bronze gong resonance (slight 18ms bloom into shimmering sustain)
        gong_bloom = 1.0 - math.exp(-t / 0.018)
        gong = 0.0
        for freq, amp, tau in gong_modes:
            gong += amp * math.sin(TWO_PI * freq * t) * math.exp(-t / tau)
        gong *= gong_bloom * 0.85

        s = drum + wind + gong
        out[i] = soft_clip(s, 1.45)
    return out


def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    out_dir = os.path.join(script_dir, "GeneratedSFX")
    os.makedirs(out_dir, exist_ok=True)

    specs = [
        ("SFX_BladeSwing.wav", synth_blade_swing, 0.002),
        ("SFX_FleshHit.wav", synth_flesh_hit, 0.0005),
        ("SFX_HeavyHit.wav", synth_heavy_hit, 0.0005),
        ("SFX_ShieldClang.wav", synth_shield_clang, 0.0005),
        ("SFX_GuardBreak.wav", synth_guard_break, 0.0005),
        ("SFX_ParryRing.wav", synth_parry_ring, 0.0005),
        ("SFX_OilExplosion.wav", synth_oil_explosion, 0.0008),
        ("SFX_MusouRoar.wav", synth_musou_roar, 0.001),
    ]

    for filename, synth_fn, fade_in_sec in specs:
        samples = synth_fn()
        filepath = os.path.join(out_dir, filename)
        normalize_and_write_wav(filepath, samples, fade_in_sec=fade_in_sec)
        size = os.path.getsize(filepath)
        dur = len(samples) / SAMPLE_RATE
        print(f"Generated {filename:22s} | {dur:.2f}s | {size:6d} bytes | {filepath}")


if __name__ == "__main__":
    main()
