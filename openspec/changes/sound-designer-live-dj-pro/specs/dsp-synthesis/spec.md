## ADDED Requirements

### Requirement: Dual-bank FX tail spillover on preset switches
The synthesis engine SHALL maintain dual master FX processing banks so that switching presets transfers the outgoing preset's ringing delay, Aetherizer, and reverb tails to a spillover bank that decays naturally with zero input while the newly loaded preset processes cleanly on the active bank without hard cuts or discontinuities.

#### Scenario: Switching from wet cathedral preset to dry preset preserves decaying tail
- **GIVEN** a synthesis engine playing a note through a preset with high reverb and multitap delay wet mix
- **WHEN** preset spillover is triggered and a dry preset with zero reverb/delay wet mix is loaded with no new notes
- **THEN** subsequent rendered stereo audio blocks contain finite, non-silent, smoothly decaying spillover tail energy from the outgoing preset before fading to silence

### Requirement: DJ bipolar master filter and momentary stage FX pads
The synthesis engine SHALL provide a center-transparent bipolar master DJ filter (`dj.filter` in `[-1.0, +1.0]`, resonant 24 dB low-pass below zero and resonant 24 dB high-pass above zero) and momentary real-time `dj.freeze`, beat-synced `dj.stutter` (`1/4`, `1/8`, `1/16`, `1/32` divisions), and `dj.washout` transition stage effects.

#### Scenario: Bipolar DJ filter low-pass and high-pass sweep
- **GIVEN** a harmonic broadband note rendering through the master bus
- **WHEN** `dj.filter` is set to `-0.75` and then `+0.75` versus neutral `0.0`
- **THEN** `-0.75` attenuates high frequencies while `+0.75` attenuates low frequencies, and `0.0` passes the signal transparently without clicks or NaNs

#### Scenario: Momentary stutter, freeze, and washout engagement and release
- **GIVEN** active audio playing at a configured master BPM
- **WHEN** `dj.stutter`, `dj.freeze`, or `dj.washout` is engaged and later released
- **THEN** each momentary effect alters the rendered stereo audio cleanly in sync with the master clock and returns smoothly to normal signal flow upon release

### Requirement: MIDI sustain pedal, pitch bend, aftertouch, and MPE expression
The synthesis engine SHALL support MIDI Sustain Pedal (CC64) voice hold and release, smoothed pitch bend with configurable semitone range, polyphonic and channel aftertouch routed to `midi.aftertouch_out`, and MPE per-channel voice tracking for independent per-voice pitch bend, CC74 timbre slide, and channel pressure.

#### Scenario: Sustain pedal holds released notes until pedal up
- **GIVEN** sustain pedal (`CC64 >= 64`) engaged while a note is triggered and released with note-off
- **WHEN** audio frames are rendered while sustain remains held and then after `CC64 = 0` is sent
- **THEN** the voice stays gated throughout sustain hold and enters its envelope release phase once the sustain pedal is released

#### Scenario: Per-channel MPE independent pitch bend and timbre
- **GIVEN** MPE enabled with two simultaneous voices triggered on MIDI channels 2 and 3
- **WHEN** pitch bend and CC74 slide messages arrive on channel 2 only
- **THEN** channel 2's voice pitch and timbre modulate independently while channel 3's voice remains unaffected

### Requirement: Unified master BPM clock with tap tempo and beat nudge
The synthesis engine SHALL provide a sample-accurate unified Master BPM clock (`[30, 240]` BPM) supporting 4-tap Tap Tempo calculation and live +/- beat phase nudging, synchronizing the step sequencer, DJ stutter divisions, arpeggiator, and phrase looper.

#### Scenario: Tap tempo updates unified clock BPM
- **GIVEN** a master clock initialized at 112 BPM
- **WHEN** four tap-tempo events are supplied 0.50 seconds apart
- **THEN** the unified master BPM converges to 120.0 BPM and updates synchronized tempo consumers

### Requirement: Master mastering strip and Stereo/LUFS metering
The synthesis engine SHALL process master output through a configurable 20–250 Hz rumble high-pass filter, a +/-6 dB 1 kHz pivot Tilt EQ, and a zero-overshoot lookahead brickwall peak limiter, and SHALL report stereo phase correlation, limiter gain reduction (dB), true peak (dBFS), and ITU-R BS.1770 K-weighted LUFS loudness in real-time telemetry.

#### Scenario: Brickwall limiter enforces peak ceiling under heavy drive
- **GIVEN** the master limiter enabled with ceiling `-0.3 dBFS` and `+12 dB` drive on loud polyphonic audio
- **WHEN** stereo audio blocks are rendered
- **THEN** output sample magnitude never exceeds the linear ceiling threshold and telemetry reports negative gain reduction, valid stereo correlation in `[-1, +1]`, and finite LUFS values

### Requirement: Lock-free live stereo WAV stem recording
The synthesis engine SHALL support arming, capturing, stopping, and exporting the post-limiter stereo master output into a standard 16-bit PCM 44.1 kHz RIFF/WAVE stem without performing heap allocation or blocking I/O on the audio rendering thread.

#### Scenario: Capturing and exporting a stereo WAV stem
- **GIVEN** the live WAV recorder started prior to audio rendering
- **WHEN** stereo audio blocks are rendered while notes play and recording is stopped and exported
- **THEN** the exported RIFF/WAVE payload contains valid stereo 16-bit PCM audio with non-zero RMS matching the rendered take

### Requirement: Dual-preset A/B morphing, 8 morphable scene snapshots, and runtime WAV sample import
The synthesis engine SHALL support continuous real-time parameter morphing between Preset Slot A and Preset Slot B (`morph.ab` in `[0.0, 1.0]`), storing and smoothly morphing across 8 Scene Snapshots, and loading user-provided 16/24-bit PCM or 32-bit float `.wav` audio bytes directly into Sample/Granular oscillator slots at runtime.

#### Scenario: Continuous A/B morph and scene snapshot glide
- **GIVEN** two distinct patch snapshots stored in Slot A and Slot B and a third snapshot stored in Scene 2
- **WHEN** `morph.ab` sweeps from `0.0` to `1.0` and Scene 2 is recalled with a `0.5s` morph time
- **THEN** effective synthesis parameters interpolate continuously without clicks, NaNs, or audio dropouts

#### Scenario: Runtime user WAV sample import into granular slot
- **GIVEN** a valid external 16-bit or 24-bit PCM `.wav` buffer provided at runtime
- **WHEN** the sample is imported into sample slot 15 and Oscillator 1 is set to Sample or Granular mode targeting slot 15
- **THEN** triggering a note synthesizes finite non-silent audio directly from the imported waveform
