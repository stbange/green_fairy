# Proposal

## Why

Green Fairy v2.0 established a 7-room retro-3D modular synth sanctum with an Absynth-caliber DSP core and 320+ presets, but live performers, DJs, and professional sound designers still hit friction points on stage and in the studio: preset switches abruptly truncate wet FX tails, there are no momentary DJ stage effects or master mastering tools, keyboard interaction lacks strike velocity/aftertouch/sustain/pitch-bend and scale/chord assistance, the phrase looper is single-lane and unsynchronized to a unified BPM clock, presets cannot be exported or A/B morphed across scenes, and external Web MIDI / MPE / user `.wav` drag-and-drop workflows are absent.

## What Changes

Implement the **Sound Designer & Live DJ Pro Upgrade** across three ordered tiers while strictly preserving zero baked-in assets, `<64 KB` per C source file, OpenSpec strict validation, `>=95%` C and Lua line coverage, and Native + Playwright Desktop/Mobile/WebXR E2E verification:

- **Tier 1 — Live Performance Feel & Expressive Playability**
  - **FX Tail Spillover**: Dual-bank FX handoff (`active_fx_bank` / `spillover_fx_bank`) so switching presets lets the outgoing preset's reverb/delay/aetherizer tails decay naturally with zero hard cuts or clicks while the new preset plays cleanly on the active bank.
  - **DJ Bipolar Master Filter & Momentary Stage Pads**: Center-detent resonant bipolar LP/HP master filter (`dj.filter`, `dj.filter_res`) plus momentary `FREEZE`, beat-synced `STUTTER` (`1/4`–`1/32`), and `WASHOUT` transition pads on 3D racks and quick HUD strip.
  - **Velocity-Sensitive & Vertical-Aftertouch Piano Keys**: Strike Y-position velocity sensitivity (`0.22–1.00`) and continuous vertical finger/mouse drag aftertouch (`midi.aftertouch_out` + subtle default timbre/vibrato response) across both the 2D chromatic pianos and Room 6 3D 61-key console.
  - **MIDI Sustain (CC64) & Pitch Bend**: Real-time sustain pedal hold/release semantics and smooth 14-bit pitch bend (`[-1, +1]` with configurable semitone range) across MIDI, HUD controls, and DSP voices.
  - **Precision 3D Knob Ergonomics**: Shift-fine dragging (`6x` precision), double-click-to-default reset for 3D knobs/faders/dials/rings, and hover mouse-wheel stepping across native SDL3 and Web.
  - **Scale Highlight/Fold & 8 One-Finger Cinematic Chord Pads**: Musical scale engine (9 scales, 12 roots) with key Highlight and in-scale Fold modes plus 8 dynamically voiced cinematic chord pads with reference-counted polyphony.

- **Tier 2 — Live Clock, Multi-Lane Looper, Sound Design Workflow & Mastering**
  - **Unified Master BPM Clock + Tap Tempo + Beat Nudge**: Sample-accurate master BPM clock driving the step sequencer, DJ stutter divisions, arpeggiator, and looper, with 4-tap Tap Tempo and live +/- Beat Nudge.
  - **Bar-Quantized 4-Lane Phrase Looper**: Upgrade the looper to 4 independent lanes with per-lane Mute, Solo, bar-quantized loop boundaries, and non-destructive Undo Last Overdub while preserving 100% compatibility with the 108 Hans Zimmer cinematic melodies.
  - **Save/Export `.lua` Presets + A/B Compare + Mutator Module Locks**: External `.lua` preset serializer/exporter (file save on native, `.lua` download + virtual FS registration on Web), instantaneous A/B Compare snapshots, and per-module Mutator Locks (`osc`, `filter`, `fx`, `mod`).
  - **Live REC WAV Stereo Stem Export**: Real-time lock-free post-limiter stereo audio recorder with instant 16-bit 44.1 kHz `.wav` stem export on native and browser download on Web.
  - **Master Brickwall Limiter + High-Pass/Tilt EQ + Stereo/LUFS Metering**: Studio mastering strip featuring a 20–250 Hz rumble HPF, +/-6 dB Tilt EQ around 1 kHz, lookahead zero-overshoot brickwall limiter, phase correlation meter, and ITU-R BS.1770 K-weighted LUFS metering exposed in telemetry and UI.

