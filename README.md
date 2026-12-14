# Screemage Nukem Dingie Gerbils

A comedy side-scrolling beat-'em-up for your terminal, in the spirit of the
Saturday-morning "mutant martial-arts animal team" craze.

One night a Nukem Glow Soda truck crashes outside the Pet-O-Rama, and four
ordinary gerbils from cage number 9 come out glowing, with weapons and
attitude. Emperor Fluffington, a hamster with a monocle and a giant rolling
battle station, wants every cheese puff in town. Only the gerbils can stop him.

- Four original heroes, each with their own weapon, stats and special move.
- One player, or two players on one keyboard (hot-seat co-op).
- Four stages with set pieces and a boss each, plus an endless Horde mode.
- Original art, a cartoon intro, a procedural chiptune soundtrack and sound effects.

![Two gerbils brawling in the strip-mall parking lot](docs/screenshots/stage1.jpg)

| Title and attract mode | Two-player character select | Roll call in the cartoon intro |
| --- | --- | --- |
| ![Title](docs/screenshots/title.jpg) | ![Select](docs/screenshots/select-2p.jpg) | ![Intro](docs/screenshots/rollcall.jpg) |

| DJ Scratchmo at the roller rink | The bottling plant | The moves list |
| --- | --- | --- |
| ![Boss](docs/screenshots/boss2.jpg) | ![Factory](docs/screenshots/stage3.jpg) | ![Help](docs/screenshots/help-moves.jpg) |

## The team

| Hero | Weapon | Special | Style |
| --- | --- | --- | --- |
| **Wedge**, the Captain | hockey stick | Glow Puck: a shot down the lane | all-rounder |
| **Mabel**, the Demolisher | sledgehammer | Ground Pound: shockwaves both ways | slow, huge hits |
| **Doodle**, the Sugar Rush | twin yo-yos | Around the Block: a spinning yo-yo storm | fast, long reach |
| **Crumbs**, the Snack Sage | frying pan | Belly Bowl: rolls through a whole crowd | best grip and throws |

## Features

- **Fighting.**
  - four-hit combos with a knockdown finisher, dash attacks, flying kicks and a back attack
  - grabs with knee strikes and throws that bowl over other enemies
  - specials powered by glowing pips that fill as you fight (or a little health when they are empty)
  - hit-stop, screen shake, comic-book hit bubbles and combo counters
- **Stages.**
  1. *Strip Mall After Dark*: runaway shopping carts, then Chad Thunderchunk.
  2. *Roller Rink Rumble*: falling mirror balls, then DJ Scratchmo and his sound rings.
  3. *The Nukem Bottling Plant*: conveyors, barrels and steam vents, then the Vacuubot 9000.
  4. *The Doom Ball*: an elevator ride up, the Doom Ball itself, then Emperor Fluffington.
- **Enemies.** Fuzz Brigade grunts, dart slingers, bruisers, hoppers, lid guards, mop-bots and pigeon drones, with skater and elite variants.
- **Modes.** Story (with continues and a stage select once you have unlocked stages) and Horde (endless waves).
- **Presentation.**
  - a narrated cartoon intro, roll call and villain reveal
  - an attract mode that alternates the intro, a robot demo and the high scores
  - stage title cards, a stage-clear tally and an ending
  - a 4-voice chiptune soundtrack with a theme for each stage and boss
- **Complete game.**
  - four difficulties: easy, normal, hard and gnarly
  - settings for volume, music, effects, screen shake, flashes, control hints and renderer
  - pause, a three-page how-to-play, high-score tables with initials, and saved progress
  - keyboard, mouse and up to two gamepads
- **Two renderers.**
  - Kitty graphics in the terminal (kitty, Ghostty, WezTerm, Konsole and others with the Kitty graphics protocol).
  - A native Wayland/EGL window.
  - Both draw the same software-rasterized frame, so they look identical. The 16:9 stage letterboxes to any window size and follows resizes live.

## Build and run

