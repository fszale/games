[Design index](README.md) / [The Singing Cut](mission.md)

[Open the full six-frame UE5 guide](field-guide.md) for the Longbell, Veilwater, Orra Coil and detailed recreation notes for these first three views.

# Room for Eight · Color and light on Ossa Vale

When the last warm light in the distance goes out, you should know which bunker needs you.

These three AI-generated mockups are visual targets for the first mission, made before the playable build. [Pictures from the running game](README.md#in-the-game-now) show where it stands. The camera angles, enemy density and HUD are visual proposals. The first level has since moved from dry salt to **wet mud, puddles and dense rain**, and the Chorus has grown slick and slimy. See [ground, weather and light](playtest-04.md#7--ground-weather-and-light). The [mission plan](mission.md) defines the two playable sites and wave sizes. All images were generated from original text prompts with the built-in image generator. No third-party assets are included.

## 01 · Room for one more

![A rifleman fires beside the player through Reed's low slit as coral sails race across the salt.](concepts/reed-slit.png)

The lamps are close enough to hit your helmet on. A squadmate takes up most of your left side, and spent brass collects where you need to put your elbow. The thin band of daylight is the only clear view of the attack. Keep the Tine's copper sight open enough to see a sail fold just before the leap.

**Prototype check.** Duck half a head lower. The salt disappears behind the sill. Rise again and the player can see the target, but the target can hit them too.

## 02 · Hold still, Reed

![A gloved operator welds a split ceramic plate with the Spindle while two soldiers cover the work under a rippling mint shield.](concepts/spindle-repair.png)

Keep the hot weld on one side of the frame and the covering rifles on the other. The player's empty hand braces against the plate. Both hands are busy when the nearest defender reloads. A brief ripple overhead tells the operator that the shield just took a hit.

The ring belongs to the current job. The striped upper bar belongs to the shield and the solid lower bar to the structure. In the prototype, a damaged seam should correspond to missing structure until the weld finishes. Keep the arc small enough that a player can still track the next runner.

## 03 · Six seconds in the open

![Reed sits exposed at left beneath a shield. The squad crosses the high causeway to Bell as a second group of attackers rounds the basalt.](concepts/singing-cut.png)

Reed has the squad's first shield and a clear view of a very large problem. Bell has a wall of rock and a much smaller problem nobody can see from Reed. Follow the soldiers across the high road, then trace the longer covered route below. This observer reference shows the routes together. Players stay in first person and use the [squad radio](controls.md#call-for-help).

**Prototype check.** Hide the site names. Can a player point out the shielded bunker, the blind approach and the quickest route? Check that the first-person radio roster conveys the same shield state with a level numeral beside the single striped bar. The [second award](campaign.md) can deepen Reed's shield or bring Bell online with its own.

## Palette for the first lighting pass

These are proposed material and interface swatches. The same ceramic should read amber under a lamp and blue-grey under open sky.

| Color | Target | Where it earns its place |
| --- | --- | --- |
| Petrol teal | `#245456` | Exposed ribs, tool bodies and recessed human machinery |
| Bone ceramic | `#DED5BE` | Overlapping roof plates and the same pattern scaled down on a soldier's back |
| Saffron | `#F2AA26` | Diagonal service markings and helmet bands visible through salt spray |
| Icy mint | `#A5F2DC` | Shield impact ripples and the striped upper bar |
| Basalt | `#202936` | Rocks, blind corners and the folded bodies of the Chorus |
| Coral | `#FF806F` | Light passing through a pleated sail as it opens |
| Lamp amber | `#FFB564` | Caged bulbs and the way back to a working rear hatch |

Check each frame in grayscale. A fan shape should still announce a threat, a striped bar should still mean shield, and a lit doorway should still lead home.

<details>
<summary>Generation prompts for the three concept frames</summary>

Use the shared direction followed by one camera prompt per image.

**Shared direction**

One separate 16:9 widescreen 2048x1152 photoreal AAA sci-fi gameplay concept screenshot, edge-to-edge. Original game Room for Eight, The Singing Cut on Ossa Vale. Naturalistic high-end cinematic CGI, intricate physically based surfaces, crisp readable action and atmospheric depth, subtle halation, grounded scale, restrained contrast, no letterbox, no title, no watermark or existing IP. Cold blue-hour sky, windswept pale salt flats crusted with black basalt fins and a distant split needle mountain, low drifting salt, shafts of pearl light. Human shelters are low angular armored wedges with overlapping bevelled bone ceramic shingles over oxidized petrol-teal ribs, narrow black slit and saffron diagonal service stripes, tungsten lamps. Human soldiers are slim, dark woven pressure suits, off-white segmented ceramic ribs, compact sloped helmets with smoked faceplate and saffron band. The Chorus are original dark, low, fast creatures with folding stilt legs and translucent luminous coral pleated sea-fan sails. Minimal crisp off-white condensed HUD, extremely sparse.

**01 · Reed**

True first person at eye height INSIDE Reed bunker. You are squeezed shoulder to shoulder with a rifleman in left foreground leaning and firing out. A teammate's elbow barely intrudes at right edge. Your own gloved hands and detailed compact petrol-teal Tine rifle with open copper fork sight come from bottom right, aimed at center. The defining geometry is ONE very long very narrow horizontal firing slit across the middle, only a fifth of image height, heavy scarred lintel just above your eyes and chipped ceramic sill below catching brass cases. Through it see a close skittering coral-sailed creature and dozens rushing across cold salt towards you. Rich amber caged utility lights on cramped ceiling, cables, stenciled "REED", smoky backlit dust and sparks inside. Strong warm vs cold. Tiny crosshair, simple health line bottom left and "24 / 90" right.

**02 · Spindle**

True first person OUTSIDE at arm's length beside Reed's sloping wall which fills left half in steep perspective. The player's gloved left hand braces against a cracked plate, right hand bottom right holds a clearly industrial chunky Spindle welding tool with two asymmetric copper prongs pointing at a broken seam center-left. Intense tiny white arc, molten orange droplets raining down, burnt metal. Through the open right half of frame two human squadmates crouch on salt firing away from us at oncoming coral-sailed runners between basalt towers. A delicate translucent icy mint shield follows just above the bunker skin and ripples under an impact overhead, clear beyond it. Strong foreground tactile detail. Minimal precision HUD small white circular repair progress at weld and compact "REED" with thin striped mint bar above a thicker ivory structure bar at lower left. No player rifle.

**03 · Singing Cut** (original observer image prompt, retained for art reference only)

Live tactical zoomed-out camera, steep high oblique aerial view looking down 55 degrees over TWO distinct matching small eight-person bunkers about 45 metres apart. NO first-person elements. Reed left fully exposed on open white salt fan, faint transparent icy mint shield contour just over its roof. Bell right nestled behind dark towering rock screen around a blind bend, unshielded. Connect them with a straight elevated narrow metal causeway across frame and a second U-shaped recessed covered trench below. Several tiny clearly human soldiers sprint along the causeway. A huge branching wave of dark creatures with coral sails and kicked up salt streams from upper left toward Reed, smaller group flanks around right rocks. Amber-lit rear hatches face bottom. Dramatic long shadows. Real full 3D world, no map grid. Minimal floating tiny UI tags "REED" with striped mint bar above ivory bar and "BELL" with just ivory bar, tiny white squad chevrons, no other text.

</details>
