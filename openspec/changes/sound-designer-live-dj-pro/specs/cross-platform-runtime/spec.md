## ADDED Requirements

### Requirement: Web MIDI, MPE, and extended desktop pointer forwarding
The cross-platform runtime SHALL forward mouse-wheel events, double-click/Shift-fine modifiers, and Web MIDI / virtual MIDI byte streams (Notes, CC, CC64 Sustain, Pitch Bend, Channel/Poly Aftertouch, and MPE member channels) cleanly into the C engine and Lua layer.

#### Scenario: Receiving Web MIDI and wheel events in browser
- **GIVEN** the Web build running in a browser with `navigator.requestMIDIAccess` available
- **WHEN** a MIDI device sends note, sustain CC64, pitch bend, or CC messages and the user scrolls the wheel over the canvas
- **THEN** MIDI messages route directly to the DSP engine and MIDI Learn bindings, and wheel events adjust hovered 3D controls

### Requirement: Drag-and-drop user WAV import and browser/native preset & stem export
The runtime SHALL allow users to drag-and-drop `.wav` audio files onto the application window or canvas to load them into Sample/Granular oscillator slots, and SHALL support exporting `.lua` presets and recorded stereo `.wav` stems to disk on native or downloadable browser Blobs on Web.

#### Scenario: Importing a dropped WAV file and exporting a recorded WAV stem on Web
- **GIVEN** the Web build running in a browser
- **WHEN** a user drops or imports a valid `.wav` buffer and records/stops a stereo master stem
- **THEN** the sample loads into the requested oscillator sample slot and the recorded WAV export yields a valid non-empty RIFF/WAVE binary payload
