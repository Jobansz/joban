// The Morning Paper board: Waveshare ESP32-S3-ePaper-3.97.
//
// Bernard (the Lounge worker) hands over each page already drawn, by the same code as the Lounge
// preview, so the board shows exactly what the preview shows. The board only:
//   - sets the clock on the "Right now" page itself (partial refresh, every 1/5/15 minutes),
//   - draws the Music page itself from what Spotify is playing: album art, time bar, song
//     (press = like, press twice = next song, hold = previous song; turning still changes page),
//   - stands up (480 x 800) or lies down (800 x 480), as the Lounge says,
//   - shows pictures people sent from joban.me/reach once Joban approves them,
//   - opens on a home screen of apps, like a phone: turn moves the highlight, press opens,
//     hold the wheel anywhere to go back home; inside an app, turning browses it,
//   - Tarot (press to draw a card) and Alarm (turn to choose a day, press to change it, saved to the Lounge),
//   - turns pages with the side wheel (turn = page, press = read in full / back),
//   - rings the alarm through the speaker (press = snooze, turn = stop),
//   - and updates itself over Wi-Fi when a new version is published on joban.me.
//
// First start: it opens a Wi-Fi network called "Morning Paper" to be told the home Wi-Fi,
// then shows a 6-digit code to type into the Lounge. Nothing secret is built into this file.

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <HTTPUpdate.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <ESP_I2S.h>
#include <mbedtls/base64.h>
#include <time.h>
#include <math.h>
#include <JPEGDEC.h>
#include "DEV_Config.h"
#include "EPD_3in97.h"
#include "fonts.h"
#include "es8311.h"
#include "certs.h"

#define FW_VERSION 15
static const char *API = "https://lounge.jobanxy.workers.dev";
static const char *TZ_PACIFIC = "<-07>7";     // until Bernard says otherwise (BC: UTC-7 all year)
char curTz[40] = "";

// the side wheel (low when pressed)
#define KEY_UP 4
#define KEY_PRESS 5
#define KEY_DOWN 6
// audio
#define I2C_SDA 41
#define I2C_SCL 42
#define I2S_MCK 13
#define I2S_BCK 14
#define I2S_LRCK 47
#define I2S_DOUT 48
#define I2S_DIN 21
#define PA_CTRL 39
#define RATE 24000

// ---------------------------------------------------------------- pages
int PW = 480, PH = 800;                  // the page: standing up, or 800 x 480 lying down
bool landscape = false;
const size_t G2 = 96000, BW = 48000;     // bytes: a 4-grey page, a black/white page
struct View { int page, sub; bool grey; String file, sha; uint8_t *data; };
View views[32]; int nViews = 0;
const int HOME = 11;
struct Cell { int x, y, w, h, page; }; Cell cells[20]; int nCells = 0, homeSel = 0;
// Tarot and Alarm
int tImg[4], tCx, tName, tCap, tLh, tLines, tMax, aHead, aHint, aTop, aRowH, aBase, aX, aRight; bool haveApps = false;
String cardName = "", cardMeaning = "", cardDay = ""; uint8_t *cardBits = nullptr; bool cardHasArt = false;
int alarmSel = 0, editMin = -1; bool editing = false;
const char *DAY_KEYS[7] = { "mon", "tue", "wed", "thu", "fri", "sat", "sun" };
const char *DAY_NAMES[7] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" };
bool fetchApps(); bool dealCard(bool random); void expandView(struct View *v); void drawTarot(); void drawAlarm(); void alarmKey(int k);
String editionId = "", lastPaper = "";
uint8_t *bw = nullptr, *bwBefore = nullptr, *scratch = nullptr;
int curPage = HOME, curSub = -1;             // sub -1 = the page itself
bool flip = false;

// the clock's letters, drawn in the paper's font by Bernard's side
struct Glyph { float adv; int w, h, ox, oy; uint8_t *bits; };
Glyph big[11], smallAM, smallPM; bool haveGlyphs = false;
const char *STATUS_CHARS = "0123456789:% APMUSB+";
Glyph statusG[20];
int boxX, boxY, boxW, boxH, clockX, clockBase, clockGap;

// the Music page: its frame and letters, drawn in the paper's fonts by Bernard's side
struct Font { Glyph g[95]; };
Font songF, artistF; Glyph barG[11]; bool haveKit = false;
uint8_t *frameBits = nullptr, *heartEmpty = nullptr, *heartFull = nullptr;
int songCx = 240, artX, artY, artS, songBase, songLH, songMax, artistGap, artistMax, heartDX, heartDY, barX, barY, barW, barH, barTimes;
// what's playing
String songId = "", songName = "", songArtist = "";
bool songPlaying = false, songLiked = false, shownActive = false; String shownKey = "", shownSong = "";
uint32_t lastPlayingAt = 0, lastSongPoll = 0, progressAt = 0; int progressMs = 0, durationMs = 0, shownBar = -1;
uint8_t *artBits = nullptr;   // artS x artS, 1 = black

// ---------------------------------------------------------------- settings from the Lounge
int alarmAt[7];                           // minutes after midnight per weekday (0 = Sunday), -1 = off
int snoozeMin = 9, volume = 6, fadeIn = 30, clockEvery = 1, startPage = 0;
volatile int soundId = 0; int chosenSound = 0;               // 0 bells, 1 marimba, 2 soft rise
bool nightOn = false; int nightFrom = 23 * 60 + 30, nightTo = 6 * 60 + 30;

Preferences prefs;
String key;                               // this board's own pass to Bernard
I2SClass i2s;
es8311_handle_t codec = nullptr;

// ================================================================ drawing on a page
// standing-up (x, y) -> the panel's (X, Y), as render-board.mjs packs them
static inline void mapXY(int x, int y, int &X, int &Y) {
  if (landscape) { X = x; Y = y; } else { X = y; Y = 479 - x; }
  if (flip) { X = 799 - X; Y = 479 - Y; }
}
static inline void bwSet(int x, int y, bool black) {
  if (x < 0 || y < 0 || x >= PW || y >= PH) return;
  int X, Y; mapXY(x, y, X, Y);
  uint8_t &b = bw[Y * 100 + (X >> 3)], m = 0x80 >> (X & 7);
  if (black) b &= ~m; else b |= m;
}
// Waveshare's bitmap fonts, scaled up for the board's own messages
void text(int x, int y, const char *s, sFONT &f, int scale) {
  int rb = (f.Width + 7) / 8;
  for (; *s; s++, x += f.Width * scale) {
    if (*s < 32 || *s > 126) continue;
    const uint8_t *c = f.table + (*s - 32) * f.Height * rb;
    for (int r = 0; r < f.Height; r++) for (int col = 0; col < f.Width; col++)
      if (c[r * rb + col / 8] & (0x80 >> (col % 8)))
        for (int a = 0; a < scale; a++) for (int b = 0; b < scale; b++) bwSet(x + col * scale + b, y + r * scale + a, true);
  }
}
void textCentre(int y, const char *s, sFONT &f, int scale) { text((PW - (int)strlen(s) * f.Width * scale) / 2, y, s, f, scale); }
void rule(int y, int t) { for (int i = 0; i < t; i++) for (int x = 22; x < PW - 22; x++) bwSet(x, y + i, true); }

// a whole screen of the board's own words (setting up, pairing, updating)
void message(const char *title, const char *l1, const char *l2 = "", const char *l3 = "", const char *big = nullptr) {
  memset(bw, 0xFF, BW);
  text(22, 40, "Morning Paper", Font24, 2);
  rule(96, 3); rule(102, 1);
  text(22, 150, title, Font24, 1);
  text(22, 200, l1, Font16, 1); text(22, 226, l2, Font16, 1); text(22, 252, l3, Font16, 1);
  if (big) textCentre(340, big, Font24, 4);
  EPD_3IN97_ShowBW(bw);
  EPD_3IN97_Sleep();
}

