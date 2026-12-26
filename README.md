# Kawaii Manor 2.0

**The hunt:** pull a trigger, take her 5 red bows, reach the door. She moves when you look away. Stare 3 seconds and she charges.

Build: push to GitHub (Actions > Build APK), or `gradle assembleDebug`.
The APK is built from `app/`. `original_godot/` is the separate Godot prototype.

## LAN room

For a shared room, put the computer and all headsets on the same Wi-Fi/LAN,
then run `python server.py` on the computer. Allow inbound UDP port `2456`
through its firewall. The game discovers that room automatically on startup;
there is no IP address to enter. The server relays headset positions so players
appear to one another. Hunt progress and the enemy remain local to each headset.

On Windows, an administrator can allow the server with:

```powershell
New-NetFirewallRule -DisplayName "Kawaii Manor LAN" -Direction Inbound -Protocol UDP -LocalPort 2456 -Action Allow
```

Wi-Fi access-point client isolation must be disabled for headsets to reach the
computer and each other.

- **Mirror** (left of the start): walk up to it. It cracks, shatters and pulls you into the void; walk into the light to leave.
- **Pink camera:** press A or X to place or remove it; its screen films you.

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
