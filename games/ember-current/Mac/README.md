[Ember Current](../README.md) / [Install](../install.md)

# Working on the build

This folder holds the Mac app and the source of its launcher. The game is a web page with no dependencies and no build step. The app is a small window around it.

| Looking for | Go to |
| --- | --- |
| Installing and starting the game | [Install and run](../install.md) |
| Controls, objectives and enemies | [How to play](../how-to-play.md) |
| Every balance value and how to change it | [The numbers](../balance.md) |
| Frame rates | [Performance](../performance.md) |

## What to look at in the code

The game is in [`Ember Current.app/Contents/Resources/game`](Ember%20Current.app/Contents/Resources/game). This is the only copy, so edits there are edits to the app.

| File | Holds |
| --- | --- |
| `index.html`, `style.css` | The cabinet: panels, title card and layouts for smaller windows |
| `game.js` | Rules, waves, enemies, the Lockkeeper, input, drawing the playfield |
| `art.js` | Sprites written as rows of letters, and the generated canyon |
| `sound.js` | The synthesized samples, the score and the sound effects |
| `instruments.js` | The title picture and the panel readouts |
| [`Source/main.m`](Source/main.m) | The Mac window and menu, using Cocoa and WebKit |

The scripts load in the order `art`, `sound`, `game`, `instruments`, and share their top-level names.

## Rebuild the app

You need Apple's Command Line Tools. If you do not have them, run `xcode-select --install`. Run everything from this folder.

After changing only the game files, sign the app again:

```sh
codesign --force --sign - 'Ember Current.app'
```

After changing `Source/main.m`, build the launcher first, then sign:

```sh
xcrun clang -fobjc-arc -arch arm64 -arch x86_64 -mmacosx-version-min=13.0 \
  -framework Cocoa -framework WebKit Source/main.m \
  -o 'Ember Current.app/Contents/MacOS/Ember Current'
```

This is a local signature. It does not identify a developer to macOS, so a downloaded copy still [needs approval](../install.md#if-something-goes-wrong).

## Checks

There are no automated tests in this folder. After a change, open the page in a browser with the console showing, then check the title screen, both modes, pause and resume, a loss, and a win.

```sh
codesign --verify --strict 'Ember Current.app'
```

## Not in this build

- One route and one boss.
- Keys cannot be rebound, and there is no gamepad or touch support.
- The app is not notarized by Apple.
