# Kawaii Manor — Enhanced source package

Open `original_godot/project.godot` in Godot 4.3+.

This update focuses on the oversized manor, clean green forest environment, boot/menu UI, skinned player-avatar placement, and a basic LAN multiplayer prototype. See `original_godot/README.md` for setup and known limitations.

The Android APK is built from the native OpenXR project in `app/` with `gradle assembleDebug`. The GitHub Actions workflow publishes the APK and a ZIP of the repository source as separate downloadable artifacts. The Godot project is a separate editor-based source build and still requires matching Godot export templates for its Android export.

## Quest (native) controls
Push the left thumbstick to walk relative to where you are looking. You can also hold a grip button and pull your hand to move; release to glide to a stop. The supplied pink chimp model is used for your character and for nearby multiplayer players.

## Secret map
Find the black door in a far forest corner; reopen the app after it closes. Touch the red bathroom button. In the void, hold both grips inside a pair of eyes and pull apart.

## Multiplayer (same Wi-Fi, up to 8)
Run `python server.py` on a computer (allow it through the firewall), then open the game on each headset. No IP entry needed.