// ================================================================ battery and the status line
// the power chip (AXP2101-style, at 0x34 on the same I2C as the speaker): charge %, charging, battery present
#define PMU 0x34
int lastStatusMin = -1, lastStatusPct = -2, statusTicks = 0;
void drawGlyph(const Glyph &g, int penX, int base);
bool timeKnown();
int batPct = -1; bool batCharging = false; uint32_t lastBatRead = 0;
uint8_t pmuRead(uint8_t r) { Wire.beginTransmission(PMU); Wire.write(r); if (Wire.endTransmission(false)) return 0; Wire.requestFrom(PMU, 1); return Wire.available() ? Wire.read() : 0; }
void pmuSetBit(uint8_t r, int bit) { uint8_t v = pmuRead(r) | (1 << bit); Wire.beginTransmission(PMU); Wire.write(r); Wire.write(v); Wire.endTransmission(); }
void pmuInit() { pmuSetBit(0x68, 0); pmuSetBit(0x18, 3); }   // battery detection, fuel gauge on
void readBattery() {
  lastBatRead = millis();
  bool present = pmuRead(0x00) & 0x08;
  batPct = present ? min(100, (int)pmuRead(0xA4)) : -1;
  batCharging = present && ((pmuRead(0x01) >> 5) & 0x03) == 0x01;
}
float statusWidth(const String &t) { float w = 0; for (char c : t) { const char *p = strchr(STATUS_CHARS, c); if (p) w += statusG[p - STATUS_CHARS].adv; } return w; }
// top right of every page: the time (not on the clock page, which has a big one) and the battery
void drawStatus() {
  if (!haveGlyphs) return;
  int right = PW - 22, top = 8;
  for (int y = 2; y < 28; y++) for (int x = right - 190; x < right + 2; x++) bwSet(x, y, false);
  int ix = right - 24;
  if (batPct >= 0) {                                     // the battery: outline, nub, fill
    for (int x = ix; x < ix + 22; x++) { bwSet(x, top + 2, true); bwSet(x, top + 13, true); }
    for (int y = top + 2; y < top + 14; y++) { bwSet(ix, y, true); bwSet(ix + 21, y, true); }
    for (int y = top + 5; y < top + 11; y++) { bwSet(ix + 22, y, true); bwSet(ix + 23, y, true); }
    int f = (18 * batPct + 50) / 100; for (int y = top + 4; y < top + 12; y++) for (int x = ix + 2; x < ix + 2 + f; x++) bwSet(x, y, true);
  }
  String t = batPct >= 0 ? String(batCharging ? "+" : "") + String(batPct) + "%" : "USB";
  if (!(curPage == 2 && curSub == -1) && timeKnown()) {
    struct tm tm; getLocalTime(&tm);
    char b[12]; snprintf(b, sizeof b, "%d:%02d %s   ", (tm.tm_hour + 11) % 12 + 1, tm.tm_min, tm.tm_hour < 12 ? "AM" : "PM");
    t = String(b) + t;
  }
  float x = (batPct >= 0 ? ix - 6 : right) - statusWidth(t);
  for (char c : t) { const char *p = strchr(STATUS_CHARS, c); if (!p) continue; const Glyph &g = statusG[p - STATUS_CHARS]; if (g.bits) drawGlyph(g, (int)lroundf(x), top + 13); x += g.adv; }
  lastStatusMin = timeKnown() ? (int)(time(nullptr) / 60) : -1; lastStatusPct = batPct;
}

void statusInto2bpp(uint8_t *g2) {
  memset(bw, 0xFF, BW); drawStatus();
  for (int y = 2; y < 28; y++) for (int x = PW - 214; x < PW - 18; x++) {
    int X, Y; mapXY(x, y, X, Y); int i = Y * 800 + X;
    uint8_t lvl = (bw[Y * 100 + (X >> 3)] & (0x80 >> (X & 7))) ? 3 : 0;
    g2[i >> 2] = (g2[i >> 2] & ~(0xC0 >> (2 * (i & 3)))) | (lvl << (6 - 2 * (i & 3)));
  }
}

// the home screen's highlight: the chosen square turned inside out (black, with the icon in white)
void invertCell(int i) {
  if (i < 0 || i >= nCells) return;
  const Cell &c = cells[i];
  for (int y = c.y + 3; y < c.y + c.h - 3; y++) for (int x = c.x + 3; x < c.x + c.w - 3; x++) {
    int X, Y; mapXY(x, y, X, Y); bw[Y * 100 + (X >> 3)] ^= 0x80 >> (X & 7);
  }
}
void moveHome(int d) {
  int next = homeSel;
  for (int k = 0; k < nCells; k++) { next = (next + d + nCells) % nCells; if (cells[next].page >= 0) break; }
  if (next == homeSel) return;
  memcpy(scratch, bw, BW);
  invertCell(homeSel); invertCell(next); homeSel = next;
  EPD_3IN97_PartialFull(bw, scratch);
}

// ================================================================ the clock
void drawGlyph(const Glyph &g, int penX, int base) {
  int rb = (g.w + 7) / 8;
  for (int r = 0; r < g.h; r++) for (int c = 0; c < g.w; c++)
    if (g.bits[r * rb + c / 8] & (0x80 >> (c % 8))) bwSet(penX + g.ox + c, base + g.oy + r, true);
}
bool timeKnown() { return time(nullptr) > 1700000000; }
void drawClock(const struct tm &t) {
  for (int y = boxY; y < boxY + boxH; y++) for (int x = boxX; x < boxX + boxW; x++) bwSet(x, y, false);
  char s[8]; snprintf(s, sizeof s, "%d:%02d", (t.tm_hour + 11) % 12 + 1, t.tm_min);
  float pen = clockX;
  for (char *p = s; *p; p++) { const Glyph &g = big[*p == ':' ? 10 : *p - '0']; drawGlyph(g, (int)lroundf(pen), clockBase); pen += g.adv; }
  drawGlyph(t.tm_hour < 12 ? smallAM : smallPM, (int)lroundf(pen - clockX) + clockX + clockGap, clockBase);
}
// the clock's box on the panel, widened to whole bytes
void clockWindow(int &x0, int &y0, int &x1, int &y1) {
  int ax, ay, bx, by; mapXY(boxX, boxY, ax, ay); mapXY(boxX + boxW - 1, boxY + boxH - 1, bx, by);
  x0 = min(ax, bx) & ~7; x1 = (max(ax, bx) + 8) & ~7; y0 = min(ay, by); y1 = max(ay, by) + 1;
}
int partials = 0, lastClockMin = -1, barTicks = 0;
uint32_t barTickCount = 0, lastRefreshMs = 0, loops = 0;
void tickClock(bool force) {
  if (!haveGlyphs || !timeKnown() || curPage != 2 || curSub != -1) return;
  struct tm t; getLocalTime(&t);
  int m = t.tm_hour * 60 + t.tm_min;
  if (!force && (m == lastClockMin || t.tm_min % clockEvery)) return;
  lastClockMin = m;
  memcpy(scratch, bw, BW);
  drawClock(t); drawStatus();
  if (partials % 10 == 9) memset(scratch, 0xFF, BW);   // re-darken everything now and then
  if (++partials >= 30) { partials = 0; EPD_3IN97_ShowBW(bw); }   // a full refresh now and then clears the ghosting
  else EPD_3IN97_PartialFull(bw, scratch);
}

