[Ember Current](README.md) / [How to play](how-to-play.md) / [Performance](performance.md)

# The numbers, and why they are what they are

This page describes the current build. Every value comes from [`game.js`](Mac/Ember%20Current.app/Contents/Resources/game/game.js). Distances are in playfield pixels: the playfield is 360 wide and 448 high.

**The difficulty has been checked with a script, not with a group of players.** Expect these values to move once more people fly it.

- [What the numbers aim for](#what-the-numbers-aim-for)
- [Difficulty](#difficulty)
- [Waves](#waves)
- [Enemies](#enemies)
- [The Lockkeeper](#the-lockkeeper)
- [Your ship](#your-ship)
- [Scoring](#scoring)
- [Change the numbers yourself](#change-the-numbers-yourself)

## What the numbers aim for

1. **Standing still loses.** Firing from the middle without moving ends the run in about 20 seconds.
2. **Moving well wins.** A clean run is possible in both modes without a dash or a pulse bomb. They are there to forgive you.
3. **You can learn it.** Formations, scheduled pickups and boss phases never change order.
4. **A hit costs more than hull.** Losing a cannon level and the chain is the real price.

## Difficulty

| | Arcade | Ace |
| --- | --- | --- |
| Speed of enemy shots | 100% | 124% |
| Enemy rate of fire | 100% | 130% |
| Lockkeeper rate of fire | 100% | 123%, except while the beam is active |
| Lockkeeper health | 240 | 315 |
| Points for a kill | 100% | 200% |

The number, health and movement of ordinary enemies stay the same.

### How it was tested

A script flew whole runs using the game's own rules.

| Scripted pilot | Arcade | Ace |
| --- | --- | --- |
| Never moves or fires, 1 run each | Lost at 17.5 s | Lost at 14.8 s |
| Fires from the middle, never moves, 3 runs each | Lost at 20.9 s | Lost at 19.9 s |
| Steers around shots, 3 runs each | **Won 3 of 3**, no hull lost | **Won 3 of 3**, no hull lost |
| Length of the winning runs | 75 s | 79 to 83 s |
| Best score | 94,520 | 177,540 |

The steering script sees the exact position of every shot, so it says that a perfect run exists, not that it is easy.

## Waves

![Gunships and a turret firing during the Floodgate Approach](screenshots/floodgate-approach.jpg)

| Section | Clock | Scouts | Darts | Turrets | Gunships | Scheduled pickups |
| --- | --- | --- | --- | --- | --- | --- |
| Bluewater Trench | 0:00 to 0:21 | 27 | 6 | 1 | 2 | Cannon at 0:03 and 0:11 |
| Cinder Terraces | 0:21 to 0:43 | 19 | 10 | 4 | 7 | Cannon at 0:25, hull at 0:37 |
| Floodgate Approach | 0:43 to 1:04 | 19 | 15 | 2 | 4 | Bomb at 0:47, hull at 0:55, cannon at 0:58 |
| **Total** | | **65** | **31** | **7** | **13** | |

That is 116 enemies and the Lockkeeper. On top of the schedule, every tenth kill drops a cannon upgrade or, once you have the spread cannon, alternates between a bomb and an upgrade.

## Enemies

| Enemy | Hits to destroy | Descent | Points | Fires | Shot speed | Time between shots |
| --- | --- | --- | --- | --- | --- | --- |
| Scout | 1 | 69 px/s | 100 | One aimed shot, weaving lines only | 111 px/s | 5 s |
| Dart | 2 | 94 px/s | 170 | One aimed shot | 128 px/s | 3 s |
| Turret | 5 | 47 px/s | 310 | One aimed shot | 111 px/s | 3 s |
| Gunship | 7 | 46 px/s | 440 | A fan of three | 109 px/s | 2.85 s |

Nothing fires within 76 pixels of you, or from the bottom 82 pixels of the screen. A shot fired from there could not be dodged.

## The Lockkeeper

![The Lockkeeper firing volleys from both sides](screenshots/lockkeeper.jpg)

| Phase | Begins at | Attacks | Pause between attacks |
| --- | --- | --- | --- |
| 1 | Full health | Two aimed volleys of three, then a fan of eleven | 1.1 s |
| 2 | 68% | The same, and a beam every fourth attack | 1.1 s |
| 3 | 33% | The same, with volleys at 158 instead of 132 px/s. The core takes double damage | 0.77 s |

The beam marks its column for 1.13 seconds and fires for 0.42. Each new phase clears the shots on screen, so you never enter one already trapped. A pulse bomb does 25 damage. Overdrive shots do half damage unless they hit the center. Without that, overdrive would skip the fight.

## Your ship

| | Value |
| --- | --- |
| Hull | 3 |
| Speed with the keys | 244 px/s |
| Top speed with the pointer | 490 px/s |
| Time between shots | 0.11 s, or 0.078 s in overdrive |
| Shots at a time | 1, 2, 3, or 5 in overdrive |
| Dash | About 88 px in 0.14 s, safe for 0.3 s, ready again after 2.4 s |
| Safe time after a hit | 2.1 s |
| Safe time after a pulse bomb | 0.55 s |
| Pulse bombs | Start with 2, carry up to 5 |
| Overdrive | 8 s |

## Scoring

| Kills in the chain | 1 to 2 | 3 to 5 | 6 to 8 | 9 to 11 | 12 or more |
| --- | --- | --- | --- | --- | --- |
| Multiplier | ×1 | ×2 | ×3 | ×4 | ×5 |

The multiplier already counts for the kill that raises it. The chain ends 2.7 seconds after the last kill, or when you are hit. A pickup is worth 250 points. The Lockkeeper is worth 5,000 plus 1,000 for each point of hull, with no multiplier.

## Change the numbers yourself

The game is plain JavaScript, so there is nothing to compile. Edit `game.js`, then reload the browser page.

| To change | Look for |
| --- | --- |
| Formations and pickups | `waves` and `drops` |
| Enemy health, speed, size and points | `enemyData` |
| When the Lockkeeper arrives | `bossTime` |
| Lockkeeper attacks | `bossStep` |
| Your cannon | `fire` |

To try the change in the Mac app, [sign it again](Mac/README.md#rebuild-the-app).
