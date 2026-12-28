# HUD redesign: Battle Captain

Status: **draft for the owner's review.** Mockup: [c-battle-captain.png](../../images/hud-concepts/c-battle-captain.png).

## Intent

The HUD shows orders well but not why a fight goes well or badly. The redesign should let the player see, without reading a manual, which Group is which, what each is doing, what the enemy is, what just went wrong and whether an attack is worth ordering.

## Goals

1. Every Group is identifiable by number, Unit name and role icon, on its card, over its head and on the minimap.
2. The combat rules already in the game (side, rear, higher ground, trees) are visible while they apply.
3. A wiped-out Group stays on the list, greyed.
4. Seen enemies are named.
5. Flanking, losses and first sightings are listed and one key turns the view to the latest.
6. Aiming at an enemy shows a forecast of that fight.
7. Less permanent clutter: key guide on demand, one Commander card, orders only with a selection, no Defense bar, no map seed in play.

## Non-goals

Sounds, a clickable minimap, sight and range outlines while placing orders, all new gamepad work (owner, 2026-12-28: keyboard and mouse first; gamepad is revisited once movement and controls are final), though a gamepad user keeps the on-screen hints they have today, a HUD settings screen, new portraits, menu screens.

## Anti-goals

- The HUD must not reveal anything about a Hidden enemy: no name, count or forecast.
- The HUD must not change any game rule or outcome.
- Nothing may depend on colour alone.

## Approaches

| Approach | Trade-off |
| --- | --- |
| A, Commander's Eye: banners over units, order wheel, empty screen | Immersive; banners pile up and Groups are hard to compare |
| B, War Table: unit bar along the bottom, strength bar, log | Most information; covers about a fifth of the screen and the Commander |
| **C, Battle Captain: cards left, intel right, orders when selected, forecast** | Explains the fight and keeps the centre clear; most new work |

The owner picked C.

## Screen

| Where | What |
| --- | --- |
| Top left | One card per Group by number, Commander first: portrait, role icon, number and name, health bar (no figure count: owner, 2026-12-28), distance, order icon, a state line. Alert plates stay. Fallen Groups greyed, "Lost" |
| Top centre | Up to 3 alerts, newest on top, 8 s each |
| Top right | "Enemy seen": Unit name, role icon and health of each enemy Group now in view |
| Right, under it | Forecast, only while aiming at a seen enemy |
| Bottom centre, right of the Commander | Order buttons while at least one Group is selected. With none, only the lit Hold fire button, and only while your controlled Group holds fire (owner, 2026-12-28) |
| Bottom left | Minimap, Group numbers on the dots |
| Bottom | "K keys". K shows or hides the key guide and the map seed. The guide is open at the start of play until you first close it, then stays closed until you quit the game (owner, 2026-12-28) |
| Over heads | Role icon on a side-coloured plate, number or enemy name, health bar. Alert plates as now |

State line, first that applies: "Fighting <enemy>", "Shooting <enemy>", "Under attack", "Moving", else the order name. One tag after it, first that applies: "Attacked from behind", "Flanked", "Attacking from behind", "Flanking", "High ground", "In cover". A state or tag lasts 1.5 blow intervals after the blow that caused it.

Alerts: a fight starting on a Group of yours that you are not controlling (again only after 8 s with no blow on it; owner, 2026-12-28), a Group of yours flanked or attacked from behind (at most once per Group per 8 s), a Group of yours wiped out, an enemy Group destroyed, an enemy Group seen for the first time. Z turns the camera towards the latest one. The message beside the pointer stays as it is.

Forecast: the subject is the first selected Group, else the controlled one. It assumes the two fight alone to the end from where they stand now (height and trees), and that a defender with shorter reach than the shooter does not strike. A defender that can strike back turns to face the attacker before the first blow, so a side or rear bonus counts only against one that cannot, or that is moving. Your own hold fire is ignored, because ordering the attack lifts it. It shows a verdict, "You win / You lose / Both fall / Cannot hurt it", saying "You barely win / lose" when the winner would end with less than a quarter of its full health (owner, 2026-12-28), the reasons that apply (attacking or attacked from the side or behind, high ground either way, cover), and the label "One on one". It shows no time, health left or damage numbers: they look more certain than a real battle allows (owner, 2026-12-28).

## Calls I made, please check

- Seen enemies show their Unit name. The rules hide the enemy Team only while arranging. Confirmed by the owner, 2026-12-28.
- No "N groups not yet seen" (the mockup had it): it would give away the enemy's size.
- K for the key guide (F1 is Unreal's own debug key in development builds), Z to look.
- Overhead marks are the small ones in the mockup, not A's large banners.
- The unit sandbox hides the enemy list, where the combat log sits, places the forecast below the log, and starts with the key guide shown.
- Names are the Unit names the game has today. The mockup's "Troll" and "Battle Orcs" are model names: in the game they read "Brute" and "Warriors". Giving Units new names is a separate change.
- WBP_Hud, WBP_UnitCard, WBP_UnitBars and WBP_Overhead are deleted and generated again. **Any change made to them by hand in the widget editor is lost.**

## Constraints

Unreal 5.9, C++ fills widgets and the generator builds the assets. Alegreya SC and the colours of [menu-style.md](../../menu-style.md). Sizes are for 1080p and scale with Unreal's DPI curve. Area layering and the code map of the repo apply. Up to 8 Groups must fit.
