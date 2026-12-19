# Ensemble 16

A 16-oscillator additive, phase-distortion, wavefolding, and cross-FM synthesizer for **Akai MPC** standalone hardware and **MPC Desktop**, by **Tronje**.

Inspired by and built on the open-source **4ms Ensemble Oscillator** DSP engine by **Matthias Puech and Dan Green** (BSD 2-Clause License — see `src/enosc/LICENSE-4ms-enosc.txt`).

## Requirements

- **Standalone MPC:** MPC OS **3.10.1** or later, with **Preferences → Enhancements (Beta) → Enable Enhancements** and **External Plugin Support** turned on. Copy `Tronje - VST - Ensemble 16/` into `VST2 Plugins/` on a drive. *(Instruments do not run on the MPC Sample.)*
- **MPC Desktop (Controller Mode):** MPC software **3.10.2** or later. *(Unsigned/ad-hoc macOS builds are for local use on this computer.)*

## Features

- **Authentic 16-oscillator engine (`4ms/enosc`):**
  - 30 factory scales across 3 banks (**12TET**, **Oct.**, **Free**) — shown by real name on the `Scale` knob.
  - **Twist** (phase distortion): `Ramp` (Feedback), `Pulsar`, `Crush`.
  - **Warp** (wavefolding): `Fold`, `Cheb` (Chebyshev), `Seg` (Segment).
  - **Cross FM**: `Up`, `All`, `Down`.
  - **Freeze** with `Alt`, `Lo/Hi`, and `Low/Rest` split modes, plus **Stereo Mode** (`Alt`, `Lo/Hi`, `Low/Rest`).
  - Runtime sample-rate support (`44.1 / 48 / 96 kHz`).
- **MPC Instrument Extras:**
  - Up to **4 voices** (`Mono` / `2` / `4`) plus **Drone** mode.
  - **Amp ADSR** + **Mod ADSR** routed to Spread, Twist, Warp, Cross FM, and LP Cutoff.
  - Stereo **LP SVF** + 1-pole **HP** filter and soft-clip output drive.
  - **Dual tempo-synced LFOs** (`Sine`, `Tri`, `S&H`, `Rnd`) with fade-in and retrigger.
  - **8 built-in factory presets:** Init Ensemble, Glass Choir, Just Organ, West Coast Fold, Metallic Bells, Bohlen Drone, Scale Keys, Sub Swarm.
- **Fixed MPE** (turn MPE on for the track in MPC's MPE settings, or on the generated **MPE** sub-page):
  - **Per-note Pitch Bend:** voice pitch.
  - **Press (channel pressure):** opens Warp, Cross FM, and LP Cutoff.
  - **Slide (CC74, bipolar around 64):** sweeps Twist and Spread.

## Pages (Q-Link Columns)

1. **ENOSC:** Pitch & Scale · Ensemble · Twist & Warp · FM & Output
2. **SHIFT:** Osc & Stereo · Freeze & Tune · Voice & Vel · 16-Osc visual strip
3. **ENV:** Amp Env · Mod Env · Mod → EnOsc · Filter
4. **MOD:** LFO 1 · LFO 1 Route · LFO 2 · LFO 2 Route

## Not Included / Limitations

- Custom scale **Learn** mode (Flash storage on hardware) is not implemented; all 30 factory scales are included.
- On the 4-voice default setting, CPU usage is higher than a basic subtractive synth (use `Voices: Mono` or `2` or lower `# Oscs` if running many heavy instances together).

## Attribution & License

- Plugin wrapper & UI: MIT License (Tronje).
- Vendored DSP core (`src/enosc/`): **Copyright (c) 2020, Matthias Puech and Dan Green** — BSD 2-Clause License (`src/enosc/LICENSE-4ms-enosc.txt`).
- "Ensemble Oscillator" and "4ms" are trademarks of 4ms Company. This is an independent community instrument.
