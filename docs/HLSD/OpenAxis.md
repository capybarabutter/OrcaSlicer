# OpenAxis navigation

Enable the optional native GUI integration with `-DSLIC3R_OPENAXIS=ON` when
configuring OrcaSlicer. CMake 3.24 or newer fetches the OpenAxis C++ SDK at
`cpp/v1.0.0-rc.1`; `-DOPENAXIS_SOURCE_DIR=/path/to/openaxis` uses a local checkout.
The normal OrcaSlicer dependencies are still required. With the option off,
the application does not fetch or link the SDK. The integration supplies the SDK
with OrcaSlicer's bundled JSON target so both use the same JSON types and ABI.

The SDK connects to Rotatrix on localhost and schedules navigation on the wx UI
thread. One controller, owned by the Plater, holds the connection and follows the
current viewport. It cancels gestures when focus, model, plate, dimensions, or
scene revision change. Pose writes use the native camera while preserving the user's projection preference. The native orbit target
stays on the viewing axis at the pivot's depth, including off-center pivots.
Close-range navigation clips near-eye geometry instead of moving the camera away;
native zooms, rotations, view presets, projection switches and plate changes first
return to the native distance, which keeps the target and its size on screen but changes the perspective. A native pan
keeps the external view. Writes return the realized pose, and native camera changes are reconciled with the session.

Picks use the existing mesh raycasters without changing native hover state.
Plate body meshes participate in ordinary picks; plate toolbar icons and gizmos
do not. Selection picks use selected model volumes. Plate placement is already
baked into its picking mesh and must not be translated again.
G-code Preview registers the current plate body without its toolbar icons.
Ordinary Preview picks also sample visible toolpath geometry in a separate depth
buffer, respecting the viewer's current layer and visibility filters. Selection
picks remain limited to selected model volumes.

View > OpenAxis Diagnostics shows a compact connection, focus, and gesture panel.
Viewport evidence is enabled while the panel is open; the pivot remains visible
independently. Logs are available in the external Rotatrix log viewer.

## Verification

The dependency-free overlay checks cover clipping, perspective division, DPI,
and viewport offsets:

```
cmake -S tests/openaxis -B build_openaxis_checks
cmake --build build_openaxis_checks --config Release
ctest --test-dir build_openaxis_checks -C Release --output-on-failure
```

In a GUI build, verify rotation, pan, zoom, native mouse input after navigation,
plate switching, selection-only picking, and focus loss in Prepare and Preview.
Open and close the diagnostics panel and confirm viewport evidence follows it.

## This build

This port has its own name, turns off the official update check and links to its
own releases. It shares its settings and its Windows installation with an official
OrcaSlicer, so the installer replaces an installed copy; the portable package does
not. CMake fetches the SDK at `acc4da095cde6747556245b4b6c110c16b968b6b`
(`cpp/v1.0.0-rc.1`). The licenses of the SDK and its bundled IXWebSocket ship in
`resources/`.