// ================================================================ the Music page
bool songActive() { return songId.length() && (songPlaying || millis() - lastPlayingAt < 10 * 60000UL); }
void blit(const uint8_t *bits, int x0, int y0, int w, int h) {       // black pixels only
  int rb = (w + 7) / 8;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (bits[y * rb + x / 8] & (0x80 >> (x % 8))) bwSet(x0 + x, y0 + y, true);
}
float textWidth(Glyph *g, const String &t) { float w = 0; for (char c : t) if (c >= 32 && c < 127) w += g[c - 32].adv; return w; }
void drawText(Glyph *g, const String &t, float x, int base) { for (char c : t) { if (c < 32 || c > 126) continue; drawGlyph(g[c - 32], (int)lroundf(x), base); x += g[c - 32].adv; } }
void centred(Glyph *g, const String &t, int base) { drawText(g, t, songCx - textWidth(g, t) / 2, base); }
// up to n lines, words kept whole, the last one cut short with "..." if it has to be
int wrapLines(Glyph *g, const String &text, int max, int n, String *out) {
  int count = 0; String line = "", rest = text; rest.trim();
  while (rest.length() && count < n) {
    int sp = rest.indexOf(' '); String word = sp < 0 ? rest : rest.substring(0, sp);
    String trial = line.length() ? line + " " + word : word;
    if (textWidth(g, trial) <= max || !line.length()) { line = trial; rest = sp < 0 ? "" : rest.substring(sp + 1); }
    else { out[count++] = line; line = ""; }
  }
  if (count < n && line.length()) out[count++] = line;
  if (rest.length() && count) {                      // didn't fit: shorten the last line
    String &l = out[count - 1]; l += " " + rest;
    while (l.length() && textWidth(g, l + "...") > max) l.remove(l.length() - 1);
    l.trim(); l += "...";
  }
  return count;
}
int elapsed() { long e = progressMs + (songPlaying ? (long)(millis() - progressAt) : 0); return (int)constrain(e, 0L, (long)durationMs); }
String mmss(int ms) { int s = ms / 1000; char b[8]; snprintf(b, 8, "%d:%02d", s / 60, s % 60); return b; }
int barFill() { return durationMs ? (int)((long)barW * elapsed() / durationMs) : 0; }
const Glyph &barGlyph(char c) { return barG[c == ':' ? 10 : constrain(c - '0', 0, 9)]; }
void drawBar() {
  for (int y = barY - 2; y < barTimes + 4; y++) for (int x = 0; x < PW; x++) bwSet(x, y, false);
  for (int x = barX; x < barX + barW; x++) { bwSet(x, barY, true); bwSet(x, barY + barH - 1, true); }
  for (int y = barY; y < barY + barH; y++) { bwSet(barX, y, true); bwSet(barX + barW - 1, y, true); }
  int f = barFill(); for (int y = barY; y < barY + barH; y++) for (int x = barX; x < barX + f; x++) bwSet(x, y, true);
  String a = mmss(elapsed()), b = mmss(durationMs);
  float wb = 0; for (char c : b) wb += barGlyph(c).adv;
  float x = barX; for (char c : a) { drawGlyph(barGlyph(c), (int)lroundf(x), barTimes); x += barGlyph(c).adv; }
  x = barX + barW - wb; for (char c : b) { drawGlyph(barGlyph(c), (int)lroundf(x), barTimes); x += barGlyph(c).adv; }
  shownBar = elapsed() / 1000;
}
void drawMusic() {
  memset(bw, 0xFF, BW);
  blit(frameBits, 0, 0, PW, PH);
  if (artBits) for (int y = 0; y < artS; y++) for (int x = 0; x < artS; x++) if (artBits[y * artS + x]) bwSet(artX + x, artY + y, true);
  drawBar();
  String lines[2]; int n = wrapLines(songF.g, songName, songMax, 2, lines);
  for (int i = 0; i < n; i++) centred(songF.g, lines[i], songBase + i * songLH);
  int ab = songBase + max(0, n - 1) * songLH + artistGap;
  String art1[1]; if (wrapLines(artistF.g, songArtist, artistMax, 1, art1)) centred(artistF.g, art1[0], ab);
  blit(songLiked ? heartFull : heartEmpty, songCx + heartDX, ab + heartDY, 48, 30);
  drawStatus();
}

// ================================================================ showing a page
int detailCount(int page) { int n = 0; for (int i = 0; i < nViews; i++) if (views[i].page == page && views[i].sub >= 0) n++; return n; }
View *findView(int page, int sub) { for (int i = 0; i < nViews; i++) if (views[i].page == page && views[i].sub == sub && views[i].data) return &views[i]; return nullptr; }
void pollPlaying();
void post(const String &path);
// ---------- the Reach page: approved pictures, newest first ----------
struct Pic { String id, name, caption; };
Pic pics[20]; int nPics = 0, picIdx = 0; String picLoaded = ""; uint8_t *picData = nullptr; uint32_t lastPicPoll = 0;
uint8_t *reachFrame = nullptr; int rPicX, rPicY, rPicS, rCx, rName, rCap, rLh, rMax, rLines; bool haveReachKit = false, reachShown = false;
bool get(const String &path, HTTPClient &http);
bool readAll(HTTPClient &http, uint8_t *dst, size_t want);
uint8_t *b64(const char *in, size_t &n);
bool fetchReachKit() {
  HTTPClient http; if (!get("/board/kit?which=reach", http)) return false;
  if (http.GET() != 200) { http.end(); return false; }
  JsonDocument d; DeserializationError e = deserializeJson(d, http.getString()); http.end();
  if (e || (int)(d["w"] | 0) != PW || (int)(d["h"] | 0) != PH) return false;
  size_t n; free(reachFrame); reachFrame = b64(d["frame"]["bits"] | "", n);
  rPicX = d["pic"][0]; rPicY = d["pic"][1]; rPicS = d["pic"][2]; rCx = d["cx"]; rName = d["name"]; rCap = d["cap"]; rLh = d["lh"]; rMax = d["max"]; rLines = d["lines"] | 3;
  return haveReachKit = reachFrame != nullptr;
}
void fetchPictures() {
  lastPicPoll = millis();
  HTTPClient http; if (!get("/board/pictures", http)) return;
  if (http.GET() != 200) { http.end(); return; }
  JsonDocument d; if (deserializeJson(d, http.getString())) { http.end(); return; } http.end();
  String newest = nPics ? pics[0].id : "";
  nPics = 0;
  for (JsonObject p : d["pictures"].as<JsonArray>()) { if (nPics >= 20) break; pics[nPics].id = (const char *)(p["id"] | ""); pics[nPics].name = (const char *)(p["name"] | ""); pics[nPics].caption = (const char *)(p["caption"] | ""); nPics++; }
  if (nPics && pics[0].id != newest) picIdx = 0;     // something new: show it first
  if (picIdx >= nPics) picIdx = 0;
}
bool loadPicture() {
  if (!nPics) return false;
  if (picLoaded == pics[picIdx].id && picData) return true;
  if (!picData) picData = (uint8_t *)ps_malloc(48400);
  HTTPClient http; if (!picData || !get("/board/picture?id=" + pics[picIdx].id, http)) return false;
  bool ok = http.GET() == 200 && readAll(http, picData, 48400); http.end();
  picLoaded = ok ? pics[picIdx].id : "";
  return ok;
}
int wrapLines(Glyph *g, const String &text, int max, int n, String *out);
void centred(Glyph *g, const String &t, int base);
// the page in black and white first (frame, words, status), then widened to 4 greys with the picture laid in
bool showReach() {
  if (!haveReachKit || !haveKit || !nPics || !loadPicture()) return false;
  memset(bw, 0xFF, BW);
  blit(reachFrame, 0, 0, PW, PH);
  int save = songCx; songCx = rCx;
  String nm[1]; if (wrapLines(songF.g, "From " + pics[picIdx].name, rMax, 1, nm)) centred(songF.g, nm[0], rName);
  String cap[8]; int n = wrapLines(artistF.g, pics[picIdx].caption, rMax, min(rLines, 8), cap);
  for (int i = 0; i < n; i++) centred(artistF.g, cap[i], rCap + i * rLh);
  songCx = save;
  drawStatus();
  for (int i = 0; i < 384000; i++) { int lvl = (bw[i >> 3] & (0x80 >> (i & 7))) ? 3 : 0; if ((i & 3) == 0) scratch[i >> 2] = 0; scratch[i >> 2] |= lvl << (6 - 2 * (i & 3)); }
  for (int y = 0; y < rPicS; y++) for (int x = 0; x < rPicS; x++) {
    int sx = x * 440 / rPicS, sy = y * 440 / rPicS, si = sy * 440 + sx;
    int lvl = (picData[si >> 2] >> (6 - 2 * (si & 3))) & 3;
    int X, Y; mapXY(rPicX + x, rPicY + y, X, Y); int i = Y * 800 + X;
    scratch[i >> 2] = (scratch[i >> 2] & ~(0xC0 >> (2 * (i & 3)))) | (lvl << (6 - 2 * (i & 3)));
  }
  EPD_3IN97_Show4Gray(scratch, bw);
  memset(bw, 0xFF, BW);
  return true;
}
void show() {
  reachShown = false;
  if ((curPage == 9 || curPage == 10) && curSub == -1) {
    View *v = findView(curPage, -1);
    if (v && !v->grey && haveKit && (haveApps || fetchApps())) {
      String today = timeKnown() ? String((int)(time(nullptr) / 86400)) : "";
      if (curPage == 9 && cardDay != today) { if (dealCard(false)) cardDay = today; }
      expandView(v);
      if (curPage == 9) drawTarot(); else { editing = false; drawAlarm(); }
      drawStatus();
      EPD_3IN97_ShowBW(bw); partials = 0;
      return;
    }
  }
  if (curPage == 4 && curSub == -1) {
    if (WiFi.status() == WL_CONNECTED && (!lastPicPoll || millis() - lastPicPoll > 60000)) { if (!haveReachKit) fetchReachKit(); fetchPictures(); }
    if (showReach()) { reachShown = true; partials = 0; return; }
  }
  if (curPage == 3 && curSub == -1) {
    if (WiFi.status() == WL_CONNECTED && millis() - lastSongPoll > 8000) pollPlaying();
    shownActive = songActive() && haveKit; shownKey = songId + (songLiked ? "+" : "");
    if (shownActive) { drawMusic(); shownSong = songId; EPD_3IN97_ShowBW(bw); partials = 0; return; }
  }
  View *v = findView(curPage, curSub);
  if (!v) { message("Waiting for the paper", "Bernard hasn't handed over", "today's pages yet.", "They'll appear here on their own."); return; }
  if (v->grey) {
    const uint8_t *src = v->data;
    if (flip) { for (size_t i = 0; i < G2; i++) { uint8_t b = src[G2 - 1 - i]; scratch[i] = (b >> 6) | ((b >> 2) & 0x0C) | ((b << 2) & 0x30) | (b << 6); } }
    else memcpy(scratch, src, G2);
    statusInto2bpp(scratch); src = scratch;
    // Show4Gray needs its own scratch; use the black/white buffers back to back (they're one allocation)
    EPD_3IN97_Show4Gray(src, bw);
    memset(bw, 0xFF, BW);
  } else {
    memset(bw, 0xFF, BW);
    for (int y = 0; y < 480; y++) for (int x = 0; x < 800; x++) {
      int i = y * 800 + x;
      if (((v->data[i >> 2] >> (6 - 2 * (i & 3))) & 3) < 2) {
        int X = flip ? 799 - x : x, Y = flip ? 479 - y : y;
        bw[Y * 100 + (X >> 3)] &= ~(0x80 >> (X & 7));
      }
    }
    drawStatus();
    if (curPage == HOME) invertCell(homeSel);
    if (curPage == 2 && curSub == -1) {
      if (haveGlyphs && timeKnown()) { struct tm t; getLocalTime(&t); drawClock(t); lastClockMin = t.tm_hour * 60 + t.tm_min; }
    }
    EPD_3IN97_ShowBW(bw);
    partials = 0;
  }
}

