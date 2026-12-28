# Emberwild engineering guide

Keep the original quiet exploratory aesthetic, orange wanderer, clear biome silhouettes and purposeful landmarks. Use only verified public-domain/CC0 local audio, original sprites, and the selected original icon. Never generate substitute audio, stream from the network, fetch protected recordings or use ambiguous licenses. No online services or telemetry.

## Ownership
- `src/engine/main.blood`: game loop and native frame/input boundary.
- `src/engine/world.blood`: deterministic terrain, traversability, coordinates (16 pixel tile, 1/256 pixel position).
- `src/engine/motion.blood`: fixed-step acceleration, drag, current, collision and sliding.
- `src/engine/navigation.blood`: bounded BFS and waypoint steering.
- `src/engine/wildlife.blood`: seeded habitat, rest/wander/avoidance.
- `src/engine/discovery.blood`: unique landmark/wildlife masks, proximity and day cycle.
- `src/engine/residents.blood`: two local NPCs per realm, spatial contact and daily routines.
- `src/native/ew_audio.c`: bounded SDL audio stream and locally stored ambience/radio assets, independently controllable; headless tests never use real speakers.
- `src/engine/streaming.blood`: global signed sectors, shared-edge gate keys, resident 3×3 cache, continuous coordinates, collision and cached BFS. Never regenerate overlap.
- `src/engine/habitat_cache.blood`: bounded 9-sector local populations and overlap-preserving state.
- `src/engine/life.blood`: clock/weather/growth, realm-specific routines and toy motion.
- `src/engine/director.blood`: utility-based autonomous decisions, bounded novelty memory, committed paths, braking and recovery. No completion gate or LLM.
- `src/engine/tests/director_tests.blood`: braking, cooldown and waypoint/progress fixtures.
- `src/native/ew_progress.c`: private local persisted masks/positions, checksummed bounded format, lock and atomic replace; never read/write real save in replay/tests. History is optional, never a score or gate.
- `src/engine/tests/streaming_tests.blood`: actual seam crossings, overlap, signed world, new sector variability and life and toy fixtures.
- `src/engine/tests/simulation_tests.blood`: deterministic and seeded physics/navigation fixtures.
- `src/native/native.c`: SDL3 clock, input, renderer, original art and screenshot/replay instrumentation. Do not move simulation rules into the bridge.

Keep physics fixed at 120 simulation ticks per second; clamp catch-up steps to avoid a spiral after sleep or resize. Treat the seed as a reproducibility input. Prefer seeded connected sectors and coherent clustered terrain over noisy independent tiles. Guarantee shared boundary gateways; never snap or teleport on crossing. Keep the resident cache bounded. Collision must match object placement. Route planning must use the actual traversable map and never teleport.

Run Blood check and tests (including seeded multi-realm traversal and wildlife) before building. Run `sh scripts/test-progress.sh` against synthetic temporary saves and `sh scripts/test-audio.sh` with dummy audio. Verify actual native screenshots for each realm and a bounded synthetic replay. Report real measured frame timing and hardware, never confuse a target refresh rate with measured FPS. Repository visibility and release publication require explicit owner approval. Never skip CI or publish releases without approval. Local checks are the default.

Keep the normal canvas quiet. Info, Help, and Settings belong to the on-demand field guide; only contextual dialogue remains visible when closed. Use integer pixel scaling and the actual drawable viewport, not letterboxing, and convert event coordinates before hit tests. Pause simulation while the guide or journal is open. Run `sh scripts/test-menu.sh` for native hidden-window mouse, fullscreen, resize, modal and dummy-audio controls.

The living universe has no XP, levels, unlocks, compulsory discoveries or checklist objective. Keep legacy save masks as memories only. Nearby habitats retain food and hunger while cached. Never claim uncached sectors continue simulating.

## 3D preview boundary
The source is an independent copy of the validated 0.4.0 Blood core. `src/native/native3d.c` owns genuine xyz geometry, CPU z-buffer rasterization and Metal-backed SDL texture presentation. Preserve the existing 2D app/project and never share its progress path. Rotate only the camera and camera-relative input; do not change global physics or save coordinates. Avoid unsupported GPU/vertical-gameplay claims. Run the native depth/rotation fixture and real app replay for graphical changes.

0.2.0 uses a bounded 2× logical depth buffer, smooth normal-lit near characters, faceted organic foliage, soft shadow lobes and native CoreText labels (`src/native/presentation3d.inc`). Keep visible geometry aligned with planar Blood collision, retain explicit camera-relative controls and never turn the guide into persistent HUD.

0.3.0 art reset: `src/native/voxel_art.inc` is the character/prop asset library and bounded greedy mesher. The user-selected orange ghost icon defines the exact hero front mask (27×26, offset white eyes/black pupils, stepped crown and skirt); never replace it with a rounded humanoid, helmet head, or generic robot. Preserve the pixel/voxel family, genuine volume, silhouette-readable NPCs and species, and transparent protective visor. Trees and rocks are sculpted three-axis volumes, not camera-facing extruded slabs. Check native captures before changing art direction.

Canonical display/bundle name is Emberwild 3D. Retain the original 3D bundle identifier and legacy save-directory name deliberately for compatibility. Never migrate, clear or inspect real saves in release checks. `scripts/build.sh` runs verified release checks; the app packaging script refuses to overwrite an existing bundle. Keep source/asset hashes stable when doing packaging-only releases. See docs/RELEASE.md for pinned upstream SDL extraction, DMG verification, checksums and distribution limits.

The tiny realm accessories sit below the eyes at the side of the original orange silhouette. C toggles them session-only. Never restore bulky torso wraps or alter the approved mask. Preserve sourced CC0 audio and distinguish illustrative key art from actual gameplay.

Use `scripts/trajectory.sh` for reproducible autonomous checks; metrics are test-only, aggregate, no live telemetry. Keep novelty and cooldown memory bounded, route around obstacles and actively brake in low-drag realms. Manual takeover must remain immediate.

Auto toggling suspends/resumes a running scene/route, not the director memory. Actual manual motion/interaction abandons a suspended route without recording a failure. Coffee is a low-frequency occasion, not a startup requirement. Preserve the contextual eligibility of shore fishing, tree-adjacent firewood, dry-land fire and actual resident contact for play; never fabricate a resource or NPC. Winter decoration must be limited to active snow in Frostline. Radio is a bounded local exact-PCM stream with no automatic network loading, and ordinary window sizing must stay separate from fullscreen.
