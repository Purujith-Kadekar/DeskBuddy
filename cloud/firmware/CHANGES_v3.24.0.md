# v3.24.0 - the HUMAN face

Based on v3.23.1 (the FIXED source). Notes, reminders with start/end dates and
everything else are unchanged. NEW: a complete redesign of the face.

## What you will notice
- **A new face style, "Human"** (now the default - once; the 6 classic eye styles are
  still in the menu / web app). Eyes with a white sclera, a dark **iris** that glides with
  the gaze, **catch-lights**, real **upper and lower eyelids** (with a lid crease when
  sleepy), **eyebrows**, **cheeks** that push the lower lid up when smiling, soft
  **blush**, and a mouth built from **corner lifts, an opening, teeth and tongue**.
- **81 emotions** (the original 41, redrawn for the human face, plus 40 new ones):
  content, joy, amused, excited, proud, relieved, hopeful, curious, attentive,
  skeptical, worried, anxious, scared, terrified, disgusted, contempt, annoyed,
  frustrated, furious, sulky, sorry, embarrassed, flustered, flirty, affection, melt,
  hurt, teary, lonely, tired, exhausted, sigh, sneeze, determined, concentrate, awe,
  gloomy, playful, grumble, listening. Every old name still works (serial `FACE`,
  web app, Ventuno Q), and the new names work the same way.
  Contact sheets: `docs/faces/human_sheet_1..4.png`.
- **Layered, felt animation**: when the emotion changes the brows move first, the
  eyes and lids follow, the iris and the mouth arrive last (with a little overshoot),
  the head tilts slowly. The lids follow the gaze (looking down lowers the upper
  lid), the face never stands perfectly still (idle sway), the mouth and brows shift a
  little with the gaze (a touch of 3-D), closed eyes show a lash line, blinks sweep
  the upper lid down.
- **More human behaviour** (`src/app.cpp`): feelings now *drift* instead of jumping
  (the next idle face is chosen near the current one in valence / arousal; a rare
  surprise still happens), the eyes return to the viewer often (eye contact), a big
  glance or a change of feeling usually comes with a blink, looking down is a gaze
  option (`F_LOOK_DOWN`: lonely, concentrate).
- Every personality (balanced, dramatic, silent, active, romantic, grumpy, sleepy) has
  a new set of emotions, scenes and pet reactions built from the new faces.
- 3 new little voices: curious ("hm?"), scared ("eep"), sneeze.

## Files
- `tools/human_emotions.py`  - ALL 81 emotions as "facial muscle" numbers. Edit, then run
  `python3 tools/gen_faces.py`.
- `src/faces_human.inc` (C++) and `tools/face_renderer.js` (the web page's live mirror)
  draw the face from the same numbers; I checked them pixel by pixel for all 81
  emotions in several sizes and moods - they are identical.
- `include/animations.h` / `src/animations.cpp`: the rig got brow / iris / mouth springs.
- `src/settings.cpp`: the Human style becomes the default ONCE (NVS flag `face2`).
- Classic styles 0-5: pixel-identical to v3.23.

## Not tested on the device
The firmware was not compiled with PlatformIO (no toolchain here). The drawing, the
animation rig and the generated tables were compiled and run on a PC with a stand-in
for the display library; `src/app.cpp`, `src/settings.cpp` and `src/audio.cpp` edits
are small but have not been compiled.

## v3.24.1 - cloud sync reader fixed (important if cloud sync is on)
Found while reading the Mnemosyne web app: the buddy's reader for the server's reply
(`src/cloudsync.cpp`) could not parse ANY alarm or task from the cloud - it choked on the
opening `{` of each entry and on numbers / true / false values - and an unreadable reply was
then treated as "the cloud has nothing", which replaces the buddy's own lists with empty
ones. Fixed (leading `{`, non-string values), and a reply with entries that cannot be read
at all is now ignored instead of wiping the buddy. Tested against the exact JSON the
Mnemosyne server sends (alarm with from/until, task with done:false).
