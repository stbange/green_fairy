## ADDED Requirements

### Requirement: Physical-modeling, West Coast, vocal, and sympathetic string expansion synthesis modules
The synthesis engine SHALL provide four real-time expansion voice/generator modules integrated with polyphonic note triggers and the modular patchbay: a 12-mode Modal Resonator (`modal.*`), a West Coast Complex Oscillator with multi-stage wavefolder, organic vactrol low-pass gate, and Source of Uncertainty (`wc.*`), a 4-formant Vocal Tract Choir physical synthesizer (`vocal.*`), and a 6-string Sympathetic Harp extended Karplus-Strong waveguide (`harp.*`).

#### Scenario: Exciting physical-modeling and West Coast synthesis modules produces finite distinct timbres
- **GIVEN** a synthesis engine initialized with default patch
- **WHEN** `modal.mix`, `wc.mix`, `vocal.mix`, or `harp.mix` is raised independently and a MIDI note is triggered
- **THEN** each module renders finite, non-silent stereo audio with bounded peak amplitude and distinct spectral character responsive to its timbre controls

### Requirement: Clock-synced Euclidean percussion, chaos attractor, Turing sequencer, and dual Maths
The synthesis engine SHALL provide a Master-Clock-synced 4-voice Euclidean drum forge (`drums.*`), a 3-system Lorenz/Rössler/Chua chaos audio/CV oscillator (`chaos.*`), a 16-bit Turing Machine shift register with quantizer, clock divider, and Boolean logic (`turing.*`), and a Dual Maths rise/fall cycling function generator (`maths.*`).

#### Scenario: Euclidean drums and generative modulation sources produce deterministic clock-synced outputs
- **GIVEN** the Master BPM Clock running at 120 BPM with `drums.enabled`, `turing.enabled`, `maths.cycle1`, and `chaos.audio_mix` configured
- **WHEN** audio frames are rendered across multiple beats
- **THEN** Euclidean triggers fire deterministically on Bjorklund rhythm steps, chaos state stays bounded without divergence or NaNs, Turing pitch/gate/logic outputs step cleanly on clock subdivisions, and Maths outputs oscillate smoothly within bounds

### Requirement: Spectral freeze resynthesis, analog tape/BBD/bitcrusher/micro-looper, and 3D spatial acoustic link
The synthesis engine SHALL provide a 16-band Spectral Resynthesis & Freeze / Formant-Shift filter bank (`spectral.*`), an Analog Tape Echo with wow/flutter/saturation paired with BBD Ensemble Chorus, Bitcrusher/Sample-Rate Decimator, and live-input granular Micro-Looper (`tape.*`), and a Spatial 3D Acoustic Link (`spatial.*`) that modulates airy horizon filtering and stereo spatial breadth from the listener's live 3D camera distance and elevation.

#### Scenario: Spectral freeze holds harmonic spectrum and spatial link tracks 3D listener elevation
- **GIVEN** audio flowing through the master expansion chain with `spectral.mix` and `tape.mix` active
- **WHEN** `spectral.freeze` is engaged while input drops to silence and `gf_synth_set_listener_pos` moves from Citadel center `(0, 1.6, 0)` to an upper level or outer hillside
- **THEN** the frozen spectral bank sustains decaying harmonic content cleanly without NaNs, the tape/BBD/micro-looper renders finite processed audio, and the spatial acoustic link smoothly adapts to the listener's 3D coordinates
