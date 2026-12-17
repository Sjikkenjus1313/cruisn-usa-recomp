# Cruis’n USA Recomp roadmap

## 17 December 2026 · Preparing for public testing

Our first milestone is a playable Windows and Linux test release. The project has private builds on both platforms. **There is no public game download yet.** The Python utility in this repository cannot launch the game.

### What works in private testing

Windows playtesting covered race starts, the results screen and Top 10 entry. Changes to rendering, audio scheduling and Controller Pak writes reduced the pauses around those transitions. The Linux build uses an earlier baseline. We still need to compare the two on the same test route.

Fresh extractions of both private packages stayed running for a 16-second startup check with normal drivers and new storage. Some tests with dummy SDL drivers exited early. We have not verified a full race or save reload from either fresh package yet.

### What comes next

1. **Make setup reproducible.** Players should supply their own legally obtained USA Rev 2 (v1.2) ROM. Local generation now reproduces the lookup file, function declarations and one complete compiled C unit. We still need to reproduce 21 game-specific units and confirm the origin and license of the host and build tools.
2. **Check the remaining game references.** Verify how the game selects the Controller Pak slot, uses the boot stack and allocates audio tracks. We can reproduce the observed allocation pattern in logs, but still need to establish how the game calculates it.
3. **Review overlay functions.** Overlays are sections of code loaded as the game runs. An older conversion rule matches 285 of 320 functions in one overlay. We need to review that rule and understand the 35 exceptions.
4. **Test fresh installs.** Verify Windows and Linux startup, controller input, audio, full races, results, Top 10 entry and save persistence after restarting. Publish supported setup instructions, checksums, notices and known issues alongside an approved release.

### Quality-of-life improvements

We’ll keep the gameplay baseline stable for comparisons and develop quality-of-life changes separately. Feedback from the first public tests will help prioritize improvements.

### How to help

When testing opens, please report the build version, operating system, controller, track, steps to reproduce and what you expected to happen. For timing issues, tell us whether the music also paused. Keep ROMs, game assets, generated code, saves and private builds out of issues and pull requests.
