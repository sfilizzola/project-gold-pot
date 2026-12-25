# Stick Figure Movement Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Figures jog or walk without obvious sliding, swing convincingly, blend between actions, and damage lands with the blow.

**Architecture:** Stage 1 improves the generated clips and measures them numerically; playback stays single-node. Stage 2 adds a C++ `UAnimInstance` with an Animation Blueprint (blend by gait, upper-body slot) and an anim notify that applies melee damage.

**Tech Stack:** Unreal 5.9 C++, editor Python (`scripts/ue py`), Unreal automation tests.

**Spec:** `docs/superpowers/specs/2026-12-25-stickman-movement-design.md`

## Global Constraints

- Read the named skill in `unreal-engine-skills/skills/core/<name>/SKILL.md` before each task; note where it helped or was wrong. Do not commit `unreal-engine-skills/`.
- No worktrees. Branch from `dev` (`git switch -c <name> dev`), merge back into `dev`. Never touch `main`, do not push.
- Do not change movement speeds, pathing, formations or attack stats.
- Small 600 cm/s scale 0.5 and Medium 450 cm/s scale 1.0 jog; Large 300 cm/s scale 1.5 walks. Commander follows its size.
- Melee clip is 0.6 s or less. Blends are 0.1 to 0.2 s.
- State dump names stay `Idle`, `Walk`, `Defend`, `Shoot`, `Melee` (the jog reports `Walk`).
- `scripts/ue` needs the editor closed. Claim a pass only after seeing `BUILD PASS` / `TESTS PASS` / `PY PASS`.
- Commit messages end with `Co-Authored-By: Claude Sonnet 5.6 <noreply@anthropic.com>`.

## Review Focus

1. Target destroyed by someone else between swing and strike: no damage, no crash (Task 5).
2. New move order mid-swing: damage still lands if in reach, lost if out of reach (Task 5).
3. Player takes or leaves control of a figure mid-swing: exactly one hit (Task 5).
4. Slow terrain, group speed cap and catch-up boost: legs follow actual speed, not the stat (Task 3).
5. Size applied after spawn (team builder): Large must end up walking, others jogging (Task 3).

---

## Stage 1: motion (branch `anim-motion`)

### Task 1: Measure today's clips

Skills: `ue-animation-authoring`, `ue-editor-scripting-and-python`.

**Files:**
- Create: `scripts/measure_stickman_anims.py`
- Local only, never committed: `/Game/Characters/Stickman/Before/`, `Saved/AnimCompare/`

**Interfaces:**
- Produces: `scripts/ue py scripts/measure_stickman_anims.py` prints, per size, `SLIP <size> clip=<name> rate=<r> slip=<percent>`, and for each looping or attack clip its foot height, foot travel and right-hand path per frame.

- [ ] **Step 1: Keep the originals.** With a throwaway script in the job's temp folder, duplicate the five `A_Stickman_*` assets into `/Game/Characters/Stickman/Before/` (`unreal.EditorAssetLibrary.duplicate_asset`). Add that folder to `.git/info/exclude`.
- [ ] **Step 2: Write the measurement script** using `unreal.AnimPoseExtensions.get_anim_pose_at_frame` and world-space bone poses for `LeftFoot_017`, `RightFoot_020`, the right hand (the child of `RightForeArm_013`), `Head_05`, `Root_00`. The mesh faces +Y.

  Definitions: a foot is *planted* when its height is within 3 cm of its minimum over the clip. *Slip* = mean over planted frames of `|foot_back_speed * scale * rate - ground_speed| / ground_speed`, as a percentage. Today's rate is `clamp(speed / (450 * scale), 0.3, 3)`.
- [ ] **Step 3: Run it.** Expected: `PY PASS` and three `SLIP` lines. Save the output to `Saved/AnimCompare/baseline.txt`.
- [ ] **Step 4: Take stills of today's game.** `scripts/ue shot Saved/AnimCompare/before-walk.png -SandboxAutoWalk` and `scripts/ue shot Saved/AnimCompare/before-attack.png -SandboxAttack`. Look at both images.
- [ ] **Step 5: Commit** the script: `Measure the Stickman animations`.