// the Music page while it's up: a new song or a like redraws the page without a flash;
// otherwise just the time bar's strip ticks along, once a second
void refreshMusic() {
  if (curPage != 3 || curSub != -1) return;
  bool active = songActive() && haveKit; String k = songId + (songLiked ? "+" : "");
  if (active != shownActive || (active && k != shownKey)) {
    memcpy(scratch, bw, BW);
    if (active) drawMusic();
    else {
      View *v = findView(3, -1); if (!v) return;
      memset(bw, 0xFF, BW);
      for (int y = 0; y < 480; y++) for (int x = 0; x < 800; x++) {
        int i = y * 800 + x;
        if (((v->data[i >> 2] >> (6 - 2 * (i & 3))) & 3) < 2) { int X = flip ? 799 - x : x, Y = flip ? 479 - y : y; bw[Y * 100 + (X >> 3)] &= ~(0x80 >> (X & 7)); }
      }
    }
    bool newArt = active && songId != shownSong;
    shownActive = active; shownKey = k; shownSong = active ? songId : "";
    if (newArt || ++partials >= 40) { partials = 0; EPD_3IN97_ShowBW(bw); }   // a new cover: a full refresh, so the old one leaves no shadow
    else EPD_3IN97_PartialFull(bw, scratch);
    return;
  }
  if (!active || !songPlaying || elapsed() / 1000 == shownBar) return;
  // just the bar moves: the whole screen is sent as a partial refresh, and only the pixels that
  // changed (the bar and its times) actually flip, so nothing else blinks
  memcpy(scratch, bw, BW);
  drawBar(); drawStatus();
  // pixels a partial redraw doesn't change slowly fade; every 20 ticks, say the page "was" all white,
  // so every black pixel (the cover, the text) is driven black again, still without a flash
  if (++barTicks % 20 == 0) memset(scratch, 0xFF, BW);
  uint32_t t0 = millis();
  EPD_3IN97_PartialFull(bw, scratch);
  lastRefreshMs = millis() - t0; barTickCount++;
}

void tickStatus() {
  if (curPage == 2 && curSub == -1) return;              // the clock page ticks itself
  if (curPage == 3 && curSub == -1 && shownActive) return; // so does the music page
  if (reachShown) return;                                   // a picture page in greys: it updates when it's next drawn
  View *v = findView(curPage, curSub); if (!v || v->grey || !haveGlyphs || !timeKnown()) return;
  if ((int)(time(nullptr) / 60) == lastStatusMin && batPct == lastStatusPct) return;
  memcpy(scratch, bw, BW);
  drawStatus();
  if (++statusTicks % 10 == 0) memset(scratch, 0xFF, BW);   // re-darken everything now and then
  EPD_3IN97_PartialFull(bw, scratch);
}

