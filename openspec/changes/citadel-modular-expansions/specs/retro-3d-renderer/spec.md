## ADDED Requirements

### Requirement: Dynamic multi-room and multi-level Citadel expansion architecture
The 3D camera rig, scene graph, spatial UI, and renderer SHALL support dynamic room slots (`8..15`) alongside the 7 base Citadel rooms, allowing expansion wings to be added, frustum-culled, rendered with 3D racks/cables, navigated, and removed as outer landscape pavilions (`level = 0`) or stacked upper Citadel levels (`level = 1` at `y = +5.6 m` and `level = 2` at `y = +15.6 m`).

#### Scenario: Adding and walking across an upper Citadel level and outer landscape pavilion
- **GIVEN** a running scene initialized in Room 6 of the ground-floor Citadel
- **WHEN** an upper-level expansion room is registered at `y = +5.6 m` (`level = 1`) and an outer landscape pavilion is registered at `R = 42 m` (`level = 0`), and the camera teleports and walks within each
- **THEN** teleporting to the upper-level room elevates the camera to `y = 5.6 + eye_height` with walkable skybridge bounds, teleporting to the pavilion places the camera on the local terrain height, and removing a dynamic room cleans up its racks, widgets, and scene entities without affecting ground Rooms 1..7
