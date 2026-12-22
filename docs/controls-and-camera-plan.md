# Controls and camera implementation plan

**Status — phases 1 to 5 implemented (2026-12-22).** The owner played phase 1 and asked for phase 2, then asked for development to continue without stopping, past the planned stop after phase 3. Owner playtests of phases 2 to 5 and a physical controller check remain. Results are in [current state](current-state.md#gamepad-phase-5-2026-12-22).

## Agent handoff

> Implement the first unfinished phase in docs/controls-and-camera-plan.md using docs/controls-and-camera.md as the design reference. Follow AGENTS.md. Build on the existing code. Where current behavior conflicts with the design, the design wins; otherwise preserve it. Verify, document results and commit into dev. Report remaining manual checks and the next phase.

This plan covers phases 1–5. Competitive visibility belongs to the [match prototype milestone](roadmap.md).

Work in phase order. Each phase should leave a playable build. **Stop after phase 1 and after phase 3** for the owner to play, even if asked to build the entire plan. Do not start the next phase until they have. Otherwise, repeat the verification and handoff steps after each phase. Record partial progress when a check is unavailable. Leave unchecked work visible.

Read the [wiki](index.md), [current state](current-state.md), [design](controls-and-camera.md), [game rules](game-design.md), [architecture](architecture.md), [workflow](development-workflow.md), [roadmap](roadmap.md) and [decisions](decisions.md) before editing. Inspect the working tree. Read [HUD assets](hud-assets.md) before adding HUD art. Use Unreal Editor for binary assets.

Runtime paths below are relative to Source/SkirmishSandbox/Private. Inspect corresponding Public headers and Config/DefaultInput.ini. Extend the existing controller and tests incrementally. Keep the builder usable throughout. Leave network transport, match rules, new art, manual attacks and controlled-group combat for separate work.

## Agreed decisions

Settled with the owner in a plan review on 2026-12-22. The [design](controls-and-camera.md) describes the behavior and the [glossary](../CONTEXT.md) defines the terms.

- **Scope:** this plan is phases 1–5. Competitive visibility belongs to the match prototype milestone. Player-editable settings and remapping wait for a later settings screen; Phase 5 is gamepad only. See the [roadmap](roadmap.md).
- **Terms:** Team, Unit type, Group, Slot, Controlled group and Recipients, as in the glossary. Avoid "squad", "command group" and "selection" for a group.
- **Stance and order:** an order is a one-off job, and the stance is what a group does without one. A priority attack is an order that works in any stance.
- **Following:** following a named group is the Follow stance. It stays on that group even while you control it. If that group is wiped out, its followers become Idle.
- **Blocked placement:** move a blocked footprint by at most about 3 m (a playtest value) and show it before release. If any recipient still cannot fit, nobody moves and existing orders stay.
- **Arrangement:** recipients stand in a line abreast in their current left-to-right order, wrapping to a second row when too wide. Without a drag, each faces its direction of travel.
- **Playtests:** stop after phase 1 and after phase 3 until the owner has played.
- **Existing code:** build on it. Where it conflicts with the design, the design wins.

## Where the current code differs from the design

Read against the source on 2026-12-22. Each item is handled by the phase named.

| Current behavior | Design | Phase |
| --- | --- | ---: |
| Launches with `-SandboxTeam=` leave the camera looking almost straight down (cause unconfirmed) | Action pitch in every launch | 1 |
| A lone Commander's camera is 3 m away (`UpdateGroupCamera`) | 3.5–5 m | 1 |
| Pressing the controlled group's own number clears recipients (`SelectGroup`) | Only switching control clears them | 3 |
| G spreads groups on a ring (`OrderMoveTo`) | Line abreast | 4 |
| A blocked destination moves to open ground at any distance, without notice | At most about 3 m, shown before release | 4 |

## 1. Action camera and switching

- [x] First find and fix why `-SandboxTeam=` launches look almost straight down. Camera screenshots from those launches are unreliable until then.

- [x] Inspect SandboxController.cpp (`UpdateGroupCamera`, `SelectGroup`, `PossessSlot`) and SandboxDummy.cpp (`SetCameraFraming`, spring arm). Record current single, triangle and square framing before tuning.
- [x] Isolate tunable distances, pitch, offset, zoom limits and smoothing. Use expected formation geometry in SkirmishFormation.cpp to bound the influence of a lagging member. Keep collision enabled.
- [x] Add wheel zoom, recenter and previous-group input. Ensure Shift + Tab triggers one switch. Preserve view direction, clear recipients on switch and keep existing stance and movement semantics.
- [x] Handle near and far switches, loss of a member, loss of the active group and no surviving slots. Test simulated losses without adding new combat mechanics.

**Pass when** zoom stays bounded, a straggler cannot pull the camera across the map, the reticle stays clear, walls push the camera inward and distant switches reveal no intervening terrain. Test cycling in both directions, including empty slots, in Tests/SandboxPlayTests.cpp. Compare screenshots and play through a narrow gap.

- [x] Automated checks and screenshots.
- [x] Owner playtest: the owner played and asked for phase 2 without reporting problems. Which of wheel, middle click, Shift + Tab, the switch transitions, walls and a narrow gap were tried is not recorded.

## 2. Real-time tactical view

- [x] Add match-only Q enter/exit with a hold default and toggle option. Store action pitch and zoom separately. Interpolate camera distance and pitch without changing time scale or possession.
- [x] Route mouse movement to a visible cursor in tactical view. Distinguish middle click from orbit drag. Restore capture without a sudden look delta. Keep WASD and existing shortcuts active.
- [x] Handle switching while Q is held, rapid reversal, focus loss and B back to the builder. Discard pending gestures on exit. Keep the camera attached to the group.

**Pass when** repeated entry and exit restore framing and cursor ownership, live orders continue during the transition and the builder still accepts clicks after returning. Test mode transitions and verify input in a real window. The existing debug overview camera is unrelated to this feature.

- [x] Automated mode tests and a real-window run with injected input events.
- [ ] Owner playtest: hold and feel of Q, cursor, drag and click, wheel, switching while Q is held, B from tactical view.

## 3. Recipients and contextual commands

- [x] Reuse `CommandMask`, `ToggleCommandGroup` and `SelectAllForCommand`. Add R, Esc, tactical click, box selection and Shift modification. Resolve members to group slots once. Route builder, UI and world clicks exclusively.
- [x] Distinguish control and recipients in UI/ and SandboxHUD.cpp. Show intended action, empty selection and invalid targets. Verify cards in Tests/HudTests.cpp.
- [x] Share command resolution across crosshair and cursor rays. Inspect `OrderMoveToAim`, which currently ignores squad actors. Resolve friendly, visible enemy and ground hits separately. Retain G as the ground shortcut.
- [x] Extend `UpdateFollow` for named leaders alongside F's dynamic leader. Reject cycles. Give AI an explicit priority target using existing SandboxDummy.cpp combat logic, as a temporary order that works in any stance; the stance resumes afterwards. Following a named group is the Follow stance, and its followers become Idle if that group is wiped out. Revalidate targets before dispatch and on loss. Keep autonomous Attack available.
- [x] Until competitive visibility exists, restrict priority targeting to confirmed friendly sight and document remaining sandbox visibility gaps. Avoid disclosing hidden targets through cursor feedback.

**Pass when** driving 1 while ordering 2 and 3 never moves 1 or 4, cancel leaves previous orders intact, stance fallback still works and selecting a new controlled slot clears recipients. Test empty, mixed, dead and self targets, lost leaders, target loss and blocked shots.

- [x] Automated tests and a real-window run with injected input events.
- [ ] Owner playtest: selecting, box and Shift, the three kinds of right click, follow and priority attack, Esc.

## 4. Formation placement and facing

- [x] Extract a shared placement calculation from `OrderMoveTo`, SkirmishFormation.cpp and existing generated-map path queries. Return group destinations, member positions, facing, route and validity. Account for the possessed anchor's offset from formation center.
- [x] Use the same result for preview and execution. Arrange recipients in a line abreast in their current left-to-right order, wrapping to a second row when too wide; without a drag, face the direction of travel. Adjust a blocked footprint by at most about 3 m, and if any recipient still cannot fit, move nobody. Keep groups apart, project onto terrain and respect clearance, water, obstacles and map bounds. Rotate formation offsets consistently when arriving.
- [x] Add press, drag, release and cancel handling in both views. Draw footprints, direction, path and accessible validity cues. Recheck on release. Reject an invalid batch without changing earlier orders.
- [x] Reuse preview results when inputs are unchanged. Measure frame cost with seven selected groups. Recompute when the map or membership changes.

**Pass when** a square and triangle fit beside each other at the displayed facing, actual arrival matches the preview within the movement system's arrival tolerance and an invalid drag moves nobody. Test a choke point, slope, water, map edge, casualty during drag and blocked path in Tests/MapPlayTests.cpp. Check arrival before resumed AI moves again.

- [x] Automated tests and a real-window run with injected input events. Choke, wall, water, edge and blocked path are pure placement tests in Tests/PlacementTests.cpp; arrival on terrain is in Tests/MoveOrderTests.cpp.
- [ ] Owner playtest: preview, drag to face, arrival, rejection.

## 5. Gamepad

- [x] Preserve existing controller actions. Add tactical triggers, select-all, recenter and a multi-select wheel. Support placement and facing with stick aim. Prevent simultaneous wheel and gameplay actions.
- [x] Show prompts for the device in use and offer single-input alternatives to chorded selection. Keep tunable values such as sensitivity, FOV, smoothing and hold/toggle in configuration, so the [later settings screen](roadmap.md) can expose them.
- [x] Verify keyboard, mouse and controller handoff. Test cancel precedence and builder return. Document any remaining builder limitations separately.

**Pass when** a player can select two recipients, order a move, change facing, cancel and switch groups using a controller in a match. Record physical controller checks separately from simulated input.

- [x] The scenario above with simulated input in a real window.
- [ ] The scenario above on a physical controller.

## Later: settings screen

Not part of phases 1–5. See the [roadmap](roadmap.md).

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
