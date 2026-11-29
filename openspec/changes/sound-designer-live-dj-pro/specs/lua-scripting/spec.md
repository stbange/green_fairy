## ADDED Requirements

### Requirement: Precision 3D knob ergonomics
The Lua interaction layer SHALL support Shift-fine dragging (`6x` precision reduction), double-click-to-default value reset on 3D knobs/faders/dials/attenuverter rings, and mouse-wheel adjustment when scrolling over hovered 3D widgets.

#### Scenario: Shift-fine drag, double-click reset, and wheel stepping on a 3D knob
- **GIVEN** a hovered or grabbed 3D rotary knob with a known default value
- **WHEN** the user drags with Shift held, scrolls the mouse wheel, and double-clicks the knob
- **THEN** Shift drag adjusts value at reduced fine sensitivity, wheel events step the normalized value smoothly, and double-click restores the knob's default value

### Requirement: Velocity-sensitive and vertical-aftertouch piano performance
The Lua keyboard controllers (2D chromatic pianos and Room 6 3D 61-key console) SHALL map vertical key strike position to note velocity and map continuous vertical pointer drag on held keys to per-note aftertouch modulation.

#### Scenario: Key strike velocity and vertical drag aftertouch
- **GIVEN** a user pressing a key near its lower edge versus its upper edge and sliding vertically while holding
- **WHEN** pointer down and vertical pointer move events are dispatched
- **THEN** lower strikes emit higher velocity than upper strikes and vertical movement continuously updates note aftertouch

### Requirement: Scale highlight, scale fold, and 8 one-finger cinematic chord pads
The Lua performance layer SHALL provide a musical scale selector (root + scale intervals) capable of highlighting in-scale keys or folding the keyboard to in-scale keys only, alongside 8 one-finger cinematic chord pads that trigger multi-note voicings with reference-counted release.

#### Scenario: Folding keyboard to scale and playing overlapping chord pads
- **GIVEN** Natural Minor scale on root D with Fold mode enabled
- **WHEN** the keyboard layout is built and Chord Pad 1 and Chord Pad 2 are pressed with overlapping holds and released sequentially
- **THEN** every key in the folded layout belongs to D Natural Minor and shared chord notes stay sustained until all pads referencing them are released

### Requirement: Bar-quantized 4-lane phrase looper with Mute, Solo, and Undo Last Overdub
The Lua phrase looper SHALL provide 4 independent phrase lanes synchronized to the unified Master BPM clock with bar-quantized loop lengths, per-lane Mute and Solo mixing, and Undo Last Overdub per lane while remaining compatible with the 108 external cinematic melodies.

#### Scenario: Multi-lane mute, solo, and undo last overdub
- **GIVEN** musical events recorded on Lane 1 and an overdubbed layer recorded on Lane 2
- **WHEN** Lane 2 is soloed, then unsoloed, Lane 1 is muted, and Undo Last Overdub is triggered on Lane 2
- **THEN** only active unmuted/soloed lanes trigger synth notes and Undo Last Overdub removes only the latest overdub take without deleting prior events

### Requirement: Lua preset export, A/B compare, and Mutator module locks
The Lua sound design layer SHALL serialize the active patch (parameters, cables, envelopes, sequencer, XYZ) into reloadable `.lua` preset source matching `assets/patches/`, provide instant A/B snapshot comparison, and honor per-module Mutator Locks (`osc`, `filter`, `fx`, `mod`).

#### Scenario: Exporting a preset and mutating with module locks
- **GIVEN** a modified patch with Mutator `osc` lock enabled
- **WHEN** the patch is exported to `.lua` text and `Mutator.mutate` runs
- **THEN** the exported `.lua` source reloads cleanly to reproduce the patch and locked `osc` parameters remain unchanged during mutation

### Requirement: Right-click MIDI Learn and Tag/Search/Favorites preset browser
The Lua scripting layer SHALL arm MIDI Learn when right-clicking a 3D synth widget (without breaking right-drag mouse-look on empty space), map incoming MIDI CC messages to the armed parameter, and provide a Tag, Search, and Favorites preset browser supporting direct Slot A / Slot B morph loading.

#### Scenario: Right-click MIDI Learn binding and preset tag search
- **GIVEN** a 3D filter cutoff knob right-clicked to arm MIDI Learn and a catalog of tagged presets
- **WHEN** MIDI CC 74 arrives and the browser filters by tag `"choir"` and toggles a favorite
- **THEN** CC 74 binds to and updates the filter cutoff parameter, and the browser returns only matching tagged or favorited presets
