## ADDED Requirements

### Requirement: Web Pro Drawer Citadel Architect controls and strict boot asset budget
The Emscripten Web/WebXR runtime and Pro Studio Drawer SHALL expose user-facing controls to add, remove, and teleport to any of the 5 modular expansion wings as an Upper Citadel Level or Outdoor Landscape Pavilion at runtime while keeping the initial `assets/manifest.json` boot list strictly under 120 external files.

#### Scenario: User adds an upper Citadel level from the Web Pro Drawer
- **GIVEN** Green Fairy running in WebGL2 desktop mode with the Pro Studio Drawer open
- **WHEN** the user triggers adding a module wing on an upper Citadel level and teleports to it
- **THEN** the new upper-level room appears in the 3D scene above the original Citadel, camera elevation rises above `y = 5.0 m`, and zero console or runtime errors occur
