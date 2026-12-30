[Design index](README.md) / [Return to Games](../../README.md)

# What to prove before production

Room for Eight will use **Unreal Engine 5**. Use a stable release for the first prototype. The [visual brief](visuals.md) sets the art direction. No playable build, production assets or release date exist yet.

## Build in phases

1. **Rough gameplay prototype.** Greybox the Singing Cut with simple shapes. Get sprinting, aiming, port cover, one enemy rush and a dangerous firing slit into players' hands. Add the second site, eight-person occupancy, continuous arrivals, AI construction, two shield levels, three kits, dragging, handoff, radio orders, remapping and the gun. Run the tests below before committing to art production.
2. **One finished mission.** Add the barracks, full attack schedule, readable creature tells, debrief and the two shield allocation choices. Produce a representative exterior, interior, character rig and original audio pass. Benchmark the heaviest rush on candidate hardware. Use the cost of this slice to decide scope.
3. **Campaign trials.** Introduce one new planet at a time. Test AI pathfinding through floods, vertical sight lines, fallback routes and site upgrades. Compare one and two guns.
4. **Production and release.** Pursue AAA-quality motion, lighting and sound across the approved maps. Budget for animation cleanup, accessibility review, performance profiling and repeated balance passes. Test a clean install, offline launch, save recovery, rebindings, updates and uninstall before publishing a download.

## First playtest sheet

Recruit ten first-time players for two runs each after the drill. Alternate which run starts in a rifle or support role. Use the same attack schedule. Record the view, order acknowledgements, time away from a weapon, damage sources, rescues, gun shots and final state. These are proposed acceptance targets, not results.

| Check | Pass target and response if missed |
| --- | --- |
| Read the line | Eight players identify the threatened site and its problem within three seconds of a first-person radio alert. Revise the callout and caption if they hesitate. |
| Move and recover | Seven voluntarily sortie and return alive. Six restore or deliberately evacuate a failing site. Review sight lines and retreat cues before adding health. |
| Trust the squad | In 20 scripted transfers the AI resumes a valid job within one second of each completed handoff. No duplicated kit, healing or abandoned assignment. Replay blocked-route cases separately. |
| Enjoy support | After each role ask “How satisfying was your biggest contribution?” on a five-point scale. Support should score a median of at least four and fall no more than half a point behind shooting. At least six choose a support action unprompted on run two. Repeat with the gun disabled to separate the appeal of rescue from the prize. |
| Keep artillery rare | Aim for a gun in two to four of ten ordinary second runs. Verify a flawless rifle-only defense can win without one. Repeatedly patching one seam or dropping the same soldier earns no extra charge. Ensure a player concentrating on support can lead the table. |
| Resolve the clock | Script one surviving site, a double collapse lasting 30 seconds, all soldiers down with reinforcements inbound, a last-tick restart and a last-tick collapse. Each result must match the [mission rules](mission.md) on every retry. |

Ask each player to describe one person they saved or one position they kept alive. If they remember only a progress bar, bring the rescued soldier's return to the port into view and let that soldier call out the next threat. Retest before increasing the reward.

## Edge cases for the prototype

All targets below are proposed tests. Treat the occupancy, ownership and upgrade limits as invariants in every run.

