# Citadel Modular Expansions: 11 New Synthesizer Modules & Dynamic Multi-Room / Multi-Level Architecture

## Why
Green Fairy's 7-room Retro-3D Sanctum Citadel now stands embedded within an explorable mountain valley, inviting sound designers to expand the synthesizer beyond its original 3-channel Absynth core. Adding 11 complementary physical-modeling, West Coast, vocal, generative, percussive, spectral, tape/micro-looper, and spatial-acoustic modules — and allowing users and presets to construct them dynamically as **additional outer landscape pavilions** OR **stacked upper Citadel tower levels** directly on top of the original Citadel — turns the Citadel itself into a living, expandable modular instrument.

## What Changes
1. **11 New Real-Time C11 DSP Modules & Patchbay Ports**:
   - **Modal Resonator** (12-mode resonant bank with strike/bow/blow/ext-audio exciter)
   - **West Coast Complex Oscillator + Multi-Stage Wavefolder + Vactrol LPG + Source of Uncertainty**
   - **Vocal Tract / Choir Formant Physical Synth** (glottal + breath exciter through 4 morphable vocal formants)
   - **Multi-String Sympathetic Harp** (6-string extended Karplus-Strong waveguide with allpass stiffness & inter-string sympathy)
   - **Modular Analog/FM Drum Forge + 4-Lane Euclidean Polyrhythmic Sequencer** (Kick, Snare, FM Hats, Modal Tom synced to Master BPM Clock)
   - **Chaos Strange-Attractor Oscillator & CV** (Lorenz, Rössler, Chua audio & CV generators)
   - **Generative Turing Machine + Scale Quantizer + Clock Divider + Boolean Gate Logic**
   - **Dual Function Generator (Maths-style)** (dual rise/fall slew limiters & cycling envelopes with EOR trigger)
   - **Spectral Resynthesis & Freeze / Formant-Shift Filter Bank** (16-band harmonic resonator with live Spectral Freeze)
   - **Analog Tape Echo + BBD Ensemble Chorus + Bitcrusher + Live Micro-Looper**
   - **Spatial 3D Acoustic Link** (couples player's live 3D Citadel/landscape distance & elevation to airy horizon acoustics)
2. **Dynamic Multi-Room & Multi-Level Citadel Expansion System**:
   - Expand room architecture from fixed 7 rooms to `GF_MAX_ROOMS = 16`, supporting dynamic room registration, removal, frustum culling, 3D racks/widgets/cables, and vertical multi-level navigation (**Level 2 Citadel Halls** at `y = +5.6 m` with elevated skybridges and **Level 3 Crown Observatory** at `y = +15.6 m`, plus **Outer Landscape Pavilions** along the valley trails).
   - Provide user controls in **Room 6 3D Citadel Architect**, **Compass HUD expansion room pills**, and **Web Pro Drawer** to add/remove/jump to any of the 5 expansion module wings as an Upper Level or Outdoor Pavilion.
3. **360 External Presets (320 Enriched + 40 New Expansion Showcases)**:
   - Update `generators.lua` so loading any preset with `expansions = { ... }` automatically builds the required upper Citadel levels or landscape pavilions and wires expansion cables.
   - Enrich all 320 existing presets across the 8 realms with realm-appropriate expansion rooms & tasteful complementary module layers.
   - Add a 9th realm (`citadel_expansions`) containing 40 new showcase presets (360 total in `assets/patches/catalog.json`).

## Impact
- **Zero baked-in assets**: Only 1 new external Lua script (`assets/scripts/rooms/citadel_expansions.lua`) added to `assets/manifest.json` (119 entries `< 120`), reusing external 3D OBJ/voxel/sprite assets.
- **Clean modular C11 footprint**: New DSP isolated in `src/dsp/ext_synths.c`, `src/dsp/ext_perc_mod.c`, and `src/dsp/ext_fx.c`; all `src/` files strictly `< 65536` bytes.
- **Strict verification**: `>= 95%` C and Lua line coverage, `openspec validate --all --strict`, Native + Playwright Desktop/Mobile/WebXR E2E passing.
