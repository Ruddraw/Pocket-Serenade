// Pocket Serenade: polls the Cloudflare relay for notes, chimes on new ones, and plays one per tap
// (a song + animation + message, or a voice note through the buzzer).
// Setup: copy config.example.h to config.h and fill it in; flashing steps are in the README.
#include <WiFi.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <U8g2lib.h>
#include "config.h"
#include "songs.h"
#include "emoji.h"

const int TAP = PIKO_TAP, BUZZ = PIKO_BUZZER, SDA_PIN = PIKO_SDA, SCL_PIN = PIKO_SCL;
const uint32_t RATE = 16000, POLL_MS = 60000;
const char *SENDER = PIKO_SENDER;
const char *BASE = PIKO_URL;

PIKO_DISPLAY oled(U8G2_R0, U8X8_PIN_NONE, SCL_PIN, SDA_PIN);

struct Note { String id; uint32_t age; bool heard; int song, anim; String text; };  // song -1 = voice note
Note notes[64];
int count = 0, unheard = 0, cursor = 0;
uint32_t lastPoll = 0, polledAt = 0;
int fails = 0;  // consecutive failed polls; one blip shouldn't show OFFLINE
String recentHeard[8];  // KV reads can lag ~60s behind our own "heard" writes; remember them locally
int recentPos = 0;

void screen(const char *big, const char *small, bool envelope = false) {
  oled.clearBuffer();
  if (envelope) {  // little envelope above the text
    oled.drawFrame(44, 2, 40, 26);
    oled.drawLine(44, 2, 64, 17);
    oled.drawLine(83, 2, 64, 17);
  }
  oled.setFont(u8g2_font_10x20_tr);
  if (oled.getStrWidth(big) > 128) oled.setFont(u8g2_font_6x12_tr);  // long song titles
  oled.drawStr((128 - oled.getStrWidth(big)) / 2, envelope ? 48 : 34, big);
  oled.setFont(u8g2_font_6x12_tr);
  oled.drawStr((128 - oled.getStrWidth(small)) / 2, 62, small);
  oled.sendBuffer();
}

void idleScreen() {
  char a[24], b[24];
  if (fails >= 3) return screen("OFFLINE", "retrying...");
  if (unheard) {
    snprintf(a, sizeof a, "%d NEW", unheard);
    snprintf(b, sizeof b, "from %s <3", SENDER);
    return screen(a, b, true);
  }
  if (count) { snprintf(a, sizeof a, "%d from %s", count, SENDER); return screen(a, "tap to replay"); }
  snprintf(b, sizeof b, "waiting for %s", SENDER);
  screen("PIKO", b);
}

void chime() {
  tone(BUZZ, 1800, 120); delay(160);
  tone(BUZZ, 2400, 200); delay(240);
  noTone(BUZZ); digitalWrite(BUZZ, LOW);
}

String url(const String &path) { return String(BASE) + path + "?k=" + PIKO_KEY; }

bool poll() {
  WiFiClientSecure c;
  c.setInsecure();  // shortcut: no TLS cert check; the URL key is the real gate. Pin the cert if this ever carries more than voice notes.
  HTTPClient h;
  h.begin(c, url("/notes"));
  int code = h.GET();
  Serial.printf("poll: wifi=%d rssi=%d http=%d (%s)\n", WiFi.status(), WiFi.RSSI(), code, h.errorToString(code).c_str());
  if (code != 200) { h.end(); return false; }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, h.getString());
  h.end();
  if (err) { Serial.printf("poll: json %s\n", err.c_str()); return false; }
  int before = count;
  count = unheard = 0;
  for (JsonObject n : doc.as<JsonArray>()) {
    if (count == 64) break;
    notes[count] = {n["id"].as<String>(), n["age"].as<uint32_t>(), n["heard"].as<bool>(), n["song"] | -1, n["anim"] | 0, n["text"] | ""};
    for (const String &r : recentHeard) if (r == notes[count].id) notes[count].heard = true;
    unheard += !notes[count].heard;
    count++;
  }
  polledAt = millis();
  if (cursor >= count) cursor = 0;
  if (count > before && unheard) chime();
  return true;
}

