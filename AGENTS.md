# Working in this repository

Each game lives in `games/<name>` and is self-contained.

## Documentation pattern

Every game has the same pages, so readers can move between games:

| Page | Holds |
| --- | --- |
| `README.md` | Overview, screenshot table, what is and is not in the build |
| `install.md` | Requirements, numbered steps, update, troubleshooting |
| `how-to-play.md` | Goal, first game, controls, enemies or moves |
| `balance.md` | Every number, why it is that value, how it was tested, how to change it |
| `performance.md` | Measured frame times with the machine named, and what keeps cost down |
| `screenshots/` | JPGs from the running game, never mock-ups |
| Code folder `README.md` | File map, rebuild steps, checks (`Unreal/RoomForEight` or `Mac`) |

When adding a game, also add it to both the game list and the **Playing the games** table in the root `README.md`. Say plainly what was measured, what was scripted and what is untested.

## Ember Current and Suncrest Duel

- The only copy of the game code is inside `Mac/<Game>.app/Contents/Resources/game`. There is no build step for it.
- Any edit inside an `.app` breaks its signature. Sign it again with the command in the game's `Mac/README.md`, then run `codesign --verify --strict`.
- Both pages run from `file://`, so they can be driven in headless Chrome. Top-level names such as `game`, `update`, `fighters` and `step` are reachable from page scripts, which allows scripted play and exact screenshots.
- In Ember Current the canyon scrolls in `frame`, not in `update`. A script that only calls `update` must also advance `scroll` by 47 a second, or every screenshot shows the same place.
- If you change a value in the code, update the game's `balance.md` and `how-to-play.md`.
