[Design index](README.md) / [The numbers today](balance.md) / [Controls](controls.md)

# After the first siege · What the fourth iteration changed

The first full siege has been played. This page holds the decisions that came out of it and **overrides older pages where they differ**. Values marked *trial* are starting points to tune.

**All of it is in the current build, except recorded voices.** The radio lines are written and appear as captions. [The numbers today](balance.md) lists every value.

## 1 · Names

| Before | Now | Worn by |
| --- | --- | --- |
| Tine rifle | **Rattler** | Marine. Bulky sealed suit, never red |
| Kiln flamethrower | **Scorcher** | Bulky red suit with a large fuel tank on the back |
| Spindle rig | **Patcher** | White engineer suit |

All three get heavier armor than today. The role must be readable at 40 m from color and outline alone, and the player's own arms follow the kit in hand. The rack indoors and the locker outdoors hold the same Patcher. Say so on both.

## 2 · Weapons

- **Scorcher balance stays:** strong against the living Chorus, weak against Lethari machines.
- **Recovery follows use.** A one-second burst clears almost at once. A long spray takes longer. Nobody should stand waiting for it. *Trial:* cooling begins 0.25 s after the trigger is released. A one-second burst clears within a second, and a full overheat unlocks in about two.
- **Grenades** on their own key. *Trial:* two with the Rattler, six with the Scorcher, refilled slowly in a working bunker. Squad soldiers throw them too, less often.
- **Reload** stays automatic by default, with a manual setting.
- **The Patcher heals soldiers** within arm's reach. *Trial:* 40 health a second, up to full, in the open or under cover.

## 3 · Say what is happening

- **Hints** for a new player, one at a time and only when they apply: what the Patcher does, where to find it, what a shield is for, how to peek, how to give an order. Each stops once the player has done it. They can be turned off.
- **Bunker status** is readable from the HUD and in the world: structure, shield, and a plain "needs repair" sign when it matters.
- **Being hit** shows red at the edge, the direction, a sound and a flashing health bar. Below a quarter health it must be impossible to miss.
- **Pain** can be heard now and then from the player and the squad.

## 4 · Feel

- **Peek** becomes a smooth half-second rise with a slight lean and a sound. Ducking stays quick enough to be useful as cover.
- **Breaks between waves** are announced with a countdown to the next attack.
- **Enemies flinch and flash** when hit.
- **Enemies die in several ways**, picked at random. Now and then one bursts and splatters. Keep that occasional so it stays a treat.

## 5 · The siege cannon

This replaces service marks and towing in the [older artillery plan](artillery.md).

1. Useful work with the Patcher fills a small **progress bar**: repairing a bunker, restoring a shield, raising a wreck, or healing a soldier. Work that restores nothing earns nothing. Only the player's own work counts.
2. It takes a few minutes of dedicated play. *Trial:* 45 seconds of useful work, which takes a few minutes because there has to be something to fix, and never before wave three.
3. An **airship** arrives with a loud cue and drops the cannon near a bunker, close enough to run to and back.
4. It unfolds, plants itself and fires on its own. Each shot is huge to hear and see and tears a hole in a pack. *Trial:* one shot every 12 seconds, at most 45% of the enemies on the field and never more than eight a shot. It must never clear a wave alone.
5. Enemies attack it. It needs the Patcher like a bunker does, and stops firing when it breaks. *Trial:* one cannon a siege.

## 6 · Voices, radio and training

- **Voices.** Generated voices for real banter, warnings, orders and pain. Several distinct speakers, slight pitch changes, and a rule against hearing the same line again soon. Keep every line in one list with its speaker, trigger and source. Jokes may refer to light current topics that have been checked, and each of those carries an end date. [Radio priorities](sound.md#the-radio-gets-the-last-word) still apply.
- **Radio menu.** Bring in rosters and orders by name, to be judged in play.
- **Training drills.** Short lessons for each kit and for orders, offered at the start and easy to skip.

## 7 · Graphics

The [six concept pictures](field-guide.md) are the target. Soldiers, enemies and bunkers need the biggest step. Compare before and after from the same camera, and hold 60 frames a second at 1080p.

## 8 · An extra bunker · built as proposed, to be judged in play

The player expected to build one, and no rule existed. Proposed:

- **One field bunker at a time**, on one of three marked spots: in front of Reed, in front of Bell, or by the high road.
- **Available from the first break**, after wave one.
- **Built with the Patcher** in 15 seconds of work on clear ground. No resources to collect.
- **Smaller than the others:** 60 structure, room for four, no shield. It heals and supplies ammunition like the others.
- **It does not win the siege.** Reed or Bell must still stand at 6:00. If it falls, its spot can be used again after 60 seconds.

## Out, and later

Out: the medic, carrying wounded soldiers, and taking over a teammate's body. Later: the other planets, recorded actors and an installer. Older pages may still describe them.

## Review checklist

| Check | Pass condition |
| --- | --- |
| Scorcher | Measure recovery after bursts of 1, 2 and 4 seconds, and after an overheat |
| Patching | A soldier at 30 health is full in under two seconds. A dead one cannot be patched |
| Cannon | Shooting only never earns it. Dedicated repair does, in wave three or later. With it, a siege is easier but an unattended one is still lost |
| Low health | Visible in a still picture at a glance, with sound off |
| Deaths | Ten of the same enemy show at least three different deaths |
| Voices | No line repeats within two minutes, and warnings interrupt banter |
| Frame rate | The last wave with a cannon, grenades and splatter still averages 60 at 1080p |
