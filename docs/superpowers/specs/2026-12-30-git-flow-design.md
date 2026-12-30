# Git flow: main, staging, dev and visible worktrees

Status: design, waiting for the owner's review. Nothing here is set up yet.

## Goal

A git flow the owner can follow at a glance: three permanent branches, one branch per feature, and a visible folder for each feature in progress. Code, art and planning can go on at the same time.

## Permanent branches

| Branch | Holds | Changes when |
| --- | --- | --- |
| `main` | Released versions | A release passed the owner's play test on `staging` |
| `staging` | The release being tested | The owner asks for a release |
| `dev` | Approved features and all plans | A plan is written, or the owner approves a feature |

Nobody builds features in these branches. Only designs, plans and other documents that do not belong to a feature in progress are committed directly to `dev`. Everything else, small fixes included, gets its own branch.

## Work branches

Always created from the latest `dev`: `feature/<name>`, `fix/<name>` or `art/<name>`. They stay on this machine; only the permanent branches are pushed.

## Folders

```
project-gold-pot/            dev (staging only during a release test)
  worktrees/
    order-menu/              feature/order-menu
    elf-rider/               art/elf-rider
```

- A worktree is an extra folder of the same repository with another branch in it. Commits are shared between all folders at once.
- Worktrees live only in `worktrees/<name>`, named after their branch. Never in `.claude/` or another hidden or outside folder.
- `/worktrees/` is in `.gitignore`.
- A folder exists only while its work does. Keep at most two open: each one that builds C++ needs about 2 GB for its own build.
- One agent per folder. Agents in different folders do not edit the same Unreal asset, because binary assets cannot be merged.
- Never run `git clean -ffdx` in the main folder; it would delete the worktrees and their uncommitted work.

`git worktree list` shows every folder and its branch.

## A feature from start to finish

1. **Plan.** In the main folder, write the design and plan and commit them to `dev`.
2. **Start.** From the main folder:

   ```sh
   git worktree add worktrees/order-menu -b feature/order-menu dev
   git -C worktrees/order-menu lfs pull
   ```

3. **Build.** The agent works, commits, builds and tests inside `worktrees/order-menu`.
4. **Get ready for approval.** Commit everything, merge the latest `dev` into the branch, then run `scripts/ue test --changed` there. The agent reports the result, any file left for the full run and the path of the project to open.
5. **Owner test.** The owner opens `worktrees/order-menu/SkirmishSandbox.uproject` and plays it. Requested changes go on the same branch.
6. **Approve.** Only after the owner clearly approves, from the main folder with the Unreal Editor closed there:

   ```sh
   git merge --no-ff feature/order-menu
   git push origin dev
   git worktree remove worktrees/order-menu
   git branch -d feature/order-menu
   ```

If `dev` gained code or assets since step 4, repeat step 4 before merging. If `git worktree remove` refuses because of uncommitted files, stop and look at them; do not force it.

A rejected feature is not merged. Its folder and branch are deleted only when the owner says so.

## Releases

Only when the owner asks, from the main folder with the Unreal Editor closed:

1. `git switch staging`, then `git merge --ff-only dev`.
2. Run the full `scripts/ue test`, then push `staging`.
3. The owner plays the whole game from this folder. No planning is committed here until it is back on `dev`.
4. If it passes: `git switch main`, then `git merge --ff-only staging`, then run the full `scripts/ue test` again (a hotfix or something unusual may have reached `main`), then push `main` only if it passes. The full suite runs only in these two places.
5. `git switch dev`.

If it fails, return to `dev` and fix the problem as a normal `fix/<name>` branch. After approval it goes to `dev`, and `staging` is updated from `dev` again. No commit is made directly on `staging` or `main`, so both can always move forward without a merge. The cost is that a fix also brings along anything else approved in the meantime.

## Changes needed

1. **Ignore file:** add `/worktrees/` to `.gitignore`.
2. **Old worktrees:** run `git worktree prune` for the seven entries whose folders are gone, and remove `.claude/worktrees/` if it is empty.
3. **Old branches:** delete the seven `worktree-*` branches and `anim-blend`, `anim-motion`, `command-controls`, `hud-umg`, `placement-facing` and `recipients-orders`. All are merged into `dev`; use `git branch -d`, which refuses otherwise.
4. **`staging`:** create it from `main` and push it. The first release then moves both forward.
5. **`AGENTS.md`:** replace the Git and Git workflow sections with these rules. This removes "merge into `dev` without asking", the ban on worktrees and permission to work directly on `dev`. `main` and `staging` change only when the owner asks for a release.
6. **`docs/development-workflow.md`:** replace "Do not use git worktrees" with the commands above.
7. **Tests in daily work** (changed at the owner's request on 2026-12-30): `scripts/ue test --changed` compares with where the branch left `dev` and never runs the full suite. The stored record of the last passing run, which all worktrees would have shared, is removed.
8. **Records:** add the decision to `docs/decisions.md` and the status to `docs/current-state.md`.

`"bgIsolation": "none"` stays in `.claude/settings.json`; it is there so that background agents do not get their own hidden worktrees.

## Checks

- `bash scripts/tests/selftest.sh` shows no new failure (one `shot` case is already known to fail).
- In a trial worktree: art files are real and not LFS pointers, `scripts/ue build` and `scripts/ue test` pass, and the owner can open the project.
- With that worktree present, `git status` in the main folder is clean and `scripts/ue build` there still passes. Unreal ignoring the nested project is expected but has not been tried.
- Removing the trial worktree leaves nothing behind in `git worktree list`.

If Unreal does trip over the nested folder, stop and ask the owner about placing `worktrees` next to the project instead.
