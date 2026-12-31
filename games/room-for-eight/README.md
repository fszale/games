[Games](../../README.md) / Room for Eight

# Room for Eight

*Working title · Full siege with a squad, playable from source on Windows*

![View from the high road, rifle firing at a pack of Skirls in the rain beside Reed bunker](screenshots/high-road.jpg)

Hold two bunkers in the mud for about twelve minutes, until something the size of a house comes for them. Eleven kinds of enemy hunt you, a squad runs in from the barracks and goes where you send it, and if you keep repairing, an airship brings you a very big gun.

**[Install it](install.md)** · **[Learn to play](how-to-play.md)** · **[See the numbers](balance.md)** · **[See how it stays smooth](performance.md)** · **[Work on the code](Unreal/RoomForEight/README.md)**

## In the game now

| | |
| --- | --- |
| ![Rifle resting on the sill as Skirls come through the rain](screenshots/slit.jpg) | ![Skirls clawing at the front of Reed](screenshots/bunker-under-attack.jpg) |
| Peek over the sill to shoot. Whatever you can see can hit you. | Enemies pick a wall and start taking it apart. |
| ![Two armored Striders walking in](screenshots/lethari-attack.jpg) | ![Welding a cracked plate](screenshots/repair.jpg) |
| Lethari armor opens just before it fires. | Repairs go twice as fast from the dangerous side. |
| ![Three soldiers with rifle, flamethrower and welding rig](screenshots/squad.jpg) | ![Giving an order to a soldier](screenshots/orders.jpg) |
| Repair tool in white, rifle in slate, flamethrower in red. Swap at any rack. | Point at a soldier, then send them where you need them. |
| ![A siege cannon on four legs beside Reed](screenshots/cannon.jpg) | ![Four soldiers holding a small outpost](screenshots/outpost.jpg) |
| Repair and patch to earn a siege cannon. Then keep it alive. | Build up to two outposts. They heal four and draw fire. |
| ![The radio list with every soldier by name](screenshots/radio.jpg) | ![A training lesson on patching a hurt soldier](screenshots/training.jpg) |
| Call anyone by name on the radio, or everyone at once. | Ten short lessons for new players. Skip any of them. |
| ![A huge wet creature with a glowing sac on its back, in heavy rain](screenshots/glut.jpg) | ![A missile turret on wet ground beside a bunker](screenshots/turret.jpg) |
| The Glut ends the level. Aim for the glowing sac on its back. | Missile turrets shoot down flyers, and bring more of them. |
| ![Lightning showing giant creatures far out in the rain](screenshots/lightning.jpg) | ![Machine gun sights over the front wall of an outpost](screenshots/machine-gun.jpg) |
| Lightning shows what is standing out there. | Take the outpost's machine gun. Short bursts keep it ready. |

All of these are taken in the running game. The squad warns, jokes and complains out loud. They talk while they fight and while they run, and much more once it goes quiet. The score changes with the fight: seven loops play in step and join or leave as enemies arrive.

**Coming next:** whatever the next playtest turns up. The two other planets come after that. [What changed in this build](playtest-04.md).

## The world

The ground on Ossa Vale rings like a glass struck with a spoon. When the pitch rises, the colony bolts its shelters shut. You're one of the people left outside.

The defense line is a string of pressure shelters protecting the last open crossing to an evacuation lift. Each bunker drives a buried dampener that keeps the crossing steady. The local **Chorus** hunts by vibration. Every occupied shelter draws it closer.

> “Eight soldiers fit comfortably.” — Procurement, following a trial with seven soldiers.

## The player promise

Move fast, aim for yourself and live through the consequences of leaving a firing port empty. Learn a rifle in the barracks. Build the line with your squad, fight through its narrow slits, chase a threat into the open and get back before the shutters close. The most valuable move of the night might be putting your weapon away.

The design takes the broad tactical pleasures of garrisoning, crossfire and emergency repair from classic real-time strategy games. Here the distance between two bunkers is ground you have to cross. The world, soldiers, creatures, equipment, visual motifs and score are original creative work for this project.

## Read the plan

**[What the current build changed](playtest-04.md)** comes first, then [what the build before it changed](playtest-03.md). They hold the decisions made after playing. The other pages describe the whole intended game. Where they differ from the build, the [play guide](how-to-play.md) and [the numbers](balance.md) describe what is there today.

| Topic | Question |
| --- | --- |
| [Barracks, roles and squad](squad.md) | Who takes your place when you pick up the rig? |
| [Remappable controls and squad radio](controls.md) | How do you read two fights without leaving the first one? |
| [First mission and worked example](mission.md) | Which bunker can you afford to lose? |
| [Rescues, repairs and artillery](artillery.md) | When does saving a teammate earn a field gun? |
| [Planets and squad upgrades](campaign.md) | Which bunker gets the first shield? |
| [Squad voices and adaptive sound](sound.md) | How does a teammate remember a rescue in the middle of a siege? |
| [Production and playtests](production.md) | What has to feel good before the world gets expensive to build? |
| [Six concept images](field-guide.md) and [palette](visuals.md) | What should each planet look like? These are AI-generated visual targets, not game captures |

## What is settled

The core vision is a fast solo first-person shooter with connected defenses, autonomous teammates, risky support work, first-person radio commands, midfight role changes and rare artillery earned through saving the line. Only working bunkers heal occupants, even while they fire. There are no field pickups or general power-ups.

Each bunker fits eight soldiers. Barracks dispatch reinforcements every 30 seconds when the squad has room. They travel to the fight on foot. A destroyed shelter ejects everyone alive at current health. Any soldier can take up a rig and rebuild. The squad earns limited bunker upgrades through combat objectives. Each upgrade is either a shield level or a level of squad training. Support work earns artillery, and credit follows the player across soldiers. There is no personal upgrade tree.

The following pages propose a playable interpretation. The design caps each bunker at eight soldiers and two shield levels. Timings, scores, layouts and balance targets are playtest proposals. Every keyboard and mouse action can be rebound from the main or pause menu. The first solo playable covers the Singing Cut with two bunkers, three field roles and autonomous squadmates. Release platforms and the wider campaign remain open. [Production decisions](production.md) explain what to test first.