Play in [Kilix](https://github.com/itsmygithubacct/kilix) or another terminal with Kitty graphics support.

```sh
git clone --recursive https://github.com/itsmygithubacct/screemage-nukem-dingie-gerbils.git
cd screemage-nukem-dingie-gerbils
make
./bin/screemage-nukem-dingie-gerbils
```

If you cloned without `--recursive`, run `git submodule update --init --recursive`.

### Requirements

You need:
- Linux with a C11 compiler, `make` and `pkg-config`
- zlib
- a terminal with the Kitty graphics protocol, which is used for display and for key-release events

The native window is optional. To build it you also need:
- `wayland-client`, `wayland-egl` and `wayland-protocols`
- `wayland-scanner`
- `xkbcommon`
- EGL and GLES2

When those are present, `make` builds the window automatically. Use
`make ENABLE_GPU=0` for a terminal-only build, or `ENABLE_GPU=1` to require the
window.

Sound needs one of `pacat`, `pw-play`, `aplay` or `play` on the `PATH`. Without
them the game runs silently.

### Command line

```
screemage-nukem-dingie-gerbils [--renderer=auto|gl|scalar] [--difficulty=LEVEL] [--skip-intro]
screemage-nukem-dingie-gerbils --selftest [RUNS [SEED]]
screemage-nukem-dingie-gerbils --render-test OUTPUT SCENE [--size=WxH]
screemage-nukem-dingie-gerbils --sprite-preview DIRECTORY
screemage-nukem-dingie-gerbils --list-scenes | --asset-check | --help | --version
```

- `--renderer=auto` (the default) prefers the native window and falls back to the terminal.
- `--difficulty` sets easy, normal, hard or gnarly for this session.
- `--render-test` writes any scene from `--list-scenes` to a PNG, with no terminal needed. The screenshots above were made this way.
- `--sprite-preview DIRECTORY` writes one labelled PNG per fighter, showing each state and move in both directions.
- `--selftest` plays robot games headless and reports stage clears, deaths, invariants and replay determinism.

Artwork and audio are found next to the executable or in the installed share
directory; set `SCREEMAGE_DATA_DIR` to override that. `SCREEMAGE_MUTE=1`
silences the game. Settings and high scores live in
`$XDG_DATA_HOME/screemage-nukem-dingie-gerbils`, which is normally
`~/.local/share/screemage-nukem-dingie-gerbils`.

## Controls

| Action | One player | Player 1 (two players) | Player 2 (two players) | Gamepad |
| --- | --- | --- | --- | --- |
| Move | arrows or WASD | WASD | arrows | stick or d-pad |
| Run | double-tap a direction | double-tap | double-tap | double-tap |
| Attack | J, Z or F | F (or C) | J (or `,`, keypad 1) | X or Y |
| Jump | K, X, Space or G | G (or V) | K (or `.`, keypad 2) | A or RB |
| Special | L, C or H | H (or B) | L (or `/`, keypad 3) | B or LB |

- Press **2** on the character-select screen (or Start on the second gamepad) to add player 2.
- **Esc** or **P** pauses, **F1** shows how to play, **Q** asks to quit. Press **Q** again to confirm. In the terminal, **Ctrl+C** exits immediately.
- The mouse works in every menu. In play, the left button attacks, the right button jumps and the middle button uses the special.

See [docs/CONTROLS.md](docs/CONTROLS.md) for every binding and
[docs/GUIDE.md](docs/GUIDE.md) for moves, items, enemies and boss tips.

## Development

```sh
make test              # combat, AI, app, render, audio and CLI suites, plus an audio drift check
make sanitize          # the same under ASan and UBSan
make test-clang        # clang with -Werror
make generate-audio    # re-render assets/audio from src/sfx.c
make test-install      # staged install, asset check and uninstall
./bin/screemage-nukem-dingie-gerbils --selftest 20 1
```

- The game builds on the [Kilix Game SDK](third_party/kilix-game-sdk), pinned as a submodule. Set `KILIX_GAME_SDK_DIR` to build against another checkout.
- The simulation runs at a fixed 60 Hz and is deterministic for a seed, which the tests and the selftest check.
- Fighters, projectiles, impact effects and pickups use the atlases in `assets/art/sprites`. Each actor’s feet stay anchored to the stage as its pose changes. Attack frames follow the same startup, active and recovery ticks as the combat simulation.

Install with `make install` (`PREFIX=/usr/local` by default, `DESTDIR` for
staging). That installs the binary, the assets, the docs and the
`screemage-nukem-dingie-gerbils(6)` manual page.

## Credits and license

- Code: MIT, see [LICENSE](LICENSE).
- Artwork, sound and music: original to this project. See `assets/*/PROVENANCE.md` for how each asset was made.
- This is a parody of a genre, not of any one show: the characters, names, story, art and music were all made for this game.
