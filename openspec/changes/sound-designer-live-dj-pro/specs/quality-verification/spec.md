## ADDED Requirements

### Requirement: Pro Upgrade Tier 1–3 unit and E2E verification with >=95% coverage and modular file discipline
The verification suite SHALL test all Tier 1, Tier 2, and Tier 3 capabilities across C unit tests, Lua unit tests, Native headless E2E, and Playwright Desktop/Mobile/WebXR E2E while enforcing >=95.0% C line coverage, >=95.0% Lua line coverage, zero baked-in assets, and <64 KB per C source file.

#### Scenario: Full Tier 1–3 verification pipeline
- **GIVEN** all Tier 1, Tier 2, and Tier 3 features implemented across C, external Lua scripts, external assets, and Web runtime
- **WHEN** `openspec validate --all --strict`, C unit tests + `gcovr`, Lua unit tests, `native_e2e.py`, and `run_web_e2e.mjs` execute
- **THEN** all validations, unit suites, coverage gates (>=95% C and Lua), and Native + Playwright Desktop/Mobile/WebXR E2E checks pass with zero errors