// ================================================================ talking to Bernard
String playingNote = "";
String lastNote() {
  return "v" + String(FW_VERSION) + " pg:" + String(curPage) + "/" + String(curSub) + " busy:" + String(EPD_busyTimeouts) + " sp:" + playingNote +
    " act:" + String(shownActive) + String(songPlaying) + " el:" + String(elapsed() / 1000) + "/" + String(durationMs / 1000) + " bar:" + String(barTickCount) +
    " ms:" + String(lastRefreshMs) + " loops:" + String(loops) + " up:" + String(millis() / 60000) + "m";
}
NetworkClientSecure tls;
bool get(const String &path, HTTPClient &http) {
  http.setTimeout(20000);
  if (!http.begin(tls, String(API) + path)) return false;
  http.addHeader("Authorization", "Bearer " + key);
  http.addHeader("X-Board-Firmware", String(FW_VERSION));
  http.addHeader("X-Board-Note", lastNote());
  http.addHeader("X-Board-Battery", String(batPct) + (batCharging ? "+" : ""));
  return true;
}
bool readAll(HTTPClient &http, uint8_t *dst, size_t want) {
  WiFiClient *s = http.getStreamPtr(); size_t got = 0; uint32_t t0 = millis();
  while (got < want && millis() - t0 < 30000) {
    int a = s->available();
    if (a > 0) got += s->readBytes(dst + got, min((size_t)a, want - got)); else delay(5);
  }
  return got == want;
}
uint8_t *b64(const char *in, size_t &n) {
  size_t len = strlen(in); uint8_t *out = (uint8_t *)ps_malloc(len); n = 0;
  if (out) mbedtls_base64_decode(out, len, &n, (const uint8_t *)in, len);
  return out;
}
void loadGlyph(Glyph &g, JsonObject o) {
  g.adv = o["adv"]; g.w = o["w"]; g.h = o["h"]; g.ox = o["ox"]; g.oy = o["oy"];
  size_t n; if (g.bits) free(g.bits); g.bits = b64(o["bits"] | "", n);
}
bool fetchGlyphs() {
  HTTPClient http; if (!get("/board/glyphs", http)) return false;
  if (http.GET() != 200) { http.end(); return false; }
  JsonDocument d; DeserializationError e = deserializeJson(d, http.getString()); http.end();
  if (e) return false;
  boxX = d["box"][0]; boxY = d["box"][1]; boxW = d["box"][2]; boxH = d["box"][3];
  clockX = d["x"]; clockBase = d["base"]; clockGap = d["gap"];
  const char *chars = "0123456789:";
  for (int i = 0; i < 11; i++) { char k[2] = { chars[i], 0 }; loadGlyph(big[i], d["big"][k]); }
  loadGlyph(smallAM, d["small"]["AM"]); loadGlyph(smallPM, d["small"]["PM"]);
  for (int i = 0; STATUS_CHARS[i]; i++) { char k[2] = { STATUS_CHARS[i], 0 }; if (!d["status"][k].isNull()) loadGlyph(statusG[i], d["status"][k]); }
  return haveGlyphs = true;
}
void loadFont(Font &f, JsonObject g) { for (int i = 0; i < 95; i++) { char k[2] = { (char)(32 + i), 0 }; loadGlyph(f.g[i], g[k]); } }
bool fetchKit() {
  HTTPClient http; if (!get("/board/kit", http)) return false;
  if (http.GET() != 200) { http.end(); return false; }
  JsonDocument d; DeserializationError e = deserializeJson(d, http.getString()); http.end();
  if (e || (int)(d["frame"]["h"] | 0) != PH || (int)(d["frame"]["w"] | 0) != PW) return false;   // a kit for the other way up: wait for the new one
  size_t n;
  if (frameBits) free(frameBits); frameBits = b64(d["frame"]["bits"] | "", n);
  if (heartEmpty) free(heartEmpty); heartEmpty = b64(d["heart"]["empty"]["bits"] | "", n);
  if (heartFull) free(heartFull); heartFull = b64(d["heart"]["full"]["bits"] | "", n);
  heartDX = d["heart"]["dx"]; heartDY = d["heart"]["dy"]; songCx = d["cx"] | PW / 2;
  artX = d["art"][0]; artY = d["art"][1]; artS = d["art"][2];
  barX = d["bar"]["x"]; barY = d["bar"]["y"]; barW = d["bar"]["w"]; barH = d["bar"]["h"]; barTimes = d["bar"]["times"];
  const char *digits = "0123456789:";
  for (int i = 0; i < 11; i++) { char k[2] = { digits[i], 0 }; loadGlyph(barG[i], d["bar"]["glyphs"][k]); }
  songBase = d["song"]["base"]; songLH = d["song"]["lh"]; songMax = d["song"]["max"]; artistGap = d["artistGap"]; artistMax = d["artist"]["max"];
  loadFont(songF, d["song"]["glyphs"]); loadFont(artistF, d["artist"]["glyphs"]);
  free(artBits); artBits = nullptr; songId = "";       // the art box may have changed size
  return haveKit = frameBits && heartEmpty && heartFull;
}

// album art: Spotify's JPEG, made grey, sized to the box, then dithered to black and white
// (black and white, not the 4 greys, so the clock and song changes can still refresh without a flash)
uint8_t *greyImg = nullptr; int greyW = 0, greyH = 0;
int jpegDraw(JPEGDRAW *p) {
  uint8_t *px = (uint8_t *)p->pPixels;
  for (int y = 0; y < p->iHeight; y++) for (int x = 0; x < p->iWidth; x++) {
    int X = p->x + x, Y = p->y + y;
    if (X < greyW && Y < greyH) greyImg[Y * greyW + X] = px[y * p->iWidth + x];
  }
  return 1;
}
String urlEncode(const String &s) { String o; char b[4]; for (char c : s) { if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.') o += c; else { snprintf(b, 4, "%%%02X", (uint8_t)c); o += b; } } return o; }
// a picture from Bernard's relay: JPEG -> grey -> sized to cover w x h -> Floyd-Steinberg to black and white
// (out: w*h bytes, 1 = black; made if null)
bool fetchImage(const String &url, int W, int H, uint8_t *&out) {
  if (W <= 0 || H <= 0) return false;
  HTTPClient http; if (!get("/board/art?u=" + urlEncode(url), http)) return false;
  if (http.GET() != 200) { http.end(); return false; }
  int len = http.getSize(); const int CAP = 400000;
  uint8_t *jpg = (uint8_t *)ps_malloc(len > 0 ? len : CAP); bool ok = jpg;
  if (ok && len > 0 && len <= CAP) ok = readAll(http, jpg, len);
  else if (ok) {                                       // no length given: read until the server's done
    WiFiClient *st = http.getStreamPtr(); len = 0; uint32_t t0 = millis();
    while ((http.connected() || st->available()) && len < CAP && millis() - t0 < 20000) { int a = st->available(); if (a > 0) len += st->readBytes(jpg + len, min(a, CAP - len)); else delay(5); }
    ok = len > 0;
  }
  http.end();
  if (!ok) { free(jpg); return false; }
  static JPEGDEC jpeg;
  if (!jpeg.openRAM(jpg, len, jpegDraw)) { free(jpg); return false; }
  jpeg.setPixelType(EIGHT_BIT_GRAYSCALE);
  greyW = jpeg.getWidth(); greyH = jpeg.getHeight();
  free(greyImg); greyImg = (uint8_t *)ps_calloc(greyW * greyH, 1);
  ok = greyImg && jpeg.decode(0, 0, 0); jpeg.close(); free(jpg);
  if (!ok) return false;
  int16_t *e = (int16_t *)ps_malloc(W * H * 2); if (!e) return false;
  float sc = max((float)W / greyW, (float)H / greyH);
  float ox = (greyW - W / sc) / 2, oy = (greyH - H / sc) / 2;
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    int sx = constrain((int)(ox + x / sc), 0, greyW - 1), sy = constrain((int)(oy + y / sc), 0, greyH - 1);
    e[y * W + x] = greyImg[sy * greyW + sx];
  }
  if (!out) out = (uint8_t *)ps_malloc(W * H);
  if (!out) { free(e); return false; }
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    int i = y * W + x, old = e[i], v = old < 128 ? 0 : 255, err = old - v;
    out[i] = v == 0;
    if (x + 1 < W) e[i + 1] += err * 7 / 16;
    if (y + 1 < H) { if (x) e[i + W - 1] += err * 3 / 16; e[i + W] += err * 5 / 16; if (x + 1 < W) e[i + W + 1] += err / 16; }
  }
  free(e);
  return true;
}
bool fetchArt(const String &url) { return artS && fetchImage(url, artS, artS, artBits); }

