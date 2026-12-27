# Duel arena: a test version with one Group against one

Status: **follow-up, not designed or built.** Asked for by the owner on 2026-12-27.

## What was asked

A sandbox version for testing: one Group against a single enemy Group, which either stands still or does not, in a very small arena.

## Why

To try one matchup at a time (fight length, ranges, sight) without building Teams or crossing a 200 m map.

## What exists today

- `-SandboxTeam=` and `-SandboxEnemyTeam=` name both Teams, but every Team includes its Commander, so neither side can be a single Group.
- The flat arena is 40 m across, smaller than Archers now see (64 m); Archers shoot 32 m and Marksmen 40 m.
- The enemy stands its ground. An enemy that moves by itself does not exist before the computer opponent (step 6).

## To settle when it is designed

- How it is opened: a main-menu entry, or a launch flag only.
- How the two Groups are picked.
- What "not stopped" means before there is a computer opponent: for example, walking straight at you.
- The arena's size, given the ranges above.
- Whether sight applies, and how to restart a duel quickly.
