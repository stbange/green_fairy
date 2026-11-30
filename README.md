# Green Fairy

**Green Fairy** is a playful, walkable **retro-3D modular synthesizer playground** set inside an expandable stone Citadel surrounded by an explorable, music-reactive landscape.

Instead of staring at a flat plugin window, you wander from hall to hall, twist glowing 3D knobs, drag dangling patch cables across rooms, step outside through the Citadel gates to roam the hills, and even stack new synthesizer wings on top of the Citadel roof (Levels 2 & 3) or out in the valley.

**[Try it directly in your browser (Web & WebXR)](https://stbange.github.io/green_fairy/)**

It is built first and foremost to be **fun to explore and jam with** — a slightly wild synthesizer variant for sparking happy accidents — while packing enough real synthesis depth (West Coast wavefolding, physical modeling, spectral freezing, chaos attractors, 68-stage envelopes, Web MIDI/MPE, `.wav` sample drop-in, and direct stereo `.wav` stem recording) that sound designers, modular enthusiasts, and producers can genuinely pull weird, usable textures straight into their own tracks.

Built in **C11 + SDL3 + OpenGL (GL 3.3 Core / WebGL2 & GLES 3.0)** with hot-reloadable **Lua 5.4** scripts, **zero baked-in assets**, and **360 external `.lua` presets**.

---

## What Makes It Fun (and Surprisingly Deep)

### 1. Walkable Multi-Level Citadel & Explorable Landscape
- **7 Core Citadel Halls** (`assets/scripts/rooms/`):
  1. **Room 1 — Oscillator Conservatory**: 3 curved oscillator racks + a 32-bar interactive 3D wavetable harmonic sculptor and live waveforms.
  2. **Room 2 — Filter & Shaper Foundry**: Per-channel and master 14-mode filters + 6 wave-transfer shapers with live 3D frequency response curves.
  3. **Room 3 — 68-Stage Envelope Observatory**: Giant 3D breakpoint rail where you can grab and drag envelope stages in mid-air across 12 assignable envelopes.
  4. **Room 4 — Clockwork Mod & Trunk Patchbay**: Triple LFOs, Quad VCA matrix, 16-step polyrhythmic sequencer, and central cross-room cable trunk.
  5. **Room 5 — Aetherium & Acoustics Chamber**: 24-grain Aetherizer cloud, bidirectional waveguide pipe, 6-voice chordal multi-comb, 6-tap delay, and 8x8 FDN reverb.
  6. **Room 6 — Performance Bridge, Looper & Mutator Lab**: Floating 3D XYZ Morph Orb, tilted **61-key 3D concert keyboard**, bar-quantized **4-lane Phrase Looper**, **Mutator** patch-breeder (with module locks & undo), momentary Stage FX pads (Freeze / Stutter / Washout), 8 one-finger chord pads, and the **3D Citadel Architect** rack.
  7. **Room 7 — Preset Archive**: Walkable 3D preset browser across **9 realms (360 presets)**.
- **Walk Outside & Explore**: Step through any of the 6 twin-tower Citadel gates onto causeway paths into a continuous surrounding landscape whose terrain, sky, flora, floating crystals, and creatures transform and pulse with whatever preset and notes you play.
- **Expand the Citadel Upward or Outward** (`assets/scripts/rooms/citadel_expansions.lua`):
  - Add any of **5 modular expansion wings** either stacked on top of the Citadel (**Level 2 Halls** with skybridges at `+5.6 m` and the **Level 3 Crown Observatory** perched atop the keep at `+15.6 m`) or placed as **Outer Landscape Pavilions** out in the hills.
  - Presets automatically build the rooms and upper towers they need when loaded, and you can add, relocate, or clear wings live from Room 6, the HUD quick-jump pills, or the Web **LAB** drawer.

### 2. Core Synth Engine + 11 Modular Expansion Modules (`src/dsp/`)
- **Core Multi-Mode Voices**:
  - **9 Oscillator Modes**: Single & Double Wavetables, FM, RingMod, Sample playback (with drag-and-drop user `.wav` import), 16-grain Cloud Granular, Fractalizer, Hilbert frequency shifter, and 8-voice Super-Unison.
  - **14 Filter Topologies & 6 Waveshapers**: SVF, nonlinear ZDF 24 dB Ladder, Allpass, damped Karplus-Strong `Comb+`/`Comb-`, 5-vowel Formant, Granular filter, and 256-point transfer shapers.
  - **12× 68-Stage Envelopes & 8 Microtunings**: Sustain, Loop, Tempo-Synced Pulse, embedded `Env-LFO`, and CV `Scrub` modes; `12-TET`, `Just`, `Pythagorean`, `Bohlen-Pierce`, `Quarter-Tone`, `Pelog`, `Carlos Alpha`, and `Harmonic` scales.
- **11 Modular Expansion Modules (across 5 Buildable Wings)**:
  - **Modal Resonator** (12 coupled modes, mallet/bow/wind/pluck exciters) & **6-String Sympathetic Harp** (Karplus-Strong waveguides with stiffness & bridge sympathy).
  - **West Coast Complex Oscillator + 5-Stage Wavefolder + Vactrol LPG + Source of Uncertainty** & **Vocal Tract / Choir Formant Synth**.
  - **4-Lane Euclidean Drum Forge** (clock-synced analog/FM kit) & **Chaos Strange Attractor** (Lorenz, Rössler, and Chua audio/CV oscillators).
  - **Turing Machine + Scale Quantizer + Clock Divider + Boolean Gate Logic** & **Dual Function Generator (*Maths*)**.
  - **16-Band Spectral Resynthesis & Freeze**, **Analog Tape Echo + BBD Chorus + Bitcrusher + Live Micro-Looper**, and **Spatial 3D Acoustic Link** (where your physical position and elevation in the Citadel or valley subtly shape the stereo horizon acoustics).
- **Physical Audio + CV Cable Patchbay (`src/dsp/patchbay.c`)**:
  - Over 120 typed Audio, CV, and Trigger jacks, draggable mid-cable bipolar **3D Attenuverter Rings** (`[-2.0, +2.0]`), glowing overhead conduits, topological sorting, and 1-sample `tanh`-saturated feedback loops.

### 3. Jam, Sample & Take Sounds Into Your Own Setup
- **360 External `.lua` Presets & 108 Ambient Melodies**: 9 thematic realms (including 40 dedicated expansion showcases in `citadel_expansions/`) with tag/search/favorites browsing, smooth FX tail spillover when switching patches, and 108 slow ambient/organ melody loops to jam over.
- **Playable Anywhere**:
  - **Desktop & Web**: Velocity + vertical-aftertouch on-screen 49-key piano, scale highlighting/folding, 8 one-finger chord pads, Shift-fine / double-click-reset / mouse-wheel 3D knobs, `WASD` + right-drag look, `1`–`7` room jumps, `8` to step outside, click any rack title for **Rack-Focus** zoom.
  - **Mobile Touch Web**: Automatic touch layout with 1-finger look, 2-finger walk, virtual thumb pads, and a 25-key multi-touch piano.
  - **WebXR (`immersive-vr`)**: Stereoscopic VR rooms with 6DoF laser knob-twisting and 3D cable patching.
- **Handy for Sound Designers & Producers**:
  - **Web MIDI, Right-Click MIDI Learn & MPE** for expressive hardware controllers.
  - **Drag-and-Drop User `.wav` Samples** straight into the sample/granular engine.
  - **Dual-Preset A↔B Morphing & 8 Scene Snapshots**, **A/B Compare**, **`.lua` Patch Export**, and **Live Stereo `.wav` Stem Recording** (with master HPF, tilt EQ, limiter, and LUFS/correlation meters) so any fun experiment can be captured cleanly and dropped into a DAW.

---

## Directory Structure

```text
green_fairy/
├── assets/                 # 100% external assets beside the binary (zero baked-in data)
│   ├── manifest.json       # Core boot asset list for fast Web HTTP hydration
│   ├── scripts/            # Lua Citadel rooms, dynamic expansions, looper, mutator, worlds, HUD
│   ├── patches/            # catalog.json + 360 external .lua presets across 9 realms
│   ├── melodies/           # catalog.json + 108 external ambient/organ .lua melodies across 6 suites
│   ├── wavetables/         # 16 external harmonic/formant wavetable definitions
│   ├── sounds/             # 16 external acoustic & spectral .wav textures
│   ├── models/             # Retro-3D Citadel shells, bastion, gatehouses, terrain, racks, knobs
│   ├── sprites/            # Animated pixel-art sprites (.tga)
│   ├── voxels/             # Optional neighbor-culled voxel spires (.gfvox)
│   ├── shaders/            # GLSL shaders (mesh, catenary cable pulse, sprite, HUD)
│   └── fonts/              # External bitmap font atlas & metrics (2D + 3D plaques)
├── src/                    # C11 core engine (core, assets, dsp, render, lua, platform)
├── web/                    # Emscripten HTML shell & WebXR / touch / MIDI / browser bridge
├── tests/                  # C unit tests, Lua unit tests, 360-preset audit & E2E suites
└── openspec/               # OpenSpec specifications & change history
```

## Building & Running

### Desktop (Linux / macOS / Windows)

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
./build/linux-debug/green_fairy
```

Windows and macOS use `cmake --preset windows-release` and `cmake --preset macos-release`.

### Web & WebXR (Emscripten)

```bash
source /path/to/emsdk/emsdk_env.sh
cmake --preset web-emscripten
cmake --build --preset web-emscripten
python3 -m http.server 8080 --directory build/web-emscripten
```

## Testing & Verification

```bash
# 1. C unit tests + 360-preset vault audit + >=95% C line coverage
cmake --preset linux-coverage
cmake --build --preset linux-coverage
ctest --test-dir build/linux-coverage --output-on-failure
gcovr --root . build/linux-coverage --filter '^src/' --fail-under-line 95

# 2. Lua unit tests + >=95% Lua line coverage
./build/linux-coverage/gf_lua_test_runner --assets assets --fail-under 95

# 3. Native headless 3D + DSP + cable re-patching E2E suite
xvfb-run -a env LIBGL_ALWAYS_SOFTWARE=1 python3 tests/e2e/native_e2e.py ./build/linux-coverage/green_fairy

# 4. Playwright Desktop, Mobile Touch & WebXR E2E suite
node tests/e2e/web/run_web_e2e.mjs build/web-emscripten
```
