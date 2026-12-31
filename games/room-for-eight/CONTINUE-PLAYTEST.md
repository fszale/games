# Room for Eight · Claude continuation prompt

Continue the existing Unreal Engine 5.9 firing lane prototype in place. Start in `C:\projects\games\games\room-for-eight`. Read [START-HERE](START-HERE.md), [the second playtest brief](playtest-02.md), [the game design](README.md) and [the current project instructions](Unreal/RoomForEight/README.md). Inspect the current branch and preserve unrelated work. The second playtest brief governs this pass. Treat the current prototype as a baseline and the six visual concepts as art direction.

Implement and verify these five changes before moving on to the larger solo playable.

1. Make sorties worth taking. Start with 30 loaded plus 150 spare, aiming for a minute of paced fighting. Provide unlimited reserve in a working bunker, automatic resupply, automatic empty reload and remappable manual reload. Try 1.5 seconds. Keep fuel finite outside and venting distinct from refueling. Test reloads across thresholds and prevent free outdoor refills.
2. Add a real grounded jump on Space and retain vault on its own binding. Make both remappable. Preserve slide, sprint, peek, collision and firing behavior.
3. Keep the three-second indoor wall-rack change. Protect the soldier only during valid exchange time. Test before, during, after and cancellation. No outdoor immunity.
4. Give every practice enemy a physical origin and a continuous approach, including recycled targets viewed from a flank. Use terrain, entrances and readable cues. Preserve both firing lanes.
5. Give the sky depth with two moons and occasional distant craft. Keep ambient traffic distinct from threats. Use original graybox assets and preserve frame rate.

Inspect RFETuning, RFEKit, RFESoldier, RFELane, RFETargets, RFEGame and RFESelfTest before editing. Reuse existing systems. Keep tuning exposed. Update current HUD hints, bindings, project README and obsolete test expectations. Preserve unrelated checks. Avoid implementing future systems solely to simulate this pass. Document how the current bunker boundary will later connect to operational status.

Build RoomForEightEditor for Win64 Development. Run the complete documented RFETest suite, inspect the individual results and fix regressions. Use a rendered standalone playthrough for entrance visibility, jump clearance, reload feel and sky motion. Capture the two approaches and a flyby. Report measurements and distinguish automated results from manual checks still needed.

Stop for review after these five changes. Summarize changed files, build and test outcomes, tuning values, launch instructions and outstanding issues. Keep changes local pending review.
