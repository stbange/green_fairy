# Green Fairy

**Green Fairy** is a walkable retro-3D modular synthesizer experiment set inside an expandable stone Citadel out in the hills.

**[Open it in your browser (Web & WebXR)](https://stbange.github.io/green_fairy/)**

The idea is simple: what if a modular synth were a place you could actually walk around in? Instead of staring at another flat plugin window, you wander between rooms, spin 3D knobs, drag glowing patch cables across halls, step out the gates to roam a landscape that reacts to what you play, and stack extra synth wings onto the roof or out in the valley.

It's meant to be **fun first** — a weird, tactile synth variant to mess around with, mutate patches, and stumble into unexpected sounds. At the same time, there's plenty of real synthesis under the hood (West Coast wavefolding & vactrol LPG, modal resonators, sympathetic harp, vocal formants, 68-stage envelopes, Euclidean drums, chaos attractors, Turing Machine, spectral freeze, tape/BBD echo) plus Web MIDI/MPE, drag-and-drop `.wav` sampling, and stereo `.wav` recording — so if you're a sound designer, synth enthusiast, or producer, you can actually capture anything cool you stumble on and drop it straight into a track.

Built in C11, SDL3, OpenGL (GL 3.3 Core / WebGL2), and hot-reloadable Lua 5.4 scripts, with all 380 presets, melodies, models, and textures kept external under `assets/`.

---

## Exploring the Citadel

- **7 Ground-Floor Rooms**:
  1. **Oscillator Conservatory** — 3 oscillator racks + an interactive 3D 32-bar harmonic sculptor.
  2. **Filter & Shaper Foundry** — per-channel & master 14-mode filters and 6 waveshapers with live 3D curves.
  3. **Envelope Observatory** — a giant 3D 68-stage breakpoint rail you can grab and drag in mid-air.
  4. **Mod & Patchbay Hall** — triple LFOs, quad VCA matrix, 16-step sequencer, and cross-room cable trunk.
  5. **Effects Chamber** — 24-grain Aetherizer cloud, waveguide pipe, 6-voice chordal comb, 6-tap delay, and FDN reverb.
  6. **Performance Bridge** — floating 3D XYZ morph orb, 61-key 3D keyboard, 4-lane phrase looper, Mutator patch-breeder, momentary stage FX (Freeze / Stutter / Washout), 8 chord pads, and the **Citadel Architect** rack.
  7. **Preset Archive** — walkable 3D browser across 10 realms (380 presets, including **Cyberpunk Megacity**).
- **Walk Upstairs to Level 2**: Walk out the East or West archway of Room 6 to climb the **Twin Grand Stairways** straight up onto the **Level 2 Skywalk Ring** (`+5.6 m`) — stroll around the upper terrace and right into any Level 2 synth wings without teleporting.
- **Step Outside**: Press `8` (or walk out any of the 6 gates) to roam the surrounding landscape. The terrain, sky, flora, crystals, and creatures shift and pulse with the active preset and whatever notes you play.
- **Add Rooms & Upper Levels**: From Room 6 or the Web **LAB** drawer, add up to 5 extra synth wings either stacked onto the Citadel (**Level 2** halls + skywalk ring at `+5.6 m` and the **Level 3** observatory atop the keep at `+15.6 m`) or built out in the hills as **Landscape Pavilions**. Presets that use expansion modules spawn their rooms automatically.

## Synth & Modular Goodies

- **Core Voice Engine (`src/dsp/`)**:
  - 9 oscillator modes (single/double wavetable, FM, ring mod, sample playback with user `.wav` drop-in, 16-grain granular, fractalizer, Hilbert frequency shifter, 8-voice unison).
  - 14 filter modes (SVF, nonlinear ZDF 24 dB ladder, allpass, damped `Comb+`/`Comb-`, 5-vowel formant, granular) + 6 waveshapers.
  - 12× 68-stage envelopes (loop, tempo-pulse, embedded env-LFO, CV scrub) and 8 tuning scales (`12-TET`, `Just`, `Pythagorean`, `Bohlen-Pierce`, `Quarter-Tone`, `Pelog`, `Carlos Alpha`, `Harmonic`).
- **11 Expansion Modules (in 5 Buildable Wings)**:
  - **Modal Resonator** (12 coupled modes, 4 exciters) & **6-String Sympathetic Harp** (Karplus-Strong waveguides).
  - **West Coast Complex Osc + 5-Stage Wavefolder + Vactrol LPG + Source of Uncertainty** & **Vocal Tract Choir Synth**.
  - **4-Lane Euclidean Drum Forge** & **Chaos Strange Attractor** (Lorenz, Rössler, Chua audio + CV).
  - **Turing Machine + Quantizer + Clock Divider + Boolean Gate Logic** & **Dual Function Generator (*Maths*)**.
  - **16-Band Spectral Resynthesis / Freeze**, **Analog Tape Echo + BBD Chorus + Bitcrusher + Live Micro-Looper**, and **Spatial 3D Acoustic Link** (walking around the Citadel or climbing upstairs subtly shifts the stereo horizon acoustics).
- **3D Patchbay**: 120+ Audio, CV, and Trigger jacks with hanging cables, draggable bipolar attenuverter rings (`[-2.0, +2.0]`), and `tanh`-saturated feedback loops.
- **Easy Preset Browsing & Jamming**:
  - **380 external `.lua` presets** across **10 realms** (including 20 neon-noir **Cyberpunk Megacity** presets) + 108 ambient melody loops, smooth FX tail spillover when changing patches, and a Mutator with module locks & undo.
  - **Visual Preset Vault** on both Web (`PRESETS` button + `◀`/`▶`/`🎲` quick stepper) and Native/Touch HUD (`<` | `PATCHES` | `>`) — browse by Realm, Sound Role (Pads, Bass, Leads, Plucks, Vocal, Rhythm, Drones, Cyberpunk), Favorites, Recents, instant search, and hold-to-audition chords.
  - Dual-preset A↔B morphing, 8 scene snapshots, Web MIDI + right-click MIDI Learn + MPE, drag-and-drop `.wav` sample loading, `.lua` patch export, and live stereo `.wav` recording.
  - Works on **Desktop** (`WASD` + right-drag look, `1`–`8` room/outside jumps, click rack headers to zoom in), **Mobile Touch** (1-finger look, 2-finger walk, 25-key multi-touch keyboard), and **WebXR** (6DoF laser knob-turning and cable patching).

---

## Project Layout

```text
green_fairy/
├── assets/         # External scripts, 380 presets, 108 melodies, wavetables, models, shaders, fonts
├── src/            # C11 engine (core, assets, dsp, render, lua, platform)
├── web/            # Emscripten HTML shell & Web / WebXR / MIDI / touch bridge
├── tests/          # C unit tests, Lua unit tests, 380-preset audit & native/Web E2E suites
└── openspec/       # Specs & change history
```

## Building Locally

### Desktop (Linux / macOS / Windows)

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
./build/linux-debug/green_fairy
```

Use `windows-release` or `macos-release` on Windows / macOS.

### Web & WebXR (Emscripten)

```bash
source /path/to/emsdk/emsdk_env.sh
cmake --preset web-emscripten
cmake --build --preset web-emscripten
python3 -m http.server 8080 --directory build/web-emscripten
```

## Running Tests

```bash
cmake --preset linux-coverage && cmake --build --preset linux-coverage
ctest --test-dir build/linux-coverage --output-on-failure
gcovr --root . build/linux-coverage --filter '^src/' --fail-under-line 95
./build/linux-coverage/gf_lua_test_runner --assets assets --fail-under 95
xvfb-run -a env LIBGL_ALWAYS_SOFTWARE=1 python3 tests/e2e/native_e2e.py ./build/linux-coverage/green_fairy
node tests/e2e/web/run_web_e2e.mjs build/web-emscripten
```
