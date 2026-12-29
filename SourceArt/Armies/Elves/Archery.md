# Elven archers · Motion 02

[Compare the walk and run](Previews/Elves_Gait.mp4) · [Compare the actions](Previews/Elves_Motion.mp4) · [Watch the shot at 0.4×](Previews/Elves_Shot.mp4) · [Ranger 02](Ranger_02/README.md) · [High Archer](High_Archer/README.md)

The two Blender masters open on the walk at frame 62. Press Space to play. Move to frame 301 and step forward once to see the arrow leave. Use the scene selector to switch from **01 Motion** to **02 Silhouette** for the editable static model, packed drawing and original comparison cameras. Use the Motion scene for all rig and animation work. The owner approved both models and all Motion 02 actions on 2026-12-29. Use the Motion 02 gait reel as the visual baseline.

## Playback

The review track uses 30 fps. A shared boundary can show the last pose of the previous strip. The review cuts between actions to show each move in isolation. For individual actions, select the armature, mute the review track and choose the action in the Action Editor. To inspect the rig, turn on viewport overlays. Toggle **Rest Position** in the armature properties to inspect the neutral pose.

| Timeline start | Action | Local frames | Review |
|---:|---|---:|---|
| 1 | Idle | 1–61 | Breathing with the arrow stowed |
| 61 | Walk | 1–33 | Two cycles with ground support |
| 125 | Run | 1–21 | Three cycles with flight |
| 185 | Guard | 1–61 | Lower stance, bow lifted, free hand forward |
| 245 and 324 | Shoot | 1–80 | Complete ranged attack twice |
| 403 | Hit | 1–22 | Upper-body recoil and recovery |
| 424 | Death | 1–47 | Forward fall and hold through frame 485 |

Use **Shoot** for one continuous attack. For an adjustable hold, play **Draw** (1–51), loop **Aim** (1–31) and play **Release** (1–30). Their boundary poses match. The separate Release action fires on local frame 8. Choose a single playback path per shot. Both units use the same timing.

## Walking and running

The [gait reel](Previews/Elves_Gait.mp4) shows both units at 30 fps from the side and near the front. The run starts at 5.33 seconds. Their cadence matches so the steps line up. The High Archer covers 6.6% more ground per stride to account for his longer legs. These are animation reference speeds. Gameplay speed remains unchanged.