// ---------- Tarot and Alarm ----------
bool fetchApps() {
  HTTPClient http; if (!get("/board/kit?which=apps", http)) return false;
  if (http.GET() != 200) { http.end(); return false; }
  JsonDocument d; if (deserializeJson(d, http.getString())) { http.end(); return false; } http.end();
  JsonObject t = d["tarot"], a = d["alarm"];
  for (int i = 0; i < 4; i++) tImg[i] = t["img"][i];
  tCx = t["cx"]; tName = t["name"]; tCap = t["cap"]; tLh = t["lh"]; tLines = t["lines"] | 4; tMax = t["max"];
  aHead = a["head"]; aHint = a["hint"]; aTop = a["top"]; aRowH = a["rowH"]; aBase = a["base"]; aX = a["x"]; aRight = a["right"];
  return haveApps = tMax > 0 && aRowH > 0;
}
bool dealCard(bool random) {
  HTTPClient http; if (!get(String("/board/tarot?pick=") + (random ? "random" : "today"), http)) return false;
  if (http.GET() != 200) { http.end(); return false; }
  JsonDocument d; if (deserializeJson(d, http.getString())) { http.end(); return false; } http.end();
  cardName = (const char *)(d["name"] | ""); cardMeaning = (const char *)(d["meaning"] | "");
  String art = d["art"] | "";
  cardHasArt = art.length() && fetchImage(art, tImg[2], tImg[3], cardBits);
  return cardName.length();
}
// lay a server page into bw (black/white pages only)
void expandView(View *v) {
  memset(bw, 0xFF, BW);
  for (int y = 0; y < 480; y++) for (int x = 0; x < 800; x++) {
    int i = y * 800 + x;
    if (((v->data[i >> 2] >> (6 - 2 * (i & 3))) & 3) < 2) { int X = flip ? 799 - x : x, Y = flip ? 479 - y : y; bw[Y * 100 + (X >> 3)] &= ~(0x80 >> (X & 7)); }
  }
}
void drawTarot() {
  const int x = tImg[0], y = tImg[1], w = tImg[2], h = tImg[3];
  for (int i = -1; i <= w; i++) { bwSet(x + i, y - 1, true); bwSet(x + i, y + h, true); }
  for (int j = -1; j <= h; j++) { bwSet(x - 1, y + j, true); bwSet(x + w, y + j, true); }
  if (cardHasArt && cardBits) for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { if (cardBits[j * w + i]) bwSet(x + i, y + j, true); }
  int save = songCx; songCx = tCx;
  String nm[1]; if (wrapLines(songF.g, cardName, tMax, 1, nm)) centred(songF.g, nm[0], tName);
  String lines[8]; int n = wrapLines(artistF.g, cardMeaning, tMax, min(tLines, 8), lines);
  for (int i = 0; i < n; i++) centred(artistF.g, lines[i], tCap + i * tLh);
  songCx = save;
}
String alarmText(int m) { if (m < 0) return "Off"; char b[12]; snprintf(b, sizeof b, "%d:%02d %s", (m / 60 + 11) % 12 + 1, m % 60, m < 720 ? "AM" : "PM"); return b; }
int wdayOf(int i) { return (i + 1) % 7; }               // Monday is row 0; tm_wday counts from Sunday
void drawAlarm() {
  // the hint line says what the wheel does right now
  for (int y = aHint - 16; y < aHint + 6; y++) for (int x = aX; x < aRight; x++) bwSet(x, y, false);
  drawText(artistF.g, editing ? "Turn to change it. Press to save." : "Turn to choose a day. Press to change it.", aX, aHint);
  for (int i = 0; i < 7; i++) {
    int y = aTop + i * aRowH;
    for (int yy = y + 1; yy < y + aRowH; yy++) for (int x = aX - 6; x < aRight + 6; x++) bwSet(x, yy, false);
    if (i) for (int x = aX; x < aRight; x++) bwSet(x, y, true);
    int m = (editing && i == alarmSel) ? editMin : alarmAt[wdayOf(i)];
    drawText(artistF.g, DAY_NAMES[i], aX, y + aBase);
    String t = (editing && i == alarmSel) ? "< " + alarmText(m) + " >" : alarmText(m);
    drawText(songF.g, t, aRight - textWidth(songF.g, t), y + aBase);
    if (i == alarmSel) for (int yy = y + 4; yy < y + aRowH - 3; yy++) for (int x = aX - 6; x < aRight + 6; x++) {   // the chosen day, inside out
      int X, Y; mapXY(x, yy, X, Y); bw[Y * 100 + (X >> 3)] ^= 0x80 >> (X & 7);
    }
  }
}
void alarmKey(int k) {
  memcpy(scratch, bw, BW);
  if (k == 3) {
    if (!editing) { editing = true; editMin = alarmAt[wdayOf(alarmSel)] >= 0 ? alarmAt[wdayOf(alarmSel)] : 7 * 60; }
    else {
      editing = false; alarmAt[wdayOf(alarmSel)] = editMin;
      char t[8]; if (editMin < 0) strcpy(t, "off"); else snprintf(t, 8, "%02d:%02d", editMin / 60, editMin % 60);
      HTTPClient http; if (get("/board/alarm", http)) { http.addHeader("Content-Type", "application/json"); http.POST(String("{\"day\":\"") + DAY_KEYS[alarmSel] + "\",\"time\":\"" + t + "\"}"); http.end(); }
    }
  } else if (editing) {
    // 5-minute steps; one step past 11:55 PM (or before midnight) is Off
    int d = k == 2 ? 5 : -5;
    if (editMin < 0) editMin = d > 0 ? 0 : 23 * 60 + 55;
    else { editMin += d; if (editMin < 0 || editMin >= 1440) editMin = -1; }
  } else alarmSel = (alarmSel + (k == 2 ? 1 : 6)) % 7;
  drawAlarm(); drawStatus();
  EPD_3IN97_PartialFull(bw, scratch);
}

// what's on Spotify right now// what's on Spotify right now
void pollPlaying() {
  lastSongPoll = millis();
  if (!haveKit) fetchKit();
  HTTPClient http; if (!get("/board/playing", http)) { playingNote = "nobegin"; return; }
  int code = http.GET(); playingNote = String(code);
  if (code != 200) { http.end(); return; }
  JsonDocument d; DeserializationError e = deserializeJson(d, http.getString()); http.end();
  if (e) return;
  String id = d["id"] | "";
  songPlaying = d["playing"] | false;
  if (songPlaying) lastPlayingAt = millis();
  if (!id.length()) { if (!songPlaying && millis() - lastPlayingAt > 10 * 60000UL) songId = ""; return; }
  songLiked = d["liked"] | false;
  progressMs = d["progress"] | 0; durationMs = d["duration"] | 0; progressAt = millis();
  if (id != songId) {
    songId = id; songName = (const char *)(d["song"] | ""); songArtist = (const char *)(d["artist"] | "");
    if (!fetchArt(d["art"] | "")) { free(artBits); artBits = nullptr; }
  }
}
void post(const String &path) { HTTPClient http; if (get(path, http)) { http.POST(""); http.end(); } }

int hm(const char *s) { int h, m; return s && sscanf(s, "%d:%d", &h, &m) == 2 ? h * 60 + m : -1; }
void updateFirmware(JsonObject fw);

