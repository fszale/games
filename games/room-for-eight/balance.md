[Room for Eight](README.md) / [How to play](how-to-play.md) / [Performance](performance.md)

# The numbers, and why they are what they are

This page describes the current build. Every value comes from the game's code, most of it from [`RFETuning.h`](Unreal/RoomForEight/Source/RoomForEight/RFETuning.h). Wave contents and attack timings are in the siege and enemy code.

**One person has played the earlier builds. Nobody has played this one yet.** It was tuned with the game's automated checks and with whole levels played by a script. Expect these values to move.

- [What the numbers aim for](#what-the-numbers-aim-for)
- [Difficulty](#difficulty)
- [The level](#the-level)
- [Enemies](#enemies)
- [Weapons](#weapons)
- [Moving around](#moving-around)
- [The siege cannon](#the-siege-cannon)
- [Outposts and the machine gun](#outposts-and-the-machine-gun)
- [Missile turrets](#missile-turrets)
- [Upgrades](#upgrades)
- [Weather, darkness and flares](#weather-darkness-and-flares)
- [Bunkers, shields and repair](#bunkers-shields-and-repair)
- [Healing](#healing)
- [The squad](#the-squad)
- [Change the numbers yourself](#change-the-numbers-yourself)

## What the numbers aim for

1. **You decide the siege.** The squad buys time and you win it. With nobody at the controls, every simulated level was lost within four minutes.
2. **Leaving the bunker is a real choice.** Inside there is healing and endless ammunition. Outside there are better shots, faster repairs, both shields, and a pack that chases you.
3. **Every hit can be seen coming.** Each attack has a warning before it. Each enemy has a weak point that rewards aim over volume.
4. **Losing a bunker is a setback, not the end.** Everyone gets out alive, and the wreck can be raised again.
5. **Pressure comes in waves.** Attacks bunch up, then leave room to repair, heal and move. The next push is bigger.
6. **Every gain has a price.** A turret brings flyers, an outpost draws fire, and long bursts leave the machine gun empty.

## Difficulty

Difficulty changes how many Skirls arrive, how long the pauses are, and the boss. All other enemies keep their health, damage and speed, so what you learn on Easy still holds on Hard.

| | Easy | Medium | Hard |
| --- | --- | --- | --- |
| Skirls in each pack, rounded up | 75% | 100% | 125% |
| Pause between parts | 30 s | 22 s | 15 s |
| The Glut's health | 5,250 | 6,020 | 7,350 |
| Skirls it calls at each quarter | 70% | 75% | 100% |
| New groups during the boss fight | every 26 s | every 23 s | every 16 s |
| Skirls before the boss, without surprises | 138 | 176 | 228 |

### How it was tested

A script played whole levels. It stands at Reed's slit, peeks, and fires short bursts at the nearest enemy with a slightly unsteady hand. It never repairs, never gives an order, never spends an upgrade and never goes outside. A real player has all of those left.

| Simulated levels on this build | Easy | Medium | Hard |
| --- | --- | --- | --- |
| Scripted player at Reed: held | **3 of 3** | **6 of 6** | **5 of 10** |
| The same with four turrets that nobody welds | | **1 of 2** | |
| Clock at the end | 11:05 to 13:51 | 10:56 to 15:10 | 9:45 to 13:04 |
| Nobody at the controls: held | 0 of 1 | 0 of 1 | |

Easy forgives a player who only shoots. Medium nearly does. Hard is a coin toss until you repair, install shields and give orders. The boss was made lighter on Medium after an earlier set held only 5 of 9.

With nobody at the controls, all five levels were lost, between 2:16 and 3:55. Three of those ran on a slightly earlier version of the boss, which nobody got to see. Nearly every other loss came in the boss fight with both bunkers worn down, which is what repairs, shields and training are there to prevent. The squad rarely loses people inside a bunker, so losses come from structure rather than casualties.

These are small samples and luck matters, so treat them as a direction and not as odds.

## The level

![Rain and Skirls in front of Reed](screenshots/storm.jpg)

Counts are for Medium. Reed is the west bunker and Bell the east. Times are for a level without surprises.

| Part | First arrivals | What comes | Reward |
| --- | --- | --- | --- |
| The Chorus | 0:04 | 27 Skirls, 4 Weepers | One upgrade |
| Lethari | 1:20 | 6 Striders, 2 Skiffs, 1 Anchor, 2 air groups | One upgrade for holding the high road for 20 s |
| The swarm | 2:34 | 32 Skirls, 2 Borers, 4 Spitters, 3 Weepers, 2 Hushers | One upgrade |
| *The storm* | *surprise* | 22 Skirls, 3 Weepers, 4 Slivers | One upgrade if the mast stands for 70 s |
| The dropship | 3:57 | 27 Skirls, 2 Striders, 1 Borer, 3 Weepers, 2 air groups | Two upgrades, two soldiers and a refill if it leaves whole after 45 s |
| Air assault | 4:57 | 6 air groups, 13 Skirls, 2 Skiffs, 1 Husher | One upgrade |
| *The second nest* | *surprise* | The nest, a Skirl every 1.5 s from it, 4 Weepers | One upgrade |
| Both at once | 6:09 | 39 Skirls, 5 Striders, 2 Borers, 1 Anchor, 3 Weepers, 2 Skiffs, 2 air groups | One upgrade |
| The dark | 7:35 | 38 Skirls, 12 Slivers, 2 Borers, 2 Spitters, 1 Husher, 1 air group | |
| The Glut | 9:11 | The boss, and small groups until it falls | You win |

### Why no two levels are the same length

A level ends when the boss falls, not when a clock runs out. One level in three has no surprise, two in five have one, and the rest have both. Each adds between one and a half and two minutes. In simulated Medium levels that ran to the end, the clock stopped between 10:56 and 15:10, and one earlier run reached 16:14. A player who works on the boss's sac ends it sooner.

### Tension and relief

Every part ends in a pause, counted from its last arrival. The pause is 8 seconds longer before the dropship and 6 seconds longer before the boss. Kill the second nest early and the time you saved is cut from the wait. Enemies already on the field keep fighting.

The first pause is long enough to swap to a Patcher, reach the yellow box and install the first shield: three seconds at the rack, four at the box, and the walk.

## Enemies

![A Lethari attack seen through the slit](screenshots/lethari-attack.jpg)

### How tough they are

Shots are Rattler rounds, body against weak point.

| Enemy | Health | Plates | Speed | Shots, body | Shots, weak point | Weak point |
| --- | --- | --- | --- | --- | --- | --- |
| Skirl | 90 | | 7.2 m/s | 4 | **2** | Sail |
| Weeper | 130 | | 5.6 m/s | 6 | **2** | Green sac |
| Spitter | 130 | | Rooted | 6 | **2** | Sail |
| Borer | 460 | | 2.7 m/s | 20 | **7** | Pale hinge |
| Husher | 320 | | 3 m/s circling | 14 | **5** | Sail |
| Strider | 170 | 220 | 3.8 m/s | 22 | **5** | Pilot, when open |
| Anchor | 300 | 420 | 2.4 m/s | 39 | **8** | Pilot, when open |
| Skiff | 160 | 160 | 6.2 m/s circling | 19 | **5** | Engine rings, always |
| Shrike | 95 | | 11 m/s circling, 19 diving | 4 | **2** | Belly |
| Sliver | 170 | | 3.3 m/s creeping, 8.6 rushing | 8 | **3** | Head |
| Second nest | 1,500 | | Rooted | 63 | **21** | Opening at the top |
| The Glut, Medium | 6,020 | | 1.7 m/s | 251 | **84** | Glowing sac |

A Chorus weak point takes triple damage. A Lethari weak point takes 1.6 times and skips the plates. Once plates are gone the hull still takes only 60%, so aiming stays worthwhile. Plates start to grow back after six seconds without a hit and need about four more to refill. Leave a machine alone and you start over.

### What they do to a bunker

A bunker has 130 structure. The last column is the average from one enemy attacking a wall without a break, if everything lands.

| Enemy | Attack on a wall | Every | Structure per second |
| --- | --- | --- | --- |
| Skirl | 1 | 2 s | 0.5 |
| Skiff | 2 | about 4.5 s | 0.4 |
| Spitter | 3 | about 4.5 s | 0.7 |
| Husher | 4 needles of 1 | about 5 s | 0.8 |
| Weeper | 3 | about 3.3 s | 0.9 |
| Anchor | 10 | 6 s | 1.7 |
| **Borer** | 8 | 4 s | **2.0** |
| Strider | 5 bolts of 2 | about 3.4 s | 2.9 |
| Sliver | 3 | 1.6 s | 1.9 |
| Shrike | 2 drops of 3 | each dive | |
| The Glut | Stamp of 12, or up to 8 globs of 3 | every 5 to 7 s | |

One Skirl is a nuisance and ten are an emergency: 5 a second, the same as you can repair from inside. The Borer is the one enemy your squad's welder cannot keep up with, 2.0 against 1.75 a second. That gap is there to make you act.

Each enemy at a wall takes a place there. The 24 places are shared between the two bunkers, and late arrivals circle behind until one is free. That caps how fast a big pack can tear a bunker down.

### What they do to you

You have 100 health.

| Attack | Damage | The warning you get |
| --- | --- | --- |
| Skirl leap | 14 | Rears up with its sail open for 0.45 s, then goes where it aimed |
| Weeper squirt | 14 a glob, up to 3 | The sac swells for 0.65 s |
| Spitter lob | 22, then 7 a second in the pool for 4 s | The sail opens for 1 s, then 1 to 2 s of flight |
| Husher needles | 7 each, 4 in a burst | Lights up and calls for about 1 s |
| Strider bolts | 8 each, 5 in a burst | Plates open, barrels charge for 0.75 s |
| Skiff beam | 9 every quarter second | A thin line shows the aim for 0.9 s |
| Anchor shell | Up to 45, within 3.2 m | Charges for 1.6 s, then 0.9 to 1.8 s of flight |
| Shrike acid | 14 a drop, 2 in a dive | It screams, then dives |
| Sliver claw | 24 | None in the dark. A shriek when it starts to rush |
| Glut spray | 14 a glob, up to 8 | It rears back and retches for about 1 s |
| Glut stamp | Up to 40, within 4.8 m | The leg goes up for 1.2 s |
| Lethari landing | Up to 30, within 2.6 m | The machine comes down in front of you |

### Hunting rules

| Rule | Value | Why |
| --- | --- | --- |
| Notices you in the open | within 40 m, after 0.7 s in view | A quick dash between covers can go unseen |
| Chasing you at once | at most 6 | Dangerous, but you can still turn and fight. The rest keep the bunkers under pressure |
| Loses you | after 3 s out of sight | Cover and the trench are worth using |
| Chasing a squad soldier | at most 2 | Orders outside are a risk, not a death sentence |
| Skirl speed against your sprint | 7.2 against 6.2 m/s | You cannot outrun a pack forever. A slide at 8 m/s buys a moment |
| Chorus in heavy rain | up to 12% faster | The weather is on their side |
| Entering a bunker | never | Safety is always one door away |

## Weapons

| Rattler rifle | |
| --- | --- |
| Damage | 24, or 72 on a Chorus weak point |
| Rate of fire | About 10.5 rounds a second |
| Magazine and spare | 30 and 150 |
| Reload | 1.5 s |
| Spread | 1.5° from the hip, 0.05° aimed, growing to at most 1.2° more while firing |

A full load is 180 rounds, meant for **about a minute of careful fighting outside**. Holding the trigger empties it in 23 seconds. Short bursts at weak points stretch it, since a Skirl needs only two hits.

| Scorcher flamethrower | |
| --- | --- |
| Damage | 130 a second, then 14 a second for 3 s after |
| Reach | 7.5 m, in a cone 26° wide |
| Overheats | After 4.5 s of steady fire |
| Cools by itself | From 0.25 s after you let go. A one-second burst is clear in under a second |
| Locked after an overheat | About 2 s, or 1 s with venting |
| Fuel outside | 24 s |
| Against Hushers | 170% |
| Against Lethari | 60% |

It breaks a Skirl in 0.7 seconds and hits everything in the cone. Short reach and heat are the price.

| Patcher rig | |
| --- | --- |
| Repair | 5 a second from inside, 10 from outside |
| Seal a split corner | 10% a second |
| Brace | 0.8 s to place, holds for 10 s |
| Patch a soldier | 40 health a second, within 2.6 m |
| Mend the cannon, an outpost, a turret | 12, 8 and 10 a second |
| Mend the dropship, the mast | 12 and 14 a second |
| While welding | Slowed to 1.3 m/s and unarmed |

| Grenades | |
| --- | --- |
| Carried | 2 with the Rattler, 6 with the Scorcher |
| Damage | 150 at the center, within 4.3 m |
| Fuse | 1.7 s |
| Refill in a working bunker | One every 12 s |
| Thrown by a soldier | Half the damage, at most one every 14 s each |

Swapping kits takes three seconds and hits do no harm during it, so changing roles in a crisis is safe. You still lose three seconds.

## The siege cannon

![The siege cannon beside Reed](screenshots/cannon.jpg)

| | Value |
| --- | --- |
| Work needed | 45 s of useful Patcher work by you |
| Earliest arrival | 2:40, the start of wave three |
| Fires | Every 12 s at the thickest crowd on the ground |
| Damage | 420, within 6.2 m |
| Most enemies in one shell | 45% of those on the field, at least 3 and never more than 8 |
| Wear | 5 of its 100 health each shot |

It should make a dent and never clear a wave alone. In simulated sieges of the build before this one, with nobody repairing it, it hit 12 to 23 enemies before it went silent. Counting only useful seconds means the bar takes a few minutes of real play to fill, because there has to be damage to fix.

## Outposts and the machine gun

![Soldiers in the outpost](screenshots/outpost.jpg)

| | Value |
| --- | --- |
| Build | 15 s with a Patcher, from the end of wave one |
| Structure | 60, no shield |
| Room | 4 |
| Limit | Two at once, on three spots |
| Build again after it falls | 60 s |
| Enemies that stop for one | At most 6 at a time, for about 10 s each |

An outpost is a forward base and not a third bunker. It takes some of the fire so the bunker behind can shoot. The enemy is not fooled for long, and most of it never stops. Everything that does stop hits an outpost, a turret or the cannon for double its usual damage.

![Behind the machine gun](screenshots/machine-gun.jpg)

| Machine gun | |
| --- | --- |
| Damage | 26 a round, about 14 rounds a second |
| Belt | 100 rounds, 7 s of fire |
| Starts to refill | 0.2 s after you let go |
| Refill from 75, 50 and 25 rounds | 0.4, 1.0 and 2.1 s |
| Run dry | 0.6 s pause, then 2.6 s before it fires again |

The refill speeds up as the belt fills, from 6 to 70 rounds a second. Someone who fires in bursts nearly always has a full belt. Someone who holds the trigger waits more than three seconds with the enemy at the wall.

## Missile turrets

![A missile turret](screenshots/turret.jpg)

| | Value |
| --- | --- |
| Build | 12 s with a Patcher, on four plots, two at each bunker |
| Structure | 70 |
| Fires | One missile every 2.8 s, only at flyers, up to 56 m away |
| Missile damage | 120 |
| Build again after it falls | 45 s |

| Turrets standing | 0 | 1 | 2 | 3 | 4 |
| --- | --- | --- | --- | --- | --- |
| Shrikes in each air group | 1 | 3 | 4 | 6 | 7 |
| Extra Skiff with every second group | | | | yes | yes |

The air attack answers what you build, so turrets are a choice and never a free win. None leaves a thin attack that rifles can handle. Four bring the full assault, and they have to be kept welded. The size is decided when a group arrives, so a turret lost in time also shrinks the next one.

## Upgrades

| Spend one on | Each level gives | Levels |
| --- | --- | --- |
| Shield at Reed or Bell | 50 shield | 2 each |
| Armor training | 18% less damage | 2 |
| Welding training | 30% faster | 2 |
| Aim training | 20% better | 2 |

A level offers seven upgrades, or nine with both surprises, for ten places to spend them. You cannot have everything.

## Weather, darkness and flares

| | Value |
| --- | --- |
| Rain | Light in some parts, dense in the swarm, the storm, both at once and the boss |
| Fog | Cuts how far the squad sees by up to 40% |
| Slivers in the dark | Unseen by the squad beyond 13 m, unless lit, hurt, burning or rushing |
| A flare | Lights 34 m around it for 17 s |
| Next flare | 25 s after yours. The squad fires its own every 30 to 45 s when it is dark |

## Moving around

| | Value |
| --- | --- |
| Walk, sprint, aimed, crouched | 4.3, 6.2, 2.6 and 2.3 m/s |
| Slide | Starts at 8 m/s and covers about 5.5 m |
| Jump, vault | 62 cm high, walls from 45 to 135 cm |
| High road between the bunkers | 5.9 s, in full view |
| Covered trench between the bunkers | 9.9 s, hidden from the salt |

The two routes are the same decision every time: four seconds saved, or nobody shooting at you.

The slits work the same way. The sill hides you completely until you peek, and then you can be hit by anything you can see.

## Bunkers, shields and repair

![A fallen bunker with its repair box lit](screenshots/rebuild.jpg)

| | Value |
| --- | --- |
| Structure | 130 |
| Shield | 50 for each level, two levels at each bunker |
| Scars | 8 off the top structure after 20 s below a third, or after a fall. At most four in a level |
| Install, recharge | 4 s, then 10 a second |
| Rebuild | 3 s clear of enemies, then 12 s of welding |
| Comes back with | 50 structure, and its shield level empty |
| Welders working together | Two work 1.6 times as fast as one, three 1.9 times |
| You lose when both are down for | 30 s in a row |

- **Scars** reward looking after both bunkers early. The damage from a careless minute is still there for the boss.
- **Thirty seconds** is twice what one Patcher needs to raise a wreck, which leaves time to clear the ground first.
- **Fifty structure** makes a rebuilt bunker useful and fragile. It is in trouble again right away if nobody stays.
- **Extra welders help less each time**, so three soldiers on one wall is rarely the best use of three soldiers.

## Healing

Health returns only inside a working bunker, starting two seconds after you step in. Leaving resets the wait. Being hit does not.

| From | To | Time | Rate |
| --- | --- | --- | --- |
| Nearly dead | 25 | about 8 s | 3 a second |
| 25 | 50 | 6 s | Rising from 3 to 5.5 |
| 50 | 75 | 4 s | Rising from 5.5 to 8 |
| 75 | 100 | 3 s | 8 a second |

From 25 health to full takes 14.9 seconds in all. A scratch costs almost nothing and a near miss keeps you out of the fight for a quarter of a minute. The two-second wait stops anyone from hopping through the door to heal between shots.

## The squad

![Soldiers at their slits inside Reed](screenshots/inside.jpg)

| | Value |
| --- | --- |
| At the start | 4 in each bunker, counting you |
| Reinforcements | One every 30 s, up to 22 people |
| Room in a bunker | 8. Others guard outside |
| Rifle damage | 8 a hit, a third of yours |
| Chance to hit | 62% within 6 m, falling to 20% at 60 m |
| Firing | Bursts of 4 with a pause of 0.9 to 1.8 s |
| Repair | 35% of your speed |
| What they say | 304 lines in 609 recordings |
| Talk between them | Every 8 to 15 s in a fight, every 3 to 6 s in a pause |

Up close a rifle soldier does roughly 14 damage a second. Your own rifle does about 165 with reloads, before counting weak points. Seven soldiers hold a wall for a while. You break the attack.

The barracks send a welder whenever fewer than two are alive, so basic repairs never stop. A new soldier takes about eight seconds to run to Reed and find a slit.

## Change the numbers yourself

Open the project in the editor and go to **Project Settings → Game → Room for Eight**. Every value from `RFETuning.h` is there. You can also put values in `Config/DefaultGame.ini`:

```ini
[/Script/RoomForEight.RFETuning]
SkirlHealth=70
BarracksTime=20
```

Wave contents and timing are in `ARFESiege::Plan` in [`RFESiege.cpp`](Unreal/RoomForEight/Source/RoomForEight/RFESiege.cpp).

To see what a change does, play a whole level by script. It takes a few minutes. From `Unreal/RoomForEight`, with `$ue` and `$project` set as in the [installation steps](install.md#2--point-to-your-engine):

```powershell
& "$ue\Binaries\Win64\UnrealEditor-Cmd.exe" $project -game -RFETest -RFEGroup=Night "-RFEOnly=A whole" -RFEHard=1 -RFEHelp -unattended -NullRHI -NoSound -benchmark -fps=30 "-AbsLog=$PWD\Saved\Logs\Siege.log"
```

```powershell
Select-String -Path Saved\Logs\Siege.log -Pattern "RFETEST"
```

`-RFEHard` takes 0 for Easy, 1 for Medium and 2 for Hard. Leave out `-RFEHelp` to see how the squad does alone. Add `-RFEGun` for a cannon, `-RFEPost` for an outpost, or `-RFETurrets=4` for turrets. `-RFESurprise=` picks the surprises: 0 none, 1 the storm, 2 the second nest, 3 both. Results vary, so run it several times before trusting a change.
