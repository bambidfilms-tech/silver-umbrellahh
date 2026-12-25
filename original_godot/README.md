# Kawaii Manor — Enhanced OpenXR project

This is an upgraded **Godot 4.3+ source project**, not a prebuilt APK.

## What's changed
- Replaced the dark, lumpy-looking outdoor layout with a broad green forest, layered tree canopy, shrubs, a clear courtyard and a stone approach.
- Rebuilt the manor as a very large estate: broad multi-wing footprint, three main floors, an upper keep, four tall corner towers, window bays, front terrace, stairs and open-shell interior space. The supplied manor GLB is retained as a decorative detail.
- Added a boot/menu interface with Enter, Host Multiplayer, Join Multiplayer and Quit.
- Added an ENet multiplayer prototype for up to eight players on a LAN, with remote player placeholders, basic position updates, and join/disconnect handling.
- Repositioned the supplied skinned pink chimp model as the player's avatar under the XR origin, and added a pose driver for the imported head/hand bones.
- Tuned arm-swing movement to reduce runaway velocity.

## Multiplayer limits
The included ENet implementation is a **LAN prototype**. The Join button currently targets `127.0.0.1` for same-device testing; change the address in `world_builder.gd` to the host's LAN IP for a local network test. Internet matchmaking, accounts, voice chat, moderation, a public relay and production-grade avatar replication are not included. Remote players currently use a simple placeholder capsule; a follow-up pass can replace it with the chimp model and full pose replication.

## Avatar notes
The uploaded `pink_baby_chimp.glb` contains a skin and a skeleton with head and arm bones, but no animation clips. The pose driver follows headset and hand orientation; full inverse-kinematics hand placement and collision-based hand physics still need headset testing.

## Boot icon reference
No separate boot-icon reference image was included with the uploads. The boot menu has been redesigned, but the exact icon styling can be matched once its reference image is supplied.

## Open and test
1. Install Godot 4.3 or newer with Android export templates.
2. Open `original_godot/project.godot`.
3. Enable/configure the OpenXR plugin and Android export preset for your headset.
4. Run on a supported OpenXR headset. Desktop preview is only a non-XR preview.
5. For multiplayer LAN tests, run one host and join from another device using the host's LAN IP.

The native Android sample in `app/` is preserved unchanged. This archive has not been compiled or validated on a physical headset, so it should be treated as source requiring an editor/build test before installation.
