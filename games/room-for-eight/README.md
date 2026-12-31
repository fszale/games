[Games](../../README.md) / Room for Eight

# Room for Eight

*Working title · Design plan, with a [playable six-minute siege](Unreal/RoomForEight/README.md)*

**[Play the first siege](Unreal/RoomForEight/README.md)** · Two bunkers to keep standing, eight kinds of enemy that hunt you, and a squad you can point at and send.

[![Concept view through Reed's narrow firing slit toward a wave of coral sails](concepts/reed-slit.png)](visuals.md)

**[Explore six gameplay concepts across three planets](field-guide.md)** · AI-generated visual targets and Unreal Engine 5 recreation notes.

[Longbell siege gun](field-guide.md#04-longbell) · [Lethari pilot](field-guide.md#05-lethari) · [Husher attack](field-guide.md#06-husher) · [Ossa Vale palette](visuals.md)

The ground on Ossa Vale rings like a glass struck with a spoon. When the pitch rises, the colony bolts its shelters shut. You're one of the people left outside.

The defense line is a string of pressure shelters protecting the last open crossing to an evacuation lift. Each bunker drives a buried dampener that keeps the crossing steady. The local **Chorus** hunts by vibration. Every occupied shelter draws it closer.

> “Eight soldiers fit comfortably.” — Procurement, following a trial with seven soldiers.

## The player promise

Move fast, aim for yourself and live through the consequences of leaving a firing port empty. Learn a rifle in the barracks. Build the line with your squad, fight through its narrow slits, chase a threat into the open and get back before the shutters close. The most valuable move of the night might be putting your weapon away.

The design takes the broad tactical pleasures of garrisoning, crossfire and emergency repair from classic real-time strategy games. Here the distance between two bunkers is ground you have to cross. The world, soldiers, creatures, equipment, visual motifs and score are original creative work for this project.

## Read the plan

| Topic | Question |
| --- | --- |
| [Barracks, roles and squad](squad.md) | Who takes your place when you pick up the rig? |
| [Remappable controls and squad radio](controls.md) | How do you read two fights without leaving the first one? |
| [First mission and worked example](mission.md) | Which bunker can you afford to lose? |
| [Rescues, repairs and artillery](artillery.md) | When does saving a teammate earn a field gun? |
| [Planets and squad upgrades](campaign.md) | Which bunker gets the first shield? |
| [Squad voices and adaptive sound](sound.md) | How does a teammate remember a rescue in the middle of a siege? |
| [Production and playtests](production.md) | What has to feel good before the world gets expensive to build? |

## What is settled

The core vision is a fast solo first-person shooter with connected defenses, autonomous teammates, risky support work, first-person radio commands, midfight role changes and rare artillery earned through saving the line. Only working bunkers heal occupants, even while they fire. There are no field pickups or general power-ups.

Each bunker fits eight soldiers. Barracks dispatch reinforcements every 30 seconds when the squad has room. They travel to the fight on foot. A destroyed shelter ejects everyone alive at current health. Any soldier can take up a rig and rebuild. The squad earns limited bunker upgrades through combat objectives. The first wave awards one shield for two sites. Support work earns artillery, and credit follows the player across soldiers. There is no personal upgrade tree.

The following pages propose a playable interpretation. The initial design caps each bunker at eight soldiers and two shield levels. Each award adds one level at one site. Timings, scores, layouts and balance targets are playtest proposals. Every keyboard and mouse action can be rebound from the main or pause menu. The first solo playable covers the Singing Cut with two bunkers, three field roles and autonomous squadmates. Release platforms and the wider campaign remain open. [Production decisions](production.md) explain what to test first.
