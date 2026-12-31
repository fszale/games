[Ember Current](README.md) / [Install](install.md) / [The numbers](balance.md)

# How the game stays smooth

The target is **60 frames a second**, which leaves 16.7 milliseconds for each frame.

## Measured frame times

Apple M5 with 24 GB of memory, headless Google Chrome, a 1120 × 835 window at double resolution. Ace mode for 25 seconds from 0:43, through the Floodgate Approach and into the Lockkeeper, firing constantly.

| | Average | 99th percentile | Worst |
| --- | --- | --- | --- |
| Time between frames | 16.7 ms (60 fps) | 16.8 ms | 16.8 ms |
| Game rules and drawing calls in each frame | 0.7 ms | 1.9 ms | 3.7 ms |

No frame was missed in 1,501. The second row is the time spent in the game's own script. It leaves out the browser's work to put the picture on screen.

The 99th percentile is the time that 99 of every 100 frames beat. The Mac app uses the system's WebKit engine instead of Chrome. It launches and runs, but its frame times have not been measured. No other computer has been tested.

## Why it feels responsive

**The rules run on their own clock.** Movement, shots and hits advance in steps of 1/120 of a second whatever the display does, so the game plays at the same speed on a fast or slow screen.

**A long stall does not become a hit.** A frame counts for at most 0.05 seconds, so the game slows down instead of jumping ahead.

**Losing focus pauses the run.** So does hiding the window.

**Music is scheduled ahead.** Notes are placed on the audio clock about a tenth of a second early, so a slow frame does not disturb the beat.

## What keeps the cost down

| Area | What the game does |
| --- | --- |
| Resolution | The playfield is 360 × 448 pixels and is scaled up by the browser |
| Canyon | Drawn once at the start, then scrolled |
| Glows | Three small images made once and reused, instead of live blurs |
| Sound | A small bank of samples is synthesized once. Notes replay it at different speeds |
| Explosions | A limit on how often the same sound can start |
| Instruments | The panels around the playfield refresh about 15 times a second |

## If your frame rate is low

1. Make the window smaller, or leave full screen.
2. Close other heavy programs.
3. In a browser, check that hardware acceleration is on.
