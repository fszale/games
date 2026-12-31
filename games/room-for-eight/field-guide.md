[Room for Eight](README.md) / [Production plan](production.md) / [Palette and first three prompts](visuals.md)

# Room for Eight · Six views of the line

An elbow at the firing slit, a hand against a broken plate, a whole squad reduced to six figures on a bridge. Keep the player aware of what one body can do at each distance.

| World | Reference frames |
| --- | --- |
| Ossa Vale · The Singing Cut | [01 Slit](#01-slit) · [02 Spindle](#02-spindle) · [03 Crossing](#03-crossing) · [04 Longbell](#04-longbell) |
| Veilwater · Hanging Ford | [05 Lethari](#05-lethari) |
| Orra Coil · The Bent Ladder | [06 Husher](#06-husher) |

All six PNGs are original AI-generated concept stills created with the built-in image generator. No third-party assets are included. **In frame** describes visible evidence. **UE5 trial** proposes scale, camera, motion, audio and test criteria for a future build. These images are targets. The current build has its own [captures](README.md#in-the-game-now) and [frame rates](performance.md). The linked originals travel with this file. Use the Git commit permalink to freeze the entire set for a review.

## Common setup

Start with a 180 cm standing soldier, a 165 cm eye line and a 16:9 viewport. All lens values below are proposed horizontal fields of view. Use a single soldier mannequin, bunker kit and Tine sight across the six setups. First compare untextured silhouettes, then light and surface response, then motion with the HUD. Preserve player FOV and camera comfort options outside the review captures.

Keep ceramic edges chipped where plates overlap, teal paint scuffed where hands land and brighter metal confined to rubbed parts. Repeat the curve of a soldier's back plates on the roof. Reserve saffron for human markings and pleated coral for Chorus tissue. Use the [base swatches](visuals.md) and these proposed local accents, all in sRGB.

| Frame | Accent pair | What carries the same information without hue |
| --- | --- | --- |
| 01 | Amber `#FFB564` · salt blue `#ABBFD3` | Black lintel against a thin bright horizon |
| 02 | Copper `#B86A3C` · mint `#A5F2DC` | Sharp weld point against broad moving ripples |
| 03 | Basalt `#202936` · bone `#DED5BE` | Rock screen, roof scallops, dashed and solid bars |
| 04 | Petrol `#245456` · hot seam `#FF994E` | One luminous line bisecting a taper |
| 05 | Indigo enamel `#403665` · nacre `#91BDAE` | Rigid overlapping arcs around a breathing face |
| 06 | Sunlit ochre `#BF814B` · cloud jade `#9DB7A1` | Dark spindle and two curling membranes against sky |

## 01 Slit

![A teammate fires from the left edge of Reed's slit while the player's copper sight frames open salt.](concepts/reed-slit.png)

**In frame.** Two amber cage lamps bracket a worn REED stencil. Black cable loops sag under the ceiling. The horizontal slit takes roughly a quarter of the image height. Brass lies on the chipped sill. A woven sleeve and white helmet crowd the left edge, a second shoulder crowds the right. The rifle rises from lower right with the nearest sail just left of its open fork. Cold haze separates the runners from the split mountain. A cross and health line sit low left, 24 / 90 low right.

**UE5 trial.** Start at 85° with a 32 cm aperture and eyes roughly 65 cm from the wall. Fit the shoulder and sight before narrowing the opening. Animate the cheek rising, the neighbor's recoil and a case bouncing twice. Let the report slap off the low ceiling and the case tick against ceramic. Duck until the sill covers the horizon. Verify camera, muzzle and incoming hit traces agree at both limits. The extra distant roof shapes are mood dressing. The [mission](mission.md) has only Reed and Bell as active sites.

## 02 Spindle

![Two copper tips weld a split plate while a pair of defenders fire beneath a mint impact ripple.](concepts/spindle-repair.png)

**In frame.** A spread glove on the left gives the cracked shingles hand scale. Two copper prongs meet the seam below a 78% ring. A heavy cable curves toward the bottom edge. Orange droplets fall across oxidized teal. Two crouched silhouettes recede to the right below a pale rippled shield. The split peak returns. The REED tag shows striped mint above solid ivory. The lower bar appears full despite visible damage.

**UE5 trial.** Try 80° and keep the weld within forearm reach. Lock the bracing palm to the slope, let the prongs chatter and use short falling Niagara sparks. Alternate dry contact crackle with a low glassy shield impact. In the playable HUD tie the ring to job completion and the lower bar to actual structure. Leave a visible deficit until repairs finish. Check that a shield hit neither resets the job nor conceals either defender. The field protects bunker hits, never a soldier standing outside.

## 03 Crossing

![Six figures on the raised causeway between shielded Reed and Bell beside the dark rock screen.](concepts/singing-cut.png)

**In frame.** Reed sits low left under a translucent cap. Bell is tucked behind black fins on the right. Six small figures cross a straight deck above a covered elbow-shaped return route. Long pier shadows cut across the salt. The left swarm raises a broad dust front. A few sails show around the right bend. Fine leaders anchor names to roofs, chevrons sit over several soldiers, and only Reed has a striped bar.

**UE5 trial.** Block the sites 45 m apart. Try a 60° perspective camera at 35 m height, tilted down 35° for this scenic view. Use this angle only for observer reference. From first person, time the causeway at six seconds and the trench at ten. Listen for bridge footfalls beneath distant gunfire. Test that [radio reports](controls.md#call-for-help) identify the threatened approach and shield state without revealing unspotted enemies. The crowd illustrates scale, not a spawn budget.

## 04 Longbell

![A braced Longbell fires above a bunker, its split ceramic jacket glowing over three visible spades.](concepts/longbell.png)

**In frame.** One helmeted observer fills the lower foreground. A standing crew member by a kneeling partner is dwarfed by the circular breech. Three broad feet are clearly readable through rolling dust. The triangular teal truss exposes a copper coil. Staggered, nicked ceramic scales taper up to the right along one incandescent seam. A white-orange blast clears the bunker roof against blue haze and a distant line of coral fans. Lower left reads LONGBELL and 5 / 6.

**UE5 trial.** Use a 65° review camera behind the observer, then check the same event from playable first person. Allow a roughly 16 m pad and compare the breech diameter to two standing soldiers. Keep the hatch route clear. The pose suggests an enormous vehicle. Its [support award](artillery.md) pays for a single fixed emplacement. Tow it in, lower four spades, lift wheels, lock the cradle, then enable fire. One far support may hide behind the chassis. Never imply walking feet or a second bore.

Compress the recoil assembly along the bore, shift dust outward from each contact patch and let the seam cool during reload. Sequence a latch clack, pressure thump and distant return echo. Check shell clearance over the roof, the friendly hold-fire zone and the counter after one shot. Switch soldiers before impact and verify the earning player retains credit. The observer angle is a composition study, with no forced cutaway during play.

## 05 Lethari

![A living jade pilot curls tendrils through brass controls inside an indigo walking shell at the ferry ramp.](concepts/lethari.png)

**In frame.** A wet ramp leads past three helmeted figures to a broad open iris. A soft jade mantle, lavender gill fans and dark eyes with gold slits sit inside indigo vanes. Tendrils hook through two brass rings. Pale inlay follows the arcs, and small shell pendants hang from the lower lip. Hinges, struts and wet edges catch silver light. Violet water breaks around the legs. Warm lamp reflections run along the deck. A white reticle rests on the lower armor, with 18 / 90 beside the lowered rifle.

**UE5 trial.** Try 75° from the ramp and a 6 m wide shell. Keep a soldier in the same depth plane for a scale check. Separate tissue, enamel and metal in the material pass. Use soft transmission on gill edges, broad wet highlights on skin and sharp chips on the vanes. Keep spray below the eyes. Animate a glance first, a tendril tightening next, then the ring and powered shutter. Layer wet breaths, two pitched ring taps, a ratchet and water displacement. Test that the pilot still reads as alive with audio muted.

**Encounter proposal.** The Lethari are a coastal civilization whose families mark tide routes with inlay and carry shell tokens for their home channels. This pilot blocks a ferry near a nursery. An open iris signals negotiation. Crossed vanes and a planted foreleg warn of a shove that can force defenders off the ramp. Offer a safe passage signal or a shot at the outer actuator to interrupt the shove. Preserve a visible gap for withdrawing tendrils when the iris closes. Test recognition of warning versus welcome before assigning combat rewards.

## 06 Husher

![A twin-sailed Husher over a jade cloud sea faces a rifleman and welder on a spiral cliff path.](concepts/husher.png)

**In frame.** Two unequal pleated coral sails curl around a dark hanging spindle. Thin filaments trail below it. A bright diagonal joins the body to a rifle muzzle. A second soldier welds beside a sloping wall on the right. Low gold light rakes the ochre steps, two distant shelters and rope posts. Green cloud fills the drop. The player's fork sight sits below the action with 16 / 90 at lower right. No clear center marker is visible.

**UE5 trial.** Start at 90° and a 10 m open span. Keep both tips inside frame with breathing room above the larger curl. Use a ribbed skeletal fan with a two-sided membrane and test its silhouette against sky and cliff. Let a ribbon shadow precede the opening, tighten the trailing strands, then launch one visible spike toward a bright weld. Pair a falling fabric-like rush with a short snap and a directional caption.

The still's straight line could be return fire. Treat it as the rifleman's tracer. Give the Husher a separate moving projectile with a short tail and a distinct windup. Test an interrupting rifle hit during the unfurl and a cancelled weld behind cover. From the lower ledge, verify that the [upper two sites](campaign.md) are recognizable and that vertical aiming never hides the nearest foothold for an entire attack.

## Review pass

Capture each matching camera with and without HUD at the same exposure, then replay at normal speed. Compare both at quarter size and in grayscale. Check motion with camera shake disabled, audio muted and captions enabled. Record whether testers can name the immediate danger, the available cover and the action they would take. Resolve conflicts in favor of [playable controls](controls.md), [shield rules](campaign.md) and [mission outcomes](mission.md). Update the frame note when a decision changes.

<details>
<summary>Original generation prompts for frames 04–06</summary>

These prompts record the requested shots. The observations above describe the delivered images where the two differ. Append one shot to the shared direction.

**Shared direction**

One original wide 16:9 landscape photoreal AAA gameplay mockup, edge to edge, cinematic naturalistic high-end CGI, clear playable composition, intricate grounded PBR surfaces and wear, subtle atmospheric depth, restrained contrast. Room for Eight. Entirely original shapes and silhouettes, no franchise imagery, no logos, no watermark or title, no letterbox, no panels. Human outposts are low angular wedges with overlapping bone ceramic shingles over oxidized petrol-teal ribs, narrow black horizontal slits, saffron service stripes, amber caged lamps. Human troops slim in dark woven pressure suits with bone-white segmented back ribs and smoked compact helmets marked by one saffron band. Minimal off-white condensed HUD.

**04 · Longbell**

Ossa Vale, cold blue hour, white salt flats, black tilted basalt fins, distant split needle mountain, low salt haze. An extraordinary Longbell siege cannon dominates the image, a low heavy mobile wheeled carriage now parked, all four broad articulated outriggers stabbed into ground with immense steel spades, folded wheels lifted. Huge staggered ceramic plates, weathered petrol teal hydraulics, saffron diagonal stripes and copper recoil springs. Its single enormous upward angled barrel has a distinctive lengthwise split bone ceramic jacket with a glowing central copper seam, attached to a triangular open cradle and horseshoe breech. Dramatic low three quarter broadside view from a standing soldier at rear pad, FULL machine silhouette from feet to muzzle within frame; breech on left, muzzle upper center-right firing a compact incandescent blast over ONE nearby eight-person bunker in right midground into a mass of running dark stilt-legged alien creatures with luminous pleated coral sails on far salt plain. Recoil kicks up expanding dust ring. Two much smaller friendly soldiers by rear left footing establish scale. Make clear it is parked BEHIND shelter. Tiny lower left HUD only "LONGBELL" and "5 / 6".

**05 · Lethari**

Veilwater, Hanging Ford. True first person looking from a wet ferry ramp, compact teal rifle with copper fork sight low right. Luminous violet shallow sea, rain, soft lavender fog, elevated human bunker far left on pylons. Stunning CLEAR close encounter with a thinking alien citizen of the Lethari shoal civilization, in an elegant mechanical walking shell wading chest-high out of spray. Visibly alive: central prominent soft wet opalescent jade cuttlefish-like body, expressive pair of lateral black eyes with gold horizontal pupils, frilled breathing gills and delicate tactile tendrils visibly operating separate brass control rings. Its face occupies a fifth of the frame, sharply focused. It is nestled visibly INSIDE a huge asymmetrical protective open iris of interlocking deep indigo enamel curved metal vanes, etched ivory inlays, articulated brass linkages, pistons, scalloped overlapping mechanical shields surrounding its soft body, long jointed wading limbs breaking water. An intelligent alert gaze directly at player, not humanoid, no robot face, no glass obscuring face. Unique industrial jewelry craftsmanship worn by salt. Cool silver backlight and warm ferry light reflections. Negative space between weapon and face. Tiny center white crosshair and "18 / 90" bottom right.

**06 · Husher**

Orra Coil, The Bent Ladder. Dynamic wide first person combat screenshot standing on a high narrow mineral-root switchback. Vast ochre sandstone corkscrew spires twisting out of jade cloud abyss, hard golden late afternoon sidelighting, cast ribbon shadows. A new enemy Chorus Husher dominates open sky center-left, entire distinctive flying silhouette from tip to tail clearly isolated against pale jade sky with margin. A dark spindle body hanging under TWO enormous unfolding translucent pleated luminous coral ribbon sails like asymmetric curling seed pods, trailing narrow black tendrils, absolutely no feathers or dragon anatomy. Its belly launches a bright thin coral needle diagonally down toward an exposed human repair specialist welding a sloping ceramic bunker on the right cliff ledge, sparks. One rifle soldier firing up at it. Two further tiny human shelters perched at clearly distinct ascending heights along the spiral stone path in the distance. Grounded perilous height. Player's compact Tine rifle with copper fork sight and dark gloved hands at bottom right, aiming upward. Restrained tiny center reticle and "16 / 90" bottom right. Preserve air around the entire creature.

</details>
