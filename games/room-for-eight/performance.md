[Room for Eight](README.md) / [Install](install.md) / [The numbers](balance.md)

# How the game stays smooth

The target is **60 frames a second at 1080p in the worst moment of the siege**: the last wave on Hard with a full squad. That leaves 16.7 milliseconds for each frame.

## Measured frame times

Core i9-13900HX, 32 GB of memory, GeForce RTX 4060 Laptop, development build. Each view ran for 45 seconds with up to 22 enemies and 22 people alive. A working cannon, an outpost and grenades are part of the scene.

| Last wave, seen from | 1080p average | 1080p 99th percentile | 1080p worst | 1440p average | 1440p 99th percentile | 1440p worst |
| --- | --- | --- | --- | --- | --- | --- |
| Reed's slit | 9.1 ms (110 fps) | 14.4 ms | 34.8 ms | 10.4 ms (97 fps) | 15.9 ms | 77.2 ms |
| The high road | 9.0 ms (111 fps) | 15.2 ms | 38.0 ms | 8.8 ms (114 fps) | 13.6 ms | 34.3 ms |
| Open ground by Bell | 8.9 ms (113 fps) | 14.4 ms | 84.8 ms | 9.5 ms (105 fps) | 15.1 ms | 73.0 ms |

Averages and 99th percentiles meet the target at both sizes. Single hitches of 34 to 85 milliseconds still happen and are next on the list. 1440p costs only a little more because Unreal draws fewer pixels than the window holds and rebuilds the rest.

The 99th percentile is the time that 99 of every 100 frames beat. The worst frame is the longest single hitch in 45 seconds. Results vary between runs, by about a tenth in our own repeats, and by more if other programs are busy. No other graphics card has been tested.

## Why it feels responsive

**No waiting on the game's rules.** Weapons, movement and reloads run on time, not on frames. The [automated checks](Unreal/RoomForEight/README.md#checks) play the game at a fixed frame rate and measure the results: a reload takes 1.50 seconds, a kit swap 3.02, and the high road 5.93. Earlier in this iteration the same checks also passed at 30 and 144 frames a second.

**Aim is never smoothed.** Mouse smoothing and motion blur are off. Aiming cancels a sprint within a frame.

**Music never drifts.** Seven loops start on one shared audio clock and stay in step. They fade in and out instead of stopping and starting.

## What keeps the cost down

| Area | What the game does |
| --- | --- |
| Enemies | All 67 that a siege can need at once are created before it starts. Fallen ones go back to be reused, so a new pack does not cause a hitch |
| Finding the way | Everyone shares one map of 15,000 squares, built in about 70 milliseconds at the start. The route to you is worked out at most three times a second and shared by every chaser |
| Seeing | Each enemy looks for people five times a second instead of every frame. Soldiers only check the line of sight to their four nearest targets |
| Smoke, fire and sparks | A fixed set of 360 soft and 150 solid pieces, reused oldest first. They cast no shadows |
| Flashes | Six lights shared by every muzzle flash and explosion |
| Marks on walls and ground | The newest 72 stay |
| Large scenery | Uses Nanite, which draws only the detail you can see |

## Graphics settings behind the picture

The game uses Lumen for bounced light and reflections, virtual shadow maps, volumetric fog and temporal upscaling. A few settings sit below Unreal's top preset, where the difference is hard to see. Together they saved about 2 milliseconds a frame at the slit:

```ini
r.TSR.History.ScreenPercentage=100
r.Lumen.ScreenProbeGather.DownsampleFactor=32
r.Lumen.Reflections.MaxRoughnessToTrace=0.3
r.VolumetricFog.GridPixelSize=16
r.VolumetricFog.GridSizeZ=64
```

They are in [`Config/DefaultEngine.ini`](Unreal/RoomForEight/Config/DefaultEngine.ini).

## If your frame rate is low

1. Close the Unreal Editor and other heavy programs.
2. Start the game in a smaller window, for example with `-ResX=1600 -ResY=900`.
3. Lower Unreal's overall quality by adding this to the end of the start command. The scale goes from 0, the lowest, to 4.

```
-ExecCmds="Scalability 1"
```

On the previous build this took the heaviest view from 11.5 to 7.2 milliseconds a frame at 1080p. Shadows, reflections and distant detail get simpler.

## Measure your own machine

From `Unreal/RoomForEight`, with `$ue` and `$project` set as in the [installation steps](install.md#2--point-to-your-engine). It takes about three minutes. Leave the computer alone while it runs.

```powershell
& "$ue\Binaries\Win64\UnrealEditor-Cmd.exe" $project -game -RFETest -RFEGroup=SiegeFrames -unattended -RenderOffscreen -NoSound -windowed -ResX=1920 -ResY=1080 -ForceRes "-AbsLog=$PWD\Saved\Logs\Frames.log"
```

```powershell
Select-String -Path Saved\Logs\Frames.log -Pattern "RFETEST"
```
