#pragma once
#include <Arduino.h>

// ============================================================
//  notes.h - long notes + links for revision (v3.23)
//
//  Notes live in the otherwise unused "spiffs" flash partition
//  (128 KB with min_spiffs.csv), formatted as LittleFS. They are
//  NOT in NVS (which is only 20 KB and shared with the alarms,
//  tasks and settings) and a firmware update never touches them.
//
//  One file per note:  /n_<id>.txt   line 1 = title, rest = body.
//  Notes stay on the buddy; they are not synced to the cloud.
//
//  A note can also belong to a reminder / alarm / task: its id is then
//  "al-<alarm id>" or "tk-<task id>". Nothing is stored in the alarm or task
//  itself, so the alarm / task formats and the cloud sync are untouched; the
//  note simply shows up in the Notes list as well.
// ============================================================

#define NOTE_MAX_COUNT   40       // how many notes at most
#define NOTE_MAX_BODY    12000    // bytes of body text per note
#define NOTE_TITLE_LEN   64       // 63 visible bytes
#define NOTE_ID_LEN      20       // plain id 10 hex chars, or "al-"/"tk-" + alarm/task id

struct NoteMeta {
  char     id[NOTE_ID_LEN];
  char     title[NOTE_TITLE_LEN];
  char     preview[72];
  uint32_t size;                  // body bytes
};

// error codes of noteWrite()
enum { NOTE_OK = 0, NOTE_BAD = 1, NOTE_FULL = 2, NOTE_TOO_MANY = 3,
       NOTE_IO = 4, NOTE_NOT_FOUND = 5, NOTE_TOO_BIG = 6 };

bool  notesBegin();               // mount (formats the partition on first use)
bool  notesReady();
// fills out[] with at most cap notes (oldest first); q (optional) keeps only
// notes whose title or body contains it (case-insensitive). returns the count.
int   notesList(NoteMeta* out, int cap, const char* q);
int   notesCount();
bool  noteRead(const char* id, String& title, String& body);
// id in = existing id (update) or "" (create); idOut receives the id used.
// An "al-..." / "tk-..." id that does not exist yet is created under that id.
int   noteWrite(const char* idIn, const String& title, const String& body, char idOut[NOTE_ID_LEN]);
bool  noteRemove(const char* id);
void  notesUsage(size_t& total, size_t& used);
