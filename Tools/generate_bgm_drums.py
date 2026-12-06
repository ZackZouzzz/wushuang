"""Synthesize a seamless 8.0-second 120 BPM Chinese War Drums battle BGM WAV.

Outputs: Tools/GeneratedSFX/BGM_WarDrums.wav (44100 Hz, 16-bit mono PCM, -6 dBFS peak).
Uses Python standard library only (wave, struct, math, random, os).
"""

import math
import os
import random
import struct
import wave

SAMPLE_RATE = 44100
BPM = 120.0
BEATS_PER_BAR = 4
NUM_BARS = 4
TOTAL_BEATS = BEATS_PER_BAR * NUM_BARS  # 16 beats
SECONDS_PER_BEAT = 60.0 / BPM           # 0.5 s
DURATION_SEC = TOTAL_BEATS * SECONDS_PER_BEAT  # 8.0 s
NUM_SAMPLES = int(round(SAMPLE_RATE * DURATION_SEC))  # 352800

TARGET_PEAK_DBFS = -6.0
TARGET_PEAK_LINEAR = 10.0 ** (TARGET_PEAK_DBFS / 20.0)


def quantize_loop_freq(freq_hz: float) -> float:
    """Snap a continuous tone frequency to an exact integer number of cycles over DURATION_SEC."""
    cycles = max(1, int(round(freq_hz * DURATION_SEC)))
    return cycles / DURATION_SEC


def add_taiko(buf, start_beat: float, velocity: float = 1.0, base_freq: float = 54.0,
              decay_sec: float = 0.44, rng: random.Random = None) -> None:
    """Render a deep Chinese war drum / Taiko hit wrapped into the circular loop buffer."""
    if rng is None:
        rng = random.Random(42)

    start_idx = int(round(start_beat * SECONDS_PER_BEAT * SAMPLE_RATE)) % NUM_SAMPLES
    hit_len = int(round(min(decay_sec * 3.2, 1.4) * SAMPLE_RATE))

    phase_fund = 0.0
    phase_mode2 = 0.0
    phase_sub = 0.0
    lp_noise = 0.0
    two_pi = 2.0 * math.pi
    inv_sr = 1.0 / SAMPLE_RATE

    for i in range(hit_len):
        t = i * inv_sr
        # Pitch sweep from struck membrane tension down to resonant body pitch
        pitch_env = math.exp(-t / 0.048)
        inst_freq = base_freq * (1.0 + 1.45 * pitch_env)

        phase_fund += two_pi * inst_freq * inv_sr
        phase_mode2 += two_pi * (inst_freq * 1.52) * inv_sr
        phase_sub += two_pi * (base_freq * 0.5) * inv_sr

        # Smooth 2ms attack to avoid digital clicks, warm exponential body decay
        attack = 1.0 - math.exp(-t / 0.0022)
        body_env = math.exp(-t / decay_sec)
        mode2_env = math.exp(-t / (decay_sec * 0.45))
        sub_env = math.exp(-t / (decay_sec * 0.85))

        # Leather beater transient (low-passed noise burst)
        white = rng.uniform(-1.0, 1.0)
        lp_noise = 0.65 * lp_noise + 0.35 * white
        beater_env = math.exp(-t / 0.011)

        sample = (
            0.78 * math.sin(phase_fund) * body_env
            + 0.24 * math.sin(phase_mode2) * mode2_env
            + 0.22 * math.sin(phase_sub) * sub_env
            + 0.42 * lp_noise * beater_env
        ) * attack

        # Subtle skin saturation for punch
        sample = math.tanh(sample * (1.45 * velocity)) * 0.85 * velocity
        buf[(start_idx + i) % NUM_SAMPLES] += sample


def add_rim_clapper(buf, start_beat: float, velocity: float = 0.5, pitch_scale: float = 1.0,
                    rng: random.Random = None) -> None:
    """Render a crisp wooden clapper / drum-rim accent wrapped into the circular loop buffer."""
    if rng is None:
        rng = random.Random(101)

    start_idx = int(round(start_beat * SECONDS_PER_BEAT * SAMPLE_RATE)) % NUM_SAMPLES
    hit_len = int(round(0.095 * SAMPLE_RATE))
    two_pi = 2.0 * math.pi
    inv_sr = 1.0 / SAMPLE_RATE

    f1 = 940.0 * pitch_scale
    f2 = 1710.0 * pitch_scale
    f3 = 2680.0 * pitch_scale

    prev_white = 0.0
    for i in range(hit_len):
        t = i * inv_sr
        attack = 1.0 - math.exp(-t / 0.0005)
        env1 = math.exp(-t / 0.022)
        env2 = math.exp(-t / 0.014)
        env3 = math.exp(-t / 0.008)

        # High-passed click transient
        white = rng.uniform(-1.0, 1.0)
        hp_noise = white - 0.85 * prev_white
        prev_white = white
        click_env = math.exp(-t / 0.0035)

        tone = (
            0.55 * math.sin(two_pi * f1 * t) * env1
            + 0.35 * math.sin(two_pi * f2 * t) * env2
            + 0.20 * math.sin(two_pi * f3 * t) * env3
            + 0.32 * hp_noise * click_env
        ) * attack

        buf[(start_idx + i) % NUM_SAMPLES] += tone * 0.28 * velocity


