# Design: Sound Designer & Live DJ Pro Upgrade

## Modular C Architecture (Zero Baked-In Assets, <64 KB per C Source File)

To prevent monolithic growth in `src/dsp/synth.c` (51 KB) and `src/lua/lua_host.c` (62.6 KB) and guarantee every C file stays well below the 64 KB external-asset guard, new C functionality is partitioned into focused modules registered in `CMakeLists.txt`:

```text
src/
├── dsp/
│   ├── dj_master.h / dj_master.c       # DJ bipolar LP/HP filter, Freeze/Stutter/Washout, HPF, Tilt EQ, lookahead brickwall limiter, Stereo corr & BS.1770 LUFS meter
│   ├── master_clock.h / master_clock.c # Unified sample-accurate Master BPM clock, 4-tap Tap Tempo, +/- Beat Nudge
│   ├── wav_recorder.h / wav_recorder.c # Lock-free pre-allocated int16 stereo WAV stem capture + RIFF/WAVE builder
│   ├── morph_bank.h / morph_bank.c     # Dual-Preset A<->B snapshot morphing, A/B compare, 8 morphable scene snapshots
│   └── synth.h / synth.c               # Dual-bank FX spillover, Sustain CC64, Pitch Bend, Per-Voice Aftertouch & MPE, clock/master/recorder/morph integration
├── lua/
│   ├── lua_host_internal.h             # Shared internal helpers for modular Lua C bindings
│   ├── lua_host.c                      # Existing core bindings (kept < 64 KB)
│   └── lua_pro_api.c                   # Pro bindings: gf.clock, gf.rec, gf.morph, gf.midi, gf.presets.export_file, MPE/sustain/bend/aftertouch/spillover/wav import
└── platform/
    ├── app.h / app.c                   # MIDI CC64/PitchBend/Aftertouch/MPE routing, E2E commands, extended status JSON
    └── sdl_runtime.c                   # SDL3 mouse wheel, drop-file .wav, Shift-fine, Emscripten WASM exports
```

## DSP Signal Graph & Real-Time Safety

```text
Voices (16 poly, MPE ch/bend/timbre/AT, Sustain CC64, Velocity)
  -> Modular Patchbay (Audio + CV + midi.aftertouch_out)
  -> Active FX Bank [active_fx_bank]: Master Filter/Shaper -> Pipe -> MultiComb -> MultiTap -> Aetherizer -> 8x8 FDN Reverb
  +  Spillover FX Bank [1 - active_fx_bank]: Drains outgoing preset's MultiTap/Aetherizer/Reverb tails with 0 input until energy < -72 dB
  -> Master Bus Gate (master.in_l / master.in_r patchbay check)
  -> DJ Performance Stage: Bipolar 24dB LP/HP Filter -> Momentary Stutter Micro-Looper (clock-synced) -> Momentary Washout Swell
  -> Mastering Strip: 2-Pole Rumble HPF (20-250 Hz) -> 1 kHz Tilt EQ (-6..+6 dB) -> Lookahead Brickwall Limiter (ceil -0.3 dBFS)
  -> Metering Tap (K-weighted BS.1770 LUFS, Stereo Correlation, Peak dBFS, Limiter GR dB)
  -> Lock-Free Live WAV Stem Recorder Tap (zero heap allocation on audio thread)
  -> Stereo Out L/R
```

### FX Tail Spillover Mechanics
- `GFSynth` owns `GFFxBank fx_banks[2]` (each holding `GFPipeState`, `GFMultiCombState`, `GFMultiTapState`, `GFAetherizer`, `GFSpaceReverbState`, plus its saved `GFPatchSnapshot` FX params and `bool active_tail`).
- When a preset switch calls `gf_synth_trigger_spillover(s)`:
  1. Active voices are released gracefully (no instant zeroing).
  2. Current `active_fx_bank` saves its outgoing FX params and marks `spillover_active = true` (`spillover_samples_left = 12 * sample_rate`).
  3. `active_fx_bank` flips to `1 - active_fx_bank` and resets only the fresh bank's delay state so the new preset starts pristine while the outgoing bank rings out smoothly in parallel.
  4. On each sample, if `spillover_active`, the outgoing bank processes `(0.0f, 0.0f)` input and mixes its decaying stereo tail into the pre-master-gate stereo sum; once tail RMS drops below `2.5e-4f` for a full block (or timer expires), `spillover_active` clears cleanly.

### Unified Master Clock & Beat Sync
- `GFMasterClock` runs per-sample inside `gf_synth_render_block`: `beat_phase += (bpm / 60.0) / sample_rate`.
- `gf_clock_nudge(&clock, delta_beats)` applies smooth phase nudge (`[-0.5, +0.5]` beats) over ~120 ms so beatmatching produces zero pitch pops.
- `gf_clock_tap(&clock, now_sec)` stores up to 4 timestamps, resets if `now_sec - last > 2.5s`, and updates `bpm` from mean interval.
- `GFSequencer`, `GFDjMaster` stutter length (`60 / bpm * div_beats`), Lua `Arp`, and Lua `Looper` all synchronize to `clock.bpm` and `clock.beat_phase`.

### Dual-Preset A<->B Morph & 8 Morphable Scenes
- `GFMorphBank` holds `GFPatchSnapshot slot_a`, `slot_b`, `scenes[8]`, `float ab_morph`, `bool ab_enabled`, `int active_scene`, `int target_scene`, `float scene_morph_pos`, `float scene_morph_sec`.
- `compute_effective_patch()` resolves: if `scene_morphing`, interpolate `scene_from` -> `scenes[target_scene]` by smoothstep `scene_morph_pos`; else if `ab_enabled`, interpolate `slot_a` -> `slot_b` by `ab_morph`; then apply XYZ Orb and Macro modulations on top.

