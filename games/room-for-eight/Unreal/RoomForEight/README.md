[Room for Eight](../../README.md) / [Production plan](../../production.md)

# Firing lane graybox

Step 1 of the first playable: one map, two bunkers, movement and three kits. Everything is engine primitives and synthesised placeholder sound. Squad AI, healing, radio, waves, shields, rebuilding and artillery are not in this build.

## Play it

Needs Unreal Engine 5.9 and the Visual Studio C++ game tools. In PowerShell, from this folder:

```powershell
$ue = "$HOME\Epic Games\UE_5.9\Engine"
$project = "$PWD\RoomForEight.uproject"
& "$ue\Build\BatchFiles\Build.bat" RoomForEightEditor Win64 Development "-Project=$project" -WaitMutex
& "$ue\Binaries\Win64\UnrealEditor.exe" $project -game -windowed -ResX=1920 -ResY=1080
```

Leave off everything after `$project` on the last line to open the editor, then press Play. Esc stops play in the editor, so use the standalone window to try the pause screen.

| Input | Action |
| --- | --- |
| W A S D, Shift | Move, sprint |
| Ctrl | Crouch, or slide from a sprint |
| Space | Vault a wall between 45 and 135 cm |
| V | Hold to peek up into the slit |
| Left mouse | Fire, flame or weld |
| Right mouse | Aim the Tine, vent the Kiln, or brace a plate with the Spindle |
| R | Reload or cool |
| E | Hold for three seconds at a rack to swap kit. Tap the practice fire switch |
| Esc, F1 | Pause and settings, hide the key list |

The clock at the top starts when you leave a bunker and stops at the other one.

## What to look at in the code

| File | Holds |
| --- | --- |
| `RFETuning.h` | Every balance number. Also editable under Project Settings > Game > Room for Eight |
| `RFESoldier` | Movement, eyes, hit volumes, recoil, input |
| `RFEKit` | Tine, Kiln and Spindle, and the view model |
| `RFELane` | The map, kit racks, breaches |
| `RFETargets` | Practice Skirls, practice shooters and their spikes |
| `RFESelfTest` | Scripted checks and the screenshot tour |

`Tools/make_content.py` regenerates the materials and sounds. It leaves an existing map alone.

## Checks

These press real keys in the running game and quit when done. Look for `RFETEST` lines in the log.

```powershell
& "$ue\Binaries\Win64\UnrealEditor-Cmd.exe" $project -game -RFETest -unattended -NullRHI -NoSound -benchmark -fps=60 "-AbsLog=$PWD\Saved\Logs\Test.log"
Select-String -Path Saved\Logs\Test.log -Pattern "RFETEST"
```

`-RFEGroup=Movement`, `Combat` or `Tools` runs one part. `Tools/play_in_editor_check.py` runs the same checks inside Play In Editor. `-RFEShots` with a renderer saves pictures to `Saved/Shots`.

## Placeholder rules to replace later

- Practice Skirls follow fixed routes and do no damage. Practice shooters only fire along a clear line of sight.
- Going down returns you to Reed at full health after 2.5 seconds. Teammate takeover replaces this.
- Health does not recover, because bunker healing belongs to step 2.
- The breach beside each slit stands in for structure damage, so the Spindle has real work to do.