// Returns the HTTP status; 200 only if the file was fully saved.
int download(const String &id) {
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient h;
  h.begin(c, url("/notes/" + id + "/buzz"));
  int code = h.GET();
  if (code != 200) { h.end(); return code; }
  File f = LittleFS.open("/note.u8", "w");
  int n = h.writeToStream(&f);
  f.close();
  h.end();
  return n > 0 ? 200 : -1;
}

void markHeard(const String &id) {
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient h;
  h.begin(c, url("/notes/" + id + "/heard"));
  h.POST("");
  h.end();
}

void playFile() {
  File f = LittleFS.open("/note.u8", "r");
  static uint8_t buf[4096];
  ledcAttach(BUZZ, 156250, 8);  // carrier far above hearing; the buzzer itself smooths it
  uint32_t t = micros();
  for (int n; (n = f.read(buf, sizeof buf)) > 0;)
    for (int i = 0; i < n; i++) {
      ledcWrite(BUZZ, buf[i]);
      t += 1000000 / RATE;
      while ((int32_t)(micros() - t) < 0) {}
    }
  f.close();
  ledcDetach(BUZZ);
  pinMode(BUZZ, OUTPUT);
  digitalWrite(BUZZ, LOW);  // no idle current through the buzzer
}

void playSong(int song, int anim) {
  if (song >= SONG_COUNT) song = 0;
  if (anim < 0 || anim >= ANIM_COUNT) anim = 0;
  const char *p = SONGS[song].notes;
  float beatMs = 60000.0f / SONGS[song].bpm, freq;
  uint32_t ms, start = millis();
  ledcAttach(BUZZ, 1000, 8);
  while (nextNote(p, beatMs, freq, ms)) {
    uint32_t noteStart = millis();
    ledcWriteTone(BUZZ, freq);
    bool gap = false;
    while (millis() - noteStart < ms) {
      if (!gap && millis() - noteStart > ms * 9 / 10) { ledcWriteTone(BUZZ, 0); gap = true; }  // tiny gap so repeated notes stay distinct
      oled.clearBuffer();
      ANIMS[anim](oled, millis() - start, millis() - noteStart);
      oled.sendBuffer();
    }
  }
  ledcDetach(BUZZ);
  pinMode(BUZZ, OUTPUT);
  digitalWrite(BUZZ, LOW);
  delay(800);
}

bool tapDown() { return digitalRead(TAP) == (PIKO_TAP_ACTIVE_LOW ? LOW : HIGH); }
bool tapped() { return tapDown() || Serial.read() == 't'; }

// Word-wraps the message, 4 lines per page; a tap (or 30 s) turns the page.
void showText(const String &raw) {
  // Known emoji become a marker byte (0x80 + index) plus a 0x7F filler, so each takes 2 of the 21 columns; other non-ASCII is dropped
  String s;
  for (int i = 0, L = raw.length(); i < L;) {
    uint8_t b = raw[i];
    int k = b < 0x80 ? 1 : b >> 5 == 6 ? 2 : b >> 4 == 14 ? 3 : b >> 3 == 30 ? 4 : 1;
    if (i + k > L) break;
    uint32_t cp = k == 1 ? b : b & (0x7F >> k);
    for (int j = 1; j < k; j++) cp = cp << 6 | (raw[i + j] & 0x3F);
    i += k;
    if (cp >= 32 && cp < 127) s += (char)cp;
    else if (cp == '\n') s += ' ';
    else if (int e = emojiIndex(cp); e >= 0) { s += (char)(0x80 + e); s += (char)0x7F; }
  }
  String lines[24];
  int n = 0, p = 0, len = s.length();
  while (p < len && n < 24) {
    while (p < len && s[p] == ' ') p++;
    if (p >= len) break;
    int e = min(p + 21, len);  // 21 chars of 6px font = 126px
    if (e < len && s[e] != ' ') { int sp = s.lastIndexOf(' ', e); if (sp > p) e = sp; }
    if (e < len && s[e] == 0x7F) e--;  // never split an emoji from its filler
    lines[n++] = s.substring(p, e);
    p = e;
  }
  int pages = (n + 3) / 4;
  for (int pg = 0; pg < pages; pg++) {
    oled.clearBuffer();
    oled.setFont(u8g2_font_6x12_tr);
    for (int i = 0; i < 4 && pg * 4 + i < n; i++) {
      const String &ln = lines[pg * 4 + i];
      int y = 11 + i * 13;  // text baseline
      for (int c = 0; c < (int)ln.length(); c++) {
        uint8_t ch = ln[c];
        if (ch >= 0x80) drawEmoji(oled, ch - 0x80, c * 6, y - 10);
        else if (ch != 0x7F) oled.drawGlyph(c * 6, y, ch);
      }
    }
    char foot[32];
    if (pg + 1 < pages) snprintf(foot, sizeof foot, "tap for more %d/%d", pg + 1, pages);
    else snprintf(foot, sizeof foot, "- %s <3", SENDER);
    oled.drawStr(128 - oled.getStrWidth(foot), 63, foot);
    oled.sendBuffer();
    while (tapDown()) delay(10);
    for (uint32_t t = millis(); millis() - t < 30000 && !tapped();) delay(20);
  }
}

