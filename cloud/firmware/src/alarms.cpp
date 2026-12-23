#include "alarms.h"
#include <Preferences.h>

static_assert(sizeof(Alarm) == 64, "Alarm layout changed - NVS migration needed");

// previous on-flash layouts (kept so an OTA update never loses data):
//  v1: 26 bytes, 16-char label, no type          (pre v3.10)
//  v2: 43 bytes, 32-char label + type            (pre v3.20)
struct __attribute__((packed)) AlarmV1 {
  uint8_t enabled, kind, hour, minute, weekdays;
  uint16_t year;
  uint8_t month, day, melody;
  char label[16];
};
static_assert(sizeof(AlarmV1) == 26, "AlarmV1 layout");
struct __attribute__((packed)) AlarmV2 {
  uint8_t  enabled, kind, hour, minute, weekdays;
  uint16_t year;
  uint8_t  month, day, melody, type;
  char     label[32];
};
static_assert(sizeof(AlarmV2) == 43, "AlarmV2 layout");

// v3: 56 bytes, ids but no from/to window (v3.20 .. v3.21.6)
struct __attribute__((packed)) AlarmV3 {
  uint8_t  enabled, kind, hour, minute, weekdays;
  uint16_t year;
  uint8_t  month, day, melody, type;
  char     label[ALARM_LABEL_LEN];
  char     id[ALARM_ID_LEN];
};
static_assert(sizeof(AlarmV3) == 56, "AlarmV3 layout");

#define AL_LAYOUT 4              // current layout version
#define AL_MAGIC 0xB2
static Alarm list[MAX_ALARMS];
static uint8_t nAlarms = 0;

// snooze slot
static bool    snzActive = false;
static time_t  snzAt = 0;
static char    snzLabel[ALARM_LABEL_LEN] = "";
static uint8_t snzMelody = 0;
static uint8_t snzType = AT_ALARM;

void alarmsSave() {
  Preferences p;
  p.begin("buddy", false);
  uint8_t buf[1 + 1 + 1 + MAX_ALARMS * sizeof(Alarm)];
  buf[0] = AL_MAGIC;
  buf[1] = AL_LAYOUT;         // layout version
  buf[2] = nAlarms;
  memcpy(buf + 3, list, nAlarms * sizeof(Alarm));
  p.putBytes("alarms", buf, 3 + nAlarms * sizeof(Alarm));
  p.end();
}

// local ids are "L" + 11 hex chars, so they can never collide with the ids
// the Vercel server hands out ("V" + 11 hex) - no coordination needed
void alarmGenId(char out[ALARM_ID_LEN]) {
  snprintf(out, ALARM_ID_LEN, "L%011llx",
           (unsigned long long)((uint64_t)random(0x10000) << 32 | (uint32_t)random(0x10000) << 16 | (uint32_t)random(0x10000) & 0xFFFFULL));
}