def add_bronze_bell(buf, start_beat: float, root_hz: float, velocity: float = 0.35,
                    decay_sec: float = 2.4) -> None:
    """Render an ancient Chinese bronze bell (Bianzhong) strike wrapped cleanly around the loop."""
    start_idx = int(round(start_beat * SECONDS_PER_BEAT * SAMPLE_RATE)) % NUM_SAMPLES
    hit_len = int(round(min(decay_sec * 3.0, DURATION_SEC * 0.9) * SAMPLE_RATE))
    two_pi = 2.0 * math.pi
    inv_sr = 1.0 / SAMPLE_RATE

    # Bronze bell inharmonic/pentatonic partial ratios
    partials = (
        (1.000, 0.55, 1.00),
        (1.498, 0.28, 0.72),  # ~fifth
        (2.005, 0.22, 0.55),  # octave shimmer
        (2.670, 0.14, 0.35),  # metallic sheen
        (3.540, 0.08, 0.20),
    )

    for i in range(hit_len):
        t = i * inv_sr
        attack = 1.0 - math.exp(-t / 0.006)
        s = 0.0
        for ratio, amp, decay_mult in partials:
            env = math.exp(-t / (decay_sec * decay_mult))
            s += amp * env * math.sin(two_pi * (root_hz * ratio) * t)
        buf[(start_idx + i) % NUM_SAMPLES] += s * attack * velocity


def add_pentatonic_drone(buf) -> None:
    """Add a subtle low bronze bell/chime drone (D2/A2/E3/F3) with exact loop-locked phases."""
    # Exact cycle-locked frequencies over 8.0 seconds
    f_d2 = quantize_loop_freq(73.416)   # D2
    f_a2 = quantize_loop_freq(110.000)  # A2
    f_e3 = quantize_loop_freq(164.814)  # E3
    f_f3 = quantize_loop_freq(174.614)  # F3

    two_pi = 2.0 * math.pi
    inv_sr = 1.0 / SAMPLE_RATE

    for i in range(NUM_SAMPLES):
        t = i * inv_sr
        # Slow loop-locked breathing swells (integer cycles per 8s)
        swell_slow = 0.72 + 0.28 * math.sin(two_pi * (0.25 * t - 0.125))
        swell_upper = 0.55 + 0.45 * math.sin(two_pi * (0.50 * t + 0.25))
        shimmer = 0.85 + 0.15 * math.sin(two_pi * (1.00 * t))

        d2 = 0.42 * math.sin(two_pi * f_d2 * t) + 0.12 * math.sin(two_pi * (f_d2 * 2.0) * t)
        a2 = 0.30 * math.sin(two_pi * f_a2 * t)
        e3 = 0.16 * math.sin(two_pi * f_e3 * t) * swell_upper
        f3 = 0.14 * math.sin(two_pi * f_f3 * t) * (1.15 - 0.35 * swell_upper)

        drone = (d2 + a2 + (e3 + f3) * shimmer) * swell_slow
        buf[i] += drone * 0.14