void onTap() {
  if (!count) return;
  int i = cursor;
  for (int k = 0; k < count; k++) if (!notes[k].heard) { i = k; break; }  // oldest unheard first
  char a[24], b[32];
  uint32_t age = notes[i].age + (millis() - polledAt) / 1000;
  snprintf(a, sizeof a, "%d / %d", i + 1, count);
  if (age < 3600) snprintf(b, sizeof b, "from %s, %lum ago", SENDER, (unsigned long)(age / 60));
  else snprintf(b, sizeof b, "from %s, %luh ago", SENDER, (unsigned long)(age / 3600));
  int code = 200;
  if (notes[i].song >= 0) {
    screen(SONGS[notes[i].song < SONG_COUNT ? notes[i].song : 0].name, b);
    delay(1200);
    playSong(notes[i].song, notes[i].anim);
    if (notes[i].text.length()) showText(notes[i].text);
  } else {
    screen(a, "loading...");
    code = download(notes[i].id);
    if (code == 200) { screen(a, b); playFile(); }
  }
  if (code != 200) {
    screen("OOPS", code == 404 ? "note unplayable, skipped" : "couldn't load note");
    delay(1500);
    if (code != 404) return;  // network hiccup: leave it unheard so the next tap retries
  }
  if (!notes[i].heard) {
    markHeard(notes[i].id);
    notes[i].heard = true;
    unheard--;
    recentHeard[recentPos++ % 8] = notes[i].id;
  }
  cursor = (i + 1) % count;
}

void setup() {
  Serial.begin(115200);
  pinMode(TAP, PIKO_TAP_ACTIVE_LOW ? INPUT_PULLUP : INPUT_PULLDOWN);
  pinMode(BUZZ, OUTPUT);
  digitalWrite(BUZZ, LOW);
  oled.begin();
  oled.setBusClock(400000);  // full-screen redraws fast enough for animation
  LittleFS.begin(true);

  screen("WIFI SETUP", "join PIKO-Setup");
  WiFiManager wm;
  wm.setTitle("PIKO WiFi Setup");
  wm.autoConnect("PIKO-Setup");  // uses saved WiFi; opens the setup hotspot only if that fails
  screen("PIKO", "connecting...");
  fails = poll() ? 0 : 1;
  lastPoll = millis();
  idleScreen();
}

void loop() {
  int cmd = Serial.read();  // over USB: 't' = tap, 'e' = emoji test page (debugging)
  if (cmd == 'e') { showText("Emoji test ❤️😘🥰😍😊😉😂🥺 😢😴🤗💋✨⭐🌙🌸 love you ❤️"); idleScreen(); }
  if (tapDown() || cmd == 't') {
    onTap();
    idleScreen();
    while (tapDown()) delay(10);
  }
  if (millis() - lastPoll > (fails ? 10000 : POLL_MS)) {
    lastPoll = millis();
    fails = WiFi.isConnected() && poll() ? 0 : fails + 1;
    idleScreen();
  }
  delay(20);
}
