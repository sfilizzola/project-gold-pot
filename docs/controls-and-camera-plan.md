# Controls and camera implementation plan

**Status — planned.** No phase has been verified against the new design. Existing movement, group framing, switching, orders and HUD are the baseline.

## Agent handoff

> Implement the first unfinished phase in docs/controls-and-camera-plan.md using docs/controls-and-camera.md as the design reference. Follow AGENTS.md. Preserve existing behavior outside that phase. Verify, document results and commit into dev. Report remaining manual checks and the next phase.

Work in phase order. Each phase should leave a playable build. If asked to build the entire plan, repeat the verification and handoff steps after each phase. Record partial progress when a check is unavailable. Leave unchecked work visible.

Read the [wiki](index.md), [current state](current-state.md), [design](controls-and-camera.md), [game rules](game-design.md), [architecture](architecture.md), [workflow](development-workflow.md), [roadmap](roadmap.md) and [decisions](decisions.md) before editing. Inspect the working tree. Read [HUD assets](hud-assets.md) before adding HUD art. Use Unreal Editor for binary assets.

Runtime paths below are relative to Source/SkirmishSandbox/Private. Inspect corresponding Public headers and Config/DefaultInput.ini. Extend the existing controller and tests incrementally. Keep the builder usable throughout. Leave network transport, match rules, new art, manual attacks and controlled-group combat for separate work.

## 1. Action camera and switching

- [ ] Inspect SandboxController.cpp (`UpdateGroupCamera`, `SelectGroup`, `PossessSlot`) and SandboxDummy.cpp (`SetCameraFraming`, spring arm). Record current single, triangle and square framing before tuning.
- [ ] Isolate tunable distances, pitch, offset, zoom limits and smoothing. Use expected formation geometry in SkirmishFormation.cpp to bound the influence of a lagging member. Keep collision enabled.
- [ ] Add wheel zoom, recenter and previous-group input. Ensure Shift + Tab triggers one switch. Preserve view direction, clear recipients on switch and keep existing stance and movement semantics.
- [ ] Handle near and far switches, loss of a member, loss of the active group and no surviving slots. Test simulated losses without adding new combat mechanics.

**Pass when** zoom stays bounded, a straggler cannot pull the camera across the map, the reticle stays clear, walls push the camera inward and distant switches reveal no intervening terrain. Test cycling in both directions, including empty slots, in Tests/SandboxPlayTests.cpp. Compare screenshots and play through a narrow gap.

## 2. Real-time tactical view

- [ ] Add match-only Q enter/exit with a hold default and toggle option. Store action pitch and zoom separately. Interpolate camera distance and pitch without changing time scale or possession.
- [ ] Route mouse movement to a visible cursor in tactical view. Distinguish middle click from orbit drag. Restore capture without a sudden look delta. Keep WASD and existing shortcuts active.
- [ ] Handle switching while Q is held, rapid reversal, focus loss and B back to the builder. Discard pending gestures on exit. Keep the camera attached to the group.

**Pass when** repeated entry and exit restore framing and cursor ownership, live orders continue during the transition and the builder still accepts clicks after returning. Test mode transitions and verify input in a real window. The existing debug overview camera is unrelated to this feature.

## 3. Recipients and contextual commands

- [ ] Reuse `CommandMask`, `ToggleCommandGroup` and `SelectAllForCommand`. Add R, Esc, tactical click, box selection and Shift modification. Resolve members to group slots once. Route builder, UI and world clicks exclusively.
- [ ] Distinguish control and recipients in UI/ and SandboxHUD.cpp. Show intended action, empty selection and invalid targets. Verify cards in Tests/HudTests.cpp.
- [ ] Share command resolution across crosshair and cursor rays. Inspect `OrderMoveToAim`, which currently ignores squad actors. Resolve friendly, visible enemy and ground hits separately. Retain G as the ground shortcut.
- [ ] Extend `UpdateFollow` for named leaders alongside F's dynamic leader. Reject cycles. Give AI Attack an explicit priority target using existing SandboxDummy.cpp combat logic. Revalidate targets before dispatch and on loss. Keep autonomous Attack available.
- [ ] Until phase 6, restrict priority targeting to confirmed friendly sight and document remaining sandbox visibility gaps. Avoid disclosing hidden targets through cursor feedback.

