# Roadmap

1. **Movement sandbox** — four dummies, third-person movement and switching. Implemented. A person's play check is still to be done (see [current state](current-state.md)).
2. **Tactical orders** — choose a first order and define how unselected units respond.
3. **Squad setup** — points budget, three sizes and the team model are implemented in C++ with tests (see [game design](game-design.md#team-creation)), a builder screen and sized spawning. Still to do: a second team and match rules, combat use of Attack/Defense/HP.
4. **Battlefield** — a random 200 x 200 m map each match, with paths, slow ground and line of sight, is implemented. Still to do: a person judging look, feel and fairness, and a packaged build.
5. **Match prototype** — decide objectives and multiplayer architecture, then validate two players in an arena.
6. **Presentation** — replace placeholders with authored assets following the [visual concept](art-direction.md).

Each milestone can be revised after playtesting.

The [controls and camera plan](controls-and-camera-plan.md) connects movement, orders and competitive visibility across these milestones. Begin with camera framing and switching. Its checklist tracks delivery separately from the [agreed design](controls-and-camera.md).
