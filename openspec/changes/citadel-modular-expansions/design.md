# Design: Citadel Modular Expansions

## Architecture Overview
1. **Heap-Allocated Expansion DSP Bank (`GFExtDspState`)**:
   - Held as a pointer `struct GFExtDspState *ext_dsp;` inside `GFSynth` to keep `sizeof(GFSynth)` small and stack-safe.
   - Split cleanly across three modular C11 translation units:
     - `src/dsp/ext_synths.h/.c`: Modal Resonator, West Coast Complex/Wavefolder/Vactrol LPG/Uncertainty, Vocal Tract Formant Synth, and 6-String Sympathetic Harp.
     - `src/dsp/ext_perc_mod.h/.c`: 4-Voice Euclidean Drum Engine (clock-synced), Chaos Strange Attractor (Lorenz/Rössler/Chua), 16-bit Turing Machine + Quantizer + Logic, and Dual Maths Function Generator.
     - `src/dsp/ext_fx.h/.c`: 16-Band Spectral Resynthesis/Freeze Bank, Analog Tape Echo + BBD Chorus + Bitcrusher + Micro-Looper, and Spatial 3D Acoustic Link.
   - All parameters are exposed via `GFParamId` (`GF_P_EXT_BASE` onwards) with canonical dot-separated names (`modal.*`, `wc.*`, `vocal.*`, `harp.*`, `drums.*`, `chaos.*`, `turing.*`, `maths.*`, `spectral.*`, `tape.*`, `spatial.*`), cleanly zeroed/reset on `gf_synth_reset_default_patch()` so switching presets never leaks active drum grooves or chaos drones.
   - All 11 engines register modular patchbay nodes and typed audio/CV/trigger jacks in `src/dsp/patchbay.h/.c` (`GF_MAX_CABLES = 192`).

2. **Dynamic Multi-Room & Multi-Level Citadel (`GF_MAX_ROOMS = 16`)**:
   - Base Rooms `1..7` remain immutable ground-floor Citadel rooms (`gf_sanctum_room_def(1..7)` unchanged).
   - Dynamic Room Slots `8..15` live in `GFCameraRig.dyn_rooms[]` with `active`, `level` (`0` = Landscape Pavilion, `1` = Citadel Level 2 at `y = +5.6 m`, `2` = Citadel Level 3 Crown at `y = +15.6 m`), world `center`, `walk_radius`, `spawn_offset`, `spawn_yaw`, and `theme_rgb`.
   - `gf_camera_walk()` honors `active_level`:
     - Level `0`: walks seamlessly across original Citadel ground rooms, 6 Gateways, outer valley landscape, and any placed Outdoor Landscape Pavilions (`R = 42 m`).
     - Level `1`: walks across elevated Level 2 Halls (`y = +5.6 m`) and interconnecting skybridges (`z in [-22, +22]`, `x in [-20, +20]`), clamped cleanly to active Level 2 rooms and bridges.
     - Level `2`: walks across the Level 3 Crown Observatory deck (`y = +15.6 m`, `R <= 7.2 m`).
   - `gf_spatial_remove_room()` and `gf_scene_remove_room()` allow clean add/remove/rebuild of any dynamic room slot without touching Rooms `1..7` or leaking racks/widgets/entities.
   - Capacities bumped cleanly: `GF_MAX_RACKS_3D = 96`, `GF_MAX_WIDGETS_3D = 2048`, `GF_MAX_SCENE_ENTITIES = 1024`, `GF_MAX_CABLES = 192`.

3. **5 Modular Expansion Wings & Auto-Building Presets**:
   - Implemented in external `assets/scripts/rooms/citadel_expansions.lua` (119th entry in `assets/manifest.json`):
     - `resonator` (**Resonance & Strings Conservatory**): Modal Resonator + Sympathetic Harp
     - `westcoast` (**West Coast Buchla & Vocal Hall**): West Coast Complex/Wavefolder/LPG + Vocal Tract Choir
     - `percussion` (**Euclidean Rhythm & Chaos Forge**): 4-Lane Euclidean Drum Engine + Chaos Attractor
     - `generative` (**Generative Turing & Maths Spire**): Turing Machine + Quantizer/Logic + Dual Maths
     - `acoustics` (**Spectral Tape & Spatial Observatory**): Spectral Freeze + Tape/BBD/Crush/Micro-Looper + Spatial 3D Link
   - Each wing can be constructed either on an **Upper Citadel Level** (`level2_center`, `level2_north`, `level2_south`, `level2_east`, `level3_crown`) with elevated stone platforms, skybridges, pillars, and beacons, OR as an **Outer Landscape Pavilion** (`pavilion_n/e/s/w/nw` at `R = 42 m` perched on `gf_terrain_height(x, z)`).
   - Presets specify `expansions = { { wing = "...", mode = "upper_level" | "pavilion" }, ... }`; `generators.lua` automatically invokes `Expansions.apply_preset_expansions()` so loading any preset materializes its rooms/levels immediately.