- **Tier 3 — Hardware MIDI/MPE, User Audio Sampling, Morphing & Tag Browser**
  - **Web MIDI + Right-Click MIDI Learn + MPE**: Browser Web MIDI device auto-discovery and dispatch, right-click on any 3D control to arm/map CC MIDI Learn (preserving empty-space right-drag mouse-look), and per-channel MPE (per-voice pitch bend, CC74 slide/timbre, and channel pressure).
  - **Drag-and-Drop User `.wav` Sample Import**: Drag-and-drop (and file picker) user `.wav` import (16/24-bit PCM & 32-bit float) directly into Sample/Granular oscillator slots on Web and Native SDL3.
  - **Dual-Preset A<->B Morphing & 8 Morphable Scene Snapshots**: Continuous real-time parameter interpolation between Preset Slot A and Slot B (`morph.ab`), plus 8 storable/recallable Scene Snapshots with configurable smooth morph glide time.
  - **Tag/Search/Favorites Preset Browser**: Enriched external `assets/patches/catalog.json` sonic tags, instant text search, multi-tag filtering, persistent Favorites (`★`), and direct Slot A / Slot B loading in both the Web drawer and Room 7 3D Vault.

## Non-Goals

- Embedding any binary audio samples, meshes, fonts, or presets inside C source or WASM binaries (zero baked-in assets remains strictly enforced).
- Breaking existing 320+ presets, 108 Hans Zimmer melodies, 7-room layout, or existing Desktop/Mobile/WebXR E2E workflows.

## Capabilities

### Modified Capabilities
- `dsp-synthesis`: Add dual-bank FX tail spillover, DJ bipolar master filter + momentary freeze/stutter/washout FX, MIDI sustain/pitch-bend/aftertouch/MPE voice modulation, unified master BPM clock with tap/nudge, lock-free stereo WAV stem recorder, mastering HPF/Tilt EQ/brickwall limiter + Stereo/LUFS telemetry, dual-preset A<->B morphing + 8 morphable scene snapshots, and runtime `.wav` sample import.
- `lua-scripting`: Add scale highlight/fold + 8 cinematic chord pads, velocity/vertical-aftertouch piano handling, Shift-fine/double-click-reset/wheel 3D knob UX, bar-quantized 4-lane phrase looper with Mute/Solo/Undo Overdub, `.lua` preset export + A/B compare + Mutator module locks, MIDI Learn manager, and Tag/Search/Favorites preset browser.
- `cross-platform-runtime`: Add mouse-wheel/double-click/Shift-fine input forwarding, Web MIDI + MPE ingestion, drag-and-drop `.wav` sample import, `.lua` preset & `.wav` stem download/export bridges, and Pro DJ/Designer HUD controls across Desktop, Mobile Touch, and WebXR.
- `quality-verification`: Expand C unit tests, Lua unit tests (`>=95%` line coverage each), Native headless E2E, and Playwright Desktop/Mobile/WebXR E2E to cover all Tier 1–3 capabilities and enforce `<64 KB` modular C files and zero baked-in assets.

## Impact

- **C Core (`src/dsp/`, `src/lua/`, `src/assets/`, `src/platform/`)**: Adds modular `dj_master.c/.h`, `master_clock.c/.h`, `wav_recorder.c/.h`, `morph_bank.c/.h`, and `lua_pro_api.c` + `lua_host_internal.h` (keeping all C files well under 64 KB); adds 24-bit WAV decode in `loaders.c`; updates `synth.c/.h`, `app.c/.h`, `sdl_runtime.c`, and `CMakeLists.txt`.
- **External Lua Scripts & Assets (`assets/scripts/`, `assets/patches/catalog.json`, `assets/manifest.json`)**: Adds external `scales_chords.lua`, `preset_io.lua`, `midi_learn.lua`, `preset_browser.lua`; upgrades `looper.lua`, `mutator.lua`, `arp.lua`, `compass_minimap.lua`, `r5_aetherium_fx.lua`, `r6_bridge_mutator.lua`, `r7_preset_archive.lua`, and `main.lua`; enriches `patches/catalog.json` with deterministic sonic tags.
- **Web Runtime (`web/shell.html`, `web/js/bridge.js`)**: Adds Web MIDI, drag-and-drop `.wav` upload, `.lua` & `.wav` export downloads, mouse wheel & double-click forwarding, and Pro DJ/Browser/Morph overlay drawer while retaining full Mobile Touch & WebXR compatibility.