// every few minutes: new pages? new settings? new firmware?
bool poll() {
  HTTPClient http; if (!get("/board/manifest", http)) return false;
  int code = http.GET();
  if (code == 401) { http.end(); prefs.remove("key"); ESP.restart(); }
  if (code != 200) { http.end(); return false; }
  JsonDocument d; DeserializationError e = deserializeJson(d, http.getString()); http.end();
  if (e) return false;

  JsonObject s = d["settings"];
  const char *days[7] = { "sun", "mon", "tue", "wed", "thu", "fri", "sat" };
  for (int i = 0; i < 7; i++) { const char *v = s["alarm"][days[i]] | "off"; alarmAt[i] = strcmp(v, "off") ? hm(v) : -1; }
  snoozeMin = s["snooze_minutes"] | 9;
  { const char *sn = s["chime"]["sound"] | "bells"; chosenSound = !strcmp(sn, "marimba") ? 1 : !strcmp(sn, "soft-rise") ? 2 : 0; }
  volume = s["chime"]["volume"] | 6; fadeIn = s["chime"]["fade_in_seconds"] | 30;
  JsonObject b = s["board"];
  clockEvery = max(1, (int)(b["clock_minutes"] | 1)); startPage = b["start_page"] | HOME; if (!(startPage >= 0 && startPage <= HOME)) startPage = HOME;
  nightOn = b["night_on"] | false; nightFrom = hm(b["night_from"] | "23:30"); nightTo = hm(b["night_to"] | "06:30");
  bool newFlip = b["flip"] | false;

  const char *tz = d["tz"] | "";
  if (*tz && strcmp(tz, curTz)) { strlcpy(curTz, tz, sizeof curTz); setenv("TZ", curTz, 1); tzset(); }
  JsonObject fw = d["firmware"];
  if (!fw.isNull() && (int)(fw["version"] | 0) > FW_VERSION) updateFirmware(fw);

  JsonObject ed = d["edition"];
  if (ed.isNull()) return true;
  nCells = 0;
  for (JsonObject c : ed["home"].as<JsonArray>()) { if (nCells >= 20) break; cells[nCells++] = { c["x"] | 0, c["y"] | 0, c["w"] | 0, c["h"] | 0, c["page"] | -1 }; }
  if (homeSel >= nCells || (nCells && cells[homeSel].page < 0)) homeSel = 0;
  String id = ed["id"] | "";
  if (id == editionId && newFlip == flip) return true;
  bool land = !strcmp(ed["orientation"] | "portrait", "landscape");
  if (land != landscape) { landscape = land; PW = land ? 800 : 480; PH = land ? 480 : 800; haveKit = false; haveGlyphs = false; }
  if (!haveGlyphs || id != editionId) { fetchGlyphs(); fetchKit(); fetchReachKit(); fetchApps(); }
  // download the pages that changed, into fresh buffers, then swap them in
  View next[32]; int n = 0;
  for (JsonObject v : ed["views"].as<JsonArray>()) {
    if (n >= 32) break;
    View &w = next[n]; w.page = v["page"]; w.sub = v["sub"].isNull() ? -1 : (int)v["sub"]; w.grey = v["grey"]; w.file = (const char *)v["file"]; w.sha = (const char *)v["sha"]; w.data = nullptr;
    for (int i = 0; i < nViews; i++) if (views[i].sha == w.sha && views[i].data) { w.data = views[i].data; views[i].data = nullptr; }
    if (!w.data) {
      HTTPClient h; if (!get("/board/view?f=" + w.file, h) || h.GET() != 200) { h.end(); continue; }
      w.data = (uint8_t *)ps_malloc(G2);
      if (!w.data || !readAll(h, w.data, G2)) { free(w.data); w.data = nullptr; h.end(); continue; }
      h.end();
    }
    n++;
  }
  for (int i = 0; i < nViews; i++) if (views[i].data) free(views[i].data);
  for (int i = 0; i < n; i++) views[i] = next[i];
  nViews = n; editionId = id; flip = newFlip;
  // a new paper (a new day, or the evening edition) brings it to the start page; a redraw after a settings change doesn't
  String paper = (const char *)(ed["paper"] | "");
  if (paper != lastPaper) { curPage = startPage; curSub = -1; lastPaper = paper; }
  return true;
}

void updateFirmware(JsonObject fw) {
  message("Updating", "A new version of the board", "is installing. It restarts", "by itself in about a minute.");
  NetworkClientSecure c; c.setCACert(ROOT_CAS);
  httpUpdate.rebootOnUpdate(true);
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  httpUpdate.update(c, (const char *)(fw["url"] | ""));
  show(); // only reached if it failed: carry on with the old version
}

// ================================================================ pairing
void pair() {
  if (key.length() != 64) {
    char k[65]; for (int i = 0; i < 32; i++) snprintf(k + 2 * i, 3, "%02x", (uint8_t)esp_random());
    key = k; prefs.putString("key", key);
  }
  String shown = "";
  while (true) {
    HTTPClient http;
    if (get("/board/hello", http)) {
      int code = http.POST("");
      if (code == 200) {
        JsonDocument d; deserializeJson(d, http.getString());
        if (d["paired"] | false) { http.end(); return; }
        String c = d["code"] | "";
        if (c.length() == 6 && c != shown) {
          shown = c; String spaced = c.substring(0, 3) + " " + c.substring(3);
          message("Pair this board", "In the Lounge, open the Morning", "Paper room and type this code", "under The board:", spaced.c_str());
        }
      }
      http.end();
    }
    delay(5000);
  }
}

// ================================================================ the alarm
volatile bool ringing = false, previewing = false; volatile uint32_t ringStart = 0; uint32_t previewUntil = 0;
uint32_t snoozeUntil = 0; int firedKey = -1;
void chimeTask(void *) {
  int16_t buf[480]; float t = 0; const float dt = 1.0f / RATE;
  while (true) {
    if (!ringing) { t = 0; vTaskDelay(50); continue; }
    float fade = previewing || fadeIn <= 0 ? 1.0f : min(1.0f, (millis() - ringStart) / (fadeIn * 1000.0f));
    float gain = 0.08f + 0.92f * fade;
    for (int i = 0; i < 480; i++, t += dt) {
      float v = 0;
      if (soundId == 1) {            // four notes, round and short, then a rest
        const float notes[4] = { 523.25f, 659.25f, 783.99f, 659.25f };
        float cyc = fmodf(t, 2.4f); int k = (int)(cyc / 0.35f);
        if (k < 4) { float u = cyc - k * 0.35f; float e = expf(-u * 9); v = e * (sinf(6.2832f * notes[k] * u) + 0.25f * sinf(6.2832f * notes[k] * 4 * u)); }
      } else if (soundId == 2) {    // slow rising notes that swell in
        const float notes[5] = { 440.0f, 493.88f, 554.37f, 659.25f, 739.99f };
        float cyc = fmodf(t, 5.0f); int k = (int)(cyc / 0.9f);
        if (k < 5) { float u = cyc - k * 0.9f; float e = sinf(3.1416f * min(1.0f, u / 0.9f)); v = 0.8f * e * sinf(6.2832f * notes[k] * u); }
      } else {                              // bells: a struck bell, every 2.5 seconds
        float u = fmodf(t, 2.5f), e = expf(-u * 1.6f);
        v = e * (sinf(6.2832f * 660 * u) + 0.5f * sinf(6.2832f * 1320 * u) + 0.35f * sinf(6.2832f * 1822 * u) + 0.2f * sinf(6.2832f * 3564 * u)) * 0.5f;
      }
      buf[i] = (int16_t)(constrain(v * gain, -1.0f, 1.0f) * 26000);
    }
    i2s.write((uint8_t *)buf, sizeof buf);
  }
}
void startRinging() {
  previewing = false; soundId = chosenSound;
  if (codec) es8311_voice_volume_set(codec, 40 + volume * 5, nullptr);
  digitalWrite(PA_CTRL, HIGH);
  ringStart = millis(); ringing = true;
}
void stopRinging() { ringing = false; previewing = false; previewUntil = 0; delay(60); digitalWrite(PA_CTRL, LOW); }
// a few seconds of a chime, when it's picked in the Lounge
void preview(int id, int vol) {
  if (ringing && !previewing) return;          // never cut into a real alarm
  soundId = id;
  if (codec) es8311_voice_volume_set(codec, 40 + vol * 5, nullptr);
  digitalWrite(PA_CTRL, HIGH);
  previewing = true; ringStart = millis(); ringing = true; previewUntil = millis() + 5000;
}
// every few seconds: has the Lounge asked for anything right now?
bool newPicture = false;
uint32_t lastInput = 0, lastPoll = 0, lastKeyAt = 0, firstPressAt = 0; int held = 0; bool pending = false, holdFired = false;
NetworkClientSecure pingTls; HTTPClient pingHttp; uint32_t lastPing = 0;
void ping() {
  lastPing = millis();
  pingHttp.setReuse(true); pingHttp.setTimeout(4000);
  if (!pingHttp.begin(pingTls, String(API) + "/board/ping")) return;
  pingHttp.addHeader("Authorization", "Bearer " + key);
  pingHttp.addHeader("X-Board-Note", lastNote());
  if (pingHttp.GET() == 200) {
    JsonDocument d;
    if (!deserializeJson(d, pingHttp.getString()) && !d["chime"].isNull()) {
      const char *sn = d["chime"]["sound"] | "bells";
      preview(!strcmp(sn, "marimba") ? 1 : !strcmp(sn, "soft-rise") ? 2 : 0, d["chime"]["volume"] | 6);
    }
    if (d["update"] | false) lastPoll = 0;           // "update now" from the Lounge: check straight away
    if (d["picture"] | false) newPicture = true;      // someone just sent a picture: show it if Reach is open
  }
  pingHttp.end();
}
void checkAlarm() {
  if (!timeKnown()) return;
  struct tm t; getLocalTime(&t);
  int m = t.tm_hour * 60 + t.tm_min, k = t.tm_yday * 1440 + m;
  if (ringing && millis() - ringStart > 15 * 60000UL) stopRinging(); // nobody's there: give up after 15 minutes
  if (previewing && millis() > previewUntil) stopRinging();
  if (!ringing && snoozeUntil && millis() > snoozeUntil) { snoozeUntil = 0; startRinging(); }
  if (!ringing && alarmAt[t.tm_wday] == m && firedKey != k) { firedKey = k; snoozeUntil = 0; startRinging(); }
}

