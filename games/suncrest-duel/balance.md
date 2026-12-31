[Suncrest Duel](README.md) / [How to play](how-to-play.md) / [Performance](performance.md)

# The numbers, and why they are what they are

This page describes the current build. Every value comes from [`duel.js`](Mac/Suncrest%20Duel.app/Contents/Resources/game/duel.js). Distances are in stage pixels: the stage is 480 wide, and fighters start 144 apart.

**The computer opponent has been checked with scripts, not with a group of players.** Expect these values to move once more people play.

- [What the numbers aim for](#what-the-numbers-aim-for)
- [Moves](#moves)
- [Getting hit](#getting-hit)
- [Moving around](#moving-around)
- [Rounds](#rounds)
- [The computer opponent](#the-computer-opponent)
- [Change the numbers yourself](#change-the-numbers-yourself)

## What the numbers aim for

1. **Every move has an answer.** Nothing is safe against everything.
2. **Reach costs time.** The punch is quick and short. The kick is long and slow.
3. **Mistakes hurt, once.** A miss leaves you open, but no single hit takes even a fifth of your health.
4. **The sides are equal.** Ren and Kai use the same table.

## Moves

A fighter has 100 health.

| Move | Damage | Clean hits to win a round | Reach | Can hit from | Until | Over after | Guard stops it |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Punch | 10 | 10 | 54 | 0.085 s | 0.18 s | 0.34 s | Yes |
| Kick | 18 | **6** | **74** | 0.19 s | 0.32 s | 0.59 s | Yes |
| Sweep | 14 | 8 | 68 | 0.18 s | 0.31 s | 0.65 s | **No** |
| Flying kick | 16 | 7 | 71 | 0.09 s | 0.32 s | 0.45 s | Yes |

Each attack can land once. The sweep strikes 9 pixels above the ground, so anyone higher than that is safe.

## Getting hit

| | Clean hit | Guarded |
| --- | --- | --- |
| Damage | Full | None |
| Cannot act for | 0.23 s, or 0.42 s after a sweep | 0.15 s |
| Pushed back at | 165 px/s for a punch, 275 for the rest, fading quickly | 95 px/s, fading quickly |
| The picture holds for | 0.074 s | 0.035 s |

The short hold makes contact easy to see. It stops both fighters equally, so it helps neither.

## Moving around

| | Value |
| --- | --- |
| Walk | 112 px/s, in both directions |
| Jump | About 58 px high, 0.85 s in the air |
| Closest two fighters can stand | 30 px |

You can steer in the air. You cannot walk while attacking on the ground, guarding or stunned.

## Rounds

| | Value |
| --- | --- |
| Length | 60 s |
| Rounds to win | 2 |
| Countdown | 1.35 s |
| Time runs out | More health wins. Equal health is a draw and nobody scores |

Health refills for each round.

## The computer opponent

Kai makes a new choice every 0.21 to 0.45 seconds, with some chance in each. That delay is what gives you openings.

| Situation | What Kai does |
| --- | --- |
| Further than 65 px | Walks in. Beyond 90 px, jumps about one time in ten |
| You attack within 84 px | Guards 46% of the time |
| Within 72 px, not guarding | Attacks most of the time. Punches need you within 52 px, otherwise it kicks |
| The highest 13% of its rolls while attacking | Sweeps, if it was going to kick |

There is one difficulty.

### How it was tested

Scripts played Ren for 100 whole matches each, using the game's own rules.

| Scripted Ren | Matches won | Average match |
| --- | --- | --- |
| Does nothing | 0 of 100 | 20 s |
| Only guards | 0 of 100 | 84 s |
| Walks in and only punches | 0 of 100 | 24 s |
| Walks in and only kicks | **96 of 100** | 23 s |
| Walks in and only sweeps | **99 of 100** | 24 s |
| Only flying kicks | **100 of 100** | 20 s |

Two things stand out. Guarding alone loses because Kai sweeps. And one good move, repeated with perfect timing, is enough to beat Kai. A person will find it harder than a script, but an experienced player will want a stronger opponent. Until then, that is the second player.

## Change the numbers yourself

The game is plain JavaScript, so there is nothing to compile. Edit `duel.js`, then reload the browser page.

| To change | Look for |
| --- | --- |
| Damage, reach and timing | `moves` |
| Stun, push and what a guard stops | `impact` |
| Walking and jumping | `motion` |
| How Kai thinks | `command` |
| Round length | `remaining` in `resetRound` and `home` |

To try the change in the Mac app, [sign it again](Mac/README.md#rebuild-the-app).
