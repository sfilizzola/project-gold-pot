# Elven archers · Motion 01

[Compare the actions](Previews/Elves_Motion.mp4) · [Watch the shot at 0.4×](Previews/Elves_Shot.mp4) · [Ranger 02](Ranger_02/README.md) · [High Archer](High_Archer/README.md)

The two Blender masters open on the first shot at frame 245. Press Space to play. Move to frame 301 and step forward once to see the arrow leave. Use the scene selector to switch from **01 Motion** to **02 Silhouette** for the editable static model, packed drawing and original comparison cameras. Use the Motion scene for all rig and animation work. Both motion drafts await visual review.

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

For Unreal, hand the projectile to gameplay at the release cue only once. Use the last drawn arrow direction and a spawn location at the bow. Strip the preview flight and reset before connecting the gameplay projectile. Check interrupted pickup, interrupted aim, release and death for duplicate arrows and empty grips.

## Skeleton and measurements

Both use the same 31 bone names and hierarchy. The High Archer has a larger rest pose and a longer bow. Keep the two bind transforms distinct and test retargeting before sharing animation assets. Arm and leg targets were solved and baked to keys at 30 fps. The files contain editable deformation bones with local transforms, including scale on extending segments. The cloak and tabard use keyed bones. Some overlapping shells remain around the joints, armor and grip. Check those from the gameplay camera before approval.

The scene uses centimeters and Z up. The root stays at the origin. Body, bow, string and arrow are separate triangulated meshes with a shared corner-color material. These are close models only.

| Model | Triangles with gear | Walk | Run | Measurements |
|---|---:|---:|---:|---|
| Ranger 02 | 9,114 | 75 cm/s | 210 cm/s | [Report](Ranger_02/Ranger_02.motion.json) |
| High Archer | 13,454 | 79.95 cm/s | 223.86 cm/s | [Report](High_Archer/High_Archer.motion.json) |

The speeds come from the planted feet travelling along +Y in each in-place cycle. Match actor travel to these speeds or adjust playback. Both models leave the ground at frames 133–134 and 143–144 in the first run cycle. Each report lists the measured contact frames by foot.

Run the [Blender verifier](verify_archers.py) from the project root.

```sh
elves=SourceArt/Armies/Elves
for unit in Ranger_02 High_Archer
do
  /Applications/Blender.app/Contents/MacOS/Blender -b "$elves/$unit/$unit.blend" --python-exit-code 1 -P "$elves/verify_archers.py" || exit 1
done
```

The verifier reopens each file and samples all 485 frames. It checks mesh edges and triangle area in the bind pose, weights, loop endpoints, split-action continuity, floor clearance, planted travel, bow grip, string attachments, selected limb and head clearances, arrow pickup and release, flight and reset. The tests allow intentional contact at the hands, quiver and arrow rest. They do not measure every clothing intersection or subframe transition. Owner motion review, distance meshes, engine import, actor-level foot locking and performance measurements remain open.