// ================================================================ the wheel
int keyNow() { return !digitalRead(KEY_UP) ? 1 : !digitalRead(KEY_DOWN) ? 2 : !digitalRead(KEY_PRESS) ? 3 : 0; }
bool onKey(int k);
// 1 up, 2 down, 3 press, 4 hold, 5 press twice
void act(int k) {
  bool was = ringing || snoozeUntil || previewing;
  if (was) { onKey(k >= 3 ? 3 : k); return; }
  lastInput = millis();
  if (k == 4) { editing = false; if (curPage != HOME) { curPage = HOME; curSub = -1; pending = true; } return; }   // hold: home (an unsaved alarm change is dropped)
  if (curPage == HOME) {
    if (k == 3) { int pg = homeSel < nCells ? cells[homeSel].page : -1; if (pg >= 0) { curPage = pg; curSub = -1; pending = true; } }
    else moveHome(k == 2 ? 1 : -1);
    return;
  }
  if (curPage == 10 && curSub == -1 && haveApps) { alarmKey(k); return; }
  if (curPage == 9 && curSub == -1 && haveApps) {
    if (k == 3) { if (dealCard(true)) { expandView(findView(9, -1)); drawTarot(); drawStatus(); EPD_3IN97_ShowBW(bw); } }   // a new card: a full refresh, so the last one leaves no shadow
    return;
  }
  if (onKey(k)) pending = true;
}
bool onKey(int k) {                                   // true when the page needs drawing again
  lastInput = millis();
  if (previewing) { stopRinging(); return false; }
  if (ringing) { if (k == 3) { stopRinging(); snoozeUntil = millis() + snoozeMin * 60000UL; } else stopRinging(); return false; }
  if (snoozeUntil && k != 3) { snoozeUntil = 0; return false; }   // turning during a snooze switches the alarm off for today
  // Spotify: turn skips (forward or back), press likes; each redraws without a flash
  if (curPage == 3 && curSub == -1 && shownActive) {
    if (k == 3) { songLiked = !songLiked; refreshMusic(); post("/board/like?id=" + songId + "&on=" + (songLiked ? "1" : "0")); }
    else { post(String("/board/skip?dir=") + (k == 2 ? "next" : "previous")); delay(700); pollPlaying(); refreshMusic(); }
    return false;
  }
  // Reach: turn (or press) for the next picture
  if (curPage == 4 && curSub == -1) { if (nPics < 2) return false; picIdx = (picIdx + (k == 1 ? nPics - 1 : 1)) % nPics; return true; }
  // apps with more to see (the paper's full story, the work lists, the paintings): turning walks through them
  int n = detailCount(curPage);
  if (!n || k == 3) return false;
  int at = curSub + 1, next = (at + (k == 2 ? 1 : n)) % (n + 1);
  curSub = next - 1;
  return true;
}

// ================================================================ start
bool inNight() {
  if (!nightOn || !timeKnown()) return false;
  struct tm t; getLocalTime(&t); int m = t.tm_hour * 60 + t.tm_min;
  return nightFrom <= nightTo ? (m >= nightFrom && m < nightTo) : (m >= nightFrom || m < nightTo);
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 7; i++) alarmAt[i] = -1;
  pinMode(KEY_UP, INPUT_PULLUP); pinMode(KEY_DOWN, INPUT_PULLUP); pinMode(KEY_PRESS, INPUT_PULLUP);
  bw = (uint8_t *)ps_malloc(G2);            // black/white page + room for Show4Gray's two planes
  scratch = (uint8_t *)ps_malloc(G2);
  DEV_Module_Init();
  prefs.begin("paper", false);
  key = prefs.getString("key", "");

  // sound
  Wire.begin(I2C_SDA, I2C_SCL);
  pinMode(PA_CTRL, OUTPUT); digitalWrite(PA_CTRL, LOW);
  pmuInit(); readBattery();
  codec = es8311_create(I2C_NUM_0, ES8311_ADDRRES_0);
  if (codec) {
    es8311_clock_config_t clk = { .mclk_inverted = false, .sclk_inverted = false, .mclk_from_mclk_pin = true, .mclk_frequency = RATE * 256, .sample_frequency = RATE };
    es8311_init(codec, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16);
    es8311_microphone_config(codec, false);
  }
  i2s.setPins(I2S_BCK, I2S_LRCK, I2S_DOUT, I2S_DIN, I2S_MCK);
  i2s.begin(I2S_MODE_STD, RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT);
  xTaskCreatePinnedToCore(chimeTask, "chime", 6144, nullptr, 2, nullptr, 0);

  // Wi-Fi: remembered, or asked for through the board's own network
  WiFiManager wm;
  wm.setTitle("Morning Paper");
  wm.setAPCallback([](WiFiManager *) {
    message("Hello", "On your phone, join the Wi-Fi", "network \"Morning Paper\", then pick", "your home Wi-Fi and type its password.");
  });
  wm.setConnectTimeout(30);
  if (!wm.autoConnect("Morning Paper")) ESP.restart();
  configTzTime(TZ_PACIFIC, "pool.ntp.org", "time.google.com");
  tls.setCACert(ROOT_CAS); pingTls.setCACert(ROOT_CAS);

  pair();
  message("Fetching the paper", "Bernard is bringing today's", "pages over.");
  for (int i = 0; i < 20 && !timeKnown(); i++) delay(250);
  poll();
  lastPoll = millis();
  show();
}

void loop() {
  loops++;
  // the wheel: one step per click; a few quick clicks turn several pages, then it draws once
  // the wheel: turning acts at once; a press acts when let go, or after a second held down ("hold")
  int k = keyNow();
  if (k && !held && millis() - lastKeyAt > 120) {
    held = k; lastKeyAt = millis(); holdFired = false;
    if (k != 3) act(k);
  }
  if (held == 3 && k == 3 && !holdFired && millis() - lastKeyAt > 900) { holdFired = true; act(4); }
  if (!k && held) { if (held == 3 && !holdFired) act(3); held = 0; }
  if (pending && millis() - lastKeyAt > 350) { pending = false; show(); }

  checkAlarm();
  if (millis() - lastPing > 5000 && WiFi.status() == WL_CONNECTED && !pending) ping();
  bool night = inNight();
  if (millis() - lastBatRead > 30000) readBattery();
  if (newPicture) { newPicture = false; lastPicPoll = 0; if (curPage == 4 && curSub == -1 && !pending) { fetchPictures(); show(); } }
  if (!night && !pending && curPage == 4 && curSub == -1 && WiFi.status() == WL_CONNECTED && millis() - lastPicPoll > 3 * 60000UL) {
    String before = nPics ? pics[0].id : ""; fetchPictures();
    if ((nPics ? pics[0].id : "") != before) show();
  }
  if (!night && !pending) { tickClock(false); tickStatus(); }
  if (!night && !pending && curPage == 3 && curSub == -1) {
    if (WiFi.status() == WL_CONNECTED && millis() - lastSongPoll > 10000) pollPlaying();
    refreshMusic();
  }

  // after 15 quiet minutes, go back to the page it wakes up on

  if (millis() - lastPoll > 5 * 60000UL || !lastPoll) {
    lastPoll = millis();
    if (WiFi.status() != WL_CONNECTED) WiFi.reconnect();
    else if (!ringing && !night) {
      String before = editionId; bool fl = flip;
      if (poll() && (editionId != before || flip != fl)) show();
    }
  }
  delay(10);
}
