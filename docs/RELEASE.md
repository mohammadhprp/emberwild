# macOS release verification

Requirements: Apple Silicon macOS, Blood 0.0.23-pre-alpha, SDL3 3.4.22 headers/library through Homebrew, Python 3 and Xcode command-line tools. Development builds may use the Homebrew SDL library, whose deployment target depends on the bottle. Use the official SDL macOS binary for distributable releases:

1. Download the [official SDL3 3.4.22 DMG](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22). Its release SHA-256 is `9f5e89a9280b25ed82fc74f647d56fc75e5aac10da3e79851db43c9725365231`.
2. Run `sh scripts/build.sh`, setting `BLOOD_BIN` if needed.
3. Preserve or move the existing dist bundle (the bundler refuses overwrite). Run `SDL_RELEASE_DMG=/path/to/SDL3-3.4.22.dmg sh scripts/bundle.sh`.
4. Run `sh scripts/smoke.sh`. This exercises the signed app, eight manual toy interactions, autonomous seam progression/routines and native guide with dummy audio. No real profile or speaker access.
5. Run `sh scripts/release.sh`. It creates a compressed read-only DMG, verifies the image, mounts it to test the actual bundle signature, executable, all audio hashes and an isolated gameplay replay, then writes a SHA-256 sidecar under `dist/releases/`.

The official framework's arm64 binary targets macOS 11; the Blood executable targets 15, and the bundle minimum is computed from both. The current release is built for macOS 15+ Apple Silicon and has been tested on macOS 27.3; earlier systems and Intel machines are not runtime-verified. The bundle is ad-hoc signed and not notarized or Developer ID signed. The user's installed app and saved data are not affected by preparing distribution artifacts.

Publish only after owner authorization. Tag the exact tested source revision and attach the DMG and checksum to a GitHub release. Do not publish an incomplete draft, claim unsupported platform compatibility or bypass macOS Gatekeeper.
