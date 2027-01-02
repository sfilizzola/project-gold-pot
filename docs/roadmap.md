# Roadmap

1. **Movement sandbox** — four characters, third-person movement and switching. Implemented. A person's play check is still to be done (see [current state](current-state.md)).
2. **Tactical orders** — choose a first order and define how unselected units respond.
3. **Squad setup** — points budget, three sizes and the team model are implemented in C++ with tests (see [game design](game-design.md#team-creation)), a builder screen and sized spawning. Still to do: a second team and match rules, combat use of Attack/Defense/HP.
4. **Battlefield** — a random 200 x 200 m map each match, with paths, slow ground and line of sight, is implemented. Still to do: a person judging look, feel and fairness, and a packaged build.
5. **Match prototype** — decide objectives and multiplayer architecture, then validate two players in an arena. Includes competitive visibility:
   - Separate shared team spotting from individual firing sight. Use living friendly observers and existing terrain occlusion queries. Keep camera position out of spotting decisions.
   - Apply visibility consistently to enemy rendering, bars, minimap, target selection and placement feedback. Avoid hidden-unit information in route previews. Revise earlier HUD expectations that assumed all enemy dots were visible.
   - Exercise both sides with local fixtures. Defer server enforcement to multiplayer architecture. Record remaining competitive limitations.
   - **Pass when** raising or rotating the camera reveals no enemy behind a ridge, a friendly scout can reveal it, a blocked shooter still cannot fire and losing the last observer removes live information. Repeat for a ruin and a fence. Compare both perspectives with identical camera limits.
6. **Presentation** — the army screen offers Dwarves, Orcs & Goblins and Elves. Dwarves and Orcs & Goblins have all six non-Elite role models; Elves have Commander, Warriors, Archers and Brute (Guards and Riders still to come) plus their unit portraits and blue/red emblems. The Human and Undead rosters in [art direction](art-direction.md) still need emblems, portraits and army buttons. Then replace placeholders with authored assets following the [visual concept](art-direction.md).
7. **Settings screen** — the main menu has a Settings panel with nothing in it yet. Build a screen to edit player settings: key and controller remapping with updated prompts, separate axis sensitivity and inversion, FOV, smoothing, reduced motion and hold/toggle. Persist them and offer reset to defaults. Opening it does not pause a match. **Pass when** remapped bindings and their prompts survive a restart.

**Next:** [multiplayer stage 1](superpowers/plans/2026-12-28-multiplayer-stage1-sides.md), separating the two sides, then the [computer opponent](superpowers/specs/2026-12-28-computer-opponent-design.md), an enemy that moves and fights. Both are built, and the owner has played both. [Multiplayer stage 2](superpowers/plans/2026-12-28-multiplayer-stage2-lan.md), two players on a local network, is built and waits for a play test on Windows and with a friend. The [stage 3 (Steam) plan](superpowers/plans/2026-12-30-multiplayer-stage3-steam.md) is written and not started.

Follow-up, not yet designed: a [duel arena](superpowers/specs/2026-12-27-duel-arena-brief.md), one Group against one in a very small arena, for testing.

Each milestone can be revised after playtesting.

The [controls and camera plan](controls-and-camera-plan.md) connects movement and orders across these milestones. Begin with camera framing and switching. Its checklist tracks delivery separately from the [agreed design](controls-and-camera.md).
