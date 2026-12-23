# v3.25.0 - notes live in the cloud only

Why: the buddy's notes partition is only 128 KB, and every note you never delete would
eventually fill it. Now the buddy stores NO notes at all.

## How it works
- Every note is one Firestore document on Mnemosyne (`notes/<id>`) plus a small index
  (`planner/notes_index`) - so the only limit is your Firebase storage, not 128 KB / 1 MiB.
- The Notes view on the buddy's page asks the buddy; the buddy asks `{CLOUD_BASE_URL}/api/notes`
  (same X-Api-Key as the planner sync) and passes the answer back. Nothing is saved on the buddy.
- Write notes in the Mnemosyne web app while the buddy is off: they are simply there the next
  time you open the buddy's Notes view. Notes attached to an alarm / reminder / task use the same
  ids on both sides (`al-<id>`, `tk-<id>`).
- Needs WiFi + cloud. Offline, the Notes view says so (alarms and the face still work).
- The buddy shows / edits at most 12 000 characters of a note. A longer note (the web app allows
  100 000) is shown cut, with a notice, and the Edit button is hidden so a cut copy can never
  overwrite the full note.
- A note request holds the buddy for 1-3 seconds (it opens a secure connection); the planner sync
  and the notes share one connection at a time so the C3 never runs out of RAM.

## Notes already on the buddy
v3.23 - v3.24.1 kept notes in the flash. About 20 s after the first planner sync, the buddy
moves every one of them to the cloud (one per ~8 s) and deletes the local copy only after the
cloud answered OK. The log shows `[NOTES] move <id> to the cloud: 200` and finally
`all local notes are in the cloud now`.

## Deploy order
1. Deploy Mnemosyne v1.2 first (the buddy needs its new /api/notes).
2. Then flash this firmware (`write_flash 0x10000 firmware.bin` keeps your settings).

## Changed files
`src/cloudsync.cpp` / `include/cloudsync.h` (cloudNotesRequest, one-connection mutex, migration),
`src/webapi.cpp` (the four note routes are now proxies), `tools/webui.html` + `src/webui.cpp`
(texts, cut-off notes), `include/config.h` (3.25.0). `src/notes.cpp` is kept only for the migration.
