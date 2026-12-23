# v3.23.0 - Notes + daily reminders with a date window

Based on v3.21.6 (the restored build). Only these things changed.

## 1. Daily / weekly alarms and reminders can have a start and an end date
- Editor: when "Daily" or "Weekly" is selected there are two switches,
  "Start on a date" and "Stop after a date". Use one, both or neither.
  Both days are inclusive. Neither = exactly the old behaviour.
- `include/alarms.h`, `src/alarms.cpp`: `Alarm` grew 56 -> 64 bytes
  (fromYear/Month/Day, toYear/Month/Day; year 0 = not set).
  Saved alarms are migrated automatically (layout v3 -> v4), nothing is lost.
  `alarmsCheck()` and `alarmNextFire()` respect the window; a finished window
  shows as "expired".
- `src/webapi.cpp`: alarm JSON has `"from"` / `"until"` ("YYYY-MM-DD" or "").
  A request WITHOUT those keys leaves an existing window untouched.
- `src/cloudsync.cpp`: sends/reads `from` / `until`. If the Vercel server does
  not store these two fields, the device keeps its own window when a cloud
  copy comes back without one.
- Web UI: calendar, list and day view only show the alarm on days inside the
  window; the on/off switch keeps the window.

## 2. Notes (long text + links for revision)
- New Planner view "Notes": search, + Note, tap to read (links are clickable),
  Edit, Delete. Up to 12000 characters per note, 40 notes, limited by the
  128 KB flash partition (every note uses at least 4 KB, so roughly 25-30 small
  notes). The page shows how much storage is used.
- `src/notes.cpp`, `include/notes.h`: LittleFS on the existing "spiffs"
  partition. Partition table is NOT changed, so OTA still works and a
  firmware update never erases notes. NVS (alarms/tasks/settings) is untouched.
- API: `GET /api/notes[?q=]`, `GET /api/note?id=`, `POST /api/note`,
  `DELETE /api/note?id=`.
- Notes stay on the buddy; they are not part of the cloud sync.

## 3. Notes inside alarms, reminders and tasks
- The alarm/reminder editor and the task editor each have a "Notes" box
  (long text, links). It is saved as a normal note with id `al-<alarm id>` or
  `tk-<task id>`, so it also appears in the Notes view with an
  "alarm / reminder" or "task" badge. Edit it from either place - it is the same note.
- Nothing is added to the alarm/task records or the cloud sync format.
- Emptying the box in the editor deletes that note. Deleting the alarm/task
  keeps its note in Notes (delete it there if you don't need it).

## Other
- Fixed: the task editor popup (`#tmodal`) had no CSS; it now uses the same
  popup style as the alarm editor.
- `BUDDY_VERSION` 3.23.0, `platformio.ini`: `board_build.filesystem = littlefs`.
- `src/webui.cpp` regenerated from `tools/webui.html` with `tools/gen_webui.py`.
