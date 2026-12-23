// ============================================================
//  cloudsync.cpp - the Vercel sync client (DeskBuddy v3.20)
//
//  Runs as its own background task (same recipe as weather.cpp),
//  so a slow HTTPS exchange never stalls the face animation or
//  the web server. The planner data model is tiny (max 32 + 32
//  entries), which keeps the whole-state JSON small enough to
//  build and parse in a few String buffers.
//
//  Firebase/Firestore cost discipline (the user's requirement):
//  - poll     : GET with rev -> 1 read, or 0 reads (304 reply)
//  - a change : POST ops     -> 1 read + 1 write (transaction)
//  - whole-document writes only: no partial updates, ever
//
//  Concurrency model (single core, two tasks):
//  - the cloud task  : HTTP + parse, writes STAGING buffers, then
//                      raises applyRequest
//  - the main loop   : cloudTick() copies staging out, swaps the
//                      live lists and saves NVS between frames
//  - the op queue    : written by web handlers (main loop) and
//                      read/advanced by the cloud task, both under
//                      a portMUX critical section
// ============================================================
#include "cloudsync.h"
#include "config.h"
#include "jsonutil.h"
#include "alarms.h"
#include "tasks.h"
#include "notes.h"
#include "app.h"
#include "audio.h"
#include "ota.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

// ---------------- shared state ----------------

static volatile CloudState state = CL_OFF;
static volatile uint32_t lastOk = 0;
static volatile uint32_t rev = 0;
static volatile bool syncFlag = false;       // "poll again now"
static bool seeded = false;                  // local data uploaded once
// the window state (v3.26) is used by stageReply() below, so it is declared up here
static int winKey = 0;                      // winStamp() the lists were last windowed for
static int totalAlarms = -1, totalTasks = -1;
static int winStamp();

#define OP_QUEUE_MAX 12
#define OP_MAX_LEN   300
static char opQueue[OP_QUEUE_MAX][OP_MAX_LEN];
static volatile uint8_t opCount = 0;

static Alarm newAlarms[MAX_ALARMS];          // staging (cloud task -> main loop)
static Task  newTasks[MAX_TASKS];
static volatile int newAlarmN = 0, newTaskN = 0;
static volatile uint32_t newRev = 0;
static volatile bool applyRequest = false;
static portMUX_TYPE syncMux = portMUX_INITIALIZER_UNLOCKED;

// ---------------- id helper ----------------

