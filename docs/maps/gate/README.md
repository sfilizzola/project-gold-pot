# Ruined gate meadow

A proposed scenery pass for the [original concept](../../art-direction.md). The working title and measurements are provisional. The main view guides composition. The inset minimap does not establish routes or objectives.

![Environment study with the road leading to the ruined gate and a cascade to the right](view.png)

## Build brief for the next agent

Read AGENTS.md and the linked project context. In Unreal Editor duplicate SandboxArena into `/Game/Maps/RuinedGateStudy` if absent. Work only in the study and its own environment assets. Keep the startup map, team builder, placed actors, game rules and controls intact. Deliver a playable first pass with simple meshes and flat materials. Stop after verifying the composition and movement.

![Scaled plan with gate ahead, pines left and water right](plan.svg)

1. Confirm the arena transform. The plan uses local centimeters, floor Z = 0, +X toward WallEast and +Y to the viewer’s right. Check the builder camera at (−1900, 0, 650), pitch −22°, yaw 0°, then a possessed pawn facing +X. See [game mode](../../../Source/SkirmishSandbox/Private/SandboxGameMode.cpp).
2. Keep the [arena](../../../Source/SkirmishSandbox/Private/SandboxArena.cpp) floor and collision. Use [road samples](road.csv) for a flat color mask on the floor. At each X connect the two edges Y ± width/2 to the next sample. Feather irregular grass patches into the margins. All grass remains walkable.
3. Block out the [kit](kit.md) using [placement bounds](placement.csv). Start with G1 and W1. Check both cameras before adding the left grove and secondary details. The white boundary follows wall centers at ±2000 cm. Keep the 150 cm walls visible as a weathered stone boundary. The gate is scenery beyond it. Keep the upper waterfall visible over the right wall even if the pool is hidden.
4. Use the existing sun and skylight. Add distant cool peaks only after the arch reads clearly. Leave the field open for formations. Omit units baked into scenery, faction flags, HUD art and shrine mechanics.

## Acceptance and evidence

Open the saved study explicitly in the editor and play from the team builder without sandbox flags. Follow the [build and manual checks](../../development-workflow.md). Confirm the loaded level before attributing results to the study. Switch groups, follow and issue a ground order across the road. Check the camera at both edges and verify the wall still stops movement. Compare a builder capture and a forward gameplay capture against the study above. Look for an uninterrupted road, sky through the arches and visible blue water on the right. Record the map path, captures, observed results and remaining issues in current state. Verify the default map is unchanged.
