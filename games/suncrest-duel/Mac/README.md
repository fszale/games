[Suncrest Duel](../README.md) / [Install](../install.md)

# Working on the build

This folder holds the Mac app and the source of its launcher. The game is a web page with no dependencies and no build step. The app is a small window around it.

| Looking for | Go to |
| --- | --- |
| Installing and starting the game | [Install and run](../install.md) |
| Controls and moves | [How to play](../how-to-play.md) |
| Every balance value and how to change it | [The numbers](../balance.md) |
| Frame rates | [Performance](../performance.md) |

## What to look at in the code

The game is in [`Suncrest Duel.app/Contents/Resources/game`](Suncrest%20Duel.app/Contents/Resources/game). This is the only copy, so edits there are edits to the app.

| File | Holds |
| --- | --- |
| `index.html` | The page, its styles, the buttons and the list of controls |
| `vista.js` | The generated scenery, the petals and the drawing helpers |
| `duel.js` | Rules, moves, the computer opponent, input, music, and drawing the fighters |
| [`Source/main.m`](Source/main.m) | The Mac window and menu, using Cocoa and WebKit |

`vista.js` loads first. `duel.js` uses its drawing helpers.

## Rebuild the app

You need Apple's Command Line Tools. If you do not have them, run `xcode-select --install`. Run everything from this folder.

After changing only the game files, sign the app again:

```sh
codesign --force --sign - 'Suncrest Duel.app'
```

After changing `Source/main.m`, build the launcher first, then sign:

```sh
xcrun clang -fobjc-arc -arch arm64 -arch x86_64 -mmacosx-version-min=13.0 \
  -framework Cocoa -framework WebKit Source/main.m \
  -o 'Suncrest Duel.app/Contents/MacOS/Suncrest Duel'
```

This is a local signature. It does not identify a developer to macOS, so a downloaded copy still [needs approval](../install.md#if-something-goes-wrong).

## Checks

There are no automated tests in this folder. After a change, open the page in a browser with the console showing, then check one and two players, all four attacks, the guard, pause and resume, and a match played to the end.

```sh
codesign --verify --strict 'Suncrest Duel.app'
```

## Not in this build

- One stage, and one difficulty for the computer opponent.
- Keys cannot be rebound, and there is no gamepad or touch support.
- The app is not notarized by Apple.
