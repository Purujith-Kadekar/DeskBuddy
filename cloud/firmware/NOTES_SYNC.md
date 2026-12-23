# Notes sync (v3.24.1, built+flashed 2026-12-09)
- Buddy note write -> POST {BASE}/api/notes with X-Api-Key (same auth as /api/sync).
- Buddy note delete -> DELETE {BASE}/api/notes?id=<id>.
- One-way only: NO pull from web. Device notes are never overwritten or cleared.
- Cloud config (CLOUD_BASE_URL / CLOUD_API_KEY / Wi-Fi) injected only for the
  build; this source keeps placeholders (md5 8574369cd27996f514871a1bffee1dd3).
- Flashed with write_flash 0x10000 firmware.bin only - notes/NVS preserved.
No Mnemosyne webapp changes needed: v1.1 already provides /api/notes.
