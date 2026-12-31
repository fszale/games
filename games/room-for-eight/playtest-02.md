[Design index](README.md) / [Current prototype](Unreal/RoomForEight/README.md) / [Controls](controls.md)

# Firing lane pass 2 · Make the sortie worth taking

These are requirements for the next iteration of the existing graybox. The prototype README describes what ships in the current build. This page supersedes earlier design notes on these five topics. Values labeled as trials are adjustable.

## 1 · A minute outside

The bunker supplies ammunition. Outside, every burst spends something the soldier must come home to replace. Target about a minute of purposeful fighting with time to move, aim and cover a retreat.

- **Trial load.** Keep the Tine's 30-round magazine. Start a fully stocked sortie with one loaded and five spare magazines, 180 rounds total. The current 30 + 90 gives four loads. Compare five and six loads in play. Six supports roughly one three-shot burst per second on average across a minute. Continuous fire empties it much sooner.
- **Inside either working bunker**, show the real magazine and an unlimited reserve symbol. Refill carried spares automatically on entry. Leave the current magazine alone until reloaded. Empty magazines trigger one automatic reload immediately, even with the trigger released. Allow manual reload of a partial magazine with the bound Reload action. A soldier can top off before leaving.
- **Outside**, show remaining rounds and finite spares. Auto-reload on empty while ammunition remains. Transfer only missing rounds for partial reloads. At zero, give a dry click and a concise return-to-bunker cue. No field refills, including weapon swaps at wrecks, handoffs or practice target resets.
- **Trial timing.** Compare 1.4 and 1.6 seconds against the existing 1.9. Start at 1.5 s everywhere. Preserve the vulnerable firing gap, audible latch and visible progress. A reload crossing the doorway completes once using the supply available at completion. Boundary crossings never bypass the timer. Use the soldier's interior position, never the camera or muzzle.
- **Other kits.** Give the Kiln finite outdoor fuel with bunker resupply. Keep venting separate from fuel and preserve heat through the doorway. The Spindle stays usable for rebuilding when both shelters are lost. Avoid ammunition gates on repair.

## 2 · Jump when the player presses Jump

Space defaults to a normal grounded jump on flat terrain. Trial C for the existing vault. Both can be rebound independently through Settings → Controls. Preserve forward momentum, block repeated airborne jumps and respect overhead collision. A jump cannot slip through the firing slit. Update the key list, hints and tests together.

## 3 · Three seconds at the rack

Keep the indoor tools on the wall. A valid exchange at a working interior rack costs time alone. Protect the user from all damage for the active exchange and suppress attacks, work and movement away from the rack during the hold. Incoming hits cannot interrupt it. Retain the old kit until completion. Show the timer and a clear protected indicator.

End protection immediately on completion, release, lost eligibility or bunker collapse. The structure remains vulnerable. Reject no-op exchanges. No protection while merely standing near tools, while fighting from a slit, at outdoor lockers or while actually welding. Preserve [collapse and ejection rules](mission.md).

## 4 · An origin for every attacker

On Reed's side, hide the start of the Skirl route behind the split ridge. Let salt dust crest first, then show the runners descending into the fan. At Bell, use a basalt cleft around the blind bend. Give practice shooters a physical firing recess or emergence route. Never reset a visible runner to an exposed start point.

Account for a player flanking the ridge. If an origin is visible, show a physical exit such as a burrow with a breaking crust, a hatch opening or a landing ramp. Otherwise defer entry or choose a concealed route. Simply placing enemies behind the player's back fails a quick turn. Include traversal in wave timing and avoid revealing the whole force with a single spawn effect.

## 5 · Give Ossa Vale a sky

Trial a large pale moon and a smaller crescent above the split peak. Keep them consistent from both shelters. A distant evacuation tug or pair of transports occasionally crosses the intervening cloud layers on a continuous path. Try one pass every 45–90 seconds, varied and quiet. Let haze and distant engine noise sell scale. Start and end beyond sight or behind terrain.

Use slow silhouettes and subdued navigation lights. Keep the coral sail, attack sound and warning captions exclusive to threats. No forced camera movement. Preserve the silhouette of a Husher against the sky and the clarity of radio dialogue.

## Review checklist

| Check | Pass condition |
| --- | --- |
| Sortie | Run three paced fights. Record loaded and spare rounds, reload durations, shots fired and time to depletion or return. After about a minute the player should have had time to engage more than one group and make a retreat decision. Raise reserves if normal play still feels rationed too early. |
| Supply | Fire more than 180 rounds inside. Empty the magazine and release fire. Test manual partial reloads, crossing mid-reload, exhausting all outdoor rounds, returning to either bunker and leaving again. Confirm finite fuel cannot be restored by venting. |
| Movement | Jump standing and sprinting, under a low roof and beside the slit. Verify independent vault, rebinding, saved settings and a correct help overlay. |
| Exchange | Repeatedly hit the soldier before, during and after a valid swap. Check cancellation, repeated presses, rack proximity and exposed repairs. Damage must resume on the first unprotected frame. Test collapse once that system exists. |
| Arrivals | Watch multiple cycles from both slits, outside, along the high road and from behind the ridge. Turn around mid-entry. Confirm continuous approach and no visible materialization, teleport or disappearance. |
| Sky | Watch two passes from different routes in a rendered build. Confirm motion, parallax and readable threats. Check performance against the same view without traffic. |

Extend the existing scripted checks where possible. A headless pass cannot prove the sky, spawn concealment or shooting feel. Keep those on the human review list.