def synthesize_war_drums() -> list:
    rng = random.Random(202606)
    buf = [0.0] * NUM_SAMPLES

    # 1. Subtle low pentatonic bronze drone (D2 / A2 / E3 / F3)
    add_pentatonic_drone(buf)

    # 2. Ceremonial bronze bell strikes on Bar 1 and Bar 3 downbeats
    add_bronze_bell(buf, start_beat=0.0, root_hz=73.416, velocity=0.20, decay_sec=2.8)   # D2
    add_bronze_bell(buf, start_beat=8.0, root_hz=110.000, velocity=0.16, decay_sec=2.4)  # A2
    add_bronze_bell(buf, start_beat=12.0, root_hz=164.814, velocity=0.10, decay_sec=1.6) # E3 accent

    # 3. Driving low Taiko / War-Drum pattern (beats 1, 2.5, 3, 4 per bar, plus bar-4 fill)
    for bar in range(NUM_BARS):
        base_beat = bar * BEATS_PER_BAR
        if bar < 3:
            # Beat 1 (heavy downbeat)
            add_taiko(buf, base_beat + 0.0, velocity=1.00, base_freq=52.0, decay_sec=0.46, rng=rng)
            # Beat 2.5 (syncopated war-march drive)
            add_taiko(buf, base_beat + 1.5, velocity=0.78, base_freq=58.0, decay_sec=0.34, rng=rng)
            # Beat 3 (strong martial hit)
            add_taiko(buf, base_beat + 2.0, velocity=0.90, base_freq=54.0, decay_sec=0.42, rng=rng)
            # Beat 4 (driving turnaround)
            add_taiko(buf, base_beat + 3.0, velocity=0.82, base_freq=56.0, decay_sec=0.38, rng=rng)
            if bar in (1, 2):
                # Subtle ghost pickup on 4.5
                add_taiko(buf, base_beat + 3.5, velocity=0.46, base_freq=66.0, decay_sec=0.22, rng=rng)
        else:
            # Bar 4: Driving start + escalating war-drum roll fill into Bar 1
            add_taiko(buf, base_beat + 0.0, velocity=1.00, base_freq=52.0, decay_sec=0.44, rng=rng)
            add_taiko(buf, base_beat + 1.5, velocity=0.80, base_freq=58.0, decay_sec=0.30, rng=rng)
            add_taiko(buf, base_beat + 2.0, velocity=0.88, base_freq=55.0, decay_sec=0.30, rng=rng)
            add_taiko(buf, base_beat + 2.5, velocity=0.76, base_freq=62.0, decay_sec=0.24, rng=rng)
            add_taiko(buf, base_beat + 3.0, velocity=0.92, base_freq=56.0, decay_sec=0.24, rng=rng)
            add_taiko(buf, base_beat + 3.25, velocity=0.70, base_freq=66.0, decay_sec=0.18, rng=rng)
            add_taiko(buf, base_beat + 3.5, velocity=0.94, base_freq=54.0, decay_sec=0.22, rng=rng)
            add_taiko(buf, base_beat + 3.75, velocity=0.86, base_freq=60.0, decay_sec=0.20, rng=rng)

    # 4. Crisp wooden clapper / rim accents on off-beats
    for bar in range(NUM_BARS):
        base_beat = bar * BEATS_PER_BAR
        add_rim_clapper(buf, base_beat + 0.5, velocity=0.58, pitch_scale=1.00, rng=rng)
        add_rim_clapper(buf, base_beat + 1.5, velocity=0.48, pitch_scale=1.06, rng=rng)
        add_rim_clapper(buf, base_beat + 2.5, velocity=0.62, pitch_scale=0.97, rng=rng)
        add_rim_clapper(buf, base_beat + 3.5, velocity=0.52, pitch_scale=1.04, rng=rng)
        if bar == 3:
            # Extra crisp rim punctuation during bar-4 fill
            add_rim_clapper(buf, base_beat + 3.25, velocity=0.45, pitch_scale=1.12, rng=rng)
            add_rim_clapper(buf, base_beat + 3.75, velocity=0.68, pitch_scale=1.08, rng=rng)

    # 5. Gentle bus saturation + DC removal
    mean_val = sum(buf) / NUM_SAMPLES
    for i in range(NUM_SAMPLES):
        buf[i] = math.tanh((buf[i] - mean_val) * 0.95)

    # 6. Normalize peak to -6.0 dBFS so combat SFX cut through clearly
    peak = max(abs(x) for x in buf)
    if peak > 1e-9:
        gain = TARGET_PEAK_LINEAR / peak
        for i in range(NUM_SAMPLES):
            buf[i] *= gain

    return buf


def write_wav_mono_16bit(filepath: str, samples: list) -> None:
    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    pcm = bytearray(len(samples) * 2)
    pack_into = struct.pack_into
    for i, s in enumerate(samples):
        clamped = max(-1.0, min(1.0, s))
        val = int(round(clamped * 32767.0))
        pack_into("<h", pcm, i * 2, val)

    with wave.open(filepath, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(pcm)


def main() -> None:
    script_dir = os.path.dirname(os.path.abspath(__file__))
    out_path = os.path.join(script_dir, "GeneratedSFX", "BGM_WarDrums.wav")

    samples = synthesize_war_drums()
    write_wav_mono_16bit(out_path, samples)

    peak = max(abs(x) for x in samples)
    peak_dbfs = 20.0 * math.log10(peak) if peak > 1e-12 else -120.0
    boundary_diff = abs(samples[0] - samples[-1])
    file_size = os.path.getsize(out_path)
    print(f"Generated: {out_path}")
    print(f"Duration: {len(samples) / SAMPLE_RATE:.3f}s ({len(samples)} samples @ {SAMPLE_RATE} Hz, 16-bit mono)")
    print(f"Peak: {peak_dbfs:.2f} dBFS | Loop boundary delta: {boundary_diff:.6f} | Size: {file_size} bytes")


if __name__ == "__main__":
    main()