### Task 2: Better clips

Skills: `ue-animation-authoring`.

**Files:**
- Modify: `scripts/create_stickman_anims.py`, `scripts/measure_stickman_anims.py`
- Assets: `Content/Characters/Stickman/A_Stickman_{Walk,Idle,Melee}.uasset`, new `A_Stickman_Jog.uasset`

**Interfaces:**
- Produces: `A_Stickman_Jog`; printed `CLIPSPEED walk=<cm/s> jog=<cm/s>` (planted-foot back speed at scale 1, rate 1); `MELEE_STRIKE_SECONDS` constant in the generator.

- [ ] **Step 1: Add checks first.** Give the measure script a `CHECKS` list that prints `CHECK PASS|FAIL <name>` and raises if any fail:
  - `jog_has_flight`: at least 2 frames with neither foot planted.
  - `walk_has_no_flight`: every frame has a planted foot.
  - `jog_leans`: head is at least 10 cm ahead of the root (+Y) on every frame.
  - `jog_speed`: jog clip speed is at least 300 cm/s (keeps Small under a rate of 4).
  - `stance_steady`: in walk and jog, planted-frame foot speed varies by at most 20% of its mean.
  - `melee_windup`: the right hand rises above the head before the strike frame.
  - `melee_strike`: at the strike frame the hand is ahead of the body and below the head.
  - `melee_length`: at most 0.6 s.
  - `idle_moves`: head height changes by 0.5 to 3 cm over the loop.
  - `loops_close`: first and last keys of walk, jog, idle and defend match.
- [ ] **Step 2: Run it.** Expected: `CHECK FAIL` for the jog, idle and stance checks.
- [ ] **Step 3: Rework the poses.** Add a `jog` entry to `POSES` and `build`; rewrite the walk leg curves with distinct stance and swing phases; add breathing to idle (about 60 frames); sharpen melee (wind-up, fast strike, short recovery). Negate a quaternion key whose dot with the previous key is negative (skill rule). Change shoot and defend only if the stills or numbers show a problem.
- [ ] **Step 4: Regenerate and check.** `scripts/ue py scripts/create_stickman_anims.py`, then the measure script. Expected: every `CHECK PASS`.
- [ ] **Step 5: Commit**: `Add a jog and rework the walk, idle and melee clips`.

### Task 3: Play the right clip at the right rate

**Files:**
- Modify: `Source/SkirmishSandbox/Public/SandboxDummy.h`, `Private/SandboxDummy.cpp`, `scripts/measure_stickman_anims.py`
- Create: `Source/SkirmishSandbox/Private/Tests/AnimTests.cpp`

**Interfaces:**
- Produces on `ASandboxDummy` (public):
  - `bool UsesJog() const;` (size is not Large)
  - `static float GaitPlayRate(float SpeedCmPerSecond, float BodyScale, bool bJog);` = `clamp(speed / (ClipSpeed * scale), 0.3, 4)`
  - `static constexpr float WalkClipSpeed, JogClipSpeed;` copied from `CLIPSPEED`

- [ ] **Step 1: Write the failing tests** `SkirmishSandbox.Anim.GaitBySize` and `SkirmishSandbox.Anim.PlayRate`, using `FSandboxTestWorld`:
  - After `ApplySize` with the default rules, `UsesJog()` is true for Small, Medium and Commander, false for Large.
  - `GaitPlayRate(JogClipSpeed * 0.5f, 0.5f, true)` is 1; `(WalkClipSpeed * 1.5f, 1.5f, false)` is 1.
  - Half the speed gives half the rate (slow terrain or a capped group); `(1.f, 1.f, true)` is 0.3; `(1.e6f, 1.f, true)` is 4.
