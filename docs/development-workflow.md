# Development workflow

## Working with AI tools

Use AGENTS.md as the shared source of instructions. CLAUDE.md and the Cursor rule point to it. Keep durable decisions in docs/. Give each tool a bounded task and check the diff before merging. When tools work at the same time, coordinate edits to shared files. Avoid simultaneous editing of the same Unreal asset.

## Switching between Windows and macOS

Use a separate Git checkout on each computer with the same Unreal 5.9 release. Install Git LFS and the native C++ tools (Visual Studio Build Tools with MSVC and the Windows SDK, or Xcode). Keep `ENGINE_ROOT` local to each machine. Use forward slashes in Git Bash.

1. Save your work and close Unreal. Check `git status` and share the intended commits and LFS objects through the [branch workflow](#branches-and-worktrees). Local commits stay on that machine until shared. Coordinate edits to maps and other binary assets.
2. On the other machine, check out the same shared revision, run `git lfs pull` and compare `git rev-parse HEAD`. Leave Binaries, Intermediate, Saved and DerivedDataCache local. Each platform builds its own modules.
3. Run `scripts/ue play` for the normal main menu or `scripts/ue build` for the editor. On a feature branch, run `scripts/ue test --changed` after closing the game.

## Build on Windows

Run `scripts/ue build` and `scripts/ue test --changed` from Git Bash. The scripts use Unreal 5.9 under `$HOME/Epic Games/UE_5.9` or `C:/Program Files/Epic Games/UE_5.9` and its bundled Python. For a different installation, set `export ENGINE_ROOT="C:/Program Files/Epic Games/UE_5.9"` before running them. Close the editor for this project before building.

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
| `scripts/ue run [seconds]` | Launches the game, waits for the state dump, reports errors and character positions. | closed |
| `scripts/ue test [--changed\|filter]` | Runs the automation tests headlessly: all of them, those of the changed areas, or a filter ([details](#choosing-tests)). | closed |
| `scripts/ue net [seconds] [--lag] [--drop] [game args]` | Starts a host and a guest that play three matches by themselves, plus two joiners who must be turned away, and judges their logs: same map, no unseen enemy on the guest, results, traffic; `--drop` kills the guest mid-fight and verifies pause, rejoin and resume ([details](#two-player-run)). | closed |
| `scripts/ue shot [out.png]` | Launches the game and saves a screenshot, HUD widgets included. | closed |
| `scripts/ue py <script.py>` | Runs a Python script in a headless editor and prints its output. | closed |
| `scripts/ue log [n]` | Shows errors and warnings from the newest project log. | either |
| `scripts/ue live status` | Reports whether the open editor is reachable. | open |
| `scripts/ue live py <script.py or -c CODE>` | Runs Python in the open editor. | open |
| `scripts/ue live dump` | Prints the game state during a Play session. | open, playing |
| `scripts/ue live shot [out.png]` | Screenshot of the Play session. | open, playing |

`run` and `shot` open a visible game window for a few seconds. `build` refuses to run while an editor has this project open, because Mac C++ rebuilds need the editor closed. Quit the editor first.

The game module has a non-shipping `Sandbox.Dump` console command that logs the state as JSON between `SANDBOX_DUMP_BEGIN` and `SANDBOX_DUMP_END` and writes `Saved/AgentLogs/state.json`. The launch flags `-SandboxDumpAfter=<seconds>` and `-SandboxShotAfter=<seconds>` trigger a dump or a screenshot after the squad has spawned. `-SandboxTeam=Elves:Marksmen,Guards` (an Army and its Unit types; the Commander comes with it) skips the team builder and starts with that Team, and `-SandboxEnemyTeam=` sets the enemy Team, else random; `-SandboxOrders=<list>` gives different orders to different groups at 1.5 s (`-SandboxOrdersAfter=<seconds>`), joined by `+`: a group number (0 is you), a letter (C defend, E attack-move, V scout, M move, then metres ahead/right of you; X stop, H hold fire, `!` one hit, S select), as in `1E60/-20+2H+3V40/30+3!`; `-SandboxOverview` views the squad from the fixed builder camera. `-SandboxFollow` (with `-SandboxAutoWalk`) has the other groups follow the Commander at start, which they already do. `-SandboxAutoWalk` makes the possessed character walk along -X with a side-on camera, so a screenshot shows the walk cycle (the arena is 40 m wide, so about 4 s of walking is mid-run). `-SandboxStand` gives every match the old enemy that stands its ground, not the computer opponent. A `-SandboxTeam=` start already has the standing enemy; add `-SandboxOpponent` for the computer. `shot` closes the game about 25 s after launch, so keep `-SandboxShotAfter=` under 20. `-SandboxAttack` orders the AI groups to attack-move toward the enemy after 1.5 s, so they walk across the map and fight. Matches are played on a generated map. `-SandboxSeed=<n>` fixes its seed (any 32-bit integer; the map behind the first team builder stays random), `-SandboxFlatArena` uses the flat arena instead, and `-SandboxMapShot` views the whole map from above. `-SandboxSide=1` plays from the far end (side 1; 0 is the default): menus, builder, arranging, fight and result are all seen from there, and the unit sandbox still uses side 0. `-SandboxTactical` raises the tactical view 1.5 s after the start. Shipping builds ignore `-SandboxSeed` and `-SandboxFlatArena`. Arguments after the positional one of `run` and `shot` go to the game, for example `scripts/ue shot Saved/map.png -SandboxSeed=1 -SandboxMapShot`. Unreal's own process exit code is not trusted: the scripts judge the log or the test report.

#### Building as committed code is built

Unreal's adaptive build compiles files with uncommitted changes one by one and groups the rest. Two files with the same file-local name can therefore build before a commit and fail after it. Add `-DisableAdaptiveUnity` to the build command above to group everything.

#### Choosing tests

Tests are named `SkirmishSandbox.<Area>.…`. Daily work, on a feature branch or on `dev`, runs `scripts/ue test --changed`: only the areas of the files that differ from where the branch left `dev`, committed or not. It prints why it chose them. On `dev` itself that means the uncommitted files. The full suite runs only for a release: on `staging`, and again on `main`.

The table of areas is in `scripts/lib/select_tests.py`; documents and `scripts/` run nothing. A file that belongs to no area (`Config/`, `Content/`, `TestSupport/`) runs no tests and is listed as `left for the full run`. So is the effect of a change on areas the table does not link: `Army` runs only its own tests, though everything uses it. Such a break shows on `staging`. To check one sooner, run that area by name: `scripts/ue test SkirmishSandbox.UI`.

Full and `--changed` runs build first; a run with a filter does not.

The full suite runs in `UE_TEST_SHARDS` editors at once (default 3), with one more listing the tests; it fails if a listed test did not run. `--changed` uses one editor. A failed run keeps its logs in `Saved/AgentLogs/failed/`. The scripts have their own tests: `bash scripts/tests/selftest.sh`.

Live commands talk to a small bridge that starts with the editor (Content/Python/init_unreal.py and agent_bridge.py). It listens on 127.0.0.1 only, on a random port, and requires a random token stored in `Saved/AgentLogs/bridge.json`. Anything running as your user can read that file, so the bridge is local code execution. Restart the editor once after pulling it. Unreal's built-in Python remote execution was not used: on macOS it only works if the editor listens on all network interfaces, which would expose the editor to your network. Script self-tests: `bash scripts/tests/selftest.sh`. One of them fails today: `shot: ready log + valid png passes`, because check_shot.py expects 8 characters and its fixture log has 4.

`-SandboxMenu=Main|NewGame|Builder|Arrange|Sandbox|Settings|Quit` opens that menu screen; `shot` then checks for the menu instead of the arena.

`-SandboxRevealAll` shows every enemy, for screenshots and debugging (not in shipping builds).

### Two-player run

`scripts/ue net 240` runs four games without a window or sound (with `-nosteam` so local tests always use `IpNetDriver`) and stops only those. `--lag` adds a 150 ms round trip and loses 1% of the packets. `--drop` kills the first guest mid-fight (`kill -9`), waits for the host to pause, launches a second guest with `-SandboxNetRejoin` to click Rejoin from the main menu, and verifies the match resumes with every figure kept. Any other argument goes to all of them. With `-SandboxTeam=` the Team is handed in as soon as both are there.

`-SandboxNetAuto` plays by itself: ready at once, then every Group attack-moves to the other start area. The guest first asks for a place and an order that the host refuses, and walks its own figure. One Group of the host's withdraws from the first meeting until it is out of sight, so that the guest loses it and finds it again. The guest gives up after 100 s of fighting. Then both vote to swap ends, and after that for a new map; the run ends as the third match is arranged. It logs a `SANDBOX_NET` line each second, and on the host the bytes sent to the guest. `-SandboxNetBadMap` makes a guest report a wrong map. `scripts/lib/check_net.py` says what is judged.

### Hosting and joining by hand

With Steam running, Host opens an invite-only Steam lobby with an **Invite friend** button and routes traffic through Valve's Steam Datagram Relay (no IP addresses are shared). Accepting an invite joins directly, or asks first if you are already in a match. If a guest drops during Arranging or Fighting, the host pauses for up to 60 s and the guest's main menu offers **Rejoin match**.

Without Steam (or with `-nosteam`), Host shows this machine's address and the other player types it under Join. Two copies on one machine use `127.0.0.1`. Without the menu:

```sh
UnrealEditor <project> SkirmishArena?listen -game -log
UnrealEditor <project> <host address> -game -log
```

The game uses UDP port 7777, or the next free one, which the Host screen then shows after the address. On Windows, allow it through the firewall when asked. `-SandboxMenu=HostWait` and `-SandboxMenu=JoinLocal` press Host, and Join with `127.0.0.1`, for screenshots.

### Packaging

`scripts/package_windows.bat` builds a copy for another Windows computer in `Saved\Package\Windows`; set `ENGINE_ROOT` first. It has not run yet. On a Mac, with about 4 GB free:

```sh
"$ENGINE_ROOT/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$PWD/SkirmishSandbox.uproject" -noP4 -platform=Mac \
  -clientconfig=Development -build -cook -stage -package -pak -archive -archivedirectory="$PWD/Saved/Package"
```

Without `-package` the Mac app comes out with no content in it. Assets loaded by path need their folder in `+DirectoriesToAlwaysCook` in `Config/DefaultGame.ini`. Delete `Saved/StagedBuilds` afterwards; it is a second copy.

### Unit sandbox flags

`-SandboxUnit=<Army>:<Unit>` goes straight into a [sandbox fight](game-design.md#sandbox) and is how "run sandbox with X, Y and Z" is done, for example `scripts/ue shot out.png -SandboxUnit=Dwarves:Berserkers -SandboxFoe=Orcs:Warriors -SandboxFoeMoves=no -SandboxFoeAttacks=no`. Army names are those `-SandboxTeam=` takes (`Dwarves`, `Orcs`); `Commander` is a unit name too.

| Flag | Values | When absent |
| --- | --- | --- |
| `-SandboxUnit=` | `Army:Unit` | no sandbox; the game starts as usual |
| `-SandboxFoe=` | `Army:Unit` or `Army:Any` | random army, any type |
| `-SandboxFoes=` | 1, 2 or 3 enemy Groups | random |
| `-SandboxFoeMoves=` | `no`, `patrol`, `advance` | random |
| `-SandboxFoeAttacks=` | `yes`, `no` | random |
| `-SandboxControl=` | `you`, `free` (the unit on its own) | `you` |

A bad value logs a warning naming it and is treated as absent. For screenshots only: `-SandboxFight` starts the fight without Enter and `-SandboxShowHidden` turns on the G view, and `-SandboxCircles` shows everyone's range circles. None of these work in shipping builds. `scripts/ue run` cannot take them, because it always passes `-SandboxTeam=`; use `shot`, or start the game with the flags.

The extra arguments of `run` cannot override a built-in flag such as `-SandboxTeam=`: the game reads the first occurrence. Those of `shot` can: `-SandboxTeam=`, `-SandboxShotAfter=`, and `-ResX= -ResY=` also beyond the size of the display.

To rebuild the map surfaces, run `scripts/ue py scripts/create_map_materials.py`; it rebuilds the material graphs from the script, which is the source of truth, and the game compiles the shaders when it next loads them (the headless editor cannot). `python3 -I scripts/fetch_map_textures.py` downloads the source textures again.

To rebuild the faded material of hidden enemies, run `scripts/ue py scripts/create_ghost_material.py`.

To create missing HUD assets or import new portraits and icons, run `scripts/ue py scripts/create_hud_assets.py` (see [architecture](architecture.md#match-hud-umg)).

## Measuring frame rate

Launch the game window with a team flag, a seed and the engine's CSV profiler, without `scripts/ue`:

```sh
"$ENGINE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/SkirmishSandbox.uproject" \
  -game -windowed -ResX=1280 -ResY=720 -SandboxTeam=Elves:Guards,Guards,Guards,Guards,Guards,Guards,Guards -SandboxSeed=1 -csvCaptureFrames=3600
```

The log says where the CSV went (on macOS under `~/Library/Application Support/Epic/UnrealEngine/5.9/Saved/Profiling/CSV`). `FrameTime` is one row per frame in ms; the first row is engine start-up. Add `-SandboxAttack` to measure a fight. Close the game when the log says `Capture Ended`.

## Manual play check

Run it in the game window, not the editor's Play, where Esc ends the session (see [Build on macOS](#build-on-macos); the command is under [Measuring frame rate](#measuring-frame-rate), only as far as `-windowed`, without the `-SandboxTeam` and `-SandboxSeed` flags if you want the menus).

On a generated map (the default), also check: the seed shows top right and changes with each new match; units rest on the ground; water and brush slow you; ordered groups walk round walls and standing enemies; units shoot only when they can see. Add `-SandboxFlatArena` to use the flat arena.

1. New game, choose an Army, Continue. The builder opens with the Commander already in the Team. Click + on a few rows (or press 1-9), watch the points and the greyed buttons, and click - to remove. Then Start match (or Enter).
2. Check that your Groups show the right number of figures, that Dwarf Berserkers use their own model and that the Brute is larger. You control the Commander and the other Groups follow.
3. Move with WASD and look with the mouse. Check that the legs alternate and the arms swing while moving, then rest when stopped. Space jumps, held Left Ctrl crouches, the wheel zooms and middle click recentres.
4. Press 1, then X: group 1 stops and defends. Press 1, then F: it follows the Commander again. Press 1 twice quickly to control it; Tab returns to the Commander. The HUD slot changes and the group you left stays put.
5. Select groups with 1-3, Shift+number or 0, then try T (move), E (attack-move) and V (scout), placing each with the same key or a left click and dragging to set the facing, and C (charge). The selection clears after each and the title over the order buttons follows it. With nothing selected, the same orders go to the group you control.
6. Select a group, aim at the ground and right click. It walks there, and a plate and route show the destination. Select it again and press X mid-walk: it stops.
7. Press H with a group selected: "Hold fire" shows on its card and over it, and the group stays selected. Give it E: hold fire ends and a notice says so.
8. Walk up to an enemy and stand still: your Group strikes it at its own rate (the builder shows the seconds).
9. Tap Q: the tactical view stays until the next tap; hold it and it ends when you let go. Click and box-select groups there. Press Esc with nothing selected: the menu opens and the groups carry on. Try Controls, Resume, and both ways out with Cancel.
10. HUD: a card per group on the left with its order and distance, the controlled group larger bottom-left, blue and red dots on the minimap, bars over your groups and over enemy Groups within 60 m. A group off the screen gets an arrow. A scout that sees an enemy raises a notice and a marker.
11. Fight to a Victory or a Defeat, try Rematch, then Give up from the match menu.
12. Quit the game and report any errors or unexpected behaviour.

## Branches and worktrees

Three permanent branches. Nobody builds features in them.

| Branch | Holds | Changes when |
| --- | --- | --- |
| `main` | Released versions | A release passed the owner's play test on `staging` |
| `staging` | The release being tested | The owner asks for a release |
| `dev` | Approved features and all plans | A plan is written, or the owner approves a feature |

Every feature, fix or art piece has its own branch from the latest `dev` (`feature/<name>`, `fix/<name>`, `art/<name>`) in its own worktree: an extra folder of the same repository.

```
project-gold-pot/            dev (staging only during a release test)
  worktrees/
    order-menu/              feature/order-menu
    elf-rider/               art/elf-rider
```

- Worktrees live only in `worktrees/<name>`. A folder exists only while its work does; keep at most two, as each needs about 2 GB once built.
- Commits are shared between all folders at once. `git worktree list` shows each folder and its branch.
- One agent per folder. Two folders must not edit the same Unreal asset.
- Never run `git clean -ffdx` in the main folder; it would delete the worktrees and their uncommitted work.
- A new folder has no `.claude/settings.local.json`, so tools may ask for permissions again.
- The first `scripts/ue test` in a new folder can fail a few tests with `CachedAssetRegistry` file errors. Run it again.

### A feature from start to finish

1. **Plan.** In the main folder, write the design and plan and commit them to `dev`.
2. **Start.** From the main folder:

   ```sh
   git worktree add worktrees/order-menu -b feature/order-menu dev
   git -C worktrees/order-menu lfs pull
   ```

3. **Build.** Work, commit, build and test inside `worktrees/order-menu`.
4. **Get ready for approval.** Commit everything, merge the latest `dev` into the branch, then run `scripts/ue test --changed` there. Report the result, any file left for the full run and the full path of the project to open.
5. **Owner test.** The owner opens `worktrees/order-menu/SkirmishSandbox.uproject` and plays it. Requested changes go on the same branch.
6. **Approve.** Only after the owner clearly approves. First close the Unreal Editor in both folders, and check that nothing among the worktree's ignored files (`Saved/Autosaves`, screenshots, logs) is wanted: removing the folder deletes them. Then, from the main folder:

   ```sh
   git switch dev
   git merge --no-ff feature/order-menu
   git push origin dev
   git worktree remove worktrees/order-menu
   git branch -d feature/order-menu
   ```

If `dev` gained code or assets since step 4, repeat step 4 before merging. If `git worktree remove` or `git branch -d` refuses, stop and tell the owner; do not force it.

**Rejected work** keeps its folder and branch until the owner says to delete them. Then, with the same checks as in step 6, from the main folder run `git worktree remove worktrees/<name>` and `git branch -D <branch>`. This is the only use of `-D`.

### Releases

Only when the owner asks, from the main folder with the Unreal Editor closed:

1. `git switch staging`, `git merge --ff-only dev`.
2. Run the full `scripts/ue test`. If it passes, `git push origin staging`.
3. The owner plays the whole game from this folder. Nothing is committed here until it is back on `dev`.
4. If it passes, close the game and the editor, then: `git switch main`, `git merge --ff-only staging`, and run the full `scripts/ue test` again, in case a hotfix or something unusual reached `main`. Only if it passes, `git push origin main`. If it fails, do not push.
5. `git switch dev`.

If the tests or the play test fail, close the game and the editor, return to `dev` and fix the problem on a `fix/<name>` branch as above, then update `staging` from `dev` again. A fix also brings along anything else approved in the meantime.

## Source control

Initialize Git when ready and install Git LFS before adding binary assets. The attributes file tracks .uasset, .umap, .fbx and .wav files with LFS. Keep Binaries, Intermediate, Saved and DerivedDataCache untracked.

## View the sandbox in the editor

Open Content/Maps/SkirmishArena.umap (it is also the startup map). The arena, lights and a lineup of every army model are real actors, so they show in the viewport: Dwarves on the left, Orcs & Goblins on the right. The lineup is in the outliner's Lineup folder, tagged `EditorLineup`, and the game removes it when play starts. To place it again (after adding a model to `LINEUP` in the script, or in a fresh checkout), build the editor target and run `scripts/ue py scripts/create_skirmish_map.py`; with the editor open, use `scripts/ue live py` instead.

The placed arena is what `-SandboxFlatArena` shows; on a generated map it is removed when play starts.

The older SkirmishPreview level has no SkirmishArena actor, so Play there adds a second arena. Prefer SkirmishArena.

## Initialize local Git

If the project has no repository yet, install Git LFS with `brew install git-lfs` and run

```sh
bash scripts/initialize_git.sh
```

The script initializes `main`, commits the project and creates `dev` at the same commit. It does not configure a remote. The locally generated Android File Server section is omitted from the committed version of DefaultEngine.ini to keep its token out of Git. The original working file is preserved and will show as modified. Review it before future commits and keep that section out of Git.

## Rebuild order materials

Close the editor and run `scripts/ue build` followed by `scripts/ue py scripts/create_order_materials.py`. Check for both saved assets in `Content/UI/Materials`. Run `scripts/ue test SkirmishSandbox.UI.OrderMarks`. In play, check that terrain covers the line and dims the flag in both camera views.
