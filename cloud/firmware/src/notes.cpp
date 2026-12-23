#include "notes.h"
#include <LittleFS.h>
#include <time.h>

static bool ready = false;

static bool isHex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }

// "al-" / "tk-" + the id of an alarm / task ('L' or 'V' + lowercase hex)
static bool isLinked(const char* id) {
  if (!id || strlen(id) < 5) return false;
  if (strncmp(id, "al-", 3) != 0 && strncmp(id, "tk-", 3) != 0) return false;
  if (id[3] != 'L' && id[3] != 'V') return false;
  for (const char* p = id + 4; *p; p++) if (!isHex(*p)) return false;
  return strlen(id) <= NOTE_ID_LEN - 1;
}

static bool idValid(const char* id) {
  if (!id) return false;
  if (isLinked(id)) return true;
  size_t n = strlen(id);
  if (n < 6 || n > 12) return false;
  for (size_t i = 0; i < n; i++) if (!isHex(id[i])) return false;
  return true;
}

static String pathOf(const char* id) { return String("/n_") + id + ".txt"; }

bool notesBegin() {
  // formatOnFail: the partition has never held anything (the firmware keeps all
  // its data in NVS), so the very first boot formats it once
  ready = LittleFS.begin(true, "/littlefs", 8, "spiffs");
  Serial.printf("[NOTES] storage %s (%u/%u bytes used)\n", ready ? "ready" : "UNAVAILABLE",
                ready ? (unsigned)LittleFS.usedBytes() : 0u, ready ? (unsigned)LittleFS.totalBytes() : 0u);
  return ready;
}

bool notesReady() { return ready; }

void notesUsage(size_t& total, size_t& used) {
  total = used = 0;
  if (!ready) return;
  total = LittleFS.totalBytes();
  used = LittleFS.usedBytes();
}

// reads the first line (title) of an open file; leaves the file at the body start
static void readTitle(File& f, char* out, size_t cap) {
  size_t j = 0;
  while (f.available()) {
    int c = f.read();
    if (c < 0 || c == '\n') break;
    if (c == '\r') continue;
    if (j < cap - 1) out[j++] = (char)c;
  }
  out[j] = 0;
}

static String lower(const String& s) { String t = s; t.toLowerCase(); return t; }

static bool listFiles(String* names, int cap, int& n) {
  n = 0;
  File root = LittleFS.open("/");
  if (!root) return false;
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    String nm = f.name();
    int sl = nm.lastIndexOf('/');
    if (sl >= 0) nm = nm.substring(sl + 1);
    if (!nm.startsWith("n_") || !nm.endsWith(".txt")) continue;
    if (n < cap) names[n++] = nm;
  }
  // oldest first (ids start with the creation time in hex)
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && names[j - 1] > names[j]; j--) { String t = names[j]; names[j] = names[j - 1]; names[j - 1] = t; }
  return true;
}

int notesCount() {
  if (!ready) return 0;
  String names[NOTE_MAX_COUNT + 4];
  int n = 0;
  listFiles(names, NOTE_MAX_COUNT + 4, n);
  return n;
}

int notesList(NoteMeta* out, int cap, const char* q) {
  if (!ready) return 0;
  static String names[NOTE_MAX_COUNT + 4];
  int n = 0;
  if (!listFiles(names, NOTE_MAX_COUNT + 4, n)) return 0;
  String ql = (q && q[0]) ? lower(String(q)) : String("");
  int cnt = 0;
  for (int i = 0; i < n && cnt < cap; i++) {
    File f = LittleFS.open("/" + names[i], "r");
    if (!f) continue;
    NoteMeta& m = out[cnt];
    memset(&m, 0, sizeof(m));
    String id = names[i].substring(2, names[i].length() - 4);
    strncpy(m.id, id.c_str(), NOTE_ID_LEN - 1);
    readTitle(f, m.title, sizeof(m.title));
    String body;
    bool need = ql.length() > 0;
    if (need) {
      body.reserve(f.size());
      while (f.available()) body += (char)f.read();
    } else {
      size_t j = 0;
      while (f.available() && j < sizeof(m.preview) - 1) {
        int c = f.read();
        if (c < 0) break;
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        m.preview[j++] = (char)c;
      }
      m.preview[j] = 0;
    }
    m.size = (uint32_t)f.size();
    f.close();
    if (need) {
      if (lower(String(m.title)).indexOf(ql) < 0 && lower(body).indexOf(ql) < 0) continue;
      size_t j = 0;
      for (size_t k = 0; k < body.length() && j < sizeof(m.preview) - 1; k++) {
        char c = body[k];
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        m.preview[j++] = c;
      }
      m.preview[j] = 0;
    }
    cnt++;
  }
  return cnt;
}

