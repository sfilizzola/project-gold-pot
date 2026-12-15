# Current state

Last reviewed 2026-12-15.

## Goal

Build a PC-first third-person tactical skirmish prototype. One player will eventually switch between members of a small squad and issue orders to units they are not controlling. Opposing players are intended to use squads built with equal points budgets. Theme and final name remain open.

## Implemented in source

- A native Unreal Engine 5.9 C++ project named SkirmishSandbox.
- The runtime game mode creates a 20 × 20 meter enclosed arena and spawns four dummies.
- The controller supports WASD movement, mouse look, direct selection with 1–4 and cycling with Tab.
- Each dummy is assembled from engine shapes with articulated limbs. A procedural walk cycle responds to movement speed.
- The HUD shows the active slot and input hints.
- A separate editor preview level exists at Content/Maps/SandboxPreview.umap.
- scripts/create_sandbox_preview.py can create the preview through Unreal's Python plugin when the level does not already exist. It does not overwrite an existing level.

## Verification

| Check | Status |
| --- | --- |
| Initial editor target build | A successful build was reported in the project conversation before the articulated-dummy changes, using Xcode 27.3. |
| Current articulated dummy build | A local editor module binary exists with a timestamp after the source change. A successful build log for this revision has not been captured here. |
| Current gameplay play test | Not confirmed. Check movement, switching, camera, colors and the walk cycle in the editor. |
| Preview level | The .umap file exists in the workspace. Its appearance and contents have not been independently verified in this review. |
| Preview script | Python syntax was checked. Execution inside Unreal has not been independently verified in this review. |

## Important distinctions

- The default map remains the engine Entry map. Its editor viewport can look empty and show a BADsize badge on PlayerStart. The runtime arena appears during Play.
- SandboxPreview is a separate editable inspection map. The current game mode still creates its own arena and dummies during Play, so playing the preview can produce duplicates. Use Entry for the current gameplay test.
- Preview dummies have default materials. Runtime colors are assigned by SetSlot.
- There is no tactical order system, opponent, points system or network replication yet.

## Next work

1. Open SandboxPreview in the Content Browser and inspect the figure proportions and arena scale.
2. Build the current editor target and run the manual play check in development-workflow.md using Entry.
3. Fix any visual or movement issues found and record the results here.
4. Agree on the first tactical order and its behavior before implementing it.

## Workspace notes

- The project directory was not a Git repository when reviewed. Git attributes for Unreal asset LFS are present. Initialize Git and Git LFS when ready.
- Binaries, Intermediate, Saved and DerivedDataCache are generated locally and ignored.
