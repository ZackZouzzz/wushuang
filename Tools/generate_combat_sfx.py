#!/usr/bin/env python3
"""
Synthesize 8 punchy, game-ready combat Foley WAVs (44100 Hz, 16-bit mono PCM)
into Tools/GeneratedSFX/ using only the Python standard library.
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


def biquad_bandpass_varying(noise, freq_fn, q: float = 2.0, sr: int = SAMPLE_RATE):
    """Time-varying constant-skirt-gain biquad bandpass filter."""
    out = [0.0] * len(noise)
    x1 = x2 = y1 = y2 = 0.0
    n = len(noise)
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


def normalize_and_write_wav(filepath: str, samples, peak: float = 0.92, sr: int = SAMPLE_RATE):
    n = len(samples)
    if n == 0:
        raise ValueError(f"Empty sample buffer for {filepath}")

    # Remove DC offset
    mean = sum(samples) / n
    centered = [s - mean for s in samples]

    # Short anti-click fade in / fade out
    fade_in = min(int(0.002 * sr), n // 8)
    fade_out = min(int(0.006 * sr), n // 4)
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
    """~0.24s: bandpass filtered noise whoosh rising & falling + subtle metallic shimmer."""
    dur = 0.24
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=101)

    def whoosh_freq(t):
        u = t / dur
        # Rise quickly to peak around u=0.38, then sweep down
        bell = math.sin(math.pi * (u ** 0.78))
        return 360.0 + 1480.0 * (bell ** 1.3)

    whoosh = biquad_bandpass_varying(noise, whoosh_freq, q=2.2)
    air_body = one_pole_lowpass(noise, 260.0)

    out = [0.0] * n
    phase_low = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur
        env = (math.sin(math.pi * (u ** 0.75)) ** 1.4)
        # Subtle air displacement thrum
        f_low = 185.0 - 95.0 * u
        phase_low += TWO_PI * f_low / SAMPLE_RATE
        body = math.sin(phase_low) * 0.22 * env

        # Subtle metallic blade shimmer around apex
        shimmer_env = math.exp(-((u - 0.36) / 0.14) ** 2)
        shimmer = (
            0.09 * math.sin(TWO_PI * 2460.0 * t)
            + 0.05 * math.sin(TWO_PI * 3790.0 * t + 0.7)
        ) * shimmer_env

        s = (whoosh[i] * 2.4 + air_body[i] * 0.55) * env + body + shimmer
        out[i] = soft_clip(s, 1.25)
    return out


def synth_flesh_hit():
    """~0.18s: punchy 120->45Hz sub thump + crisp short noise transient."""
    dur = 0.18
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=202)
    crisp = one_pole_highpass(one_pole_lowpass(noise, 3400.0), 900.0)
    meaty = one_pole_lowpass(noise, 700.0)

    out = [0.0] * n
    phase_sub = 0.0
    phase_mid = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        # 120 -> 45 Hz exponential pitch drop
        f_sub = 45.0 + 75.0 * math.exp(-t / 0.028)
        phase_sub += TWO_PI * f_sub / SAMPLE_RATE
        sub = math.sin(phase_sub) * math.exp(-t / 0.048)

        # Mid punch slap
        f_mid = 140.0 + 190.0 * math.exp(-t / 0.015)
        phase_mid += TWO_PI * f_mid / SAMPLE_RATE
        mid = math.sin(phase_mid) * math.exp(-t / 0.024) * 0.45

        # Crisp short noise transient
        trans_env = math.exp(-t / 0.014)
        meat_env = math.exp(-t / 0.032)
        s = sub * 1.15 + mid + crisp[i] * trans_env * 0.95 + meaty[i] * meat_env * 0.5
        out[i] = soft_clip(s, 1.55)
    return out


def synth_heavy_hit():
    """~0.30s: deep 95->32Hz sub impact + crunch noise + subtle steel ring."""
    dur = 0.30
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=303)
    crunch = one_pole_lowpass(noise, 2600.0)
    crack = one_pole_highpass(noise, 1400.0)

    out = [0.0] * n
    phase_sub = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        # 95 -> 32 Hz heavy sub drop
        f_sub = 32.0 + 63.0 * math.exp(-t / 0.042)
        phase_sub += TWO_PI * f_sub / SAMPLE_RATE
        sub = math.sin(phase_sub) * math.exp(-t / 0.095)

        # Crunch noise + initial impact crack
        crunch_env = math.exp(-t / 0.068)
        crack_env = math.exp(-t / 0.012)

        # Subtle steel cleave ring
        ring = (
            0.14 * math.sin(TWO_PI * 1180.0 * t) * math.exp(-t / 0.085)
            + 0.09 * math.sin(TWO_PI * 1890.0 * t + 0.5) * math.exp(-t / 0.065)
            + 0.05 * math.sin(TWO_PI * 2740.0 * t + 1.1) * math.exp(-t / 0.045)
        )

        s = sub * 1.35 + crunch[i] * crunch_env * 0.85 + crack[i] * crack_env * 0.65 + ring
        out[i] = soft_clip(s, 1.75)
    return out


def synth_shield_clang():
    """~0.32s: inharmonic metallic partials 620/980/1480/2120Hz with fast exponential decay."""
    dur = 0.32
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=404)
    strike = one_pole_highpass(noise, 1600.0)

    partials = [
        (620.0, 0.55, 0.095),
        (626.0, 0.20, 0.085),
        (980.0, 0.48, 0.078),
        (1480.0, 0.40, 0.062),
        (2120.0, 0.34, 0.048),
        (2940.0, 0.16, 0.030),
    ]

    out = [0.0] * n
    phase_thud = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        metal = 0.0
        for freq, amp, tau in partials:
            metal += amp * math.sin(TWO_PI * freq * t) * math.exp(-t / tau)

        # Brief iron/wood shield thud
        f_thud = 85.0 + 70.0 * math.exp(-t / 0.018)
        phase_thud += TWO_PI * f_thud / SAMPLE_RATE
        thud = math.sin(phase_thud) * math.exp(-t / 0.032) * 0.45

        trans = strike[i] * math.exp(-t / 0.010) * 0.85
        s = metal + thud + trans
        out[i] = soft_clip(s, 1.35)
    return out


def synth_guard_break():
    """~0.42s: heavy low shatter boom + crisp crackle burst."""
    dur = 0.42
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=505)
    crackle_src = one_pole_highpass(noise, 1800.0)
    debris_src = one_pole_lowpass(noise, 1400.0)

    # Generate deterministic micro-shatter bursts across 0.00..0.24s
    rng = random.Random(506)
    bursts = [(0.000, 1.0, 0.016)]
    for k in range(10):
        t0 = 0.015 + k * 0.021 + rng.uniform(-0.005, 0.006)
        amp = rng.uniform(0.35, 0.85) * math.exp(-t0 / 0.16)
        tau = rng.uniform(0.006, 0.015)
        bursts.append((t0, amp, tau))

    out = [0.0] * n
    phase_boom = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        # Heavy shatter boom 110 -> 28 Hz
        f_boom = 28.0 + 82.0 * math.exp(-t / 0.055)
        phase_boom += TWO_PI * f_boom / SAMPLE_RATE
        boom = math.sin(phase_boom) * math.exp(-t / 0.135) * 1.25

        # Sum crackle micro-bursts
        crackle_env = 0.0
        for t0, amp, tau in bursts:
            dt = t - t0
            if dt >= 0.0 and dt < tau * 6.0:
                crackle_env += amp * math.exp(-dt / tau)

        # Metallic/wood shard pings
        shards = (
            0.22 * math.sin(TWO_PI * 1350.0 * t) * math.exp(-t / 0.065)
            + 0.18 * math.sin(TWO_PI * 2240.0 * t + 0.9) * math.exp(-t / 0.048)
            + 0.12 * math.sin(TWO_PI * 3190.0 * t + 1.7) * math.exp(-t / 0.032)
        )

        s = (
            boom
            + crackle_src[i] * crackle_env * 0.85
            + debris_src[i] * math.exp(-t / 0.11) * 0.55
            + shards
        )
        out[i] = soft_clip(s, 1.65)
    return out


def synth_parry_ring():
    """~0.55s: bright heroic steel resonance 880/1320/1760/2640Hz with shimmering decay."""
    dur = 0.55
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=606)
    glint = one_pole_highpass(noise, 2400.0)

    # Heroic harmonic steel partials + slight detuned shimmer pairs
    partials = [
        (880.0, 0.55, 0.22),
        (882.6, 0.24, 0.20),
        (1320.0, 0.48, 0.19),
        (1323.5, 0.18, 0.17),
        (1760.0, 0.42, 0.15),
        (1756.5, 0.15, 0.14),
        (2640.0, 0.32, 0.11),
        (3520.0, 0.16, 0.07),
    ]

    out = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE
        # Subtle shimmer LFO modulation
        shimmer_mod = 0.88 + 0.12 * math.sin(TWO_PI * 11.5 * t)
        ring = 0.0
        for freq, amp, tau in partials:
            ring += amp * math.sin(TWO_PI * freq * t) * math.exp(-t / tau)

        # Crisp steel clash transient
        clash = glint[i] * math.exp(-t / 0.012) * 0.85
        # Tight low-mid steel ping body
        body = math.sin(TWO_PI * 440.0 * t) * math.exp(-t / 0.065) * 0.25

        s = ring * shimmer_mod + clash + body
        out[i] = soft_clip(s, 1.25)
    return out


def synth_oil_explosion():
    """~0.75s: deep 75->22Hz explosion boom + low-pass roaring flame noise."""
    dur = 0.75
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=707)
    crack_src = one_pole_highpass(noise, 1200.0)

    # Time-varying low-pass roaring flame noise
    roar = [0.0] * n
    y = 0.0
    dt = 1.0 / SAMPLE_RATE
    for i, x in enumerate(noise):
        t = i / SAMPLE_RATE
        cutoff = 320.0 + 1600.0 * math.exp(-t / 0.22)
        rc = 1.0 / (TWO_PI * cutoff)
        alpha = dt / (rc + dt)
        y += alpha * (x - y)
        roar[i] = y

    out = [0.0] * n
    phase_sub = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        # 75 -> 22 Hz deep explosion boom
        f_sub = 22.0 + 53.0 * math.exp(-t / 0.085)
        phase_sub += TWO_PI * f_sub / SAMPLE_RATE
        sub = math.sin(phase_sub) * math.exp(-t / 0.26) * 1.45

        # Turbulent roaring flame envelope
        flame_turb = 0.82 + 0.18 * math.sin(TWO_PI * 13.5 * t + 0.4)
        attack = 1.0 - math.exp(-t / 0.012)
        flame_env = attack * math.exp(-t / 0.30) * flame_turb

        # Sharp ignition crack at t=0
        crack = crack_src[i] * math.exp(-t / 0.018) * 0.90

        s = sub + roar[i] * flame_env * 1.65 + crack
        out[i] = soft_clip(s, 1.80)
    return out


def synth_musou_roar():
    """~0.65s: dramatic rising war-drum & resonant harmonic surge."""
    dur = 0.65
    n = int(dur * SAMPLE_RATE)
    noise = white_noise(n, seed=808)

    def surge_freq(t):
        u = t / dur
        return 260.0 + 1400.0 * (u ** 1.35)

    wind_surge = biquad_bandpass_varying(noise, surge_freq, q=2.5)

    out = [0.0] * n
    phase_d1 = 0.0
    phase_d2 = 0.0
    phase_horn = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur

        # Double war-drum impact (t=0.00 and t=0.14)
        f_d1 = 44.0 + 52.0 * math.exp(-t / 0.040)
        phase_d1 += TWO_PI * f_d1 / SAMPLE_RATE
        drum1 = math.sin(phase_d1) * math.exp(-t / 0.14) * 0.95

        drum2 = 0.0
        if t >= 0.14:
            td = t - 0.14
            f_d2 = 42.0 + 62.0 * math.exp(-td / 0.045)
            phase_d2 += TWO_PI * f_d2 / SAMPLE_RATE
            drum2 = math.sin(phase_d2) * math.exp(-td / 0.22) * 1.15

        # Rising resonant harmonic war-horn / aura surge (110 -> 175 Hz)
        f_horn = 110.0 + 65.0 * (u ** 1.2)
        phase_horn += TWO_PI * f_horn / SAMPLE_RATE
        surge_env = (math.sin(math.pi * min(1.0, u / 0.92)) ** 0.85) * (0.35 + 0.65 * u)
        horn = (
            0.55 * math.sin(phase_horn)
            + 0.35 * math.sin(2.0 * phase_horn)
            + 0.22 * math.sin(3.0 * phase_horn)
            + 0.14 * math.sin(4.0 * phase_horn)
            + 0.08 * math.sin(5.0 * phase_horn)
        ) * surge_env

        s = drum1 + drum2 + horn + wind_surge[i] * surge_env * 1.15
        out[i] = soft_clip(s, 1.50)
    return out


def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    out_dir = os.path.join(script_dir, "GeneratedSFX")
    os.makedirs(out_dir, exist_ok=True)

    specs = [
        ("SFX_BladeSwing.wav", synth_blade_swing),
        ("SFX_FleshHit.wav", synth_flesh_hit),
        ("SFX_HeavyHit.wav", synth_heavy_hit),
        ("SFX_ShieldClang.wav", synth_shield_clang),
        ("SFX_GuardBreak.wav", synth_guard_break),
        ("SFX_ParryRing.wav", synth_parry_ring),
        ("SFX_OilExplosion.wav", synth_oil_explosion),
        ("SFX_MusouRoar.wav", synth_musou_roar),
    ]

    for filename, synth_fn in specs:
        samples = synth_fn()
        filepath = os.path.join(out_dir, filename)
        normalize_and_write_wav(filepath, samples)
        size = os.path.getsize(filepath)
        dur = len(samples) / SAMPLE_RATE
        print(f"Generated {filename:22s} | {dur:.2f}s | {size:6d} bytes | {filepath}")


if __name__ == "__main__":
    main()
