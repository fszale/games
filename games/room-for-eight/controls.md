[Design index](README.md) / [Next — First mission](mission.md)

# Controls and squad radio

> **Changed after the first siege.** Taking over a teammate, the clinic and the Longbell request are out. Grenades, a manual reload setting and hints are in. See [what changed](playtest-03.md) and [what came after](playtest-04.md).

Play solo in first person. The [squad](squad.md) covers lanes, volunteers for repairs and evacuates casualties autonomously. Use the radio to change priorities while looking through your soldier's eyes. The [aerial illustration](field-guide.md#03-crossing) is an observer reference only. There is no overhead command camera.

## Customize controls

Open **Main menu → Settings → Controls** before deploying or **Pause → Settings → Controls** during a mission. Both edit the same local profile.

1. Select an action, choose its binding, then press a new key, mouse button or wheel direction. Show the old and proposed inputs side by side. Allow mouse axes for looking and adjust look and aimed sensitivity separately.
2. If another action uses that input in the same context, name both actions and offer **Swap** to exchange inputs, **Reassign** to move the input and clear the displaced binding, or **Cancel** to leave both unchanged. Flag unbound actions and keep a working way to navigate back and rebind.
3. Choose **Apply**. Save bindings, sensitivity and hold preferences across deaths, handoffs, mission restarts and application launches. Immediately refresh the pause list, HUD hints, interaction labels, radio shortcuts and barracks instructions. Discarding edits keeps the last applied profile.
4. **Restore defaults** previews the original bindings and sensitivity. Confirm and apply to reset, or cancel to retain the custom profile.

Every gameplay action gets its own editable row, including each movement direction, contextual kit action and individual radio command. Grouped entries below describe proposed defaults. Shared tap and hold gestures are separate actions. Keep them paired on one input or give each a dedicated key or mouse button. A dedicated radio roster button opens it immediately. Hold or toggle options change the gesture without skipping a timed task.

## Proposed defaults

| Input | Action |
| --- | --- |
| Mouse X and Y | Look horizontally and vertically |
| W, A, S, D | Forward, left, back, right |
| Shift, Ctrl, Space, C, V | Sprint, crouch or slide while sprinting, jump, vault, peek |
| Left button | Fire rifle, project flame or work with rig at the reticle |
| Right button | Aim rifle, vent Scorcher or brace a plate |
| R | Reload a partial rifle magazine or cool the Scorcher. An empty rifle reloads automatically when supplied. |
| E tap / hold | Interact or signal lift / drag casualty, staff a vacant clinic or exchange kit at a rack |
| F hold | Take over a nearby teammate under the reticle |
| Q | Ping a lane, foundation, cover point or spotted artillery target |
| T tap / hold | Quick recovery / callsigns and bunker rosters |
| 1, 2, 3, 4 in radio | Move out, Reinforce, Swap, Recover |
| Wheel up / down, left button, right button in radio | Previous entry, next entry, confirm, back |
| G | Request Longbell, then choose an online rear pad by bunker name and confirm |
| Esc | Cancel the current selection, otherwise pause or resume |

Radio navigation consumes its inputs while open. Confirming an order cannot fire a weapon. Closing the roster restores normal aim. Keep movement available and keep time running. Pause freezes solo action while editing bindings.

## In the current build

Point at a soldier and press T. Their name appears with 1 Go to Reed, 2 Go to Bell, 3 Follow me, 4 Hold this spot and, once one is built, 5 Outpost.

Press Q for the radio. It lists groups first (everyone, all at Reed, all at Bell, all Patchers), then every soldier with kit, place and health. After them come squad training, when an upgrade is ready, and **Fire a flare**. The mouse wheel moves through the list, which wraps around, and the same five numbers give the order. For training and flares, any of those numbers confirms. The game keeps running, firing still works, and the list closes with Q or after nine quiet seconds. All of these are rows on the Controls page like every other action. The taps, holds and commands below are the older plan.

A round radar in the top right covers 40 m and turns with the player. Red dots walk, red triangles fly, blue squares are teammates and white outlines are bunkers, which flash when attacked. A bunker out of range gets an arrow and a name on the rim.

