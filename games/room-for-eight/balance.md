[Room for Eight](README.md) / [How to play](how-to-play.md) / [Performance](performance.md)

# The numbers, and why they are what they are

This page describes the current build. Every value comes from the game's code, most of it from [`RFETuning.h`](Unreal/RoomForEight/Source/RoomForEight/RFETuning.h). Wave contents and attack timings are in the siege and enemy code.

**One person has played the first siege build. Nobody has played this one yet.** It was tuned with the game's automated checks and with whole sieges played by a script. Expect these values to move.

- [What the numbers aim for](#what-the-numbers-aim-for)
- [Difficulty](#difficulty)
- [Waves](#waves)
- [Enemies](#enemies)
- [Weapons](#weapons)
- [Moving around](#moving-around)
- [The siege cannon](#the-siege-cannon)
- [The outpost](#the-outpost)
- [Bunkers, shields and repair](#bunkers-shields-and-repair)
- [Healing](#healing)
- [The squad](#the-squad)
- [Change the numbers yourself](#change-the-numbers-yourself)

## What the numbers aim for

1. **You decide the siege.** The squad buys time and you win it. With nobody at the controls, all ten simulated sieges were lost, five of them with a cannon.
2. **Leaving the bunker is a real choice.** Inside there is healing and endless ammunition. Outside there are better shots, faster repairs, both shields, and a pack that chases you.
3. **Every hit can be seen coming.** Each attack has a warning before it. Each enemy has a weak point that rewards aim over volume.
4. **Losing a bunker is a setback, not the end.** Everyone gets out alive, and the wreck can be raised again.
5. **Pressure comes in waves.** Attacks bunch up, then leave room to repair, heal and move.

## Difficulty

Difficulty changes how many Skirls arrive and how soon each wave after the first begins. Enemy health, damage and speed stay the same, so what you learn on Easy still holds on Hard.

| | Easy | Medium | Hard |
| --- | --- | --- | --- |
| Skirls in each pack, rounded up | 75% | 100% | 125% |
| Wave's first arrival after its horn, waves two to four | 10 s | 6 s | 2.5 s |
| Total enemies | 128 | 152 | 184 |
| Skirls among them | 89 | 113 | 145 |

### How it was tested

A script played whole six-minute sieges. It stands at Reed's slit, peeks, and fires short bursts at the nearest enemy with a slightly unsteady hand. It never repairs, never gives an order, never installs a shield and never goes outside.

| Simulated sieges | Easy | Medium | Hard |
| --- | --- | --- | --- |
| Scripted player at Reed: held | **4 of 4** | **12 of 13** | **4 of 7** |
| The same with a cannon from 2:42, never repaired | **3 of 3** | **6 of 6** | **5 of 5** |
| Enemies broken by that player, no cannon | 51 to 60 | 58 to 75 | 63 to 74 |
| Nobody at the controls: held | 0 of 2 | 0 of 7 | 0 of 1 |

Easy forgives a player who only shoots. Medium nearly always does. Hard is close to a coin toss without repairs, shields or orders, and those are the tools meant to tip it. Every loss with the scripted player came at 6:00 with both bunkers down. With nobody at the controls, sieges ended between 2:07 and 5:28.

The squad now throws grenades and Medium got a little easier for it. If it feels too easy in play, soldier grenades are the first thing to turn down.

Two things to watch in playtests. Unattended sieges vary a lot and do not follow the difficulty setting closely, because losing early depends on which wall the first pack picks. And soldiers rarely die inside a bunker, so losses mostly come from structure rather than casualties.

## Waves

![Skirls clawing at Reed bunker in the last wave](screenshots/bunker-under-attack.jpg)

Counts are for Medium. Reed is the west bunker and Bell the east.

| Wave | Clock | What arrives | What it teaches |
| --- | --- | --- | --- |
| 1 | 0:00 to 1:15 | 27 Skirls in three packs (Reed, Bell, Reed) and 4 Weepers | Shoot from a slit, and keep an eye on the other bunker |
| 2 | 1:15 to 2:40 | 6 Striders, 2 Skiffs, 1 Anchor | Armor. Wait for the opening, then aim |
| 3 | 2:40 to 4:15 | 32 Skirls in three packs, 3 Borers, 4 Spitters, 3 Weepers, 2 Hushers | Choose targets. The Borers cannot wait |
| 4 | 4:15 to 6:00 | 54 Skirls in four packs, 5 Striders, 3 Weepers, 2 Borers, 2 Skiffs, 1 Anchor, 1 Husher | Everything at once |

Wave two has only nine enemies because each is worth far more shots. It is also when you are asked to stand on the high road, so the ground has to be clear enough to try.

### Room to breathe

Time from the last arrival of one wave to the first of the next. Enemies already on the field keep fighting.

| | Easy | Medium | Hard |
| --- | --- | --- | --- |
| After wave one | 26 s | 21 s | 16 s |
| After wave two | 37 s | 37 s | 37 s |
| After wave three | 35 s | 35 s | 35 s |
| Last arrival to 6:00 | 19 s | 21 s | 23 s |

The first pause is long enough to swap to a Patcher, reach the yellow box and install the first shield: three seconds at the rack, four at the box, and the walk. After wave three there is time to raise a wreck, which takes 15 seconds alone.

## Enemies

![Two Striders walking toward Reed, seen through the slit](screenshots/lethari-attack.jpg)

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

A Chorus weak point takes triple damage. A Lethari weak point takes 1.6 times and skips the plates. Once plates are gone the hull still takes only 60%, so aiming stays worthwhile. Plates start to grow back after six seconds without a hit and need about four more to refill. Leave a machine alone and you start over.

### What they do to a bunker

A bunker has 100 structure. The last column is the average from one enemy attacking a wall without a break, if everything lands.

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
| Lethari landing | Up to 30, within 2.6 m | The machine comes down in front of you |

### Hunting rules

| Rule | Value | Why |
| --- | --- | --- |
| Notices you in the open | within 40 m, after 0.7 s in view | A quick dash between covers can go unseen |
| Chasing you at once | at most 6 | Dangerous, but you can still turn and fight. The rest keep the bunkers under pressure |
| Loses you | after 3 s out of sight | Cover and the trench are worth using |
| Chasing a squad soldier | at most 2 | Orders outside are a risk, not a death sentence |
| Skirl speed against your sprint | 7.2 against 6.2 m/s | You cannot outrun a pack forever. A slide at 8 m/s buys a moment |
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
| Mend the cannon, the outpost | 12 and 8 a second |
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

It should make a dent and never clear a wave alone. In simulated sieges where nobody repaired it, it hit 12 to 23 enemies before it went silent. That is about one enemy in nine. Counting only useful seconds means the bar takes a few minutes of real play to fill, because there has to be damage to fix.

## The outpost

![Soldiers in the outpost](screenshots/outpost.jpg)

These rules are a first proposal, made to be judged in play.

| | Value |
| --- | --- |
| Build | 15 s with a Patcher, from the end of wave one |
| Structure | 60, no shield |
| Room | 4 |
| Limit | One at a time, on one of three spots |
| Build again after it falls | 60 s |

At most four enemies go for the cannon or the outpost at once, and each does double its usual damage there. They are bait as well as help: every enemy at the outpost is one less at a bunker.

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
| Structure | 100 |
| Shield | 50 for each level, two levels at most |
| Awards in a siege | Two: one for wave one, one for holding the high road for 20 s |
| Install, recharge | 4 s, then 10 a second |
| Rebuild | 3 s clear of enemies, then 12 s of welding |
| Comes back with | 40 structure, and its shield level empty |
| Welders working together | Two work 1.6 times as fast as one, three 1.9 times |
| You lose when both are down for | 30 s in a row, or at 6:00 |

- **Two awards for two bunkers** means a real choice: one strong bunker or two decent ones.
- **Thirty seconds** is twice what one Patcher needs to raise a wreck, which leaves time to clear the ground first.
- **Forty structure** makes a rebuilt bunker useful and fragile. It is in trouble again right away if nobody stays.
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
| Warnings, answers and jokes | 158 lines in 428 recordings. Nobody repeats one within two minutes |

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

To see what a change does, play a whole siege by script. From `Unreal/RoomForEight`, with `$ue` and `$project` set as in the [installation steps](install.md#2--point-to-your-engine):

```powershell
& "$ue\Binaries\Win64\UnrealEditor-Cmd.exe" $project -game -RFETest -RFEGroup=Night "-RFEOnly=A whole" -RFEHard=1 -RFEHelp -unattended -NullRHI -NoSound -benchmark -fps=30 "-AbsLog=$PWD\Saved\Logs\Siege.log"
```

```powershell
Select-String -Path Saved\Logs\Siege.log -Pattern "RFETEST"
```

`-RFEHard` takes 0 for Easy, 1 for Medium and 2 for Hard. Leave out `-RFEHelp` to see how the squad does alone. Add `-RFEGun` for a cannon at the start of wave three, or `-RFEPost` for an outpost after wave one. Results vary, so run it several times before trusting a change.
