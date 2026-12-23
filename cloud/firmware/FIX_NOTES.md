# Fixes in this v3.23.1 build (flashed 2026-12-07)
1. NO HANDS: handsDraw() is a no-op; handPose state and "hands" fields in
   web/serial FACE commands removed. No arms, no arm/elbow lines.
2. NO VENTUNO TELEMETRY: reportGesture() and its [TOUCH] USB writes removed;
   TTP223 toggle-mode serial print removed. Gestures still drive the buddy
   locally; nothing is streamed to the host.
3. REMINDERS RING ONCE: ringTimeoutTick() no longer auto-snoozes reminders.
   Alarms keep their escalation.
4. NOTES: notes.cpp / notes UI retained (v3.23.1 feature).
wifi_credentials.h is the placeholder (md5 8574369cd27996f514871a1bffee1dd3);
real values were used only for the build and restored afterwards.
Flashed with write_flash 0x10000 firmware.bin only - NVS preserved.
