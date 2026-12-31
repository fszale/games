[Suncrest Duel](README.md) / [How to play](how-to-play.md)

# Install and run Suncrest Duel

The Mac app is in this repository, already built. There is nothing to install or compile. You can also play in a browser.

## What you need

| | Requirement |
| --- | --- |
| Mac app | macOS 13 or later, on Apple silicon or Intel |
| In a browser | A desktop browser with a keyboard. Tested in Google Chrome |
| Disk | Under 1 MB for the app, about 6 MB with these guides |
| Internet | Only to download it |

The app has been launched on one machine, an Apple M5 running macOS 26. The game inside it was played through by scripts in Chrome. The Intel half is built but nobody has tried it.

## 1 · Get the files

These commands fetch only this game and leave out the much larger ones.

```sh
git clone --depth 1 --filter=blob:none --sparse https://github.com/fszale/games.git
```

```sh
cd games && git sparse-checkout set games/suncrest-duel
```

Without Git, use **Code → Download ZIP** at the top of the [repository page](https://github.com/fszale/games) and extract it. That downloads every game.

## 2 · Play

```sh
open "games/suncrest-duel/Mac/Suncrest Duel.app"
```

Or open `games/suncrest-duel/Mac` in Finder and double-click **Suncrest Duel**. Pick **1 Player** or **2 Players**, then choose **Fight** or press **Return**.

![The start screen with player buttons, the Fight button and both sets of controls](screenshots/start-screen.jpg)

**Control–Command–F** goes full screen.

### Play in a browser instead

```sh
open -a "Google Chrome" "games/suncrest-duel/Mac/Suncrest Duel.app/Contents/Resources/game/index.html"
```

On another system, open that `index.html` with your browser. No server is needed. Windows and Linux are untested.

## Update

Quit the game, then get the new version.

```sh
git pull
```

## If something goes wrong

| What you see | What to do |
| --- | --- |
| macOS says it cannot verify the app | The app has no Apple developer signature, so macOS stops it when it comes from a ZIP. If you trust this repository, open **System Settings → Privacy & Security** and choose **Open Anyway**. Playing in a browser avoids this |
| macOS says the app is damaged | A file inside it changed after signing. Download it again, or [sign it again](Mac/README.md#rebuild-the-app) |
| No sound | Press **M**. Sound starts with the first fight, not on the menu |
| The game pauses by itself | It pauses when another window takes focus. Press **P** to go on |
| The player buttons do nothing | The number of players is fixed during a match. Press **Esc** for the menu first |
| Some keys are ignored with two players | Many keyboards cannot report every combination of held keys. Try a different keyboard |

To remove the game, delete the folder you cloned.
