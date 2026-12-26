# Kawaii Manor 1.1

Build: push to GitHub (Actions > Build APK), or `gradle assembleDebug`.
The APK is built from `app/`. `original_godot/` is the separate Godot prototype.

## Controls
- Left stick: walk. Hold left trigger: sprint.
- Right stick: 45° turn.
- Hold grip and pull your arm back (or reach down low): arm movement.

## Secrets
- The door by the start takes you near the hidden tree (it no longer closes the game).
- Hidden tree: behind and left of the manor. Follow the clicking.
- Far: clicks and faint screams. Closer: 5D warp. Closer still: bubbling glitch.
  Right up to it: the glitch stops and the trees become the photo.
- Walk 30 m away to reset.

`tools/bake.py` rebuilt `scene.z` from the old one; only needed again if you change the photo (run it on the OLD scene.z).
