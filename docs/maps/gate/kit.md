# Environment kit

Use the [clean view](view.png) for shape and light and the [plan](README.md) for placement. These are modeling briefs for reusable static meshes. Each row in [placement.csv](placement.csv) gives a bottom-center pivot and total bounds at zero rotation. Depth follows X, width follows Y and height follows Z. Fit each instance to its row. Disable scenery collision, navigation influence and trace blocking so the arena retains control of movement and orders.

| Kit | Construction brief |
| --- | --- |
| gate | Face −X. Span 26 m with an 8 m central opening rising 6 m, flanked by narrower open towers. Build arches from wedge blocks. Break the parapet and raise the right tower to 12.5 m. Leave sky visible through the top opening. |
| pine | Taper a brown six-sided trunk. Stack three overlapping irregular cones, darkest at the base. Offset tips slightly and keep a clean triangular silhouette. |
| boulder | Cut broad planes into a squat angular mass. Tilt the crown and cluster smaller fragments against one side within the footprint. |
| fence | Run two rough rails along X between three square posts. Vary post heights and angle one rail downward. |
| cascade | Face −Y. Step two slate shelves down toward the field. Fold a cyan ribbon over both lips, widening into a shallow pool. Add broken ivory foam strips. Use static opaque geometry for the first pass. |

## Color and depth

Suggested sRGB base colors sampled by eye from the concept. Tune under the level light. Use matte surfaces and hard facet normals.

| Layer | Colors |
| --- | --- |
| Field | Meadow `#939735`, dry grass `#BDAD51`, dirt `#CE9657` |
| Grove | Needles `#374D28`, tips `#667839`, timber `#86532D` |
| Ruins | Warm stone `#897772`, shadow `#554F57` |
| Water | Pool `#287D91`, falls `#74C5EA`, foam `#DBF5F5` |
| Horizon | Ridge `#637FA0`, distant snow `#DDE9FA` |

For the horizon, place two overlapping faceted ridges beyond the gate, roughly 100–150 m from the origin. Shift the highest snowy silhouette right of the main arch. Leave room for sky above it. The ridges are a background treatment outside the measured kit.