// 'L'/'V' + lowercase hex, 2..12 chars - matches the server's id rule
static bool idOk(const String& s) {
  if (s.length() < 2 || s.length() > 12) return false;
  if (s[0] != 'L' && s[0] != 'V') return false;
  for (size_t i = 1; i < s.length(); i++) {
    char c = s[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return true;
}

// ---------------- op queue ----------------

void cloudEnqueueOp(const char* json) {
  if (state == CL_OFF) return;
  portENTER_CRITICAL(&syncMux);
  if (opCount < OP_QUEUE_MAX) {
    strncpy(opQueue[opCount], json, OP_MAX_LEN - 1);
    opQueue[opCount][OP_MAX_LEN - 1] = 0;
    opCount = (uint8_t)(opCount + 1);
  } else {
    // queue full: drop the oldest, keep the newest, and force a full
    // re-read afterwards so the local view cannot drift
    for (int i = 1; i < OP_QUEUE_MAX; i++) strcpy(opQueue[i - 1], opQueue[i]);
    strncpy(opQueue[OP_QUEUE_MAX - 1], json, OP_MAX_LEN - 1);
    opQueue[OP_QUEUE_MAX - 1][OP_MAX_LEN - 1] = 0;
    syncFlag = true;
  }
  state = CL_PENDING;
  portEXIT_CRITICAL(&syncMux);
}

int cloudQueuedOps() { return opCount; }

// ---------------- entry <-> JSON ----------------
// The wire format is EXACTLY the device web API's alarm/task shape, so the
// Vercel app, the buddy's own web UI and the Ventuno Q all speak one dialect:
//
//   alarm: {"id","enabled","type","kind","time","date","weekdays","melody","label"}
//   task : {"id","title","date","end","time","done"}

static void alarmToJson(const Alarm& a, String& s) {
  char date[24] = "";
  if (a.kind == AK_ONCE || a.kind == AK_COUNTDOWN)
    snprintf(date, sizeof(date), "%04u-%02u-%02u",
             (unsigned)a.year, (unsigned)a.month, (unsigned)a.day);
  char from[16] = "", until[16] = "";           // v3.23: optional active window
  if (a.fromYear) snprintf(from, sizeof(from), "%04u-%02u-%02u",
                           (unsigned)a.fromYear, (unsigned)a.fromMonth, (unsigned)a.fromDay);
  if (a.toYear)   snprintf(until, sizeof(until), "%04u-%02u-%02u",
                           (unsigned)a.toYear, (unsigned)a.toMonth, (unsigned)a.toDay);
  char b[280];
  snprintf(b, sizeof(b),
    "{\"id\":\"%s\",\"enabled\":%s,\"type\":\"%s\",\"kind\":\"%s\",\"time\":\"%02u:%02u\","
    "\"date\":\"%s\",\"weekdays\":%u,\"melody\":%u,\"label\":\"%s\","
    "\"from\":\"%s\",\"until\":\"%s\"}",
    a.id, a.enabled ? "true" : "false", a.type == AT_REMINDER ? "reminder" : "alarm",
    a.kind == AK_ONCE ? "once" : a.kind == AK_DAILY ? "daily"
    : a.kind == AK_WEEKLY ? "weekly" : "countdown",
    (unsigned)a.hour, (unsigned)a.minute, date,
    (unsigned)a.weekdays, (unsigned)a.melody, a.label, from, until);
  s += b;
}

static void taskToJson(const Task& t, String& s) {
  char date[16], end[16], time[8];
  snprintf(date, sizeof(date), "%04u-%02u-%02u", (unsigned)t.year, (unsigned)t.month, (unsigned)t.day);
  if (t.hasEnd)
    snprintf(end, sizeof(end), "%04u-%02u-%02u", (unsigned)t.endYear, (unsigned)t.endMonth, (unsigned)t.endDay);
  else end[0] = 0;
  if (t.hour != TASK_NO_TIME) snprintf(time, sizeof(time), "%02u:%02u", (unsigned)t.hour, (unsigned)t.minute);
  else time[0] = 0;
  char b[180];
  snprintf(b, sizeof(b),
    "{\"id\":\"%s\",\"title\":\"%s\",\"date\":\"%s\",\"end\":\"%s\",\"time\":\"%s\",\"done\":%s}",
    t.id, t.title, date, end, time, t.done ? "true" : "false");
  s += b;
}

// builds a complete "alarm.put" / "task.put" op for the queue
static void putAlarmOp(const Alarm& a) {
  String j;
  alarmToJson(a, j);
  String op = String("{\"op\":\"alarm.put\",\"id\":\"") + a.id + "\",\"alarm\":" + j + "}";
  cloudEnqueueOp(op.c_str());
}
static void putTaskOp(const Task& t) {
  String j;
  taskToJson(t, j);
  String op = String("{\"op\":\"task.put\",\"id\":\"") + t.id + "\",\"task\":" + j + "}";
  cloudEnqueueOp(op.c_str());
}

// ---------------- tiny array/object walker ----------------

// extracts the "alarms":[...] or "tasks":[...] array text out of a reply
static bool arrayText(const String& body, const char* key, String& out) {
  String k = String("\"") + key + "\":[";
  int i = body.indexOf(k);
  if (i < 0) return false;
  int depth = 1, j = i + (int)k.length();
  int inStr = 0;
  while (j < (int)body.length() && depth > 0) {
    char c = body[j];
    if (inStr) { if (c == '\\') j++; else if (c == '"') inStr = 0; }
    else if (c == '"') inStr = 1;
    else if (c == '[' || c == '{') depth++;
    else if (c == ']' || c == '}') depth--;
    j++;
  }
  if (depth != 0) return false;
  out = body.substring(i + (int)k.length(), j - 1);      // inside the brackets
  return true;
}

// walks one  "key":"value"  pair starting at pos (both in/out)
static bool nextPair(const String& s, int& pos, String& key, String& val) {
  // the object text handed in starts with '{' (it is skipped here); before v3.24 that
  // made every cloud alarm / task fail to parse
  while (pos < (int)s.length() && (s[pos] == ',' || s[pos] == ' ' || s[pos] == '{')) pos++;
  if (pos >= (int)s.length()) return false;
  key = ""; val = "";
  if (s[pos] != '"') return false;                       // all our keys are strings
  int e = ++pos;
  while (e < (int)s.length() && s[e] != '"') { if (s[e] == '\\') e++; e++; }
  key = s.substring(pos, e);
  pos = e + 1;
  while (pos < (int)s.length() && s[pos] != ':') pos++;
  pos++;
  while (pos < (int)s.length() && s[pos] == ' ') pos++;
  if (pos >= (int)s.length()) return false;
  if (s[pos] != '"') {
    // numbers, true / false, null (the server sends "enabled":true, "weekdays":0,
    // "done":false ...). Before v3.24 only string values were understood, so every
    // alarm / task coming from the cloud failed to parse and was dropped.
    e = pos;
    while (e < (int)s.length() && s[e] != ',' && s[e] != '}' && s[e] != ' ') e++;
    val = s.substring(pos, e);
    pos = e;
    return true;
  }
  e = ++pos;
  while (e < (int)s.length() && s[e] != '"') { if (s[e] == '\\') e++; e++; }
  val = s.substring(pos, e);
  pos = e + 1;
  return true;
}

// parses ONE alarm object text into a struct. Same validation rules as the
// device web API (bad entries are dropped by the caller).
static bool parseAlarmObj(const String& o, Alarm& a) {
  memset(&a, 0, sizeof(a));
  String id, kind, type, timeStr, date, label, fromS, untilS;
  long enabled = 1, melody = 0, weekdays = 0;
  int pos = 0; String k, v;
  while (nextPair(o, pos, k, v)) {
    if      (k == "id")       id = v;
    else if (k == "kind")     kind = v;
    else if (k == "type")     type = v;
    else if (k == "time")     timeStr = v;
    else if (k == "date")     date = v;
    else if (k == "label")    label = v;
    else if (k == "from")     fromS = v;
    else if (k == "until")    untilS = v;
    else if (k == "enabled")  enabled = (v == "true") ? 1 : 0;
    else if (k == "melody")   melody = v.toInt();
    else if (k == "weekdays") weekdays = v.toInt();
  }
  sanitizeLabel(label, a.label, sizeof(a.label));
  if (idOk(id)) strncpy(a.id, id.c_str(), ALARM_ID_LEN - 1);
  a.enabled = enabled ? 1 : 0;
  a.type = (type == "reminder") ? AT_REMINDER : AT_ALARM;
  if (a.type == AT_REMINDER)   // reminders use the notification tones
    a.melody = (melody >= MEL_FIRST_NOTIFY && melody < MEL_COUNT) ? (uint8_t)melody : (uint8_t)MEL_NOTIFY;
  else                          // alarms use the alarm tones
    a.melody = (melody >= 0 && melody < MEL_FIRST_NOTIFY) ? (uint8_t)melody : (uint8_t)MEL_CLASSIC;
  a.weekdays = (uint8_t)(weekdays & 0x7F);

  if (kind == "daily") a.kind = AK_DAILY;
  else if (kind == "weekly") a.kind = AK_WEEKLY;
  else if (kind == "countdown") a.kind = AK_COUNTDOWN;
  else a.kind = AK_ONCE;

  uint8_t h, m;
  if (!parseHMStr(timeStr, h, m)) return false;
  a.hour = h; a.minute = m;
  if (a.kind == AK_ONCE || a.kind == AK_COUNTDOWN) {
    uint16_t y; uint8_t mo, da;
    if (!parseDateStr(date, y, mo, da) || !validDate(y, mo, da)) return false;
    a.year = y; a.month = mo; a.day = da;
  }
  if (a.kind == AK_WEEKLY && a.weekdays == 0) return false;
  if (a.kind == AK_DAILY || a.kind == AK_WEEKLY) {       // optional window (v3.23)
    uint16_t y; uint8_t mo, da;
    if (fromS.length() >= 10 && parseDateStr(fromS, y, mo, da) && validDate(y, mo, da)) {
      a.fromYear = y; a.fromMonth = mo; a.fromDay = da;
    }
    if (untilS.length() >= 10 && parseDateStr(untilS, y, mo, da) && validDate(y, mo, da)) {
      a.toYear = y; a.toMonth = mo; a.toDay = da;
    }
    if (a.fromYear && a.toYear &&
        ((uint32_t)a.toYear * 10000UL + a.toMonth * 100UL + a.toDay) <
        ((uint32_t)a.fromYear * 10000UL + a.fromMonth * 100UL + a.fromDay)) return false;
  }
  return true;
}

static bool parseTaskObj(const String& o, Task& t) {
  memset(&t, 0, sizeof(t));
  String id, title, date, end, timeStr;
  long done = 0;
  int pos = 0; String k, v;
  while (nextPair(o, pos, k, v)) {
    if      (k == "id")    id = v;
    else if (k == "title") title = v;
    else if (k == "date")  date = v;
    else if (k == "end")   end = v;
    else if (k == "time")  timeStr = v;
    else if (k == "done")  done = (v == "true") ? 1 : 0;
  }
  sanitizeLabel(title, t.title, sizeof(t.title));
  if (!t.title[0]) return false;
  if (idOk(id)) strncpy(t.id, id.c_str(), TASK_ID_LEN - 1);
  uint16_t y; uint8_t mo, da;
  if (!parseDateStr(date, y, mo, da) || !validDate(y, mo, da)) return false;
  t.year = y; t.month = mo; t.day = da;
  if (end.length() >= 10) {
    uint16_t ey; uint8_t emo, eda;
    if (!parseDateStr(end, ey, emo, eda) || !validDate(ey, emo, eda) ||
        ((uint32_t)ey * 10000UL + emo * 100UL + eda) <
        (uint32_t)y * 10000UL + mo * 100UL + da) return false;
    t.endYear = ey; t.endMonth = emo; t.endDay = eda;
    t.hasEnd = 1;
  }
  uint8_t h, m;
  if (parseHMStr(timeStr, h, m)) { t.hour = h; t.minute = m; }
  else { t.hour = TASK_NO_TIME; t.minute = 0; }
  t.done = done ? 1 : 0;
  return true;
}

// number of top-level objects inside an array text
static int arrayCount(const String& s) {
  int n = 0, depth = 0, inStr = 0, i = 0;
  while (i < (int)s.length()) {
    char c = s[i];
    if (inStr) { if (c == '\\') i++; else if (c == '"') inStr = 0; }
    else if (c == '"') inStr = 1;
    else if (c == '{') { if (depth++ == 0) n++; }
    else if (c == '}') depth--;
    i++;
  }
  return n;
}

// slices the n-th object text out of an array text
static bool arrayObjAt(const String& s, int want, String& out) {
  int depth = 0, inStr = 0, i = 0, n = -1, start = -1;
  while (i < (int)s.length()) {
    char c = s[i];
    if (inStr) { if (c == '\\') i++; else if (c == '"') inStr = 0; }
    else if (c == '"') inStr = 1;
    else if (c == '{') { if (depth++ == 0) { n++; start = i; } }
    else if (c == '}') { if (--depth == 0 && n == want) { out = s.substring(start, i + 1); return true; } }
    i++;
  }
  return false;
}

// ---------------- staging ----------------

// The cloud task waits until the main loop has drained the previous staging
// (max a few seconds: it runs every loop pass) before writing a new one.
static bool waitDrained(uint32_t maxMs) {
  uint32_t t0 = millis();
  while (applyRequest) {
    if (millis() - t0 > maxMs) return false;
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  return true;
}

// Parses a full sync reply body into the staging arrays. false = not usable.
static bool stageReply(const String& body) {
  if (!waitDrained(5000)) return false;
  long r = 0;
  if (!jInt(body, "rev", r)) return false;
  String at, tt;
  if (!arrayText(body, "alarms", at)) return false;
  if (!arrayText(body, "tasks", tt)) return false;
  if (arrayCount(at) > MAX_ALARMS || arrayCount(tt) > MAX_TASKS) return false;

  int na = 0, nt = 0;
  for (int i = 0; na < MAX_ALARMS; i++) {
    String o;
    if (!arrayObjAt(at, i, o)) break;
    if (parseAlarmObj(o, newAlarms[na])) na++;
  }
  for (int i = 0; nt < MAX_TASKS; i++) {
    String o;
    if (!arrayObjAt(tt, i, o)) break;
    if (parseTaskObj(o, newTasks[nt])) nt++;
  }
  // never replace the device's lists with NOTHING when the server sent entries we could
  // not read at all (that would silently wipe every alarm / task on the buddy)
  if ((arrayCount(at) > 0 && na == 0) || (arrayCount(tt) > 0 && nt == 0)) return false;
  newAlarmN = na; newTaskN = nt; newRev = (uint32_t)r;
  winKey = winStamp();
  { int p = body.indexOf("\"totalAlarms\":"); if (p >= 0) totalAlarms = body.substring(p + 14).toInt();
    p = body.indexOf("\"totalTasks\":");  if (p >= 0) totalTasks  = body.substring(p + 13).toInt(); }
  applyRequest = true;                          // main loop swaps it in
  return true;
}

// ---------------- HTTP ----------------

static void addAuth(HTTPClient& http) {
  if (strlen(CLOUD_API_KEY) > 0)
    http.addHeader("X-Api-Key", CLOUD_API_KEY);   // must match SYNC_API_KEY in Vercel
}

// ---------------- the window (v3.26) ----------------
// The cloud keeps hundreds of alarms / tasks; the buddy has 32 slots of flash. It therefore asks for
// "the next CLOUD_WIN entries" together with its local date, and the cloud sends only those. Anything
// farther away stays in the cloud and comes down when its day gets close: the buddy re-asks every 6 hours.
#define CLOUD_WIN 30
// today's local date as YYYYMMDD (0 while the clock is not set); iso gets "YYYY-MM-DD"
static int todayKey(char* iso) {
  time_t t = time(nullptr);
  if (t < 1700000000) { if (iso) iso[0] = 0; return 0; }
  struct tm tm;
  localtime_r(&t, &tm);
  if (iso) snprintf(iso, 11, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
  return (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday;
}
// changes every 6 hours: the window is re-requested then even if nothing was edited, so alarms that
// were too far away to hold come down in time (and ones that already rang make room)
static int winStamp() {
  time_t t = time(nullptr);
  if (t < 1700000000) return 0;
  struct tm tm;
  localtime_r(&t, &tm);
  return ((tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday) * 4 + tm.tm_hour / 6;
}
int cloudTotalAlarms() { return totalAlarms; }
int cloudTotalTasks()  { return totalTasks; }

static bool cloudGet() {
  char iso[11];
  int tk = todayKey(iso);
  // a new local day: ask for the whole window again even if the revision did not change
  int stamp = winStamp();
  long askRev = (stamp && winKey != stamp) ? -1L : (long)rev;
  String url = String(CLOUD_BASE_URL) + "/api/sync?dev=deskbuddy&rev=" + String(askRev) + "&win=" + String(CLOUD_WIN);
  if (tk) url += String("&today=") + iso;
  WiFiClientSecure client;
  client.setInsecure();                       // same policy as the weather client
  HTTPClient http;
  http.useHTTP10(true);
  http.setConnectTimeout(7000);
  http.setTimeout(12000);
  if (!http.begin(client, url)) return false;
  addAuth(http);
  int code = http.GET();
  if (code == 304) { http.end(); return true; }          // nothing new
  if (code != 200) {
    Serial.printf("[CLOUD] GET failed: %d\n", code);
    http.end();
    return false;
  }
  String body = http.getString();
  http.end();
  if (!stageReply(body)) {
    Serial.println("[CLOUD] bad GET body");
    return false;
  }
  return true;
}

static bool cloudPush() {
  // copy the batch out (the queue may grow while we talk)
  char batch[OP_QUEUE_MAX][OP_MAX_LEN];
  int n;
  portENTER_CRITICAL(&syncMux);
  n = opCount;
  for (int i = 0; i < n; i++) strcpy(batch[i], opQueue[i]);
  portEXIT_CRITICAL(&syncMux);
  if (n == 0) return true;

  char iso[11];
  int tk = todayKey(iso);
  String body = "{\"dev\":\"deskbuddy\",\"baseRev\":" + String((unsigned)rev) + ",\"win\":" + String(CLOUD_WIN);
  if (tk) body += String(",\"today\":\"") + iso + "\"";
  body += ",\"ops\":[";
  for (int i = 0; i < n; i++) {
    if (i) body += ",";
    body += batch[i];
  }
  body += "]}";

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.useHTTP10(true);
  http.setConnectTimeout(7000);
  http.setTimeout(12000);
  if (!http.begin(client, String(CLOUD_BASE_URL) + "/api/sync")) return false;
  addAuth(http);
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(body);
  if (code != 200 && code != 409) {
    Serial.printf("[CLOUD] POST failed: %d\n", code);
    http.end();
    return false;
  }
  String resp = http.getString();
  http.end();

  if (code == 409) {
    // stale baseRev (someone else wrote first): stage the fresh state; our
    // ops stay queued and are re-sent on top of the new rev next round
    Serial.println("[CLOUD] 409 - re-syncing before pushing again");
    if (!stageReply(resp)) return false;
    return false;                             // not a success: retry soon
  }
  if (!stageReply(resp)) return false;        // reply carries the post-op state
  portENTER_CRITICAL(&syncMux);
  int sent = n;                               // drop exactly the ops we sent
  for (int i = sent; i < opCount; i++) strcpy(opQueue[i - sent], opQueue[i]);
  opCount = (uint8_t)(opCount - sent);
  portEXIT_CRITICAL(&syncMux);
  return true;
}

// first contact: if the cloud document is empty and we have local data,
// upload ours (one POST, one op per entry) so nothing is lost
// ---------------- the ONE-TIME upload (v3.27) ----------------
// The first time this firmware talks to the cloud it offers EVERYTHING the buddy holds (alarms, reminders,
// tasks) as "add" operations: an entry the cloud does not have is added, an entry the cloud already has is
// left exactly as the cloud has it (never overwritten). Only when the cloud has confirmed this does the
// buddy start its normal cloud mode (a window of the next 30, pulled from the cloud, which replaces the
// local lists). Until then the buddy's own lists are never touched. Notes follow the same rule (see
// cloudNotesMigrateTick: a note is deleted from the buddy only after the cloud said OK).
static bool migLoad() {
  Preferences p;
  bool v = false;
  if (p.begin("buddy", true)) { v = p.getBool("cmig3", false); p.end(); }
  return v;
}
static void migSave() {
  Preferences p;
  if (p.begin("buddy", false)) { p.putBool("cmig3", true); p.end(); }
}

static bool cloudSeedIfNeeded() {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.useHTTP10(true);
  http.setConnectTimeout(7000);
  http.setTimeout(12000);
  if (!http.begin(client, String(CLOUD_BASE_URL) + "/api/sync?dev=deskbuddy&rev=0&win=" + String(CLOUD_WIN))) return false;
  addAuth(http);
  int code = http.GET();
  if (code != 200) { http.end(); return false; }
  String body = http.getString();
  http.end();
  long r = 0;
  if (!jInt(body, "rev", r)) return false;               // the cloud answered nonsense: change nothing
  String at, tt;
  bool cloudHas = arrayText(body, "alarms", at) && arrayText(body, "tasks", tt) &&
                  (arrayCount(at) > 0 || arrayCount(tt) > 0);

  bool migrated = migLoad();
  if (migrated) {
    if (cloudHas || r > 0) { seeded = true; syncFlag = true; return true; }
    if (alarmsCount() == 0 && tasksCount() == 0) { seeded = true; return true; }
  }

  // offer everything the buddy has (finished alarms are not worth keeping)
  String ops = "";
  int n = 0;
  for (int i = 0; i < alarmsCount(); i++) {
    time_t nf;
    if (!alarmNextFire(i, nf)) continue;                 // can never ring again
    if (ops.length()) ops += ",";
    String j;
    alarmToJson(alarmGet(i), j);
    ops += "{\"op\":\"alarm.add\",\"id\":\"" + String(alarmGet(i).id) + "\",\"alarm\":" + j + "}";
    n++;
  }
  for (int i = 0; i < tasksCount(); i++) {
    if (ops.length()) ops += ",";
    String j;
    taskToJson(taskGet(i), j);
    ops += "{\"op\":\"task.add\",\"id\":\"" + String(taskGet(i).id) + "\",\"task\":" + j + "}";
    n++;
  }
  if (n == 0) { migSave(); seeded = true; syncFlag = true; return true; }

  String seedBody = "{\"dev\":\"deskbuddy\",\"baseRev\":0,\"ops\":[" + ops + "]}";
  if (!http.begin(client, String(CLOUD_BASE_URL) + "/api/sync")) return false;
  addAuth(http);
  http.addHeader("Content-Type", "application/json");
  code = http.POST(seedBody);
  String reply = (code > 0) ? http.getString() : String("");
  http.end();
  // the cloud must say OK *and* that it understands "add" (an older web app would silently ignore the
  // operations - then nothing is uploaded and we must NOT carry on to cloud mode)
  if (code != 200 || reply.indexOf("\"ok\":true") < 0 || reply.indexOf("\"caps\":\"add\"") < 0) {
    Serial.printf("[CLOUD] first-boot upload not confirmed (HTTP %d) - the buddy keeps its own lists; update the web app (v1.5.3+) and check the key\n", code);
    return false;
  }
  migSave();
  seeded = true;
  syncFlag = true;                       // now fetch the cloud's window
  Serial.printf("[CLOUD] first-boot upload done: %d entries offered, the cloud keeps what it already had\n", n);
  return true;
}

// ---------------- one TLS connection at a time ----------------
// The planner sync task and the notes requests (made from the web server) share the
// radio and the heap: two TLS sessions at once could run the C3 out of memory.
static SemaphoreHandle_t netMux = nullptr;
static bool netLock(TickType_t wait) {
  if (!netMux) netMux = xSemaphoreCreateMutex();
  return xSemaphoreTake(netMux, wait) == pdTRUE;
}
static void netUnlock() { if (netMux) xSemaphoreGive(netMux); }

// ---------------- background task ----------------

static void cloudTask(void*) {
  uint32_t lastTry = 0, lastOkLocal = 0;
  bool backoff = false;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(500));
    if (ota_busy) continue;                             // firmware update: keep the radio free
    if (WiFi.status() != WL_CONNECTED) { state = CL_WAIT; lastTry = 0; backoff = false; continue; }

    uint32_t now = millis();
    uint32_t quiet = backoff ? CLOUD_BACKOFF_S * 1000UL : CLOUD_POLL_S * 1000UL;
    bool pushDue = (opCount > 0) && (now - lastTry > CLOUD_PUSH_S * 1000UL);
    bool pollDue = syncFlag ||
                   (lastOkLocal == 0 && (lastTry == 0 || now - lastTry > 20000UL)) ||
                   (lastOkLocal != 0 && now - lastTry > quiet);
    if (!pushDue && !pollDue) continue;

    state = CL_SYNCING;
    syncFlag = false;
    lastTry = now ? now : 1;
    bool ok;

    netLock(portMAX_DELAY);                 // one TLS connection at a time (the C3 has little RAM)
    if (!seeded)              ok = cloudSeedIfNeeded();
    else if (opCount > 0)     ok = cloudPush();
    else                      ok = cloudGet();
    netUnlock();

    backoff = !ok;
    if (ok) {
      lastOkLocal = now ? now : 1;
      lastOk = lastOkLocal;
    }
    state = (opCount > 0) ? CL_PENDING : (ok ? CL_SYNC : CL_ERROR);
  }
}


// ---------------- notes: they live ONLY in the cloud (v3.25) ----------------
// Mnemosyne keeps every note as its own Firestore document behind /api/notes. The buddy
// stores nothing: the web page on the buddy asks the buddy, the buddy asks the cloud.
// (Notes the buddy still holds from older versions are moved up once, see below.)
static void cloudJsonEscape(String& out, const String& in) {
  for (size_t i = 0; i < in.length(); i++) {
    unsigned char c = (unsigned char)in[i];
    switch (c) {
      case '"':  out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n";  break;
      case '\r': out += "\\r";  break;
      case '\t': out += "\\t";  break;
      default:
        if (c < 32) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); out += b; }
        else out += (char)c;
    }
  }
}

bool cloudNotesConfigured() { return strlen(CLOUD_BASE_URL) > 0; }

#define NOTES_MAX_REPLY 60000      // bigger than this would not fit next to a TLS session

// returns the HTTP status (200, 404 ...) or: -10 no cloud configured, -11 no WiFi,
// -12 busy, -13 reply too big, -1 transport error. The reply body is left in `out`.
int cloudNotesRequest(const char* method, const String& query, const String* body, String& out) {
  out = "";
  if (!cloudNotesConfigured()) return -10;
  if (WiFi.status() != WL_CONNECTED) return -11;
  if (!netLock(pdMS_TO_TICKS(20000))) return -12;
  int code = -1;
  {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.useHTTP10(true);
    http.setConnectTimeout(7000);
    http.setTimeout(15000);
    if (http.begin(client, String(CLOUD_BASE_URL) + "/api/notes" + query)) {
      addAuth(http);
      if (body) {
        http.addHeader("Content-Type", "application/json");
        code = http.sendRequest(method, (uint8_t*)body->c_str(), body->length());
      } else {
        code = http.sendRequest(method);
      }
      if (code > 0) {
        int len = http.getSize();
        if (len > NOTES_MAX_REPLY) code = -13;
        else {
          out = http.getString();
          if ((int)out.length() > NOTES_MAX_REPLY) { out = ""; code = -13; }
        }
      }
      http.end();
    }
  }
  netUnlock();
  return code;
}

// ---- one-time move of notes saved on the buddy by v3.23 .. v3.24 into the cloud ----
// every local note is posted, and only deleted from the flash once the cloud said OK.
void cloudNotesMigrateTick() {
  static uint8_t st = 0;                 // 0 = not looked yet, 1 = working, 2 = nothing (more) to move
  static uint32_t next = 0;
  if (st == 2 || !notesReady() || !cloudNotesConfigured()) return;
  if (WiFi.status() != WL_CONNECTED || ota_busy) return;
  uint32_t now = millis();
  if ((int32_t)(now - next) < 0) return;
  if (now < 20000) return;               // let the first planner sync go first
  next = now + 8000;
  if (st == 0) {
    if (notesCount() == 0) { st = 2; return; }
    st = 1;
  }
  static NoteMeta m[1];
  if (notesList(m, 1, "") < 1) { st = 2; Serial.println("[NOTES] all local notes are in the cloud now"); return; }
  String title, body;
  if (!noteRead(m[0].id, title, body)) { noteRemove(m[0].id); return; }
  bool linked = (strncmp(m[0].id, "al-", 3) == 0) || (strncmp(m[0].id, "tk-", 3) == 0);
  String payload = "{";
  if (linked) { payload += "\"id\":\""; cloudJsonEscape(payload, String(m[0].id)); payload += "\","; }
  payload += "\"title\":\""; cloudJsonEscape(payload, title);
  payload += "\",\"body\":\""; cloudJsonEscape(payload, body);
  payload += "\"}";
  String reply;
  int code = cloudNotesRequest("POST", "", &payload, reply);
  Serial.printf("[NOTES] move %s to the cloud: %d\n", m[0].id, code);
  if (code >= 200 && code < 300) noteRemove(m[0].id);
  else if (code == 400) { next = now + 600000UL; }       // the cloud refuses it: do not hammer
  else next = now + 60000UL;
}

// ---------------- public API ----------------

void cloudBegin() {
  if (strlen(CLOUD_BASE_URL) == 0) {
    state = CL_OFF;
    Serial.println("[CLOUD] disabled (no CLOUD_BASE_URL in wifi_credentials.h)");
    return;
  }
  Serial.printf("[CLOUD] syncing with %s every %ds\n", CLOUD_BASE_URL, CLOUD_POLL_S);
  xTaskCreate(cloudTask, "cloud", 16384, nullptr, 1, nullptr);
}

CloudState cloudState() { return state; }
const char* cloudStateName() {
  switch (state) {
    case CL_SYNC:     return "sync";
    case CL_SYNCING:  return "syncing";
    case CL_PENDING:  return "pending";
    case CL_ERROR:    return "error";
    case CL_OFF:      return "off";
    default:          return "wait";
  }
}
uint32_t cloudLastOkMs() { return lastOk; }
uint32_t cloudRev() { return rev; }
void cloudRequestSync() { if (state != CL_OFF) syncFlag = true; }

// main-loop hook: swap staged cloud state into the live lists between frames.
// Waits out a running ring (the ring engine keeps its own copy of the entry,
// but the dismiss step re-reads by index, so a mid-ring swap could disable
// the wrong entry; retrying afterwards is simpler and always correct).
void cloudTick() {
  cloudNotesMigrateTick();
  if (!applyRequest) return;
  static Alarm A[MAX_ALARMS];
  static Task  T[MAX_TASKS];
  int na, nt; uint32_t r;
  portENTER_CRITICAL(&syncMux);
  memcpy(A, (const void*)newAlarms, sizeof(A));
  memcpy(T, (const void*)newTasks, sizeof(T));
  na = newAlarmN; nt = newTaskN; r = newRev;
  portEXIT_CRITICAL(&syncMux);
  if (appRingingExternally()) return;         // keep staged: try again next pass
  // v3.23: if the cloud copy of an alarm carries no from/until window (an older
  // server that does not store those two fields), keep the window the device has
  for (int i = 0; i < na; i++) {
    if (A[i].fromYear || A[i].toYear) continue;
    int li = alarmFind(A[i].id);
    if (li < 0) continue;
    Alarm loc = alarmGet(li);
    if (loc.kind == A[i].kind && (loc.fromYear || loc.toYear)) {
      A[i].fromYear = loc.fromYear; A[i].fromMonth = loc.fromMonth; A[i].fromDay = loc.fromDay;
      A[i].toYear = loc.toYear;     A[i].toMonth = loc.toMonth;     A[i].toDay = loc.toDay;
    }
  }
  portENTER_CRITICAL(&syncMux);
  applyRequest = false;                       // drain AFTER the copy was taken
  portEXIT_CRITICAL(&syncMux);
  alarmsReplaceAll(A, na, true);              // NVS save outside the critical
  tasksReplaceAll(T, nt, true);
  rev = r;
  Serial.printf("[CLOUD] applied rev %u: %d alarms, %d tasks\n",
                (unsigned)r, na, nt);
}

// ---------------- helpers used by webapi.cpp / app.cpp ----------------

// build + queue ops for a changed alarm / task (by id), or a delete
void cloudQueueAlarmPut(const Alarm& a) { putAlarmOp(a); }
void cloudQueueTaskPut(const Task& t)   { putTaskOp(t); }
void cloudQueueAlarmDel(const char* id) {
  cloudEnqueueOp((String("{\"op\":\"alarm.del\",\"id\":\"") + id + "\"}").c_str());
}
void cloudQueueTaskDel(const char* id) {
  cloudEnqueueOp((String("{\"op\":\"task.del\",\"id\":\"") + id + "\"}").c_str());
}
