[Room for Eight](README.md) / [How to play](how-to-play.md)

# Install and run Room for Eight

There is no ready-made download yet, so you build the game from source. After Unreal Engine is installed it takes four steps.

## What you need

| | Requirement |
| --- | --- |
| System | 64-bit Windows with a DirectX 12 graphics card that supports Shader Model 6 |
| Engine | [Unreal Engine 5.9](https://www.unrealengine.com/download), installed through the Epic Games Launcher |
| Compiler | [Visual Studio](https://visualstudio.microsoft.com/downloads/) 2022 version 17.14 or Visual Studio 2026, with the **Game development with C++** workload. The free Community edition works |
| Windows SDK | 10.0.22621 or newer. The Visual Studio installer offers it |
| Disk | About 3 GB for the game once built, plus the engine and Visual Studio |
| Optional | [Git](https://git-scm.com/downloads), for easy updates |

The game has been tested on one machine: Core i9-13900HX, 32 GB of memory and a GeForce RTX 4060 Laptop, where it runs [above 60 frames a second at 1080p](performance.md). Slower machines may work but nobody has tried one. macOS and Linux are untested.

## 1 · Get the files

```powershell
git clone https://github.com/fszale/games.git
```

```powershell
cd games\games\room-for-eight\Unreal\RoomForEight
```

Without Git, use **Code → Download ZIP** at the top of the [repository page](https://github.com/fszale/games), extract it, and open PowerShell in `games\room-for-eight\Unreal\RoomForEight` inside the extracted folder. All art, sound and music are included.

## 2 · Point to your engine

This is the launcher's usual location. Change it if you installed the engine somewhere else. It should end in `UE_5.9\Engine`.

```powershell
$ue = "C:\Program Files\Epic Games\UE_5.9\Engine"
```

```powershell
$project = "$PWD\RoomForEight.uproject"
```

These two last as long as the PowerShell window. Set them again in a new one.

## 3 · Build

```powershell
& "$ue\Build\BatchFiles\Build.bat" RoomForEightEditor Win64 Development "-Project=$project" -WaitMutex
```

Look for `Result: Succeeded`. A clean copy from GitHub took about a minute and a half on the test machine.

## 4 · Play

```powershell
& "$ue\Binaries\Win64\UnrealEditor.exe" $project -game -windowed -ResX=1920 -ResY=1080
```

The first launch is slow because Unreal prepares the shaders. Later launches reuse them. Choose **Training** for ten short lessons, or go straight to **Defend the crossing**. The **Practice lane** lets you shoot without pressure.

![The start screen with Defend the crossing, difficulty, training, practice lane and settings](screenshots/start-screen.jpg)

For full screen, replace `-windowed` with `-fullscreen` and set your own resolution. To open the project in the editor instead, run `& "$ue\Binaries\Win64\UnrealEditor.exe" $project`.

## Update

Close the game, then get the new version and repeat step 3.

```powershell
git pull
```

## If something goes wrong

| What you see | What to do |
| --- | --- |
| `Build.bat` is not recognized or cannot be found | `$ue` points to the wrong folder. Repeat step 2 |
| The build cannot find a Visual C++ toolchain or Windows SDK | Open the Visual Studio Installer, choose Modify, and add **Game development with C++** and a Windows SDK |
| The build says a file is in use, or asks about Live Coding | Close the game and the editor, then build again |
| The project was made with a different engine version | Install Unreal Engine 5.9. Other versions are untested |
| The game stutters in the first minutes | Shaders are still being prepared. It settles once they are done |
| The frame rate stays low | Try a smaller `-ResX` and `-ResY`. [More options](performance.md#if-your-frame-rate-is-low) |
| Keys are not where you expect | Everything can be rebound under **Controls and settings**. **Restore default controls** puts them back |

Settings are kept in `Saved\Config\WindowsEditor\GameUserSettings.ini` in the project folder. To remove the game, delete the folder you cloned.