* **Walk** uses 32 frames per stride and 112.5 steps per minute. Heel contact to toe-off spans 19 frame intervals (59.4%). The boot rolls over the heel, rests flat, then pivots over the forefoot. The pelvis moves over the supporting leg and the opposite knee bends to clear the ground. Look for both feet touching during each transfer. See the [normal gait cycle](https://pmc.ncbi.nlm.nih.gov/articles/PMC9800936/) and [ankle and foot motion](https://pmc.ncbi.nlm.nih.gov/articles/PMC6602390/).
* **Run** uses 20 frames per stride and 180 steps per minute. Ground contact spans eight intervals (40%). The chest leans forward, the knee compresses after landing and the heel rises behind the body. The next foot lands after a short flight. The [running speed study](https://pmc.ncbi.nlm.nih.gov/articles/PMC3979434/) informed the support timing. Cadence was chosen to fit a 30 fps loop.
* **Arms** swing opposite the legs. The shoulders counter the pelvis, with less swing on the bow side to keep the weapon clear. See [coordination of the arms and legs](https://pmc.ncbi.nlm.nih.gov/articles/PMC5071371/). The carry angles and cloak motion are specific to these rigs.

Contact and toe-off markers live in the Walk and Run actions. Both endpoints count as contact samples. The verifier follows the same grounded boot vertices on adjacent frames, including the loop boundary. It subtracts the intended travel and reports residual horizontal movement per frame. This avoids mistaking ankle rotation for foot sliding.

## Quiver to target

The left hand carries the bow. The right hand reaches over the right shoulder and retrieves one arrow. The fingers turn the fletching clear of the wrist. The arrow meets the string, the bow arm extends and the drawing hand settles at the cheek. The limbs bend with the pull. After release the drawing hand travels back while the bow stays up briefly. These choices follow [World Archery’s recurve technique guide](https://extranet.worldarchery.sport/documents/index.php/Media/Information_Sheets/003_Guide_to_Recurve_Technique.pdf) and [USA Archery’s shooting checklist](https://www.usarchery.org/resources/explore-archery-example-activity---outer-ring-challenge-250319085534.pdf). The quiver reach and timing are artistic choices for these fantasy models.

| Cue | Shoot | First | Second |
|---|---:|---:|---:|
| Take arrow | 13 | 257 | 336 |
| Nock | 36 | 280 | 359 |
| Anchor | 50 | 294 | 373 |
| Last frame under tension | 57 | 301 | 380 |
| Release | 58 | 302 | 381 |
| Hidden reset | 65 | 309 | 388 |
| Rearmed | 77 | 321 | 400 |

One animated arrow replaces an outer spare. The other shafts remain in the quiver. The point retracts into the short quiver while stowed, then extends to full length during pickup. The arrow is independent of the drawing hand so it can leave on the release frame. The first free sample is already beyond the bow. The preview uses 38 m/s forward along −Y and 9.81 m/s² downward acceleration. The arrow scales down after leaving view, moves back while hidden and reappears in the quiver during recovery. This is a repeatable preview with no ammunition counter.

In Unreal, the exporter reparents the `arrow` bone under `spine_02` (baking the same world transforms) so it blends cleanly on the upper-body attack slot and can be hidden while the gameplay arrow flies. `USkirmishThrowComponent` plays the full `Shoot` clip scaled to the unit's blow interval, hides the `arrow` bone and spawns `SM_ElfArrow` from `hand_l` on zero-based clip frame 57 (one-based release frame 58; last frame under tension is zero-based 56), and shows the bone again on zero-based frame 76 (one-based rearm frame 77), stripping the preview flight visually. Both Ranger 02 and High Archer currently reuse `Shoot` up close as well (suppressing the projectile while still hiding `arrow` across frames 57–76); if the hurried reach feels frantic in play, starting the clip at the nock (zero-based frame 35) is the agreed fallback.

## Skeleton and measurements

Both use the same 31 bone names and hierarchy. The High Archer has a larger rest pose and a longer bow. Keep the two bind transforms distinct and test retargeting before sharing animation assets. Arm and leg targets were solved and baked to keys at 30 fps. The files contain editable deformation bones with local transforms, including scale on extending segments. The cloak and tabard use keyed bones. Some overlapping shells remain around the joints, armor and grip. Check those from the gameplay camera before approval.

The scene uses centimeters and Z up. The root stays at the origin. Body, bow, string and arrow are separate triangulated meshes with a shared corner-color material, authored at four detail levels (`LOD0` to `LOD3`).

| Model | LOD0 | LOD1 | LOD2 | LOD3 | Walk | Run | Measurements |
|---|---:|---:|---:|---:|---:|---:|---|
| Ranger 02 | 9,114 | 2,624 | 1,142 | 546 | 130 cm/s | 300 cm/s | [Report](Ranger_02/Ranger_02.motion.json) |
| High Archer | 13,454 | 6,812 | 2,926 | 1,330 | 138.58 cm/s | 319.8 cm/s | [Report](High_Archer/High_Archer.motion.json) |

The speeds come from the planted feet travelling along +Y in each in-place cycle. Match actor travel to these speeds or adjust playback. Both models leave the ground at frames 134 and 144 in the first run cycle. Each report lists the measured contact frames by foot.

Run the [Blender verifier](verify_archers.py) from the project root.

```sh
elves=SourceArt/Armies/Elves
for unit in Ranger_02 High_Archer
do
  /Applications/Blender.app/Contents/MacOS/Blender -b "$elves/$unit/$unit.blend" --python-exit-code 1 -P "$elves/verify_archers.py" || exit 1
done
```

The verifier reopens each file and samples all 485 frames across all four detail levels. It checks triangle budgets, mesh edges and triangle area in the bind pose, weights, loop endpoints, split-action continuity, floor clearance, planted travel, bow grip, string attachments, selected limb and head clearances, arrow pickup and release, flight and reset. The tests allow intentional contact at the hands, quiver and arrow rest. They do not measure every clothing intersection or subframe transition. Both models are now imported into Unreal and verified by `scripts/verify_armies.py`; owner play check in Unreal (foot contact at fast speeds, hurried draw, close-range shot, distance switching) is awaiting approval.