bool noteRead(const char* id, String& title, String& body) {
  if (!ready || !idValid(id)) return false;
  File f = LittleFS.open(pathOf(id), "r");
  if (!f) return false;
  char t[NOTE_TITLE_LEN];
  readTitle(f, t, sizeof(t));
  title = t;
  body = "";
  body.reserve(f.available());
  while (f.available()) body += (char)f.read();
  f.close();
  return true;
}

static size_t roundBlock(size_t n) { return ((n + 4095) / 4096) * 4096; }

int noteWrite(const char* idIn, const String& titleIn, const String& body, char idOut[NOTE_ID_LEN]) {
  if (!ready) return NOTE_IO;
  idOut[0] = 0;
  if (body.length() > NOTE_MAX_BODY) return NOTE_TOO_BIG;
  // title: single line, trimmed, capped
  String title = titleIn;
  title.replace("\r", " "); title.replace("\n", " ");
  title.trim();
  if (title.length() >= NOTE_TITLE_LEN) title = title.substring(0, NOTE_TITLE_LEN - 1);
  if (!title.length() && !body.length()) return NOTE_BAD;
  if (!title.length()) title = "Untitled";

  String id;
  size_t oldSize = 0;
  if (idIn && idIn[0]) {
    if (!idValid(idIn)) return NOTE_BAD;
    File o = LittleFS.open(pathOf(idIn), "r");
    if (o) { oldSize = o.size(); o.close(); }
    else if (isLinked(idIn)) {                         // first note of a reminder / task
      if (notesCount() >= NOTE_MAX_COUNT) return NOTE_TOO_MANY;
    } else return NOTE_NOT_FOUND;
    id = idIn;
  } else {
    if (notesCount() >= NOTE_MAX_COUNT) return NOTE_TOO_MANY;
    time_t now = time(nullptr);
    if (now < 100000) now = (time_t)(millis() / 1000);            // clock not set yet
    for (int tries = 0; tries < 20; tries++) {
      char b[NOTE_ID_LEN];
      snprintf(b, sizeof(b), "%08x%02x", (unsigned)(uint32_t)now, (unsigned)(random(256)));
      if (!LittleFS.exists(pathOf(b))) { id = b; break; }
    }
    if (!id.length()) return NOTE_IO;
  }

  // space check: littlefs works in 4 KB blocks and needs a little slack
  size_t need = roundBlock(title.length() + 1 + body.length()) + 8192;
  size_t freeB = LittleFS.totalBytes() - LittleFS.usedBytes();
  size_t back = roundBlock(oldSize);
  if (need > freeB + back) return NOTE_FULL;

  File f = LittleFS.open(pathOf(id.c_str()), "w");
  if (!f) return NOTE_IO;
  bool ok = f.print(title) == title.length() && f.write('\n') == 1;
  if (ok && body.length()) ok = f.write((const uint8_t*)body.c_str(), body.length()) == body.length();
  f.close();
  if (!ok) return NOTE_IO;
  strncpy(idOut, id.c_str(), NOTE_ID_LEN - 1);
  idOut[NOTE_ID_LEN - 1] = 0;
  return NOTE_OK;
}

bool noteRemove(const char* id) {
  if (!ready || !idValid(id)) return false;
  return LittleFS.remove(pathOf(id));
}
