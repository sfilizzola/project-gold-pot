# In-match HUD (UMG) design

Approved 2026-12-22, with one change from the proposal: built with Unreal's widget editor (UMG).

## Intent
Give a match the HUD of [the concept](../../images/skirmish-concept.png): group roster on the left, active group bottom-left, order buttons, minimap, and health and defense bars over units.

## Scope
- Roster: one card per group (number, portrait, role or stance, health, defense, command selection).
- Active group: larger card bottom-left.
- Order buttons for the real orders: Idle (Z), Defend (X), Attack (C), Follow (F), Move (G). Current one lit. Key-driven, not clicked.
- Minimap: terrain, water, obstacles, friendly groups blue, enemies red; +X (the enemy end) up.
- Overhead: one health and defense pair per group; enemy blocks health only.
- Defense bar = group's Defense rating over the highest defined rating. No combat change.
- Portraits cropped from the dwarf concept art; icons are drop-in textures that may be missing.
- Not included: score, timer, objectives, abilities, UMG team builder (it stays canvas-drawn).

## Approaches
- Canvas HUD (as before): simplest, testable, no assets. Not editable in the designer.
- UMG (picked by the owner): editable layout. C++ base classes hold the data; `WBP_*` assets hold the look.
  Python cannot edit a widget tree, so a small editor-only module generates the initial assets once and never
  overwrites them.
