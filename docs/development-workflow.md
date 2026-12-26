# Development workflow

## Working with AI tools

Use AGENTS.md as the shared source of instructions. CLAUDE.md and the Cursor rule point to it. Keep durable decisions in docs/. Give each tool a bounded task and check the diff before merging. Do not use git worktrees (see AGENTS.md). When tools work at the same time, coordinate edits to shared files. Avoid simultaneous editing of the same Unreal asset.

## Build on macOS

The project has used Xcode 27.3 at /Applications/Xcode-27.3.0.app. Epic recommends Xcode 26.1.1 for UE 5.9. Check `xcode-select -p` and `xcodebuild -version` if the toolchain changes or a build fails.

Save work and quit Unreal Editor before rebuilding C++ on Mac. From the project directory, set the engine path to your installed version and run

```sh
ENGINE_ROOT="/Users/Shared/Epic Games/UE_5.9"
"$ENGINE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" SkirmishSandboxEditor Mac Development -project="$PWD/SkirmishSandbox.uproject" -WaitMutex
```

After a successful build, open the editor with

```sh
"$ENGINE_ROOT/Engine/Binaries/Mac/UnrealEditor" "$PWD/SkirmishSandbox.uproject"
```

If the editor asks to rebuild the module, allow it. Use the Play button and click the viewport to capture input. Escape ends Play before the game sees it, so in the editor Esc neither cancels an order nor opens the match menu. To play with it, launch the game window (the command under [Measuring frame rate](#measuring-frame-rate), only as far as `-windowed`), or give Stop another key under Editor Preferences > Keyboard Shortcuts > Play World.

## Agent verification tools

`scripts/ue` lets an agent observe the game instead of assuming. Every command prints a short result and keeps the full output in `Saved/AgentLogs/`. Unknown results count as failures.

| Command | What it does | Editor must be |
| --- | --- | --- |
| `scripts/ue build` | Builds SkirmishSandboxEditor. Prints errors only, then `BUILD PASS` or `BUILD FAIL`. | closed |
| `scripts/ue run [seconds]` | Launches the game, waits for the state dump, reports errors and dummy positions. | closed |
| `scripts/ue test [filter]` | Runs the automation tests (`SkirmishSandbox.*`) headlessly. | closed |
| `scripts/ue shot [out.png]` | Launches the game and saves a screenshot, HUD widgets included. | closed |
| `scripts/ue py <script.py>` | Runs a Python script in a headless editor and prints its output. | closed |
| `scripts/ue log [n]` | Shows errors and warnings from the newest project log. | either |
| `scripts/ue live status` | Reports whether the open editor is reachable. | open |
| `scripts/ue live py <script.py or -c CODE>` | Runs Python in the open editor. | open |
| `scripts/ue live dump` | Prints the game state during a Play session. | open, playing |
| `scripts/ue live shot [out.png]` | Screenshot of the Play session. | open, playing |

`run` and `shot` open a visible game window for a few seconds. `build` refuses to run while an editor has this project open, because Mac C++ rebuilds need the editor closed. Quit the editor first.

The game module has a non-shipping `Sandbox.Dump` console command that logs the state as JSON between `SANDBOX_DUMP_BEGIN` and `SANDBOX_DUMP_END` and writes `Saved/AgentLogs/state.json`. The launch flags `-SandboxDumpAfter=<seconds>` and `-SandboxShotAfter=<seconds>` trigger a dump or a screenshot after the squad has spawned. `-SandboxTeam=C1,S3,M2,L2` (C Commander, S Small Groups, M Medium Groups, L Large Units) skips the team builder and spawns that team (`scripts/ue run` and `shot` pass `S1,M1,L1`); `-SandboxOrders=<list>` gives different orders to different groups at 1.5 s (`-SandboxOrdersAfter=<seconds>`), joined by `+`: a group number (0 is you), a letter (C defend, E attack-move, V scout, M move, then metres ahead/right of you; X stop, H hold fire, `!` one hit, S select), as in `1E60/-20+2H+3V40/30+3!`; `-SandboxOverview` views the squad from the fixed builder camera. `-SandboxFollow` (with `-SandboxAutoWalk`) has the other groups follow the Commander at start, which they already do; it needs a team with a Commander (`C1`). `-SandboxAutoWalk` makes the possessed dummy walk along -X with a side-on camera, so a screenshot shows the walk cycle (the arena is 40 m wide, so about 4 s of walking is mid-run). `-SandboxAttack` puts the AI groups in Attack after 1.5 s, so they walk across the map and fight. Matches are played on a generated map. `-SandboxSeed=<n>` fixes its seed (any 32-bit integer; the map behind the first team builder stays random), `-SandboxFlatArena` uses the flat arena instead, and `-SandboxMapShot` views the whole map from above. Shipping builds ignore `-SandboxSeed` and `-SandboxFlatArena`. Arguments after the positional one of `run` and `shot` go to the game, for example `scripts/ue shot Saved/map.png -SandboxSeed=1 -SandboxMapShot`. To rebuild the Stickman animations, run `scripts/ue py scripts/create_stickman_anims.py`. Unreal's own process exit code is not trusted: the scripts judge the log or the test report.

Live commands talk to a small bridge that starts with the editor (Content/Python/init_unreal.py and agent_bridge.py). It listens on 127.0.0.1 only, on a random port, and requires a random token stored in `Saved/AgentLogs/bridge.json`. Anything running as your user can read that file, so the bridge is local code execution. Restart the editor once after pulling it. Unreal's built-in Python remote execution was not used: on macOS it only works if the editor listens on all network interfaces, which would expose the editor to your network. Script self-tests: `bash scripts/tests/selftest.sh`. One of them fails today: `shot: ready log + valid png passes`, because check_shot.py expects 8 dummies and its fixture log has 4.

`-SandboxMenu=Main|NewGame|Builder|Settings|Quit` opens that menu screen; `shot` then checks for the menu instead of the arena.

The extra arguments of `run` cannot override a built-in flag such as `-SandboxTeam=`: the game reads the first occurrence. Those of `shot` can: `-SandboxTeam=`, `-SandboxShotAfter=`, and `-ResX= -ResY=` also beyond the size of the display.

To create missing HUD assets or import new portraits and icons, run `scripts/ue py scripts/create_hud_assets.py` (see [architecture](architecture.md#match-hud-umg)).

## Measuring frame rate

Launch the game window with a team flag, a seed and the engine's CSV profiler, without `scripts/ue`:

```sh
"$ENGINE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/SkirmishSandbox.uproject" \
  -game -windowed -ResX=1280 -ResY=720 -SandboxTeam=C1,S7 -SandboxSeed=1 -csvCaptureFrames=3600
```

The log says where the CSV went (on macOS under `~/Library/Application Support/Epic/UnrealEngine/5.9/Saved/Profiling/CSV`). `FrameTime` is one row per frame in ms; the first row is engine start-up. Add `-SandboxAttack` to measure a fight. Close the game when the log says `Capture Ended`.

## Manual play check

On a generated map (the default), also check: the seed shows top right and changes with each Start; units rest on the ground; water and brush slow you; ordered groups walk round walls and enemy blocks; Attack groups stop to shoot only when they can see. Add `-SandboxFlatArena` for the steps that mention the arena.

0. Start Play. The team builder opens with a visible cursor. Click + on Small Group, Medium Group, Large Unit and Commander (or press 1-4), watch the points bar and the greyed buttons at the budget, click - to remove, then START MATCH (or Enter). Confirm the characters appear in rows with Small half height and Large 50% taller, and that Large is visibly slower than Small. Press Esc and choose Back to team builder to return (in the editor, see [Escape](#build-on-macos)).
1. With a team spawned, confirm colored, full-body dummies appear in an enclosed arena.
2. Move using WASD and look around with the mouse. Check that the legs alternate and the arms swing while moving, then return to rest when stopped.
3. Press 1, 2, 3 or 4 to select a dummy, and the same number twice quickly to control it. (The four-dummy sandbox has no Commander; in a team match Tab returns to the Commander.)
4. Press 2, then F: group 2 follows the Commander. Press 2, then X: it stops and defends.
4. Confirm the HUD slot changes and the previous dummy stays where you left it.
5. Press Space to jump and hold Left Ctrl to crouch. Select groups with numbers, then try E (attack-move), C (defend there) and V (scout) with a drag to face; the selection clears after each. H toggles hold fire. Left click an enemy within 10 m: the unit you control attacks it, and again while you hold the button.
6. Select a group, aim at the floor and right click. It walks there; flags and lines show in the dummies' colours. X mid-walk stops it.
7. Tap Q: the tactical view stays until the next tap; hold it and it ends when you let go. Press Esc with nothing selected: the menu opens and the groups go on. Try Controls, Resume, and both ways out with Cancel.
7. HUD: a card per group on the left with its order and distance, the controlled group larger bottom-left, the current order lit, blue and red dots on the minimap, bars over your groups and over enemy blocks within 60 m. Send groups to different places: each has a plate and a route there, and an arrow once it is off the screen. H shows "Hold fire" on the card and over the group.
8. Stop Play and report any build errors or unexpected behavior.

## Source control

Initialize Git when ready and install Git LFS before adding binary assets. The attributes file tracks .uasset, .umap, .fbx and .wav files with LFS. Keep Binaries, Intermediate, Saved and DerivedDataCache untracked.

## View the sandbox in the editor

Open Content/Maps/SandboxArena.umap (it is also the startup map). The arena, lights and four colored dummies are real actors, so they show in the viewport. Select a dummy to change its `Slot` (0–3), which sets its color and selection key. To recreate the map in a fresh checkout, build the editor target and run `scripts/ue py scripts/create_sandbox_map.py`; an existing map is left untouched.

The placed arena is what `-SandboxFlatArena` shows; on a generated map it is removed when play starts.

The older SandboxPreview level has no SandboxArena actor, so Play there adds a second arena. Prefer SandboxArena.

## Initialize local Git

If the project has no repository yet, install Git LFS with `brew install git-lfs` and run

```sh
bash scripts/initialize_git.sh
```

The script initializes `main`, commits the project and creates `dev` at the same commit. It does not configure a remote. The locally generated Android File Server section is omitted from the committed version of DefaultEngine.ini to keep its token out of Git. The original working file is preserved and will show as modified. Review it before future commits and keep that section out of Git.