## External Lua Scripting Layout

New external Lua modules (all registered in `assets/manifest.json` and covered in `tests/unit/lua/run_lua_tests.lua`):
- `assets/scripts/dsp/scales_chords.lua`: 9 musical scales, root `0..11`, Highlight/Fold keyboard note mapping, 8 dynamic cinematic chord pads with reference-counted polyphonic note tracking.
- `assets/scripts/dsp/preset_io.lua`: Deterministic `.lua` preset serializer/exporter matching `assets/patches/` format + A/B compare helper.
- `assets/scripts/dsp/midi_learn.lua`: CC-to-parameter mapping registry, right-click learn arming state, MPE channel state helpers.
- `assets/scripts/dsp/preset_browser.lua`: Tag/search/favorites filtering over `assets/patches/catalog.json`, Slot A/B loading hooks.

Updated external Lua modules:
- `assets/scripts/dsp/looper.lua`: Bar-quantized 4-lane phrase looper with per-lane Mute, Solo, active lane selection, and Undo Last Overdub stack (keeping Lane 1 backwards-compatible with all 108 Zimmer melodies & existing tests).
- `assets/scripts/dsp/mutator.lua`: Per-module locks (`osc`, `filter`, `fx`, `mod`) respected during parameter, cable, and envelope mutation.
- `assets/scripts/dsp/arp.lua`: Synced to `gf.clock.get_bpm()`.
- `assets/scripts/rooms/r6_bridge_mutator.lua`: Adds 3D DJ Performance & Mastering rack (Bipolar Filter, Freeze/Stutter/Washout pads, HPF/Tilt/Limiter, Tap/Nudge), 3D Mutator Module Lock switches + A/B Compare + Export buttons, 3D 4-Lane Looper Mute/Solo/Undo controls, and 3D Scene Snapshot / A<->B Morph controls.
- `assets/scripts/rooms/r7_preset_archive.lua`: Integrates tag filter, favorites toggle, and Load-to-A / Load-to-B actions.
- `assets/scripts/ui/compass_minimap.lua`: Velocity + vertical-aftertouch piano interaction, Scale Highlight/Fold rendering, collapsible 8-Pad Cinematic Chord Strip, Sustain/Pitch-Bend strip, DJ Stage FX quick pads, Beat LED + BPM/Tap, and live Stereo/LUFS/GR mastering meter bar.
- `assets/scripts/main.lua`: Integrates Shift-fine drag (`6x`), double-click-to-default reset (`0.35s` window), mouse-wheel 3D widget stepping, right-click MIDI Learn on widgets (while preserving right-drag look on empty space), and momentary 3D stage pad press/release.

## Web Runtime & GitHub Pages Packaging

- `web/shell.html` & `web/js/bridge.js`:
  - Preserves existing `#gf-overlay-bar`, `#gf-preset-select`, `#gf-melody-select`, `#gf-rec-btn`, `#gf-loop-btn`, `#gf-mutate-btn`, `#gf-audio-btn`, `#gf-xr-btn` IDs and Touch/WebXR layouts.
  - Adds a compact toggleable **PRO DRAWER** (`PRO` button) housing: Tag/Search/Favorites Preset Browser (with A/B Load), Dual-Preset A<->B Morph fader + 8 Scene Snapshot buttons, BPM/Tap/Nudge, Live WAV REC + Download, `.lua` Preset Export, User `.wav` Sample Drop/Picker, and Web MIDI/MPE status badge.
  - Registers `wheel`, `dblclick`, drag-and-drop `.wav`, and `navigator.requestMIDIAccess()` handlers.
- Zero baked-in assets: all scripts, enriched `patches/catalog.json`, models, shaders, sounds, melodies, and presets remain strictly external in `assets/` beside the built executable and on `gh-pages`.

## Testing & Verification Strategy (>=95% Coverage)

1. **C Unit Tests (`tests/unit/c/`)**: Add dedicated `test_pro_upgrade.c` (plus extensions to `test_dsp.c`, `test_lua_host.c`, `test_platform.c`, `test_assets.c`) covering every new C module & branch to maintain `>=95%` overall C line coverage verified via `gcovr --root . build/linux-coverage --filter '^src/' --fail-under-line 95`.
2. **Lua Unit Tests (`tests/unit/lua/run_lua_tests.lua`)**: Add all 4 new Lua modules to `target_files` and add comprehensive tests covering Tier 1–3 Lua features to maintain `>=95%` Lua line coverage.
3. **Native Headless E2E (`tests/e2e/native_e2e.py`)**: Verify FX tail spillover non-silence after preset switch, DJ bipolar filter/stutter/freeze/washout, sustain CC64 + pitch bend, unified BPM clock tap/nudge, 4-lane looper mute/solo/undo, mastering limiter ceiling + LUFS telemetry, Live WAV stem export file validity, `.lua` preset export round-trip, dual-preset A<->B morphing, and `<64 KB` C source check.
4. **Playwright Web/Mobile/WebXR E2E (`tests/e2e/web/run_web_e2e.mjs`)**: Verify all existing Desktop/Mobile/WebXR flows plus Web MIDI mock + MIDI Learn + MPE, `.wav` sample import, `.lua` preset export, Live WAV REC bytes, Tag/Search/Favorites browser, Scale Fold + Chord Pads, DJ Stage Pads, and Dual-Preset A<->B Morph + Scenes.