- [ ] **Step 2: Run** `scripts/ue test SkirmishSandbox.Anim`. Expected: does not compile.
- [ ] **Step 3: Implement.** Load `A_Stickman_Jog`; `UpdateAnimation` picks jog or walk by `UsesJog()`; `Tick` sets the rate from the current velocity with `GaitPlayRate`; `GetAnimName` returns `Walk` for both.
- [ ] **Step 4: Run** `scripts/ue build` then `scripts/ue test`. Expected: `BUILD PASS`, `TESTS PASS`, including all earlier tests.
- [ ] **Step 5: Report slip.** Update the measure script's `SLIP` to the new clips, constants (read from `SandboxDummy.h`) and clamp. Expected: each size at or below its baseline. If one is worse, fix the clip before going on.
- [ ] **Step 6: Commit**: `Jog or walk by size, at the clip's measured stride`.

### Task 4: Stage 1 review gate

**Files:** Modify `docs/current-state.md`, `docs/decisions.md`

- [ ] **Step 1:** Take `after-walk.png` and `after-attack.png` as in Task 1 Step 4 and look at them.
- [ ] **Step 2:** Record the slip numbers before and after, what was not observed, and what the skills got right or wrong.
- [ ] **Step 3:** Commit, then `git switch dev && git merge anim-motion`.
- [ ] **Step 4: Stop.** Ask the user to compare: play the game, and open the `Before/` clips beside the new ones in the editor. Do not start Stage 2 until the user says so.

---

## Stage 2: blending and timing (branch `anim-blend`)

### Task 5: Strike-timed damage and the anim instance

Skills: `ue-animation-system`, `ue-automation-and-testing`.

**Files:**
- Create: `Source/SkirmishSandbox/Public/SandboxAnimInstance.h`, `Private/SandboxAnimInstance.cpp`, `Public/AnimNotify_SandboxStrike.h`, `Private/AnimNotify_SandboxStrike.cpp`
- Modify: `SandboxDummy.h/.cpp`, `Private/Tests/SandboxTestWorld.h`, `Private/Tests/AnimTests.cpp`, `Private/Tests/SandboxPlayTests.cpp:636-644`

**Interfaces:**
- Produces:
  - `UENUM() enum class ESandboxGait : uint8 { Idle, Walk, Jog, Guard };` (in `SandboxAnimInstance.h`)
  - `ESandboxGait ASandboxDummy::GetGait() const;` priority: moving faster than 10 cm/s (Walk or Jog), then Guard (Defend stance, no priority target, not player controlled), then Idle
  - `void ASandboxDummy::Strike();` applies the pending melee hit once
  - `USandboxAnimInstance : UAnimInstance` with `UPROPERTY(BlueprintReadOnly) int32 GaitIndex; float PlayRate;` filled in `NativeUpdateAnimation`
  - `UAnimNotify_SandboxStrike : UAnimNotify`, which calls `Strike()` on the owning dummy

- [ ] **Step 1: Write the failing tests** in `AnimTests.cpp`, each with an adjacent Large unit and one block, calling `TickAttack(0.1f, true)` to start the swing:
  - `Anim.StrikeTiming`: block HP unchanged right after the swing starts; after `Sandbox.Tick(30)` it is down by exactly `MeleeDamage`; `Strike()` again changes nothing.
  - `Anim.StrikeTargetGone`: `ApplyHit(1000)` on the block before the strike; ticking does not crash and `Strike()` is a no-op.
  - `Anim.StrikeOutOfReach`: move the unit 500 cm away before the strike; HP unchanged and `GetAttackCooldown() > 0`.
  - `Anim.StrikeNewOrderInReach`: `SetMoveOrder` to a point 10 cm away; the hit lands.
  - `Anim.StrikeAfterPossession`: possess the unit mid-swing with the controller; exactly one hit.
