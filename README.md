# Emberwild

A peaceful native voxel world to explore or simply watch. An expressive orange ghost wanders between eight ever-expanding realms, meets residents, watches wildlife and follows little daily routines. No quests, XP, enemies or online services.

![Frostline illustrative key art](assets/preview.png)

*Frostline key art — an illustration of the game’s visual direction, not a gameplay screenshot.*

## Play

- Eight seeded worlds with coherent terrain, local wildlife, weather and physical toys.
- Manual movement or autonomous little stories: visit residents, play a board game, tend plants, chop firewood, fish beside actual water, rest by a fire or watch the weather. Auto remembers its route and occasions when paused.
- Seven locally streamed radio recordings and realm ambience from credited CC0 sources; no network or telemetry.
- A quiet canvas: starts in an ordinary display-filling window; open **?** for the guide, audio settings and optional fullscreen.

![Actual Frostline gameplay](assets/gameplay.jpg)

## Download

The [GitHub releases](https://github.com/mohammadhprp/emberwild/releases) page contains macOS Apple Silicon disk images and SHA-256 checksums. The current build targets macOS 15 or newer and is tested on macOS 27.3. It is ad-hoc signed, not Developer ID signed or notarized, so macOS can block first launch under Gatekeeper. Never disable system security to run a download.

## Project structure

- `src/engine/` — Blood game loop, physics, world, autonomous director and ecology.
- `src/engine/tests/` — Blood guarded and seeded regression fixtures.
- `src/native/` — SDL3 rendering, input, audio and local persistence.
- `tests/` — native C integration tests; `assets/`, `scripts/`, and `docs/` contain resources, build tools and documentation.

## Build locally

Apple Silicon macOS, Blood 0.0.23-pre-alpha, SDL3 3.4.22 and Xcode command-line tools. Install SDL3 through Homebrew; install Python 3, then make the compatible Blood compiler available on PATH or set `BLOOD_BIN` to its executable.

```sh
sh scripts/build.sh
sh scripts/bundle.sh
sh scripts/smoke.sh
open 'dist/Emberwild 3D.app'
```

WASD/arrows move, Space toggles auto, E/Tab changes realm, F interacts (at a suitable actual river, oasis, underground pool or canal bank, fish; in a dry woodland clearing, camp; F again stops; valid interactions take manual control from Auto; elsewhere F offers a brief hint), Q/R rotates, scroll zooms, C toggles accessories. The complete controls are in the field guide.

Local audio is distributed as lossless FLAC segments and automatically restored to the exact original PCM by the native macOS decoder during build (no network). The simulation is Blood at 120 fixed steps per second; SDL3 presents a real CPU-rasterized 3D scene via Metal. [Engine and verification](docs/ENGINE.md) · [Contributing](CONTRIBUTING.md) · [Changelog](CHANGELOG.md)

## License

MIT for the project source and original assets to the extent rights are held by contributors. The bundled audio retains its individual CC0 1.0 terms; [credits](assets/audio/CREDITS.md). See [third-party notices](THIRD_PARTY_NOTICES.md).
