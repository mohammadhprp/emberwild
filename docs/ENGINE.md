# Engine

The Blood implementation lives in `src/engine/` with its guarded fixtures in `src/engine/tests/`; native SDL3, rendering, audio and persistence sources are in `src/native/`. The root `package.blood` is the package manifest.

The game uses a fixed 120 Hz Blood simulation and a bounded 3×3 resident cache of deterministic 72×72 sectors. Global signed coordinates preserve movement across shared-edge gates. The 8 realms share a planar collision model, with distinct drag/acceleration and physical toys. The renderer uses genuine xyz voxel geometry and a CPU per-pixel z-buffer presented by SDL3 Metal textures, not GPU triangles or vertical traversal physics.

The autonomous director never teleports or chases a moving target indefinitely. It scores reachable candidate positions by time, weather, local novelty, recent routes and activity cooldowns, commits to a collision-checked BFS path, skips only collinear waypoints, and actively brakes to avoid overshoot in low-drag realms. A progress deadline allows one recovery replan and temporarily rejects blocked destinations. Reaching a site initiates an actual routine, social encounter, observation or toy interaction. The director's short, bounded memory is session-only and independent of saved memories; movement input takes over instantly. There is no progression score. Only resident sectors are simulated.

## Reproducible trajectory metrics

`sh scripts/trajectory.sh` runs 24 ten-minute simulations: all eight realms at seed 47 and the Far Side, Frostline, Hollow Glow and Cloud Archipelago at seeds 1, 12, 1234 and 99999. The hidden `EW_METRICS=1` entry point disables rendering only: the same simulation, input, cache, physics, and goal logic continue running. It never uses real saved positions or speakers. Counts are aggregate, test-only and local. The baseline was the 0.3.4 game instrumented with the same counters before replacing the director; this historical executable is not distributed.

| Metric | Baseline 0.3.4 | Director 0.3.5 |
|---|---:|---:|
| Sampled frames | 863,904 | 863,904 |
| Abrupt sample heading reversals | 891 | 88 |
| Revisited tile transitions | 5,008 / 60,396 (8.29%) | 831 / 38,666 (2.15%) |
| Goal changes | 1,312 | 1,018 |
| Routine arrivals | 172 | 226 |
| Encounters | 323 | 388 |
| Mean first sector crossing (simulated seconds) | 46.15 | 36.17 |
| Regions visited, sum | 504 | 439 |

The new behavior intentionally moves less total distance (61% of baseline) and explores fewer regions overall, with more varied interactions. Reversal and revisit counts are proxies for looping, not proof every turn is unintended. Both versions had no prolonged stationary episode in this sample (maximum one sampled frame while attempting movement). The new director completed 1,017 goal arrivals, rejected three blocked routes and did not need a recovery replan in these scenarios. Guarded fixtures independently exercise a progress timeout, cooldown, path corner preservation and braking.

Actual native 7,200-frame signed visual replay averaged 8.406 ms per frame on the development Apple Silicon Mac, crossing two seams and visiting three regions with three routines and four encounters. This is measured in a bounded replay, not a universal frame-rate guarantee.

## Local data and artwork

The legacy 3D bundle identifier and profile directory are preserved for compatibility; the separate 2D project and profile are not accessed. The bounded checksummed journal stores only locally observed memories, seed and positions. The app has no runtime network access. Hidden replays do not read/write the real profile. All audio is sourced, local CC0, with exact provenance and hashes in `assets/audio/`. The orange ghost front mask retains the original app icon silhouette. Illustrative key art is separate from actual native screenshots. System typography is not bundled.
