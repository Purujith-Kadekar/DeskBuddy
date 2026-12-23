# v3.26.0 - alarms, reminders and tasks: the cloud keeps them all, the buddy only the next ones

Problem: the buddy has 32 slots for alarms and 32 for tasks, and the cloud had the same cap, so
"alarm list full" came quickly. Now:

- **Mnemosyne v1.4 holds up to 30 000 alarms/reminders and 30 000 tasks (one Firestore document each).**
- **The buddy asks for a window**: `GET /api/sync?...&win=30&today=YYYY-MM-DD` (and `win` / `today` in
  the POST). The cloud answers with the 30 alarms that ring first (daily / weekly ones are always in;
  finished ones and ones whose start date is far away stay in the cloud) and the 30 most relevant tasks.
  The buddy's flash therefore never holds more than 32 of each, however many you create.
- The window is re-requested **every 6 hours** and whenever something changes, using the buddy's own
  local date, so far-away alarms come down in time. The buddy keeps ringing from its local copy
  when the Wi-Fi is down (the next days are always local).
- **Adding on the buddy when its 32 slots are full**: it lets go of the entry that rings farthest away
  (finished / switched-off first) - locally only, the cloud still has it.
- The buddy's List page says "the cloud holds N alarms and M tasks" when it shows fewer.

## Good to know
- An alarm you create on the buddy that is far in the future disappears from the buddy's list after
  the next sync (about 20 s): it is safe in the cloud and comes back when its day gets close.
- Reliable limit: if you put more than ~30 one-shot reminders on the SAME day, the ones beyond the
  30th are only fetched at the next 6-hourly refresh. Put real crowds of reminders into daily /
  weekly ones or spread them over the days.
- Deploy Mnemosyne v1.4 first. (An older server ignores `win`, sends everything and the buddy refuses
  a list longer than 32 - it keeps what it has.)
- Other clients (Ventuno Q) that call GET /api/sync WITHOUT `win` still receive the complete list.

Files: `src/cloudsync.cpp`, `include/cloudsync.h`, `src/alarms.cpp`, `src/tasks.cpp`, `src/webapi.cpp`,
`tools/webui.html` + `src/webui.cpp`, `include/config.h`.

## Works with Mnemosyne v1.4 / v1.5
The buddy's requests (`rev`, `win=30`, `today=`) are answered by the v1.4 server from indexed queries, so
20 000 entries cost the buddy the same as 20, and the v1.5 cleanup removes expired alarms/reminders after
30 days (the buddy already ignores finished ones). No firmware change was needed for v1.4 / v1.5.
Deploy order: Mnemosyne first, then flash this firmware.