| Scenario | What must happen |
| --- | --- |
| Rebind from both menus | Change Peek from main menu and the rig work action from pause. Try a mouse button, adjust look and aim sensitivity separately, then verify both actions, live prompts and drill text after handoff, restart and relaunch. Restore defaults and verify original behavior. |
| Resolve conflicts | Bind Takeover to Reload. Test Swap, Reassign and Cancel separately. Check both resulting bindings, unbound warnings and unchanged inputs on cancel. Verify a confirmed roster selection never fires a shot. |
| Radio gestures | Tap on a wounded ally and check the nearest reachable clinic. Hold on the same target and cancel without sending anyone. Split tap and hold onto separate inputs and repeat. Use all four commands from a named roster. Stay in first person throughout. |
| Entrance exchange | Send two patients to a full shelter. Check unique reservations and exit before entry. Change range, enemy resistance and available cover. Test a same-role tie, named override, refusal to strip the last shooter and rerouting on collapse. |
| Full house | Send a ninth soldier and a casualty to a full bunker together. Never exceed eight. A defender steps out for the patient. Overflow fights outside, covers builders and later fills vacancies. Verify continued arrivals through the final wave. |
| Slit exposure | Fire from high, level and low positions. The narrow slit blocks the high and low views. A direct shot wounds a peeking soldier behind a full shield. Duck and repeat to confirm wall cover. |
| First award | Check structure alone at deployment. Survive wave one with zero personal kills. Try repairing and installing from the radio alone. Neither should progress. Have two rig operators attempt installation on site at once. Exactly one award exists. Interrupt the installer, retry at the other site and verify no shield appears before physical completion. |
| Terrain and allocation | Run paired trials with the same waves. Compare level two on exposed Reed against level one on both. Swap the rock screen and main attack direction, then repeat. Log exposed seconds, incoming damage by site, repair time, chosen allocation and survival. Ask which terrain cue drove the choice. If one allocation dominates both layouts, revisit cover and threat angles. |
| Shield accounting | Fail the causeway challenge and confirm no second award. Pass it twice within a wave and receive only one. Test spillover, repair either damaged bar first, upgrade an empty shield and reject a third level. Rebuild twice. Expect one shield bar, one structure bar, the same level and no refunded awards. |
| Total collapse | Destroy both sites with full crews, wounded patients and no surviving rig operator. Compare health and bleed timers before and after ejection. Every occupant must emerge alive and exposed. Take rigs at wrecks and recover before timeout without gathering resources. |
| Volunteer behavior | Compare one, two and three builders on the same repair and rebuild. Each added worker saves less time. Verify a covering shooter stays when available, extra workers return to fire, and AI never duplicates job credit. |
| Support accounting | Replay the [three-target example](artillery.md) while switching soldiers mid-flight. Expect 24 combat points. Split a build, rescue then heal one patient, recycle a wreck and farm friendly damage. Verify no duplicated awards. Compare a dedicated support run with a shooting run for rank, satisfaction and the same shared outcome. |

## Quality bar

**Visual language.** Shelter crews wear overlapping chalk-white ribs over dark woven pressure suits. An asymmetric copper fork marks the working side of every human tool. The Chorus grows translucent fans with no straight edges. Read a closed fan as armor and an unfolding fan as danger. Keep silhouettes distinct through smoke and at long range.

**Feel and animation.** Let the hand catch the sill during a vault, the rig pull against its harness and a rescued soldier limp back into position. Keep camera control through each transition. Blend reloads, bracing and interrupted drags without snapping hands or sliding feet. Use contact shadows and dust to ground a heavy gun's recoil.

**Original music and sound.** Compose a new score around bowed ceramic textures, dry palm percussion and low breath tones. Add a second pulse when the line splits, then let the rhythm fall away when the lift locks. Give each door a distinct pitch. Place drilling, footsteps and weld strikes in space. Duck the score under urgent calls and keep essential signals legible with music muted.

**Accessibility and performance.** Remap every action, offer hold or toggle, adjustable field of view, sensitivity, subtitle size, directional captions, patterned warnings and independent shake, flash and motion controls. Start trials with a 60 fps target at 1080p on a declared reference PC. Measure 99th-percentile frame time against 16.7 ms during a full rush, flame sweep and opening the radio roster. Reduce distant effects before compromising aim response or threat cues.

## Decisions still open

Select target platforms, controller support and minimum hardware after input and performance trials. Set the number of planets, staffing and fidelity budget from the finished mission. Decide on licensing, distribution and a possible hosted hub before release.
