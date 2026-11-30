## ADDED Requirements

### Requirement: Verification of all 11 expansion modules, dynamic multi-level rooms, and 360 presets
Automated C unit tests, Lua script tests, Native E2E, and Emscripten Playwright E2E suites SHALL verify all 11 expansion DSP modules, dynamic upper-level and pavilion room lifecycle and culling, automatic room creation across all 360 presets, C source file sizes under 65536 bytes, and maintain at least 95% C line coverage and 95% Lua line coverage.

#### Scenario: Full verification suite passes with coverage and E2E gates
- **GIVEN** the compiled coverage and Emscripten Web builds
- **WHEN** CTest, gcovr, `gf_lua_test_runner`, `native_e2e.py`, and `run_web_e2e.mjs` execute
- **THEN** 100% of unit and E2E tests pass with >= 95% C and Lua line coverage and strict OpenSpec validation succeeds
