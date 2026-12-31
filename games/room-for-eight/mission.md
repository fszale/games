[Design index](README.md) / [Next — Artillery](artillery.md)

# First mission · The Singing Cut

> **Changed in the fifth iteration.** The level now runs for about twelve minutes and ends when the boss falls, not at a deadline. The clock, wave table and structure values below are the older plan. See [the level today](balance.md#the-level) and [what changed](playtest-04.md).

On Ossa Vale, hold the crossing until the evacuation lift locks at **06:00**. One working dampener at the deadline is enough. The last sound of a successful run is the sudden silence of the ground beneath your boots.

## Lay of the land

    NORTH      Salt fan          Split ridge        Glass wash
                   ↓                 ↓                  ↓
             [Reed bunker] ==== high causeway ==== [Bell bunker]
                   └──────── covered trench ────────────┘
                Rear pad          Lift gate           Rear pad
    SOUTH                      Evacuation lift

Reed commands the long salt fan. Bell overlooks a blind bend. The doors face south, so getting home from a sortie means rounding a corner. The sites are 45 metres apart. Aim for six seconds across the exposed causeway and ten through the trench. A sortie costs time away from [bunker healing](squad.md#get-people-home). Retreat while you can still reach a door.

The current build starts with both bunkers already standing. Later, start with a short untimed build. Let the squad start both frames, ping a foundation and help seal one, then check the firing arcs. Both shelters must be online before the player signals the lift. Each starts with four soldiers, 100 structure and no shield. [Barracks reinforcements](squad.md) start on the signal.

## Difficulty

Choose before deployment. All quantities and timings are provisional. The six-minute lift, shield objectives, healing, reinforcement checks, footprint clearance and emergency clock stay the same across difficulties. The pauses below are design targets. [The numbers](balance.md#tension-and-relief) list the pauses in the current build.

| Setting | Skirls per scheduled pack | Target pause with no new spawns |
| --- | --- | --- |
| Easy | 75% of the listed count, rounded up | 20 seconds |
| Medium | Listed count | 12 seconds |
| Hard | 125% of the listed count, rounded up | 5 seconds |

Keep the specialist enemies in all three versions. Schedule arrivals within the active part of each wave. The quiet window stops fresh spawns, while surviving enemies keep fighting. The causeway challenge must be completed during the active attack. A cleared lane earns time to recover, rebuild or place a shield.

## Enemies hunt people

Nothing that can move stands still. Hunters within 40 m turn on anyone who steps outside, up to six on the player at once, and the rest stay on the bunker. They follow over the high road and through the trench a little faster than a sprint. Break line of sight for three seconds and they return to the nearest standing bunker. Breakers ignore people. Shooters keep their distance. Every leap and shot has a visible warning, and no enemy enters a bunker.

## Escalation

Every wave must travel from a [physical origin](playtest-02.md) into the fight. Time arrivals at the lane with travel included. Keep passing traffic in the sky distinguishable from airborne threats.

| Mission clock | Attack | Squad choice |
| --- | --- | --- |
| 00:00–01:15 | **The Chorus feels out both sites.** Ten Skirls at Reed, eleven at Bell, six more at Reed, with four Weepers spitting acid behind them. | Peek from Reed or meet them outside. At 01:15 surviving the wave earns **one shield level**. |
| 01:15–02:40 | **The Lethari alone.** Three Striders toward each bunker, a Skiff at each and an Anchor shelling Reed from far out. | Shoot when the plates open. Hold the high road for the [second award](campaign.md), paid at 02:40. |
| 02:40–04:15 | **The full swarm.** 32 Skirls in three packs, three Borers, four Spitters, three Weepers and a Husher over each site. | Kill the Borers first, or keep a Patcher on the wall they chose. |
| 04:15–06:00 | **Both at once.** 54 Skirls in four packs, five Striders, two Borers, an Anchor, two Skiffs, three Weepers and a Husher. | Choose a fallback site or hold both for crossfire. |

Counts are for Medium, tuned in simulation. Unattended, every siege is lost. A scripted player firing steadily from Reed's slit held Easy in 11 of 11 runs, Medium in 10 of 11 and Hard in 5 of 11. [See the full results](balance.md#how-it-was-tested). The two civilizations never fight each other. No playtest has checked the difficulty with a person yet.

Scheduled attackers carry over. A Borer pulse hits the bunker shield first. The first pulse to damage structure also jams the door open. A Scorcher sweep can clear the threshold while an operator resets the door. Killing every attacker is optional.

## Ejection and recovery

At zero structure the dampener and clinic go offline. **Eject every occupant alive at their existing health**, including the player and medic. Place them at distinct reachable spots outside the footprint, with no collapse damage, free healing or protection from subsequent fire. Downed soldiers stay downed with their remaining bleed time. Stabilized patients stay stable. The medic can take cover or help rebuild. Reserve one of the eight places for whoever staffs the reopened clinic. Cancel interrupted work and handoffs. Everyone able to fight can fire immediately in the open.

Any soldier can take a rig at the wreck. Mark the original ground footprint. Require **three continuous seconds clear of enemies** before reconstruction begins. An enemy inside the boundary resets the clear timer. If one enters during work, freeze construction at its current percentage and show “Contested”. Resume only after another uninterrupted three seconds clear. Enemy fire from outside the footprint is dangerous but does not contest it. Friendly bodies do not block it. More builders speed the weld only.

The emergency and lift clocks continue through every pause in construction. Multiple builders [speed reconstruction](squad.md) while reserves screen them. On completion restore 40 structure, reopen the clinic and retain the site's installed [shield level](campaign.md) empty. Reoccupy up to eight places. With both bunkers down, the squad can still win.

## Shared result · proposed timing

- If both dampeners go dark, start a visible 30-second emergency countdown. Restore either by expiry to cancel it. A later double collapse starts a fresh countdown. Repeated rebuilds cannot earn repeated rewards.
- If nobody is standing, follow the next barracks arrival. At the squad cap, wait for an eligible survivor or a vacancy and the next dispatch. Recruits must travel to the line before the two-second handoff can begin. The clock keeps running. A wiped field squad alone never ends the mission.
- Resolve hits, ejections and completed rebuilds before checking timers. Lose when the emergency timer expires with both sites down, or when the lift locks at 06:00 with neither site online. A completed restart on the deadline counts if the site survives that tick.
- Win together at 06:00 with at least one functioning dampener, regardless of personal score, casualties or remaining enemies. Retry resets the squad, objectives and awards.

## One minute on the line

You put the first shield on Reed and your squad held the causeway. At 02:40 you double down on Reed. Bell's sergeant asks whether the rock screen comes with a warranty.

At 02:44 Bell reports a jam. Take the trench, shoot a Husher through its sail and drag Bell's fallen operator into the clinic with four seconds left. The medic stabilizes them. That's one [service mark](artillery.md).

Five seconds later the operator stands at 25% and can keep healing inside while working or firing. Take over in two seconds. AI takes your rifle back to the slit. Bell is at 24 structure. Under cover you restore 30 and hold above 50 for ten seconds. A second mark earns a gun. Park it behind Reed for a clear shot across the fan. Switch back to a rifle at Bell. The gun's first volley still appears under your name.
