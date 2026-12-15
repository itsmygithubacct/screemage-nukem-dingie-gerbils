# Changelog

## 1.1.1 - 2026-12-15

### Changed

- Ctrl+C leaves the game running without triggering a move. Press Esc to
  pause and return to the action, or press Q twice to quit.

## 1.1.0 - 2026-12-14

### Added

- Original animated sprites for the four heroes, seven enemy types and five boss forms, plus projectiles, hit effects and pickups.
- `--sprite-preview DIRECTORY` exports every fighter’s animations as a PNG contact sheet.

### Fixed

- When Wayland leaves the window size to the game, the first window fits
  the logical display, including on scaled and rotated screens.
- A normal exit no longer sends redundant graphics resets to Kitty.
  Interrupted frames still receive a recovery sequence.
- Connecting a controller leaves both players idle. Unplugging it releases that player's actions while preserving keys held on the keyboard.
- Q opens the quit prompt during stage selection, stage cards and the ending. Entering a Q in your initials still works.
- Ctrl+C now exits the terminal game and restores the terminal even when the keyboard reports it as a key press.
- Progress now saves when `~/.local/share` is a symbolic link.
- The graphics probe waits three seconds and retries once when a new
  terminal tab is slow to respond.

## 1.0.0 - 2026-12-02

First release.

- **Heroes.** Wedge, Mabel, Doodle and Crumbs, each with a weapon, stats and a special move (Glow Puck, Ground Pound, Around the Block, Belly Bowl), drawn as procedural cel-shaded puppets with painted portraits.
- **Fighting.**
  - four-hit combos with a knockdown finisher, dash attacks, flying kicks, back attacks and air specials
  - grabs with knee strikes and throws that bowl over other enemies
  - glow pips that power specials, juggles, hit-stop, shake, hit bubbles and combo counters
- **Enemies.** Seven Fuzz Brigade types with skater and elite variants, attack tokens so they take turns, and lane-aware approach.
- **Stages.** Strip Mall After Dark, Roller Rink Rumble, The Nukem Bottling Plant and The Doom Ball, with carts, mirror balls, conveyors, barrels, steam vents and an elevator ride.
- **Bosses.** Chad Thunderchunk, DJ Scratchmo, the Vacuubot 9000, the Doom Ball and Emperor Fluffington, each with a furious second phase and a punish window.
- **Modes.** Story with continues and an unlockable stage select; Horde with endless waves. Hot-seat co-op for two on one keyboard.
- **Presentation.**
  - a narrated cartoon intro, roll call and villain reveal, plus an attract mode with a robot demo and score tables
  - title, character select, stage select, stage cards, a stage-clear tally, continue and game-over screens, and an ending
  - pause, options, a three-page how-to-play, high-score tables with initials
  - a 16:9 stage that letterboxes to any window and follows resizes
- **Sound.** 50 procedurally synthesized effects, checked against their generator by `make test`, and a four-voice chiptune soundtrack with themes for every stage, boss and screen.
- **Settings and saves.** Difficulty, volumes, screen shake, flashes, control hints and renderer; high scores and unlocked stages persist.
- **Front ends.** Kitty graphics in the terminal (with a fallback for terminals without key releases) and an optional native Wayland/EGL window; keyboard, mouse and two gamepads.
- **Tooling.** `--render-test` scenes, a deterministic robot `--selftest`, combat, AI, app, render, audio and CLI test suites, sanitizer and clang builds, and CI.
