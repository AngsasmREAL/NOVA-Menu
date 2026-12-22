# TOTALLY NOT AI
## NOVA Menu — Geode Android64 starter project

Target: Geometry Dash **2.2091** / Geode **6.0.0** / Android **64-bit (arm64-v8a)**.

This project follows the requested layout: a title, scrollable category rail, native text search, scrollable feature rows, per-feature settings buttons, ON/OFF buttons, and a movable floating launcher button.

## Implemented in this starter

- **NoClip:** filters the 2.2091 solid / hazard / animated-hazard object types out of the player's collision list. It keeps the other objects in the list so portals and triggers can still be processed.
- **Show Hitboxes:** toggles Geometry Dash's built-in `0166` hitbox game variable.
- **Auto Safe Mode:** when enabled (default), activating NoClip or Show Hitboxes switches the current run to Practice Mode so a cheated run is not submitted as a normal completion.
- **Hide Player:** hides the player's visible sprite without changing collision behavior.
- **Practice-only option:** the gear popup for supported features can restrict that feature to Practice Mode.
- **Draggable launcher:** the NOVA floating button can be dragged around the screen; tap it to open the menu. The close button on the popup hides the menu again.
- **Search:** uses Geode's native `TextInput`, which delegates to the platform's text-input implementation (Android keyboard).

The Cosmetics and Editor sections include clearly marked **SOON** entries as extension points. They are not pretending to be working toggles yet. The five implemented features are isolated so additional hooks can be added without rewriting the UI.

## Build on GitHub (recommended)

1. Create a new GitHub repository.
2. Upload the contents of this folder to the repository root (make sure `.github/workflows/build-android64.yml` is included).
3. Open the repository's **Actions** tab.
4. Select **Build NOVA Menu (Android64)** and press **Run workflow**. A push to `main` also starts a build.
5. Open the finished workflow run. Under **Artifacts**, download **NOVA-Menu-Android64**. It contains the `.geode` package if compilation succeeds.
6. Copy the `.geode` file into the Android Geode mods folder:

   `/storage/emulated/0/Android/media/com.geode.launcher/game/geode/mods/`

7. Restart Geometry Dash / Geode and enable NOVA Menu in Geode's mod list if it is not already enabled.

The workflow uses the official `geode-sdk/build-geode-mod` GitHub Action and sets `target: Android64`; it pins the Geode SDK to `6.0.0`, matching the target declared in `mod.json`.

## Build locally

Install the Geode CLI, Android SDK/NDK, and Ninja, set `ANDROID_NDK_ROOT`, then run:

```sh
geode sdk install-binaries -p android64
geode build -p android64
```

The resulting package is placed under `build-android64/`.

## Notes / verification status

- This environment does not contain the Geode SDK, Android NDK, or an Android 64-bit Geometry Dash runtime, so I have **not** produced or tested a `.geode` binary here.
- The first GitHub Actions run is the compile check. If it reports a C++ binding mismatch, open the failed build log and adjust the indicated method/signature against the Geode 6.0.0 bindings.
- No external mod dependency is required by this starter project.