- [ ] **Step 2: Run.** Expected: compile failure.
- [ ] **Step 3: Implement.** Replace the immediate `ApplyHit` in `TickAttack` with a pending `TWeakObjectPtr<ASandboxEnemy>`. `Strike()` clears it first, then applies damage only if this dummy is alive, the target is alive and the edge gap is within `Stats.MeleeReachCm`. Until the Animation Blueprint exists (Task 6), call `Strike()` from `Tick` once `MELEE_STRIKE_SECONDS` of the swing have passed.
- [ ] **Step 4: Update the old test.** In `Combat.AttackStanceHitsClosestEnemy`, add `Sandbox.Tick(30)` before the `adjacent melee unit hits` assertion.
- [ ] **Step 5: Run** `scripts/ue build` and `scripts/ue test`. Expected: both pass.
- [ ] **Step 6: Commit**: `Land melee damage at the strike`.

### Task 6: Animation Blueprint and blending

Skills: `ue-animation-system`, `ue-ai-toolsets`, `ue-editor-scripting-and-python`.

**Files:**
- Create: `scripts/create_stickman_animbp.py`, asset `Content/Characters/Stickman/ABP_Stickman.uasset`
- Modify: `SandboxDummy.h/.cpp`, `Private/Tests/SandboxTestWorld.h`, `scripts/create_stickman_anims.py`, `SkirmishSandbox.uproject` (only if the toolset needs its plugin enabled)

**Interfaces:**
- Consumes: `USandboxAnimInstance::GaitIndex`, `PlayRate`; `UAnimNotify_SandboxStrike`; `ASandboxDummy::Strike()`.

- [ ] **Step 1: Create the asset.** By script: `AnimBlueprintFactory` with parent `SandboxAnimInstance` and the Stickman skeleton.
- [ ] **Step 2: Build this graph**, trying in order: (a) `AnimBlueprintToolset.AnimBlueprintDslToolset` (`Docs`, `Schema`, then `Write`) from `scripts/ue py`; (b) the same in the open editor (`scripts/ue live py`); (c) give the user numbered editor steps and wait.
  - Blend Poses by int on `GaitIndex`, blend time 0.15 s: 0 Idle, 1 Walk, 2 Jog, 3 Defend; walk and jog use `PlayRate`.
  - Save that as a cached pose.
  - Layered blend per bone, branch from `Spine_01`: base is the cached pose, blend pose is a `DefaultSlot` node fed by the cached pose.

  Expected: the Blueprint compiles with no errors. Record which route worked.
- [ ] **Step 3: Add the notify** in the generator: `UAnimNotify_SandboxStrike` on `A_Stickman_Melee` at `MELEE_STRIKE_SECONDS`, so regeneration keeps it.
- [ ] **Step 4: Switch playback.** `BeginPlay` sets the anim class to `ABP_Stickman`; attacks use `PlaySlotAnimationAsDynamicMontage(Anim, "DefaultSlot", 0.1f, 0.15f)`; remove the single-node switching and the timed `Strike()` call from Task 5. Keep the editor-viewport idle preview working. `GetAnimName` derives from the attack timer, then `GetGait()`.
- [ ] **Step 5: Tick the mesh in tests.** In `FSandboxTestWorld::Tick`, call `Dummy->GetMesh()->TickComponent(DeltaSeconds, LEVELTICK_All, nullptr)` so notifies fire.
- [ ] **Step 6: Run** `scripts/ue build`, `scripts/ue test`, `scripts/ue run`. Expected: all pass, and the dump shows the five names. The strike tests now prove the notify fires; if they fail, fix the notify path, not the test.
- [ ] **Step 7: Commit**: `Blend the figures' animations through an Animation Blueprint`.

### Task 7: Verify and record

Skills: `ue-pie-python`.

**Files:** Modify `docs/current-state.md`, `docs/decisions.md`, `docs/architecture.md`

- [ ] **Step 1:** `scripts/ue shot` with `-SandboxAutoWalk` and `-SandboxAttack`; look at the images. With the editor open, capture a few frames of a transition if `ue-pie-python` allows it.
- [ ] **Step 2:** Record the new classes, the blueprint, how it was built, test results, what was not observed, and a short verdict on each skill used.
- [ ] **Step 3:** Commit, `git switch dev && git merge anim-blend`, and ask the user to watch it.