Press E at the front wall of an outpost to take its machine gun and E again to leave it. The gun turns up to its stops, and fire works as with a rifle.

## Call for help

**Aim and tap radio** on a wounded ally. On release send them to the nearest reachable working shelter by walkable distance, including a full one that can arrange an exchange. A downed soldier needs a carrier. Dispatch a free rescuer or report that help is needed. A missed tap gives feedback without moving anyone.

**Hold radio** to select a specific callsign or open Reed or Bell's roster. Crossing the hold threshold suppresses the tap, even on cancellation. Show each soldier's role, condition and assignment. For each site show occupancy out of eight, reserved places, outside reserves, door, clinic, threat direction, structure and installed shield level with its own striped bar. Include available awards and work in progress. Confirm the recipient, command and destination with a short voice reply and caption.

| Command | Result |
| --- | --- |
| Move out | Send a named defender outside to join you or cover a pinged position. |
| Reinforce | Request a suitable free soldier for your position or a named bunker. Extra troops cover the perimeter at capacity. |
| Swap | Exchange a field soldier for a healthy defender at the entrance. Pick a specific eligible replacement to override the [automatic choice](squad.md#entrance-exchanges). Both walk to their new jobs. |
| Recover | Send the selected wounded soldier for care. Choose a working clinic or accept the nearest available one. |

**Example.** Aim at wounded Kite and tap T. Bell replies “Place held for Kite. Fen coming out.” Hold T, open Bell's roster and select another eligible defender before the exchange if you need a different kit. Neither order transfers player control.

## Work at the wall

Point a Patcher at a cracked seam to repair structure, at a wreck to [rebuild once clear](mission.md#ejection-and-recovery) or at the outside junction to restore shield charge. At the junction, use Interact to select **Repair shield** or **Install next level** and hold the rig's work action within reach. Show the site, cost and level before installing. A player or AI specialist must physically complete the [installation](campaign.md). Radio can bring a worker to the site. It cannot repair, install or spend an award remotely.

## On foot

Jump from the ground even without an obstacle. Jump and Vault have separate remappable actions. See the [firing lane follow-up](playtest-02.md) for clearance, reload and protection rules.

Accelerate quickly, keep the reticle steady while strafing and let a sprint flow into a low slide behind a sill. A short vault clears broken ribs. Aiming cancels sprint immediately. Narrow horizontal firing slits cut off the sky and the foot of the wall. Hold Peek (default V) to peek, raising your eyes and muzzle into the gap. Incoming shots can hit you directly, even behind a charged bunker shield. Duck back to reload. Outside, a low trench gives cover on the long route and a raised causeway offers a faster, exposed crossing.

## Hand off a soldier

Aim at a conscious field teammate who is off clinic duty within 12 metres by walkable path and hold Takeover (default F) for **two seconds**. A ring shows time remaining. Release Takeover, move out of range or lose either soldier to cancel. Until completion the destination keeps its AI assignment. On completion, control moves to that soldier and AI immediately resumes the old soldier's last valid job or takes the nearest cover. Damage, ammunition and heat stay with each body. Neither gets invulnerability.

If downed, the camera offers the nearest eligible teammate first. If none is nearby, allow an emergency handoff to a standing field soldier elsewhere after the same delay. This exception prevents a distant casualty from ending a viable defense. Voluntary transfers always require proximity. If nobody is standing, follow the [reinforcement and defeat rules](mission.md). A handoff preserves player score and gun ownership.

## Menus

Start with **Deploy**, **Barracks**, **Objectives**, **Settings** and **Quit**. Deploy offers [Easy, Medium or Hard](mission.md#difficulty) and shows the planet, objective, initial garrison and squad challenges before launch. Both Settings menus include [Audio](sound.md#headphones) with an independent binaural volume and Off switch. Solo pause offers resume, settings, restart mission and return to barracks, with confirmation for lost progress. Debrief shows the surviving line, rescues, restored systems and the [player score breakdown](artillery.md).