**Pass when** driving 1 while ordering 2 and 3 never moves 1 or 4, cancel leaves previous orders intact, stance fallback still works and selecting a new controlled slot clears recipients. Test empty, mixed, dead and self targets, lost leaders, target loss and blocked shots.

## 4. Formation placement and facing

- [ ] Extract a shared placement calculation from `OrderMoveTo`, SkirmishFormation.cpp and existing generated-map path queries. Return group destinations, member positions, facing, route and validity. Account for the possessed anchor's offset from formation center.
- [ ] Use the same result for preview and execution. Keep groups apart, project onto terrain and respect clearance, water, obstacles and map bounds. Rotate formation offsets consistently when arriving.
- [ ] Add press, drag, release and cancel handling in both views. Draw footprints, direction, path and accessible validity cues. Recheck on release. Reject an invalid batch without changing earlier orders.
- [ ] Reuse preview results when inputs are unchanged. Measure frame cost with seven selected groups. Recompute when the map or membership changes.

**Pass when** a square and triangle fit beside each other at the displayed facing, actual arrival matches the preview within the movement system's arrival tolerance and an invalid drag moves nobody. Test a choke point, slope, water, map edge, casualty during drag and blocked path in Tests/MapPlayTests.cpp. Check arrival before resumed AI moves again.

## 5. Gamepad and accessibility

- [ ] Preserve existing controller actions. Add tactical triggers, select-all, recenter and a multi-select wheel. Support placement and facing with stick aim. Prevent simultaneous wheel and gameplay actions.
- [ ] Support input remapping, updated prompts, alternate single-input selection, hold/toggle, axis sensitivity and inversion, FOV, smoothing and reduced motion. Persist settings and provide reset to defaults.
- [ ] Verify keyboard, mouse and controller handoff. Test cancel precedence and builder return. Document any remaining builder limitations separately.

**Pass when** a player can select two recipients, order a move, change facing, cancel and switch groups using a controller in a match. Verify remapped prompts after restart. Record physical controller checks separately from simulated input.

## 6. Competitive visibility and final playtest

- [ ] Separate shared team spotting from individual firing sight. Use living friendly observers and existing terrain occlusion queries. Keep camera position out of spotting decisions.
- [ ] Apply visibility consistently to enemy rendering, bars, minimap, target selection and placement feedback. Avoid hidden-unit information in route previews. Revise earlier HUD expectations that assumed all enemy dots were visible.
- [ ] Exercise both sides with local fixtures. Defer server enforcement to multiplayer architecture. Record remaining competitive limitations.

**Pass when** raising or rotating the camera reveals no enemy behind a ridge, a friendly scout can reveal it, a blocked shooter still cannot fire and losing the last observer removes live information. Repeat for a ruin and a fence. Compare both perspectives with identical camera limits.

## Verification and handoff after each phase

1. Add focused regression tests. With the editor closed, observe `scripts/ue build` and `scripts/ue test`. Use the [verification tools](development-workflow.md#agent-verification-tools) for observed state and screenshots. Follow AGENTS.md launch rules. A normal launch starts in the builder with no sandbox flags.
2. Run the applicable [manual play check](development-workflow.md#manual-play-check) plus the phase scenario. For older steps that assume all groups receive orders, explicitly select recipients first. Record unavailable checks. Automated screenshots alone cannot establish input feel.
3. For camera and final integration checks, build these teams through the builder. Try open ground and dense scenery, record the displayed seed, compare both views and note any clipping, lost orientation or mistaken orders.

| Team | Builder composition | What to observe |
| --- | --- | --- |
| Heavy | Commander + 7 Large | Shoulder framing and size transitions |
| Mixed | Commander + 3 Small + 2 Medium + 2 Large | Switching, group spacing and facing |
| Swarm | Commander + 7 Small | 29 characters, overlapping indicators and preview cost |

4. Update this checklist, [current state](current-state.md), implemented controls and relevant wiki pages. Record actual results, unresolved issues and any changed decisions. Inspect the diff, commit finished work into dev and report the commit and next unfinished item.
