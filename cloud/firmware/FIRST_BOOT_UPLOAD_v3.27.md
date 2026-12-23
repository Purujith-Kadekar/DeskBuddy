# v3.27.0 - first-boot upload, then cloud mode

On the FIRST boot of this firmware (once, remembered in flash as `cmig3`):

1. The buddy offers EVERYTHING it holds to the cloud: every alarm, reminder and task, as "add" operations.
   - an entry the cloud does not have is ADDED;
   - an entry the cloud already has is left exactly as the cloud has it (never overwritten);
   - alarms that can never ring again are skipped.
2. Only after the cloud answers `ok` AND says it understands "add" (`"caps":"add"`, web app v1.5.3+) does
   the buddy switch to cloud mode and replace its lists with the cloud's next-30 window.
   If the upload is not confirmed (wrong key, no Wi-Fi, old web app) it changes NOTHING, keeps its own lists,
   prints `[CLOUD] first-boot upload not confirmed ...` on the serial port and tries again.
3. Notes saved on the buddy are moved to the cloud one by one and deleted locally only after the cloud said OK
   (`[NOTES] move <id> to the cloud: 200`).

Needs: Mnemosyne web app v1.5.3 deployed FIRST, `CLOUD_BASE_URL` + `CLOUD_API_KEY` set, then
`write_flash 0x10000 firmware.bin` (no erase).

Also fixed: v3.26 declared its window variables after first use in `cloudsync.cpp` (it would not compile).
The new `cloudsync.cpp` was syntax-checked in full on a PC.
