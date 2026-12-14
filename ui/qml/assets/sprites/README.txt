Coo d’État | Character handoff
124 individual RGBA PNGs. No atlas slicing needed.
Paths in manifest.json are relative to this folder. Teams are light and beret.
Use the manifest order, or sort numbered files with the same team and action prefix.
Each 256 x 256 canvas includes intentional transparent padding. Keep the full
canvas and a fixed display size. Place (128,244) at the ground contact point.
Move the character in world space independently. Mirror about x=128 for leftward play.

walk        12 frames, loop every 600 ms
flap         8 frames, loop every 400 ms
fowlitzer   10 frames, play once over 1200 ms, then switch to idle
poses        4 static choices per squad, no automatic sequence

For walk and flap, ms is the duration of each frame. For fowlitzer, ms is an
array of individual durations. The default Fowlitzer sequence starts already
turned, with the beak on the left. The flash is drawn into frame 06 at 600 ms.
Keep the same mirror setting throughout the sequence, including the glance back.
Use flap_01 as the wings-up still. The poses folder includes idle, fowlitzer_ready,
grenade_hold and grenade_raise. The last two are poses, not a full throw cycle.

Version 3 includes the earlier set with both Fowlitzer frame 07 images replaced.
The head puffs are removed. Frame 08 retains a wisp at the cartoon cannon.

Additional sequences per team
grenade_throw   8 frames. The grenade leaves the wing at the start of frame 05
                (370 ms). Draw a separate moving game sprite from that point.
shotgun         8 frames. Flash is part of frame 04 (360 ms).
rocket_mount    4 frames. Plays once for 670 ms. Then switch to rocket_flight.
rocket_flight   4 frames. Loop, 90 ms per frame. Move the combined pigeon and
                rocket in game space. Both the rocket and exhaust are drawn in.

Shared sequences in manifest.shared
care_drift      Loop 4 frames while moving down in game space.
care_land       Switch on ground contact, stop translating, play 4 frames once
                and hold frame 04 for the resting crate.

All times are suggested durations in milliseconds. Numbers in ms are uniform
frame durations. Arrays list durations in playback order. The GIF is a compact
preview with shortened holds. It does not implement game physics or movement.
