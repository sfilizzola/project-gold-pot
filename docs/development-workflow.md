# Development workflow

## Working with AI tools

Use AGENTS.md as the shared source of instructions. CLAUDE.md and the Cursor rule point to it. Keep durable decisions in docs/. Give each tool a bounded task and check the diff before merging. When tools work at the same time, use separate branches or worktrees and coordinate edits to shared files. Avoid simultaneous editing of the same Unreal asset.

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

If the editor asks to rebuild the module, allow it. Use the Play button and click the viewport to capture input. Escape ends Play.

## Manual play check

1. Start Play and confirm four colored, full-body dummies appear in an enclosed arena.
2. Move using WASD and look around with the mouse. Check that the legs alternate and the arms swing while moving, then return to rest when stopped.
3. Press 1, 2, 3 or 4 to control each dummy. Tab cycles through them.
4. Confirm the HUD slot changes and the previous dummy stays where you left it.
5. Stop Play and report any build errors or unexpected behavior.

## Source control

Initialize Git when ready and install Git LFS before adding binary assets. The attributes file tracks .uasset, .umap, .fbx and .wav files with LFS. Keep Binaries, Intermediate, Saved and DerivedDataCache untracked.

## View the sandbox in the editor

The `Entry` level is empty apart from its PlayerStart. The red BADsize badge belongs to that PlayerStart. The playable arena is generated during Play.

Open Content/Maps/SandboxPreview.umap from the Content Browser to inspect the existing preview. To create it in a fresh checkout where it is missing, build and restart the editor with the Python Script Plugin enabled in the project. Save any open work first. In the editor console, run

```text
py "/Users/sfilizzola/Gitprojects/project-gold-pot/scripts/create_sandbox_preview.py"
```

The script creates and saves `/Game/Maps/SandboxPreview` with the arena dimensions and four stationary dummy actors. It leaves an existing level of that name untouched. The preview is for inspecting geometry and scale. The runtime sandbox still generates its own arena in `Entry`, so open `Entry` for the current Play test. The preview actors use their default materials until runtime colors are assigned.

## Initialize local Git

If the project has no repository yet, install Git LFS with `brew install git-lfs` and run

```sh
bash scripts/initialize_git.sh
```

The script initializes `main`, commits the project and creates `dev` at the same commit. It does not configure a remote. The locally generated Android File Server section is omitted from the committed version of DefaultEngine.ini to keep its token out of Git. The original working file is preserved and will show as modified. Review it before future commits and keep that section out of Git.
