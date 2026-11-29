# Tasks: Sound Designer & Live DJ Pro Upgrade

## Tier 1 — Live Performance Feel & Expressive Playability

- [x] 1.1 Implement dual-bank FX Tail Spillover in `GFSynth` (graceful voice release + parallel decaying outgoing FX bank on preset switches with zero hard cuts)
- [x] 1.2 Implement DJ Bipolar Master Filter (`dj.filter`, `dj.filter_res`) and Momentary `FREEZE`, clock-synced `STUTTER` (`1/4`–`1/32`), and `WASHOUT` stage FX in `src/dsp/dj_master.c/.h`
- [x] 1.3 Implement MIDI Sustain Pedal (CC64), smoothed Pitch Bend (`[-1, +1]`, configurable range), and polyphonic/channel Aftertouch (`midi.aftertouch_out` + expressive voice response) in `GFSynth` and `src/platform/app.c`
- [x] 1.4 Implement Shift-fine (`6x`), double-click-to-default reset, and mouse-wheel 3D knob/fader/dial/ring control across `sdl_runtime.c`, `bridge.js`, `lua_host.c`, and `assets/scripts/main.lua`
- [x] 1.5 Implement velocity-sensitive strike Y and continuous vertical-drag aftertouch on 2D chromatic pianos (`compass_minimap.lua`) and Room 6 3D 61-key console (`r6_bridge_mutator.lua`, `main.lua`)
- [x] 1.6 Implement Scale Highlight/Fold engine (9 scales, 12 roots) and 8 One-Finger Cinematic Chord Pads in `assets/scripts/dsp/scales_chords.lua`, HUD strip, and Room 6 3D Bridge
- [x] 1.7 Verify Tier 1 C & Lua unit tests (`>=95%` coverage)

## Tier 2 — Unified Clock, Multi-Lane Looper, Sound Design Workflow & Mastering

- [x] 2.1 Implement Unified Master BPM Clock (`src/dsp/master_clock.c/.h`) with 4-tap Tap Tempo and live +/- Beat Nudge synchronized with Step Sequencer, DJ Stutter, Arp, and Looper
- [x] 2.2 Upgrade Phrase Looper (`assets/scripts/dsp/looper.lua`) to Bar-Quantized 4-Lane Looper with per-lane Mute, Solo, active lane selector, and Undo Last Overdub (preserving 108 Zimmer melodies)
- [x] 2.3 Implement Save/Export `.lua` presets (`assets/scripts/dsp/preset_io.lua` + native/Web export), A/B Compare snapshots, and per-module Mutator Locks (`osc`, `filter`, `fx`, `mod`) in `mutator.lua` and Room 6
- [x] 2.4 Implement Lock-Free Live REC WAV Stereo Stem Recorder (`src/dsp/wav_recorder.c/.h`) with native file export and Web Blob `.wav` download
- [x] 2.5 Implement Master Mastering Strip (20–250 Hz Rumble HPF, +/-6 dB Tilt EQ, zero-overshoot lookahead Brickwall Limiter) + Stereo Correlation & ITU-R BS.1770 K-weighted LUFS metering in `dj_master.c`, telemetry, 3D Room 5/6, and HUD meter bar
- [x] 2.6 Verify Tier 2 C & Lua unit tests (`>=95%` coverage)

## Tier 3 — Web MIDI/MPE, User .wav Sampling, Dual-Preset Morphing & Tag Browser

- [x] 3.1 Implement Web MIDI (`navigator.requestMIDIAccess`), Right-Click MIDI Learn (`assets/scripts/dsp/midi_learn.lua` + 3D widget right-click arming preserving empty-space look), and MPE per-channel voice pitch-bend/timbre/pressure
- [x] 3.2 Implement Drag-and-Drop User `.wav` Sample Import (16/24-bit PCM & 32-bit float) into Sample/Granular oscillator slots on Native SDL3 and Web (`bridge.js` + `loaders.c` + `synth.c`)
- [x] 3.3 Implement Dual-Preset A<->B Morphing (`morph.ab`) and 8 Morphable Scene Snapshots (`src/dsp/morph_bank.c/.h` + Lua & Web UI + Room 6 controls)
- [x] 3.4 Enrich `assets/patches/catalog.json` with deterministic sonic tags and implement Tag/Search/Favorites Preset Browser (`assets/scripts/dsp/preset_browser.lua`, Room 7, and Web Pro Drawer with Slot A/B loading)

## Quality Gates, Verification & GitHub Pages Deployment

- [x] 4.1 Verify OpenSpec strict validation (`openspec validate --all --strict`), zero baked-in assets, and `<64 KB` per C source file
- [x] 4.2 Verify C unit tests + `gcovr` `>=95%` line coverage and Lua unit tests `>=95%` line coverage
- [x] 4.3 Verify Native headless E2E (`tests/e2e/native_e2e.py`) covering Tier 1–3 features
- [x] 4.4 Build Emscripten Web/WebXR target and verify Playwright Desktop, Mobile Touch, and WebXR E2E (`tests/e2e/web/run_web_e2e.mjs`) covering Tier 1–3 features
- [x] 4.5 Commit, push `main`, deploy verified Emscripten build + external `assets/` to `gh-pages`, and confirm live GitHub Pages deployment