// an id is 2..12 chars: 'L' or 'V' + lowercase hex (device / server origin).
// Anything else (old records, garbage) is replaced on load.
static bool idOk(const char* s) {
  if (!s[0]) return false;
  if (s[0] != 'L' && s[0] != 'V') return false;
  int n = 0;
  for (int i = 1; s[i] && i < ALARM_ID_LEN; i++, n++) {
    char c = s[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return n >= 1 && n <= 11;
}

void alarmsBegin() {
  memset(list, 0, sizeof(list));
  nAlarms = 0;
  bool dirtyMigrate = false;
  Preferences p;
  p.begin("buddy", true);
  size_t len = p.getBytesLength("alarms");
  if (len >= 3 && len <= 3 + MAX_ALARMS * sizeof(Alarm)) {
    static uint8_t buf[3 + MAX_ALARMS * sizeof(Alarm)];
    p.getBytes("alarms", buf, len);
    if (buf[0] == AL_MAGIC && buf[1] == AL_LAYOUT && buf[2] <= MAX_ALARMS &&
        len >= 3 + (size_t)buf[2] * sizeof(Alarm)) {
      nAlarms = buf[2];
      memcpy(list, buf + 3, nAlarms * sizeof(Alarm));
    } else if (buf[0] == AL_MAGIC && buf[1] == 3 && buf[2] <= MAX_ALARMS &&
               len >= 3 + (size_t)buf[2] * sizeof(AlarmV3)) {
      // migrate v3 -> v4: every entry keeps everything, from/to window stays empty
      nAlarms = buf[2];
      for (int i = 0; i < nAlarms; i++) {
        AlarmV3 o;
        memcpy(&o, buf + 3 + i * sizeof(AlarmV3), sizeof(o));
        Alarm& n = list[i];
        memcpy(&n, &o, sizeof(o));          // identical field order; window bytes stay 0
      }
      dirtyMigrate = true;
      Serial.println("[ALARM] migrated saved alarms to the from/to format");
    } else if (buf[0] == AL_MAGIC && buf[1] == 2 && buf[2] <= MAX_ALARMS &&
               len >= 3 + (size_t)buf[2] * sizeof(AlarmV2)) {
      // migrate v2 -> v3 (keep the entry, give it a fresh local id)
      nAlarms = buf[2];
      for (int i = 0; i < nAlarms; i++) {
        AlarmV2 o;
        memcpy(&o, buf + 3 + i * sizeof(AlarmV2), sizeof(o));
        Alarm& n = list[i];
        n.enabled = o.enabled; n.kind = o.kind; n.hour = o.hour; n.minute = o.minute;
        n.weekdays = o.weekdays; n.year = o.year; n.month = o.month; n.day = o.day;
        n.melody = o.melody; n.type = o.type;
        memcpy(n.label, o.label, sizeof(o.label));
        n.label[sizeof(o.label)] = 0;
        alarmGenId(n.id);
      }
      Serial.println("[ALARM] migrated saved alarms to the id format");
    } else if (buf[0] == AL_MAGIC && buf[1] == 1 && buf[2] <= MAX_ALARMS &&
               len >= 3 + (size_t)buf[2] * sizeof(AlarmV1)) {
      // migrate v1 -> v3 (all old entries were alarms)
      nAlarms = buf[2];
      for (int i = 0; i < nAlarms; i++) {
        AlarmV1 o;
        memcpy(&o, buf + 3 + i * sizeof(AlarmV1), sizeof(o));
        Alarm& n = list[i];
        n.enabled = o.enabled; n.kind = o.kind; n.hour = o.hour; n.minute = o.minute;
        n.weekdays = o.weekdays; n.year = o.year; n.month = o.month; n.day = o.day;
        n.melody = o.melody; n.type = AT_ALARM;
        memcpy(n.label, o.label, sizeof(o.label));
        n.label[sizeof(o.label)] = 0;
        alarmGenId(n.id);
      }
      Serial.println("[ALARM] migrated saved alarms to the id format");
    }
  }
  p.end();
  bool dirty = false;
  for (int i = 0; i < nAlarms; i++)              // any pre-id entry gets one now
    if (!idOk(list[i].id)) { alarmGenId(list[i].id); dirty = true; }
  if (dirty || dirtyMigrate) alarmsSave();                       // persist the migrated layout
  Serial.printf("[ALARM] loaded %d entries\n", (int)nAlarms);
}

int alarmsCount() { return nAlarms; }
int alarmsCapacity() { return MAX_ALARMS; }

Alarm alarmGet(int i) {
  Alarm a; memset(&a, 0, sizeof(a));
  if (i >= 0 && i < nAlarms) a = list[i];
  return a;
}

int alarmFind(const char* id) {
  if (!id || !id[0]) return -1;
  for (int i = 0; i < nAlarms; i++)
    if (strncmp(list[i].id, id, ALARM_ID_LEN) == 0) return i;
  return -1;
}

int alarmAdd(const Alarm& a) {
  if (nAlarms >= MAX_ALARMS) return -1;
  list[nAlarms] = a;
  if (!idOk(list[nAlarms].id)) alarmGenId(list[nAlarms].id);
  nAlarms++;
  alarmsSave();
  return nAlarms - 1;
}

// Cloud mode (v3.26): the cloud keeps every alarm, the buddy only the next ones. Frees ONE slot:
// finished and switched-off entries go first, then the enabled one that rings farthest in the future.
// Local only (no cloud op): the cloud still has it and sends it back when its day comes close.
bool alarmEvictOne() {
  if (nAlarms == 0) return false;
  time_t now = time(nullptr);
  int best = -1;
  double bestScore = -1.0;
  for (int i = 0; i < nAlarms; i++) {
    time_t nf;
    double score;
    if (!alarmNextFire(i, nf)) score = 4e9;            // finished: nothing left to ring
    else if (!list[i].enabled) score = 3e9;            // switched off
    else score = (double)(nf - now);                   // seconds until it rings: the farthest goes
    if (score > bestScore) { bestScore = score; best = i; }
  }
  if (best < 0) return false;
  Serial.printf("[ALARM] list full: '%s' stays in the cloud only\n", list[best].label);
  return alarmRemove(best);
}

bool alarmUpdate(int i, const Alarm& a) {
  if (i < 0 || i >= nAlarms) return false;
  list[i] = a;
  if (!idOk(list[i].id)) alarmGenId(list[i].id);
  alarmsSave();
  return true;
}

bool alarmRemove(int i) {
  if (i < 0 || i >= nAlarms) return false;
  for (int j = i; j < nAlarms - 1; j++) list[j] = list[j + 1];
  nAlarms--;
  alarmsSave();
  return true;
}

void alarmsReplaceAll(const Alarm* entries, int n, bool save) {
  if (n < 0) n = 0;
  if (n > MAX_ALARMS) n = MAX_ALARMS;           // cloud sends at most our capacity anyway
  if (entries && n) memcpy(list, entries, n * sizeof(Alarm));
  nAlarms = (uint8_t)n;
  if (save) alarmsSave();
}

bool validDate(int y, int m, int d) {
  if (y < 2021 || y > 2099 || m < 1 || m > 12 || d < 1) return false;
  static const uint8_t dim[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  int max = dim[m - 1];
  if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) max = 29;
  return d <= max;
}

static inline uint32_t ymdKey(int y, int m, int d) { return (uint32_t)y * 10000UL + m * 100UL + d; }

bool alarmInWindow(const Alarm& a, int y, int m, int d) {
  uint32_t k = ymdKey(y, m, d);
  if (a.fromYear && k < ymdKey(a.fromYear, a.fromMonth, a.fromDay)) return false;
  if (a.toYear   && k > ymdKey(a.toYear,   a.toMonth,   a.toDay))   return false;
  return true;
}

bool alarmTargetTime(const Alarm& a, time_t& out) {
  if (a.kind != AK_ONCE && a.kind != AK_COUNTDOWN) return false;
  if (!validDate(a.year, a.month, a.day)) return false;
  struct tm d = {};
  d.tm_year = a.year - 1900; d.tm_mon = a.month - 1; d.tm_mday = a.day;
  d.tm_hour = a.hour; d.tm_min = a.minute; d.tm_sec = 0; d.tm_isdst = -1;
  out = mktime(&d);
  return true;
}

int alarmsCheck(const struct tm& now, int from) {
  for (int i = from < 0 ? 0 : from; i < nAlarms; i++) {
    const Alarm& a = list[i];
    if (!a.enabled) continue;
    if (a.hour != now.tm_hour || a.minute != now.tm_min) continue;
    switch (a.kind) {
      case AK_ONCE:
      case AK_COUNTDOWN:
        if (a.year == (uint16_t)(now.tm_year + 1900) &&
            a.month == (uint8_t)(now.tm_mon + 1) &&
            a.day == (uint8_t)now.tm_mday)
          return i;
        break;
      case AK_DAILY:
        if (alarmInWindow(a, now.tm_year + 1900, now.tm_mon + 1, now.tm_mday)) return i;
        break;
      case AK_WEEKLY: {
        int bit = (now.tm_wday == 0) ? 6 : now.tm_wday - 1; // Mon-first
        if ((a.weekdays & (1 << bit)) &&
            alarmInWindow(a, now.tm_year + 1900, now.tm_mon + 1, now.tm_mday)) return i;
        break;
      }
    }
  }
  return -1;
}

bool alarmNextFire(int i, time_t& out) {
  if (i < 0 || i >= nAlarms) return false;
  const Alarm a = list[i];
  if (!a.enabled) return false;
  time_t now = time(nullptr);
  struct tm t; localtime_r(&now, &t);
  t.tm_hour = a.hour; t.tm_min = a.minute; t.tm_sec = 0;

  switch (a.kind) {
    case AK_ONCE:
    case AK_COUNTDOWN: {
      struct tm d = t;
      d.tm_year = a.year - 1900;
      d.tm_mon = a.month - 1;
      d.tm_mday = a.day;
      time_t ts = mktime(&d);
      out = ts;
      return ts >= now - 60;               // false = expired/past
    }
    case AK_DAILY:
    case AK_WEEKLY: {
      // start looking at the "from" day when it is still in the future,
      // otherwise today; at most 8 days are needed to find the next hit
      struct tm base = t;
      if (a.fromYear) {
        struct tm f = t;
        f.tm_year = a.fromYear - 1900; f.tm_mon = a.fromMonth - 1; f.tm_mday = a.fromDay;
        f.tm_isdst = -1;
        if (mktime(&f) > now) base = f;
      }
      for (int d = 0; d < 9; d++) {
        struct tm c = base;
        c.tm_mday += d; c.tm_isdst = -1;
        time_t ts = mktime(&c);
        if (ts <= now) continue;
        struct tm chk; localtime_r(&ts, &chk);
        int y = chk.tm_year + 1900, mo = chk.tm_mon + 1, da = chk.tm_mday;
        if (a.toYear && ymdKey(y, mo, da) > ymdKey(a.toYear, a.toMonth, a.toDay))
          return false;                    // the window is over: nothing left to ring
        if (a.kind == AK_WEEKLY) {
          int bit = (chk.tm_wday == 0) ? 6 : chk.tm_wday - 1;
          if (!(a.weekdays & (1 << bit))) continue;
        }
        if (!alarmInWindow(a, y, mo, da)) continue;
        out = ts;
        return true;
      }
      return false;                        // no days selected / window over
    }
  }
  return false;
}

String alarmNextIn(int i) {
  time_t ts;
  if (!alarmNextFire(i, ts)) return String("expired");
  long d = (long)(ts - time(nullptr));
  if (d < 0) d = 0;
  long days = d / 86400, hrs = (d % 86400) / 3600, mins = (d % 3600) / 60;
  char b[32];
  if (days > 0) snprintf(b, sizeof(b), "in %ldd %ldh", days, hrs);
  else if (hrs > 0) snprintf(b, sizeof(b), "in %ldh %ldm", hrs, mins);
  else snprintf(b, sizeof(b), "in %ldm", mins);
  return String(b);
}

// ---------------- snooze ----------------

void alarmSnooze(int minutes, const char* label, uint8_t melody, uint8_t type) {
  snzType = type;
  snzActive = true;
  snzAt = time(nullptr) + (time_t)(minutes * 60);
  strncpy(snzLabel, label ? label : "", sizeof(snzLabel) - 1);
  snzLabel[sizeof(snzLabel) - 1] = 0;
  snzMelody = melody;
}

bool snoozeActive() { return snzActive; }

bool snoozeFired() {
  if (!snzActive) return false;
  if (time(nullptr) >= snzAt) return true;
  return false;
}

const char* snoozeLabel() { return snzLabel; }
uint8_t snoozeMelody() { return snzMelody; }
uint8_t snoozeType() { return snzType; }

void snoozeClear() { snzActive = false; snzLabel[0] = 0; }

time_t snoozeRemaining() {
  if (!snzActive) return 0;
  time_t r = snzAt - time(nullptr);
  return (r > 0) ? r : 0;
}
