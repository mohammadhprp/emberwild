# Contributing

## Setup

Install a compatible Blood 0.0.23-pre-alpha compiler, SDL3 3.4.22 through Homebrew and Xcode command-line tools on Apple Silicon macOS. Set `BLOOD_BIN` or put `blood` on PATH. The source does not bundle a compiler, SDK or local user data. Python 3 and the system afconvert command reconstruct the original PCM from checked-in lossless FLAC parts; all hashes must match. Do not commit the generated WAV cache.

Run `sh scripts/build.sh`, `sh scripts/bundle.sh`, `sh scripts/smoke.sh` and `sh scripts/trajectory.sh`. Build checks include lint, guarded and seeded Blood tests, native depth/input/resize/fullscreen, synthetic persistence and dummy audio. Bundle assembly refuses to overwrite an existing artifact. Use only ephemeral synthetic profiles and avoid playing audio through physical speakers in tests.

Keep simulation and rendering separate, preserve fixed-step physics and real collisions, and avoid unnecessary dependencies. Every new behavior needs a regression test; when changing visuals inspect real native captures. No network, runtime telemetry, XP or compulsory checklist. Include source/license attribution for imported assets; never use copyrighted or ambiguously licensed recordings.

Use clear conventional commits; never use CI-skip directives or bypass configured checks. Local tests are the default. Do not expose private save files, credentials, local caches, generated toolchains or build products. Keep the repository private until the owner explicitly authorizes publication; do not make releases or change visibility without approval.

For a distributable DMG, follow [Release verification](docs/RELEASE.md). Do not publish a release or change repository visibility without explicit owner approval. Do not claim notarization or older-OS runtime compatibility without testing.
