## ADDED Requirements

### Requirement: Lua Citadel expansion builder and automatic preset room construction
The external Lua runtime SHALL provide `assets/scripts/rooms/citadel_expansions.lua` exposing interactive construction/removal of all five modular expansion wings (`resonator`, `westcoast`, `percussion`, `generative`, `acoustics`) in either `"upper_level"` or `"pavilion"` placement mode via Room 6 3D controls, HUD navigation pills, and `gf_on_pro_action`, and SHALL automatically construct preset-declared expansion rooms when loading any preset containing an `expansions` table.

#### Scenario: Loading a preset with expansion metadata constructs its rooms automatically
- **GIVEN** the Lua host initialized with the 7 base rooms
- **WHEN** a preset declaring `expansions = { { wing = "resonator", mode = "upper_level" }, { wing = "acoustics", mode = "pavilion" } }` is applied
- **THEN** both expansion wings are constructed in dynamic room slots `8..15` with active 3D racks, parameter controls, patchbay jacks, and Compass HUD quick-jump buttons

### Requirement: Enriched 360-preset external library across 9 realms
The external preset library under `assets/patches/` SHALL enrich all 320 existing presets across the 8 original realms with automatic expansion room declarations and complementary new module settings while preserving spectral diversity, and SHALL provide a 9th realm `citadel_expansions` containing 40 new showcase presets for 360 total external `.lua` presets indexed in `assets/patches/catalog.json`.

#### Scenario: All 360 presets across 9 realms load and synthesize cleanly
- **GIVEN** `assets/patches/catalog.json` indexing 9 realms including `citadel_expansions`
- **WHEN** every preset is loaded via Lua and rendered with polyphonic audio
- **THEN** all 360 presets execute without errors, spawn their declared expansion rooms, and produce finite, non-silent, headroom-safe stereo audio
