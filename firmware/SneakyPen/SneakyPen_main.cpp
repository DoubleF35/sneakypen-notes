// SneakyPen firmware v0.4 (camera: foto + domanda a Gemini)
// Menu a carosello con icone, tastiera mossa con l'IMU, Wi-Fi, note salvate sulla penna,
// domande a Gemini. Grafica con U8g2 (animazione degli occhi e logo come nella versione "passo 1").
// Un solo tasto: pressione breve = scegli, pressione lunga = indietro.
// Movimento a scatti: un'inclinazione = un passo, poi si torna dritti.
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <U8g2lib.h>
#include <math.h>
#include <vector>
#include <algorithm>
#include "esp_sleep.h"
#include "esp_camera.h"
#include "config.h"
#include "sneakypen_pins.h"

#define W 128
#define H 32

U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C g(U8G2_R0, U8X8_PIN_NONE);
Preferences prefs;
bool fsOk = false;

uint32_t lastActivity = 0;
void activity() { lastActivity = millis(); }

// =====================================================================================
// Grafica: font, icone, easing
// =====================================================================================
#define FONT_BAR   u8g2_font_squeezed_b6_tr
#define FONT_SMALL u8g2_font_5x7_tf
#define FONT_MED   u8g2_font_6x10_tf
#define FONT_LABEL u8g2_font_6x13B_tf
#define FONT_LOGO  u8g2_font_luBIS14_tr

static const uint8_t icon_ask[] = {0x00, 0x00, 0xfc, 0x3f, 0x02, 0x40, 0xc1, 0x83, 0x61, 0x86, 0x01, 0x86, 0x01, 0x83, 0x81, 0x81, 0x81, 0x81, 0x01, 0x80, 0x81, 0x81, 0x02, 0x40, 0xf4, 0x3f, 0x18, 0x00, 0x08, 0x00, 0x00, 0x00};
static const uint8_t icon_note[] = {0x00, 0x00, 0xfc, 0x07, 0x04, 0x0c, 0x04, 0x14, 0x04, 0x3c, 0xe4, 0x27, 0x04, 0x20, 0xe4, 0x2f, 0x04, 0x20, 0xe4, 0x2f, 0x04, 0x20, 0xe4, 0x21, 0x04, 0x20, 0xfc, 0x3f, 0x00, 0x00, 0x00, 0x00};
static const uint8_t icon_cam[] = {0x00, 0x00, 0xe0, 0x07, 0x10, 0x08, 0xfe, 0x7f, 0x02, 0x40, 0xc2, 0x43, 0x22, 0x44, 0x12, 0x48, 0x92, 0x49, 0x12, 0x48, 0x22, 0x44, 0xc2, 0x43, 0x02, 0x40, 0xfe, 0x7f, 0x00, 0x00, 0x00, 0x00};
static const uint8_t icon_wifi[] = {0x00, 0x00, 0x00, 0x00, 0xe0, 0x07, 0x18, 0x18, 0x04, 0x20, 0x02, 0x40, 0xc1, 0x83, 0x30, 0x0c, 0x08, 0x10, 0xc0, 0x03, 0x20, 0x04, 0x00, 0x00, 0x80, 0x01, 0x80, 0x01, 0x00, 0x00, 0x00, 0x00};
static const uint8_t icon_battery[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0x3f, 0x01, 0x20, 0x6d, 0xe3, 0x6d, 0x83, 0x6d, 0x83, 0x6d, 0xe3, 0x01, 0x20, 0xff, 0x3f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static const uint8_t icon_gear[] = {0xc0, 0x03, 0xc0, 0x03, 0x9c, 0x39, 0xfc, 0x3f, 0xfc, 0x3f, 0xf8, 0x1f, 0x3b, 0xdc, 0x3f, 0xfc, 0x3f, 0xfc, 0x3b, 0xdc, 0xf8, 0x1f, 0xfc, 0x3f, 0xfc, 0x3f, 0x9c, 0x39, 0xc0, 0x03, 0xc0, 0x03};
static const uint8_t icon_power[] = {0x00, 0x00, 0x80, 0x01, 0x80, 0x01, 0x88, 0x11, 0x9c, 0x39, 0x8c, 0x31, 0x86, 0x61, 0x86, 0x61, 0x86, 0x61, 0x06, 0x60, 0x06, 0x60, 0x0c, 0x30, 0x1c, 0x38, 0x78, 0x1e, 0xe0, 0x07, 0x00, 0x00};
static const uint8_t icon_wifi_small[] = {0x3e, 0x41, 0x1c, 0x22, 0x00, 0x08};
static const uint8_t icon_bolt_small[] = {0x18, 0x0c, 0x06, 0x1f, 0x0c, 0x06, 0x03};

float clamp01(float t) { return t < 0 ? 0 : (t > 1 ? 1 : t); }
float easeOutCubic(float t) { t = clamp01(t); float u = 1 - t; return 1 - u * u * u; }
float easeInOutCubic(float t) {
  t = clamp01(t);
  if (t < 0.5f) return 4 * t * t * t;
  float u = -2 * t + 2; return 1 - u * u * u / 2;
}
float seg(uint32_t t, uint32_t a, uint32_t b) {
  if (t <= a) return 0; if (t >= b) return 1;
  return (float)(t - a) / (float)(b - a);
}
// avvicina v a target in modo morbido (tau in ms)
float approach(float v, float target, float dtMs, float tau) {
  v += (target - v) * (1 - expf(-dtMs / tau));
  if (fabsf(target - v) < 0.02f) v = target;
  return v;
}

// UTF-8: numero di caratteri e taglio
int u8len(const String& s) { int n = 0; for (size_t i = 0; i < s.length(); i++) if (((uint8_t)s[i] & 0xC0) != 0x80) n++; return n; }
String u8sub(const String& s, int from, int count) {
  int idx = 0; size_t i = 0, a = s.length(), b = s.length();
  for (; i < s.length(); i++) {
    if (((uint8_t)s[i] & 0xC0) == 0x80) continue;
    if (idx == from) a = i;
    if (idx == from + count) { b = i; break; }
    idx++;
  }
  if (a > s.length()) return "";
  return s.substring(a, b);
}
void utf8PopBack(String& s) {
  int i = (int)s.length() - 1;
  if (i < 0) return;
  while (i > 0 && ((uint8_t)s[i] & 0xC0) == 0x80) i--;
  s.remove(i);
}
// taglia il testo per stare in maxW pixel col font corrente
String fitW(const String& s, int maxW) {
  if (g.getUTF8Width(s.c_str()) <= maxW) return s;
  int n = u8len(s);
  while (n > 0) {
    String t = u8sub(s, 0, n) + "..";
    if (g.getUTF8Width(t.c_str()) <= maxW) return t;
    n--;
  }
  return "";
}
void drawCentered(int baseline, const String& s) {
  g.drawUTF8((W - g.getUTF8Width(s.c_str())) / 2, baseline, s.c_str());
}

// Occhi "furtivi" (dalla versione passo 1). open 0..1, look -1..+1, lid 0..1
void drawEyes(int cx, int cy, float open, float look, float lid) {
  const int RX = 8, RY = 6, GAP = 11;
  int ry = (int)lroundf(RY * clamp01(open));
  for (int side = -1; side <= 1; side += 2) {
    int ex = cx + side * GAP;
    g.setDrawColor(1);
    if (ry <= 0) { g.drawHLine(ex - RX, cy, 2 * RX + 1); continue; }
    g.drawFilledEllipse(ex, cy, RX, ry, U8G2_DRAW_ALL);
    g.setDrawColor(0);
    g.drawDisc(ex + (int)lroundf(look * 4), cy + 1, 2, U8G2_DRAW_ALL);
    int lidH = (int)lroundf(clamp01(lid) * ry);
    if (lidH > 0) g.drawBox(ex - RX - 1, cy - ry - 1, 2 * RX + 3, lidH + 1);
  }
  g.setDrawColor(1);
}

// =====================================================================================
// Batteria e USB
// =====================================================================================
float vbat = 0; bool usb = false; uint32_t tBat = 0;

void readPower() {
  uint32_t a = 0, b = 0;
  for (int i = 0; i < 8; i++) { a += analogReadMilliVolts(VBAT_ADC_PIN); b += analogReadMilliVolts(VBUS_DET_PIN); }
  vbat = a / 8 * VBAT_DIVIDER / 1000.0f;
  usb = (b / 8) > VBUS_PRESENT_MV;
  tBat = millis();
}

int batPercent(float v) {
  static const float tv[] = {4.20, 4.10, 4.00, 3.90, 3.80, 3.70, 3.60, 3.50, 3.40, 3.30};
  static const int   tp[] = { 100,   90,   78,   65,   50,   35,   20,   10,    4,    0};
  if (v >= tv[0]) return 100;
  for (int i = 1; i < 10; i++)
    if (v >= tv[i]) return tp[i] + (int)((v - tv[i]) / (tv[i-1] - tv[i]) * (tp[i-1] - tp[i]));
  return 0;
}

// =====================================================================================
// IMU LSM6DSO (registri diretti, solo accelerometro)
// =====================================================================================
bool imuOk = false;
float acc[3] = {0, 0, 1};
float refAcc[3] = {0, 0, 1};
uint8_t axX = 0, axY = 1; int8_t sgX = 1, sgY = 1;

void imuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(IMU_I2C_ADDR); Wire.write(reg); Wire.write(val); Wire.endTransmission();
}
int imuReadReg(uint8_t reg) {
  Wire.beginTransmission(IMU_I2C_ADDR); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(IMU_I2C_ADDR, 1) != 1) return -1;
  return Wire.read();
}
void imuBegin() {
  imuOk = imuReadReg(IMU_WHO_AM_I_REG) == IMU_WHO_AM_I_VAL;
  if (!imuOk) { Serial.println("IMU non trovata"); return; }
  imuWrite(0x12, 0x44);   // CTRL3_C: BDU + auto-incremento
  imuWrite(0x10, 0x40);   // CTRL1_XL: 104 Hz, +-2 g
  delay(30);
}
bool imuRead(float gv[3]) {
  Wire.beginTransmission(IMU_I2C_ADDR); Wire.write(0x28);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(IMU_I2C_ADDR, 6) != 6) return false;
  for (int i = 0; i < 3; i++) {
    int16_t r = Wire.read(); r |= Wire.read() << 8;
    gv[i] = r * 0.000061f;
  }
  return true;
}

struct AxisNav { bool active = false; uint32_t since = 0; };
AxisNav nvX, nvY;

void navReset() {
  for (int i = 0; i < 3; i++) refAcc[i] = acc[i];
  nvX = AxisNav(); nvY = AxisNav();
}

// un'inclinazione = un passo. Per il passo dopo bisogna tornare dritti.
static int navAxis(float d, AxisNav& n) {
  float a = fabsf(d);
  uint32_t now = millis();
  if (n.active) {
    if (a < NAV_DEAD * 0.5f) n.active = false;
    return 0;
  }
  if (a < NAV_DEAD) { n.since = 0; return 0; }
  if (!n.since) { n.since = now; return 0; }
  if (now - n.since < NAV_HOLD_MS) return 0;
  n.since = 0;
  n.active = true;
  activity();
  return d > 0 ? 1 : -1;
}
float tiltX() { return sgX * (acc[axX] - refAcc[axX]); }
float tiltY() { return sgY * (acc[axY] - refAcc[axY]); }
int navX() { return navAxis(tiltX(), nvX); }   // +1 = destra
int navY() { return navAxis(tiltY(), nvY); }   // +1 = giu'
int navAny() { int d = navX(); return d ? d : navY(); }

void imuUpdate() {
  static uint32_t t = 0;
  if (!imuOk || millis() - t < 10) return;
  t = millis();
  float gv[3];
  if (!imuRead(gv)) return;
  for (int i = 0; i < 3; i++) acc[i] = acc[i] * (1.0f - IMU_ALPHA) + gv[i] * IMU_ALPHA;
  // penna quasi dritta: il riferimento segue piano la mano
  if (!nvX.active && !nvY.active && fabsf(tiltX()) < NAV_DEAD * 0.4f && fabsf(tiltY()) < NAV_DEAD * 0.4f)
    for (int i = 0; i < 3; i++) refAcc[i] += (acc[i] - refAcc[i]) * 0.01f;
}

// =====================================================================================
// Tasto
// =====================================================================================
enum Ev { EV_NONE, EV_SHORT, EV_LONG };
bool btnStable = false, btnLastRaw = false, btnLongFired = false, btnIgnore = false;
uint32_t btnChange = 0, btnPress = 0;

void btnInit() {
  pinMode(BTN_PIN, INPUT);
  btnStable = btnLastRaw = digitalRead(BTN_PIN) == LOW;
  btnIgnore = btnStable;   // risveglio col tasto: ignoro la pressione in corso
}

Ev btnPoll() {
  bool raw = digitalRead(BTN_PIN) == LOW;
  uint32_t now = millis();
  if (raw != btnLastRaw) { btnLastRaw = raw; btnChange = now; }
  if (now - btnChange > 25 && raw != btnStable) {
    btnStable = raw;
    if (btnStable) { btnPress = now; btnLongFired = false; }
    else {
      if (btnIgnore) { btnIgnore = false; return EV_NONE; }
      if (!btnLongFired) { activity(); return EV_SHORT; }
    }
  }
  if (btnStable && !btnLongFired && !btnIgnore && now - btnPress > BTN_LONG_MS) {
    btnLongFired = true; activity(); return EV_LONG;
  }
  return EV_NONE;
}
// avanzamento 0..1 della pressione lunga (per la barra che si riempie)
float longProgress() {
  if (!btnStable || btnLongFired || btnIgnore) return 0;
  uint32_t d = millis() - btnPress;
  if (d < 150) return 0;
  return clamp01((float)(d - 150) / (BTN_LONG_MS - 150));
}

// =====================================================================================
// Barra di stato
// =====================================================================================
void statusBar(const String& title) {
  g.setDrawColor(1);
  g.setFontMode(1);
  g.setFont(FONT_BAR);
  int x = W - 13;
  g.drawFrame(x, 0, 12, 7);
  g.drawVLine(x + 12, 2, 3);
  int p = batPercent(vbat);
  bool low = p <= 10 && !usb;
  if (!(low && (millis() / 500) % 2)) {
    int fill = (p * 10 + 50) / 100;
    if (fill > 0) g.drawBox(x + 1, 1, fill, 5);
  }
  if (!usb) {
    char pct[6]; snprintf(pct, sizeof(pct), "%d%%", p);
    x -= g.getStrWidth(pct) + 2;
    g.drawStr(x, 6, pct);
  } else {
    x -= 5 + 3;
    g.drawXBMP(x, 0, 5, 7, icon_bolt_small);
  }
  if (WiFi.status() == WL_CONNECTED) { x -= 7 + 3; g.drawXBMP(x, 0, 7, 6, icon_wifi_small); }
  g.setClipWindow(0, 0, x - 3, 7);
  g.drawUTF8(0, 6, title.c_str());
  g.setMaxClipWindow();
  for (int i = 0; i < W; i += 2) g.drawPixel(i, 8);
  float lp = longProgress();
  if (lp > 0) g.drawHLine(0, 8, (int)(lp * W));
}

void drawArrowLeft(int x, int y)  { g.drawVLine(x + 2, y, 5); g.drawVLine(x + 1, y + 1, 3); g.drawPixel(x, y + 2); }
void drawArrowRight(int x, int y) { g.drawVLine(x, y, 5); g.drawVLine(x + 1, y + 1, 3); g.drawPixel(x + 2, y + 2); }

// =====================================================================================
// Animazione di attesa (task separato, mentre Wi-Fi e HTTP bloccano): occhi che sbirciano
// =====================================================================================
volatile bool busyRun = false;
volatile TaskHandle_t busyTask = nullptr;
String busyLine1, busyLine2;

void busyLoop(void*) {
  uint32_t t0 = millis();
  while (busyRun) {
    uint32_t t = millis() - t0;
    float look = sinf(t / 450.0f);
    float open = 1;
    uint32_t b = t % 2600;                       // ogni tanto sbatte le palpebre
    if (b > 2450) open = fabsf((b - 2525) / 75.0f);
    g.clearBuffer();
    drawEyes(24, 16, open, look, 0.35f);
    g.setFont(FONT_MED);
    g.drawUTF8(50, 14, fitW(busyLine1, 78).c_str());
    g.setFont(FONT_SMALL);
    g.drawUTF8(50, 25, fitW(busyLine2, 78).c_str());
    int dots = (t / 300) % 4;                    // puntini che crescono
    for (int i = 0; i < dots; i++) g.drawBox(50 + i * 4, 29, 2, 2);
    g.sendBuffer();
    vTaskDelay(pdMS_TO_TICKS(30));
  }
  busyTask = nullptr;
  vTaskDelete(NULL);
}
void busyStart(const String& l1, const String& l2 = "") {
  busyLine1 = l1; busyLine2 = l2;
  if (busyRun) return;
  busyRun = true;
  TaskHandle_t h;
  xTaskCreatePinnedToCore(busyLoop, "busy", 4096, NULL, 1, &h, 1);
  busyTask = h;
}
void busyStop() {
  busyRun = false;
  while (busyTask) delay(5);
}

// =====================================================================================
// Risparmio energia
// =====================================================================================
void wifiOff() {
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
}

void camOff();

void goSleep(const char* why = "A presto!") {
  busyStop();
  wifiOff();
  uint32_t t0 = millis();
  while (millis() - t0 < 1100) {                 // occhi assonnati che si chiudono
    float k = clamp01((millis() - t0) / 1100.0f);
    g.clearBuffer();
    drawEyes(W / 2, 12, 1 - easeInOutCubic((k - 0.25f) / 0.6f), 0, 0.5f);
    g.setFont(FONT_SMALL);
    drawCentered(30, why);
    g.sendBuffer();
    delay(25);
  }
  g.setPowerSave(1);
  if (imuOk) imuWrite(0x10, 0x00);          // IMU spenta
  camOff();                                 // camera spenta (pin in ingresso, pull-up su EN)
  while (digitalRead(BTN_PIN) == LOW) delay(10);
  delay(50);
  Serial.println("deep sleep");
  Serial.flush();
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BTN_PIN, 0);
  esp_deep_sleep_start();
}

void serialCmd();

// va chiamata in ogni ciclo di attesa
void tick() {
  imuUpdate();
  if (millis() - tBat > 5000) {
    readPower();
    if (!usb && vbat > 2.5f && vbat * 1000 < VBAT_LOW_MV) goSleep("Batteria scarica");
  }
  if (millis() - lastActivity > SLEEP_AFTER_MS) goSleep();
  serialCmd();
}

// ritmo dei fotogrammi: ~40 fps
bool frameDue() {
  static uint32_t t = 0;
  if (millis() - t < 25) return false;
  t = millis();
  return true;
}

// =====================================================================================
// Schermate base
// =====================================================================================
// messaggio con titolo e fino a 3 righe; ms = 0 aspetta il tasto
void msg(const String& title, const String& l1, const String& l2 = "", const String& l3 = "", uint32_t ms = 0) {
  uint32_t t0 = millis();
  for (;;) {
    tick();
    Ev e = btnPoll();
    if (ms == 0 && e != EV_NONE) return;
    if (ms && millis() - t0 > ms) return;
    if (frameDue()) {
      g.clearBuffer();
      statusBar(title);
      g.setFont(FONT_SMALL);
      g.drawUTF8(0, 17, l1.c_str()); g.drawUTF8(0, 24, l2.c_str()); g.drawUTF8(0, 31, l3.c_str());
      g.sendBuffer();
    }
    delay(5);
  }
}

// lista verticale con barra di selezione animata: indice scelto o -1 (indietro)
int listSelect(const String& title, const std::vector<String>& items, int sel = 0) {
  int n = items.size();
  if (n == 0) return -1;
  if (sel < 0 || sel >= n) sel = 0;
  int top = sel > 0 ? sel - 1 : 0;
  float barY = 10 + (sel - top) * 11;
  uint32_t last = millis();
  navReset();
  for (;;) {
    tick();
    int d = navAny();
    if (d) sel = (sel + d + n) % n;
    Ev e = btnPoll();
    if (e == EV_SHORT) return sel;
    if (e == EV_LONG) return -1;
    if (frameDue()) {
      if (sel < top) top = sel;
      if (sel > top + 1) top = sel - 1;
      uint32_t now = millis();
      barY = approach(barY, 10 + (sel - top) * 11, now - last, 45);
      last = now;
      g.clearBuffer();
      statusBar(title);
      g.setFont(FONT_MED);
      for (int r = 0; r < 2 && top + r < n; r++)
        g.drawUTF8(3, 19 + r * 11, fitW(items[top + r], 118).c_str());
      g.setDrawColor(2);
      g.drawBox(0, (int)lroundf(barY), 124, 11);   // barra in XOR: il testo sotto si inverte
      g.setDrawColor(1);
      if (n > 2) {
        int h = max(3, 22 * 2 / n), y = 10 + (22 - h) * top / max(1, n - 2);
        g.drawVLine(127, y, h);
      }
      g.sendBuffer();
    }
    delay(3);
  }
}

bool confirm(const String& title) {
  return listSelect(title, {"No", "Si"}) == 1;
}

// divide il testo in righe da 'width' caratteri, a parole (UTF-8)
void wrapLines(const String& s, std::vector<String>& lines, int width) {
  lines.clear();
  String line, word;
  auto flushWord = [&]() {
    while (u8len(word) > width) {
      if (line.length()) { lines.push_back(line); line = ""; }
      lines.push_back(u8sub(word, 0, width));
      word = u8sub(word, width, 10000);
    }
    if (!word.length()) return;
    if (u8len(line) + (line.length() ? 1 : 0) + u8len(word) > width) { lines.push_back(line); line = ""; }
    if (line.length()) line += ' ';
    line += word;
    word = "";
  };
  for (size_t i = 0; i <= s.length(); i++) {
    char c = i < s.length() ? s[i] : '\n';
    if (c == ' ' || c == '\t') flushWord();
    else if (c == '\r') continue;
    else if (c == '\n') { flushWord(); if (line.length() || i < s.length()) lines.push_back(line); line = ""; }
    else word += c;
  }
  while (lines.size() && lines.back().length() == 0) lines.pop_back();
  if (lines.empty()) lines.push_back("");
}

// lettore di testo: inclina per scorrere, tasto = pagina dopo (alla fine esce), lungo = esci
void textView(const String& utf8) {
  std::vector<String> lines;
  wrapLines(utf8, lines, 25);
  int n = lines.size(), top = 0, maxTop = max(0, n - 4);
  float y = 0;
  uint32_t last = millis();
  navReset();
  for (;;) {
    tick();
    int d = navAny();
    if (d) top = constrain(top + d, 0, maxTop);
    Ev e = btnPoll();
    if (e == EV_LONG) return;
    if (e == EV_SHORT) {
      if (top >= maxTop) return;
      top = min(top + 4, maxTop);
    }
    if (frameDue()) {
      uint32_t now = millis();
      y = approach(y, top * 8, now - last, 50);
      last = now;
      g.clearBuffer();
      g.setFont(FONT_SMALL);
      int first = (int)(y / 8);
      for (int r = first; r < n && r <= first + 4; r++)
        g.drawUTF8(0, 7 + r * 8 - (int)lroundf(y), lines[r].c_str());
      if (n > 4) {
        int h = max(3, 32 * 4 / n), sy = (int)((32 - h) * y / (maxTop * 8));
        g.drawVLine(127, sy, h);
      }
      float lp = longProgress();
      if (lp > 0) g.drawHLine(0, 31, (int)(lp * W));
      g.sendBuffer();
    }
    delay(3);
  }
}

// =====================================================================================
// Tastiera: 3 righe x 16 tasti da 8x8 px nella parte bassa, testo in alto
// =====================================================================================
#define KC 16
#define KR 3
#define K_SHIFT "\x01"
#define K_SYM   "\x02"
#define K_SPACE "\x03"
#define K_DEL   "\x04"
#define K_OK    "\x05"

static const char* const KB_LO[KC * KR] = {
  "a","b","c","d","e","f","g","h","i","j","k","l","m","n","o","p",
  "q","r","s","t","u","v","w","x","y","z",".",",","?","!","@","-",
  "0","1","2","3","4","5","6","7","8","9","'",K_SHIFT,K_SYM,K_SPACE,K_DEL,K_OK };
static const char* const KB_UP[KC * KR] = {
  "A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P",
  "Q","R","S","T","U","V","W","X","Y","Z",".",",","?","!","@","-",
  "0","1","2","3","4","5","6","7","8","9","'",K_SHIFT,K_SYM,K_SPACE,K_DEL,K_OK };
static const char* const KB_SY[KC * KR] = {
  "!","\"","#","$","%","&","'","(",")","*","+",",","-",".","/",":",
  ";","<","=",">","?","@","[","\\","]","^","_","`","{","|","}","~",
  "à","è","é","ì","ò","ù","°","ç","ñ","£","ü",K_SHIFT,K_SYM,K_SPACE,K_DEL,K_OK };

void drawKey(int col, int row, const char* k, int page) {
  int x = col * 8, y = 8 + row * 8;
  switch (k[0]) {
    case 1:  // shift: freccia in su (piena se maiuscole)
      g.drawTriangle(x + 4, y + 1, x + 1, y + 4, x + 7, y + 4);
      g.drawBox(x + 3, y + 4, 3, 3);
      if (page != 1) { g.setDrawColor(0); g.drawBox(x + 4, y + 3, 1, 3); g.setDrawColor(1); }
      break;
    case 2: g.drawUTF8(x + 2, y + 7, page == 2 ? "a" : "#"); break;
    case 3: g.drawHLine(x + 1, y + 6, 6); g.drawVLine(x + 1, y + 4, 2); g.drawVLine(x + 6, y + 4, 2); break;
    case 4: g.drawTriangle(x, y + 4, x + 3, y + 1, x + 3, y + 7); g.drawBox(x + 3, y + 3, 4, 3); break;
    case 5: g.drawLine(x + 1, y + 4, x + 3, y + 6); g.drawLine(x + 3, y + 6, x + 7, y + 1);
            g.drawLine(x + 1, y + 3, x + 3, y + 5); g.drawLine(x + 3, y + 5, x + 6, y + 1); break;
    default: g.drawUTF8(x + 2, y + 7, k);
  }
}

bool keyboardInput(const String& title, String& txt, size_t maxLen) {
  int kx = 0, ky = 0, page = 0;
  float cx = 0, cy = 0;
  uint32_t last = millis(), tType = 0;
  navReset();
  for (;;) {
    tick();
    int dx = navX(), dy = navY();
    if (dx) kx = (kx + dx + KC) % KC;
    if (dy) ky = (ky + dy + KR) % KR;
    const char* const* tbl = page == 0 ? KB_LO : page == 1 ? KB_UP : KB_SY;
    Ev e = btnPoll();
    if (e == EV_LONG) return false;
    if (e == EV_SHORT) {
      const char* k = tbl[ky * KC + kx];
      switch (k[0]) {
        case 1: page = page == 1 ? 0 : 1; break;
        case 2: page = page == 2 ? 0 : 2; break;
        case 3: if (txt.length() < maxLen) txt += ' '; break;
        case 4: utf8PopBack(txt); break;
        case 5: txt.trim(); return true;
        default: if (txt.length() + strlen(k) <= maxLen) txt += k;
      }
      tbl = page == 0 ? KB_LO : page == 1 ? KB_UP : KB_SY;
      tType = millis();
    }
    if (frameDue()) {
      uint32_t now = millis();
      // il cursore scivola da un tasto all'altro (salto diretto se fa il giro)
      if (fabsf(kx * 8 - cx) > 40) cx = kx * 8;
      if (fabsf(ky * 8 - cy) > 12) cy = ky * 8;
      cx = approach(cx, kx * 8, now - last, 35);
      cy = approach(cy, ky * 8, now - last, 35);
      last = now;
      g.clearBuffer();
      g.setFontMode(1);
      g.setFont(FONT_SMALL);
      int curX;
      if (txt.length() == 0) {
        g.drawUTF8(0, 7, (title + ":").c_str());
        curX = g.getUTF8Width((title + ":").c_str()) + 2;
      } else {
        String shown = txt;
        int n = u8len(shown);
        if (n > 24) shown = u8sub(shown, n - 24, 24);
        g.drawUTF8(0, 7, shown.c_str());
        curX = g.getUTF8Width(shown.c_str()) + 1;
      }
      if ((now - tType < 500) || (now / 450) % 2) g.drawVLine(curX, 0, 7);
      for (int r = 0; r < KR; r++)
        for (int c = 0; c < KC; c++) drawKey(c, r, tbl[r * KC + c], page);
      g.setDrawColor(2);
      g.drawBox((int)lroundf(cx), 8 + (int)lroundf(cy), 8, 8);
      g.setDrawColor(1);
      float lp = longProgress();
      if (lp > 0) { g.setDrawColor(2); g.drawHLine(0, 7, (int)(lp * W)); g.setDrawColor(1); }
      g.sendBuffer();
    }
    delay(3);
  }
}

// =====================================================================================
// Wi-Fi: reti salvate in NVS, acceso solo quando serve
// =====================================================================================
struct Net { String ssid, pass; };

std::vector<Net> loadNets() {
  std::vector<Net> v;
  prefs.begin("wifi", true);
  int n = prefs.getInt("n", 0);
  for (int i = 0; i < n && i < MAX_WIFI_NETS; i++)
    v.push_back({prefs.getString(("s" + String(i)).c_str(), ""), prefs.getString(("p" + String(i)).c_str(), "")});
  prefs.end();
  return v;
}
void saveNets(const std::vector<Net>& v) {
  prefs.begin("wifi", false);
  prefs.clear();
  prefs.putInt("n", v.size());
  for (size_t i = 0; i < v.size(); i++) {
    prefs.putString(("s" + String(i)).c_str(), v[i].ssid);
    prefs.putString(("p" + String(i)).c_str(), v[i].pass);
  }
  prefs.end();
}
void rememberNet(const String& ssid, const String& pass) {
  auto v = loadNets();
  v.erase(std::remove_if(v.begin(), v.end(), [&](const Net& n) { return n.ssid == ssid; }), v.end());
  v.insert(v.begin(), Net{ssid, pass});
  if (v.size() > MAX_WIFI_NETS) v.resize(MAX_WIFI_NETS);
  saveNets(v);
}

volatile int lastDiscReason = 0;
int wifiTxQdbm = 0;   // 0 = potenza di default, altrimenti quarti di dBm (es. 34 = 8,5 dBm)
void onWifiEvent(arduino_event_id_t e, arduino_event_info_t info) {
  if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) lastDiscReason = info.wifi_sta_disconnected.reason;
}
void wifiPower() { if (wifiTxQdbm) WiFi.setTxPower((wifi_power_t)wifiTxQdbm); }

bool wifiTry(const String& ssid, const String& pass, uint32_t timeout = 12000) {
  busyStart("Wi-Fi", ssid);
  WiFi.mode(WIFI_STA);
  wifiPower();
  lastDiscReason = 0;
  WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
  uint32_t t0 = millis();
  wl_status_t st;
  while ((st = WiFi.status()) != WL_CONNECTED && millis() - t0 < timeout) {
    if ((st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL) && millis() - t0 > 4000) break;
    delay(100);
  }
  busyStop();
  activity();
  bool ok = WiFi.status() == WL_CONNECTED;
  Serial.printf("Wi-Fi %s: %s (stato %d, motivo %d, RSSI %d)\n", ssid.c_str(), ok ? WiFi.localIP().toString().c_str() : "non connesso",
                (int)WiFi.status(), lastDiscReason, (int)WiFi.RSSI());
  if (!ok) WiFi.disconnect(true, false);
  return ok;
}

struct Seen { String ssid; int rssi; bool open; };
std::vector<Seen> scanNets() {
  busyStart("Cerco reti", "Wi-Fi");
  WiFi.mode(WIFI_STA);
  wifiPower();
  WiFi.disconnect();
  int n = WiFi.scanNetworks();
  busyStop();
  activity();
  std::vector<Seen> v;
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (!s.length()) continue;
    bool dup = false;
    for (auto& x : v) if (x.ssid == s) { dup = true; x.rssi = max(x.rssi, (int)WiFi.RSSI(i)); }
    if (!dup) v.push_back({s, WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN});
  }
  WiFi.scanDelete();
  std::sort(v.begin(), v.end(), [](const Seen& a, const Seen& b) { return a.rssi > b.rssi; });
  return v;
}

bool wifiAdd() {
  auto seen = scanNets();
  if (seen.empty()) { wifiOff(); msg("Wi-Fi", "Nessuna rete trovata", "", "tasto per uscire"); return false; }
  std::vector<String> items;
  for (auto& s : seen) items.push_back(s.ssid);
  int sel = listSelect("Scegli la rete", items);
  if (sel < 0) { wifiOff(); return false; }
  Seen net = seen[sel];
  String pass;
  for (;;) {
    if (!net.open && !keyboardInput("Password", pass, 63)) { wifiOff(); return false; }
    if (wifiTry(net.ssid, pass)) {
      rememberNet(net.ssid, pass);
      msg("Wi-Fi", "Connesso a", net.ssid, WiFi.localIP().toString(), 1500);
      return true;
    }
    if (net.open) { wifiOff(); msg("Wi-Fi", "Non riesco a", "connettermi", "tasto per uscire"); return false; }
    msg("Wi-Fi", "Non connesso:", "password sbagliata?", "tasto per riprovare");
  }
}

bool ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  auto nets = loadNets();
  if (nets.empty()) {
    msg("Wi-Fi", "Nessuna rete salvata:", "scegline una adesso", "tasto per continuare");
    return wifiAdd();
  }
  if (nets.size() == 1) {
    if (wifiTry(nets[0].ssid, nets[0].pass)) return true;
  } else {
    auto seen = scanNets();
    for (auto& s : seen)
      for (auto& n : nets)
        if (n.ssid == s.ssid && wifiTry(n.ssid, n.pass)) return true;
  }
  wifiOff();
  if (confirm("Wi-Fi: un'altra rete?")) return wifiAdd();
  return false;
}

void wifiMenu() {
  int sel = 0;
  for (;;) {
    sel = listSelect("Wi-Fi", {"Aggiungi rete", "Reti salvate", "Prova connessione"}, sel);
    if (sel < 0) return;
    if (sel == 0) { wifiAdd(); wifiOff(); }
    else if (sel == 1) {
      auto nets = loadNets();
      if (nets.empty()) { msg("Wi-Fi", "Nessuna rete salvata", "", "tasto per uscire"); continue; }
      std::vector<String> items;
      for (auto& n : nets) items.push_back(n.ssid);
      int i = listSelect("Tasto = elimina", items);
      if (i >= 0 && confirm("Elimino " + nets[i].ssid + "?")) { nets.erase(nets.begin() + i); saveNets(nets); }
    } else {
      if (ensureWifi()) {
        String ssid = WiFi.SSID(), ip = WiFi.localIP().toString();
        int rssi = WiFi.RSSI();
        wifiOff();
        msg("Wi-Fi ok", ssid, ip, "segnale " + String(rssi) + " dBm");
      } else wifiOff();
    }
  }
}

// =====================================================================================
// Gemini (tramite il worker)
// =====================================================================================
int postAsk(const String& q, String& out) {
  WiFiClientSecure cli;
  cli.setInsecure();                 // prototipo: niente verifica del certificato
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(45000);
  if (!http.begin(cli, WORKER_URL)) { out = "URL non valido"; return -1; }
  http.addHeader("Content-Type", "text/plain; charset=utf-8");
  http.addHeader("X-Pen-Token", PEN_TOKEN);
  int code = http.POST(q);
  if (code > 0) out = http.getString();
  else out = HTTPClient::errorToString(code);
  http.end();
  Serial.printf("ask -> %d (%u byte)\n", code, out.length());
  return code;
}

String draftQuestion;

void askFlow() {
  for (;;) {
    if (!keyboardInput("Domanda", draftQuestion, MAX_TEXT_LEN)) return;
    if (!draftQuestion.length()) continue;
    if (!ensureWifi()) { msg("Gemini", "Senza Wi-Fi non", "posso chiedere", "tasto per uscire"); return; }
    busyStart("Ci penso", "chiedo a Gemini");
    String ans;
    int code = postAsk(draftQuestion, ans);
    busyStop();
    wifiOff();
    activity();
    if (code == 200) {
      draftQuestion = "";
      textView(ans);
      if (!confirm("Altra domanda?")) return;
    } else {
      msg("Errore " + String(code), ans.substring(0, 25), ans.substring(25, 50), "tasto per uscire");
      return;
    }
  }
}


// =====================================================================================
// Camera OV2640: anteprima sul display, scatto in JPEG, invio a Gemini
// =====================================================================================
bool camOn = false;

static const int CAM_IO[] = {CAM_PIN_XCLK, CAM_PIN_SIOD, CAM_PIN_SIOC, CAM_PIN_D0, CAM_PIN_D1, CAM_PIN_D2, CAM_PIN_D3,
                             CAM_PIN_D4, CAM_PIN_D5, CAM_PIN_D6, CAM_PIN_D7, CAM_PIN_VSYNC, CAM_PIN_HREF, CAM_PIN_PCLK};

// spegne la camera: se i pin restassero pilotati, la camera si alimenterebbe da quelli
void camOff() {
  if (camOn) esp_camera_deinit();
  camOn = false;
  for (int p : CAM_IO) pinMode(p, INPUT);
  pinMode(CAM_PIN_EN_N, INPUT);   // pull-up 100k: MOSFET spento
}

bool camStart(pixformat_t fmt, framesize_t size, int quality, int fbCount) {
  camOff();
  pinMode(CAM_PIN_EN_N, OUTPUT);
  digitalWrite(CAM_PIN_EN_N, CAM_POWER_ON);
  delay(CAM_POWERUP_MS);
  camera_config_t c = {};
  c.pin_pwdn = CAM_PIN_PWDN;   c.pin_reset = CAM_PIN_RESET; c.pin_xclk = CAM_PIN_XCLK;
  c.pin_sccb_sda = CAM_PIN_SIOD; c.pin_sccb_scl = CAM_PIN_SIOC;
  c.pin_d7 = CAM_PIN_D7; c.pin_d6 = CAM_PIN_D6; c.pin_d5 = CAM_PIN_D5; c.pin_d4 = CAM_PIN_D4;
  c.pin_d3 = CAM_PIN_D3; c.pin_d2 = CAM_PIN_D2; c.pin_d1 = CAM_PIN_D1; c.pin_d0 = CAM_PIN_D0;
  c.pin_vsync = CAM_PIN_VSYNC; c.pin_href = CAM_PIN_HREF; c.pin_pclk = CAM_PIN_PCLK;
  c.xclk_freq_hz = CAM_XCLK_HZ;
  c.ledc_timer = LEDC_TIMER_0;
  c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = fmt;
  c.frame_size = size;
  c.jpeg_quality = quality;
  c.fb_count = fbCount;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = fbCount > 1 ? CAMERA_GRAB_LATEST : CAMERA_GRAB_WHEN_EMPTY;
  c.sccb_i2c_port = 1;          // la porta 0 e' quella di display e IMU
  esp_err_t e = esp_camera_init(&c);
  if (e != ESP_OK) {
    Serial.printf("camera: init fallito 0x%x\n", e);
    camOff();
    return false;
  }
  camOn = true;
  sensor_t* s = esp_camera_sensor_get();
  if (s) {
    s->set_vflip(s, CAM_VFLIP);
    s->set_hmirror(s, CAM_HMIRROR);
  }
  return true;
}

// penna ferma? (serve a non fare foto mosse). Aspetta al massimo maxMs.
bool waitStill(uint32_t maxMs) {
  uint32_t t0 = millis(), stillSince = 0;
  float prev[3] = {acc[0], acc[1], acc[2]};
  while (millis() - t0 < maxMs) {
    float gv[3];
    if (imuOk && imuRead(gv)) {
      float d = fabsf(gv[0] - prev[0]) + fabsf(gv[1] - prev[1]) + fabsf(gv[2] - prev[2]);
      for (int i = 0; i < 3; i++) prev[i] = prev[i] * 0.6f + gv[i] * 0.4f;
      if (d < 0.05f) { if (!stillSince) stillSince = millis(); if (millis() - stillSince > 250) return true; }
      else stillSince = 0;
    } else return true;
    delay(10);
  }
  return false;
}

// anteprima in scala di grigi (QQVGA) disegnata col retino 4x4 in un riquadro 43x32
void drawPreview(camera_fb_t* fb, int ox) {
  static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  int w = fb->width, h = fb->height;
  uint8_t lo = 255, hi = 0;
  for (int i = 0; i < w * h; i += 7) { uint8_t v = fb->buf[i]; if (v < lo) lo = v; if (v > hi) hi = v; }
  int range = max(16, hi - lo);
  for (int y = 0; y < 32; y++) {
    int sy = y * h / 32;
    for (int x = 0; x < 43; x++) {
      int sx = x * w / 43;
      int v = (fb->buf[sy * w + sx] - lo) * 255 / range;
      if (v > BAYER[y & 3][x & 3] * 16 + 8) g.drawPixel(ox + x, y);
    }
  }
}

// scatta una foto JPEG grande e la copia in PSRAM (la camera resta spenta dopo)
uint8_t* camCapture(size_t& len) {
  len = 0;
  busyStart("Scatto", "tienila ferma");
  if (!camStart(PIXFORMAT_JPEG, CAM_FRAME, CAM_JPEG_Q, 1)) { busyStop(); return nullptr; }
  for (int i = 0; i < CAM_SKIP_FRAMES; i++) {     // i primi fotogrammi servono all'esposizione
    camera_fb_t* f = esp_camera_fb_get();
    if (f) esp_camera_fb_return(f);
  }
  waitStill(1200);
  camera_fb_t* fb = esp_camera_fb_get();
  uint8_t* out = nullptr;
  if (fb && fb->format == PIXFORMAT_JPEG && fb->len > 0) {
    out = (uint8_t*)ps_malloc(fb->len);
    if (out) { memcpy(out, fb->buf, fb->len); len = fb->len; }
    Serial.printf("foto: %ux%u, %u byte\n", fb->width, fb->height, (unsigned)fb->len);
  } else Serial.println("foto: nessun fotogramma");
  if (fb) esp_camera_fb_return(fb);
  camOff();
  busyStop();
  activity();
  return out;
}

// mirino: anteprima a sinistra, tasto = scatta, lungo = indietro. Ritorna la foto o nullptr.
uint8_t* viewfinder(size_t& len) {
  len = 0;
  bool live = camStart(PIXFORMAT_GRAYSCALE, FRAMESIZE_QQVGA, 12, 2);
  if (!live) { msg("Camera", "Camera non trovata:", "controlla il flat", "tasto per uscire"); return nullptr; }
  for (;;) {
    tick();
    Ev e = btnPoll();
    if (e == EV_LONG) { camOff(); return nullptr; }
    if (e == EV_SHORT) break;
    camera_fb_t* fb = esp_camera_fb_get();
    g.clearBuffer();
    if (fb) { drawPreview(fb, 0); esp_camera_fb_return(fb); }
    g.drawVLine(44, 0, 32);
    g.setFont(FONT_MED);
    g.drawUTF8(50, 10, "Inquadra");
    g.setFont(FONT_SMALL);
    g.drawUTF8(50, 19, "il foglio");
    g.drawUTF8(50, 30, "tasto = scatta");
    float lp = longProgress();
    if (lp > 0) g.drawHLine(46, 31, (int)(lp * 82));
    g.sendBuffer();
    activity();                    // col mirino aperto la penna non si addormenta
  }
  camOff();
  uint8_t* jpg = camCapture(len);
  if (!jpg) msg("Camera", "Foto non riuscita", "", "tasto per uscire");
  return jpg;
}

// %-codifica per l'header X-Question
String urlEncode(const String& s) {
  String o; const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
  }
  return o;
}

int postPhoto(const uint8_t* jpg, size_t len, const String& q, String& out) {
  WiFiClientSecure cli;
  cli.setInsecure();
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(60000);
  if (!http.begin(cli, WORKER_URL)) { out = "URL non valido"; return -1; }
  http.addHeader("Content-Type", "image/jpeg");
  http.addHeader("X-Pen-Token", PEN_TOKEN);
  http.addHeader("X-Question", urlEncode(q));
  int code = http.POST((uint8_t*)jpg, len);
  if (code > 0) out = http.getString();
  else out = HTTPClient::errorToString(code);
  http.end();
  Serial.printf("foto -> %d (%u byte inviati, %u di risposta)\n", code, (unsigned)len, out.length());
  return code;
}

String draftPhotoQ;

void photoFlow() {
  for (;;) {
    // domanda (facoltativa: OK a vuoto = "spiegami cosa c'e' nel foglio")
    if (!keyboardInput("Domanda (o OK)", draftPhotoQ, MAX_TEXT_LEN)) return;
    size_t len;
    uint8_t* jpg = viewfinder(len);
    if (!jpg) return;
    if (!ensureWifi()) { free(jpg); wifiOff(); msg("Gemini", "Senza Wi-Fi non", "posso chiedere", "tasto per uscire"); return; }
    busyStart("Guardo la foto", "chiedo a Gemini");
    String ans;
    int code = postPhoto(jpg, len, draftPhotoQ, ans);
    free(jpg);
    busyStop();
    wifiOff();
    activity();
    if (code == 200) {
      draftPhotoQ = "";
      textView(ans);
      if (!confirm("Altra foto?")) return;
    } else {
      msg("Errore " + String(code), ans.substring(0, 25), ans.substring(25, 50), "tasto per uscire");
      return;
    }
  }
}

// base64 su seriale a righe da 76 caratteri (per scaricare una foto col cavo)
void serialBase64(const uint8_t* d, size_t n) {
  static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  char line[80]; int k = 0;
  for (size_t i = 0; i < n; i += 3) {
    uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
    line[k++] = T[(v >> 18) & 63]; line[k++] = T[(v >> 12) & 63];
    line[k++] = i + 1 < n ? T[(v >> 6) & 63] : '=';
    line[k++] = i + 2 < n ? T[v & 63] : '=';
    if (k >= 76) { line[k] = 0; Serial.println(line); k = 0; }
  }
  if (k) { line[k] = 0; Serial.println(line); }
}

// =====================================================================================
// Note (LittleFS, una per riga)
// =====================================================================================
void loadNotes(std::vector<String>& v) {
  v.clear();
  if (!fsOk) return;
  File f = LittleFS.open("/notes.txt", "r");
  if (!f) return;
  while (f.available() && v.size() < MAX_NOTES) {
    String l = f.readStringUntil('\n');
    if (l.length()) v.push_back(l);
  }
  f.close();
}
bool saveNotes(const std::vector<String>& v) {
  if (!fsOk) return false;
  File f = LittleFS.open("/notes.tmp", "w");
  if (!f) return false;
  for (auto& s : v) { f.print(s); f.print('\n'); }
  f.close();
  LittleFS.remove("/notes.txt");
  return LittleFS.rename("/notes.tmp", "/notes.txt");
}

String draftNote;

// scarica le note scritte dalla pagina web (passano dal worker, una per riga)
int fetchInbox(std::vector<String>& notes) {
  if (!ensureWifi()) { wifiOff(); msg("Note", "Senza Wi-Fi non", "posso scaricare", "tasto per uscire"); return -1; }
  busyStart("Scarico", "le note dal web");
  WiFiClientSecure cli;
  cli.setInsecure();
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(20000);
  String url = String(WORKER_URL);
  url.replace("/ask", "/inbox");
  int code = -1; String body;
  if (http.begin(cli, url)) {
    http.addHeader("X-Pen-Token", PEN_TOKEN);
    code = http.GET();
    if (code > 0) body = http.getString();
    http.end();
  }
  busyStop();
  wifiOff();
  activity();
  if (code != 200) { msg("Note", "Errore " + String(code), "", "tasto per uscire"); return -1; }
  int added = 0, from = 0;
  while (from < (int)body.length() && notes.size() < MAX_NOTES) {
    int nl = body.indexOf('\n', from);
    if (nl < 0) nl = body.length();
    String t = body.substring(from, nl); t.trim();
    from = nl + 1;
    if (t.length()) { notes.insert(notes.begin(), t); added++; }
  }
  if (added) saveNotes(notes);
  return added;
}

void notesMenu() {
  if (!fsOk) { msg("Note", "Memoria note", "non disponibile", "tasto per uscire"); return; }
  std::vector<String> notes;
  int sel = 0;
  for (;;) {
    loadNotes(notes);   // ricarico ogni volta: le note possono arrivare anche dal cavo
    std::vector<String> items;
    items.push_back("+ Nuova nota");
    items.push_back("Scarica dal web");
    for (auto& n : notes) items.push_back(n);
    sel = listSelect("Note (" + String(notes.size()) + ")", items, sel);
    if (sel < 0) return;
    if (sel == 0) {
      if (notes.size() >= MAX_NOTES) { msg("Note", "Troppe note:", "cancellane qualcuna", "tasto per uscire"); continue; }
      if (keyboardInput("Nuova nota", draftNote, MAX_TEXT_LEN) && draftNote.length()) {
        notes.insert(notes.begin(), draftNote);
        draftNote = "";
        if (!saveNotes(notes)) msg("Note", "Errore nel salvare", "", "tasto per uscire");
        else msg("Note", "Nota salvata", "", "", 700);
        sel = 2;
      }
      continue;
    }
    if (sel == 1) {
      int n = fetchInbox(notes);
      if (n == 0) msg("Note", "Nessuna nota nuova", "", "", 1200);
      else if (n > 0) { msg("Note", String(n) + (n == 1 ? " nota scaricata" : " note scaricate"), "", "", 1200); sel = 2; }
      continue;
    }
    int i = sel - 2;
    int a = listSelect("Nota", {"Leggi", "Modifica", "Elimina"});
    if (a == 0) textView(notes[i]);
    else if (a == 1) {
      String t = notes[i];
      if (keyboardInput("Nota", t, 400)) {
        loadNotes(notes);
        if (i < (int)notes.size()) { if (t.length()) notes[i] = t; else notes.erase(notes.begin() + i); saveNotes(notes); }
      }
    } else if (a == 2 && confirm("Elimino la nota?")) {
      loadNotes(notes);
      if (i < (int)notes.size()) { notes.erase(notes.begin() + i); saveNotes(notes); }
      sel = 0;
    }
  }
}

// =====================================================================================
// Calibrazione del movimento e impostazioni
// =====================================================================================
void loadImuCal() {
  prefs.begin("pen", true);
  axX = prefs.getUChar("ax", 0); sgX = prefs.getChar("sx", 1);
  axY = prefs.getUChar("ay", 1); sgY = prefs.getChar("sy", 1);
  prefs.end();
}

// mostra il passo di taratura e restituisce l'accelerazione quando premi il tasto
void calibStep(const String& title, const String& l1, const String& l2, float out[3]) {
  for (;;) {
    tick();
    if (btnPoll() == EV_SHORT) break;
    if (frameDue()) {
      g.clearBuffer();
      statusBar(title);
      g.setFont(FONT_SMALL);
      g.drawUTF8(0, 18, l1.c_str());
      g.drawUTF8(0, 26, l2.c_str());
      // freccia che pulsa: "premi"
      int k = (millis() / 120) % 6;
      g.drawUTF8(98 + (k < 3 ? k : 6 - k), 31, "tasto");
      g.sendBuffer();
    }
    delay(5);
  }
  for (int i = 0; i < 3; i++) out[i] = acc[i];
}

void calibrate() {
  if (!imuOk) { msg("Taratura", "IMU non trovata", "", "tasto per uscire"); return; }
  float r[3], a[3], b[3];
  for (;;) {
    calibStep("Taratura 1/3", "Tieni la penna come", "quando leggi lo schermo", r);
    calibStep("Taratura 2/3", "Inclinala come per", "andare a DESTRA", a);
    float d[3]; int bx = 0;
    for (int i = 0; i < 3; i++) { d[i] = a[i] - r[i]; if (fabsf(d[i]) > fabsf(d[bx])) bx = i; }
    if (fabsf(d[bx]) < 0.2f) { msg("Taratura", "Movimento troppo", "piccolo: riprova", "inclinando di piu'"); continue; }
    calibStep("Taratura 3/3", "Ora inclinala come", "per andare GIU'", b);
    int by = -1;
    for (int i = 0; i < 3; i++) {
      if (i == bx) continue;
      d[i] = b[i] - r[i];
      if (by < 0 || fabsf(d[i]) > fabsf(d[by])) by = i;
    }
    if (fabsf(d[by]) < 0.2f) { msg("Taratura", "Movimento troppo", "piccolo: riprova", "inclinando di piu'"); continue; }
    axX = bx; sgX = (a[bx] - r[bx]) > 0 ? 1 : -1;
    axY = by; sgY = d[by] > 0 ? 1 : -1;
    prefs.begin("pen", false);
    prefs.putUChar("ax", axX); prefs.putChar("sx", sgX);
    prefs.putUChar("ay", axY); prefs.putChar("sy", sgY);
    prefs.putBool("cal", true);
    prefs.end();
    Serial.printf("calibrazione: X=asse %d (%+d), Y=asse %d (%+d)\n", axX, sgX, axY, sgY);
    msg("Fatto!", "Inclina e torna dritta", "per fare un passo.", "Tasto = ok, lungo = indietro", 2500);
    return;
  }
}

void rotateDisplay() {
  prefs.begin("pen", false);
  uint8_t rot = prefs.getUChar("rot", 0) ? 0 : 2;
  prefs.putUChar("rot", rot);
  sgX = -sgX; sgY = -sgY;   // girando lo schermo destra/sinistra e su/giu' si invertono
  prefs.putChar("sx", sgX); prefs.putChar("sy", sgY);
  prefs.end();
  g.setDisplayRotation(rot ? U8G2_R2 : U8G2_R0);
}

void settingsMenu() {
  int sel = 0;
  for (;;) {
    sel = listSelect("Impostazioni", {"Taratura movimento", "Ruota display"}, sel);
    if (sel < 0) return;
    if (sel == 0) calibrate();
    else rotateDisplay();
  }
}

void infoScreen() {
  readPower();
  std::vector<String> notes; loadNotes(notes);
  auto nets = loadNets();
  String s = "SneakyPen v" FW_VERSION "\n";
  s += "Batteria " + String(vbat, 2) + " V, " + String(batPercent(vbat)) + "%\n";
  s += String("USB ") + (usb ? "collegato" : "scollegato") + "\n";
  s += "Reti salvate: " + String(nets.size()) + "\n";
  s += "Note: " + String(notes.size()) + "\n";
  s += "IMU " + String(imuOk ? "ok" : "NO") + ", RAM " + String(ESP.getFreeHeap() / 1024) + "k\n";
  s += "PSRAM " + String(ESP.getFreePsram() / 1024) + "k";
  textView(s);
}

// =====================================================================================
// Menu principale: carosello con icone (come la versione passo 1)
// =====================================================================================
struct MenuEntry { const char* label; const uint8_t* icon; };
static const MenuEntry MENU[] = {
  {"Chiedi a Gemini", icon_ask}, {"Foto e domanda", icon_cam}, {"Note", icon_note}, {"Wi-Fi", icon_wifi},
  {"Impostazioni", icon_gear}, {"Info", icon_battery}, {"Spegni", icon_power},
};
const int MENU_N = sizeof(MENU) / sizeof(MENU[0]);

void drawMenuItem(int i, int x, bool pressed) {
  g.drawXBMP(x + 6, 12, 16, 16, MENU[i].icon);
  g.setFont(FONT_LABEL);
  g.drawStr(x + 27, 24, MENU[i].label);
  if (pressed) {
    g.setDrawColor(2);
    g.drawBox(x + 3, 10, 27 + g.getStrWidth(MENU[i].label) + 3 - 3, 20);
    g.setDrawColor(1);
  }
}

int mainMenu(int sel, bool slideIn) {
  float pos = sel;
  int bump = 0; uint32_t bumpAt = 0;
  uint32_t last = millis(), t0 = millis();
  navReset();
  for (;;) {
    tick();
    int d = navAny();
    if (d) {
      int ns = sel + d;
      if (ns < 0 || ns >= MENU_N) { bump = d; bumpAt = millis(); }   // rimbalzo ai bordi
      else sel = ns;
    }
    Ev e = btnPoll();
    if (e == EV_SHORT) {
      uint32_t tp = millis();                        // lampo della voce scelta
      while (millis() - tp < 120) {
        g.clearBuffer(); statusBar("SneakyPen"); drawMenuItem(sel, 0, true); g.sendBuffer(); delay(20);
      }
      return sel;
    }
    if (frameDue()) {
      uint32_t now = millis();
      pos = approach(pos, sel, now - last, 70);
      last = now;
      int b = 0;
      if (bump && now - bumpAt < 220) b = -bump * (int)lroundf(4 * sinf(3.14159f * (now - bumpAt) / 220));
      int rise = slideIn ? (int)lroundf((1 - easeOutCubic(seg(now - t0, 0, 250))) * 32) : 0;
      g.clearBuffer();
      g.setFontMode(1);
      for (int i = 0; i < MENU_N; i++) {
        float rel = i - pos;
        if (rel <= -1 || rel >= 1) continue;
        drawMenuItem(i, (int)lroundf(rel * W) + b, false);
      }
      if (sel > 0) drawArrowLeft(1, 17);
      if (sel < MENU_N - 1) drawArrowRight(W - 4, 17);
      int x0 = W / 2 - (MENU_N - 1) * 5 / 2;
      for (int i = 0; i < MENU_N; i++) {
        if (i == sel) g.drawBox(x0 + i * 5 - 1, 30, 4, 2);
        else g.drawBox(x0 + i * 5, 31, 2, 1);
      }
      statusBar("SneakyPen");
      if (rise) {   // entrata dal basso dopo l'avvio
        uint8_t* buf = g.getBufferPtr();
        // sposto il contenuto in giu' di 'rise' pixel (buffer a pagine da 8 righe)
        for (int x = 0; x < W; x++) {
          uint32_t col = 0;
          for (int p = 0; p < 4; p++) col |= (uint32_t)buf[p * W + x] << (8 * p);
          col = rise >= 32 ? 0 : col << rise;
          for (int p = 0; p < 4; p++) buf[p * W + x] = (col >> (8 * p)) & 0xFF;
        }
      }
      g.sendBuffer();
    }
    delay(3);
  }
}

// =====================================================================================
// Avvio: occhi che sbirciano, poi la penna scrive "SneakyPen" e la sottolinea
// =====================================================================================
void drawBoot(uint32_t t) {
  const uint32_t T_OPEN = 120, T_LID = 220, T_L0 = 220, T_L1 = 300, T_R0 = 420, T_R1 = 500,
                 T_CLOSE0 = 620, T_CLOSE1 = 700, T_WRITE0 = 700, T_WRITE1 = 1180, T_LINE0 = 1180, T_LINE1 = 1380;
  g.setDrawColor(1);
  g.setFontMode(1);
  if (t < T_WRITE0) {
    float open = easeOutCubic(seg(t, 0, T_OPEN));
    if (t >= T_CLOSE0) open = 1 - easeInOutCubic(seg(t, T_CLOSE0, T_CLOSE1));
    float lid = 0.45f * easeOutCubic(seg(t, T_OPEN, T_LID));
    float look = t < T_R0 ? -easeInOutCubic(seg(t, T_L0, T_L1)) : -1 + 2 * easeInOutCubic(seg(t, T_R0, T_R1));
    drawEyes(W / 2, 16, open, look, lid);
    return;
  }
  g.setFont(FONT_LOGO);
  const char* name = "SneakyPen";
  int tw = g.getStrWidth(name), tx = (W - tw) / 2, base = 19;
  float w = easeInOutCubic(seg(t, T_WRITE0, T_WRITE1));
  if (w < 1) {
    int rx = tx + (int)lroundf(w * (tw + 2));
    if (rx > 0) {
      g.setClipWindow(max(tx, 0), 0, min(rx, W), H);
      g.drawStr(tx, base, name);
      g.setMaxClipWindow();
    }
    g.drawLine(rx + 4, base - 15, rx, base + 1);
    g.drawLine(rx + 5, base - 15, rx + 1, base + 1);
  } else g.drawStr(tx, base, name);
  float u = easeOutCubic(seg(t, T_LINE0, T_LINE1));
  if (u > 0) {
    int x0 = tx + 2, len = (int)lroundf(u * (tw - 4)), fifth = (tw - 4) / 5;
    g.drawHLine(x0, 26, len);
    if (len > fifth) g.drawHLine(x0 + fifth, 27, min(len - fifth, 3 * fifth));
  }
}

void bootAnim() {
  uint32_t t0 = millis();
  for (;;) {
    uint32_t t = millis() - t0;
    if (t > 1600) break;
    if (btnPoll() == EV_SHORT) break;   // un click salta l'animazione
    g.clearBuffer(); drawBoot(t); g.sendBuffer();
    delay(15);
  }
}

// =====================================================================================
// Seriale: comandi di debug (una lettera) e protocollo note per la pagina web (Web Serial)
//   HELLO            -> SNEAKYPEN <versione>
//   NOTES            -> NOTE <i> <testo> ... poi END
//   ADD <testo>      -> OK <numero note>
//   SET <i> <testo>  -> OK
//   DEL <i>          -> OK
// =====================================================================================
void loadNotes(std::vector<String>& v);
bool saveNotes(const std::vector<String>& v);

void serialLine(String l) {
  l.trim();
  if (!l.length()) return;
  std::vector<String> notes;
  if (l == "HELLO") { Serial.printf("SNEAKYPEN %s\n", FW_VERSION); return; }
  if (l == "NOTES") {
    loadNotes(notes);
    for (size_t i = 0; i < notes.size(); i++) Serial.printf("NOTE %u %s\n", (unsigned)i, notes[i].c_str());
    Serial.println("END");
    return;
  }
  if (l.startsWith("ADD ")) {
    loadNotes(notes);
    String t = l.substring(4); t.trim();
    if (!t.length() || notes.size() >= MAX_NOTES) { Serial.println("ERR piena o vuota"); return; }
    if (t.length() > 400) t = t.substring(0, 400);
    notes.insert(notes.begin(), t);
    Serial.println(saveNotes(notes) ? "OK " + String(notes.size()) : "ERR salvataggio");
    activity();
    return;
  }
  if (l.startsWith("SET ") || l.startsWith("DEL ")) {
    loadNotes(notes);
    String rest = l.substring(4);
    int sp = rest.indexOf(' ');
    int i = (sp < 0 ? rest : rest.substring(0, sp)).toInt();
    if (i < 0 || i >= (int)notes.size()) { Serial.println("ERR indice"); return; }
    if (l[0] == 'D') notes.erase(notes.begin() + i);
    else { String t = sp < 0 ? "" : rest.substring(sp + 1); t.trim(); if (!t.length()) { Serial.println("ERR vuota"); return; } notes[i] = t; }
    Serial.println(saveNotes(notes) ? "OK" : "ERR salvataggio");
    activity();
    return;
  }
  if (l == "SNAP") {                              // foto JPEG in base64: JPEG <byte>, righe, END
    size_t len;
    uint8_t* jpg = camCapture(len);
    if (!jpg) { Serial.println("ERR camera"); return; }
    Serial.printf("JPEG %u\n", (unsigned)len);
    serialBase64(jpg, len);
    free(jpg);
    Serial.println("END");
    return;
  }
  if (l == "CAM") {                               // la camera risponde? (accensione e riconoscimento)
    bool ok = camStart(PIXFORMAT_JPEG, FRAMESIZE_SVGA, 12, 1);
    sensor_t* s = ok ? esp_camera_sensor_get() : nullptr;
    Serial.printf("camera %s, PID 0x%02x\n", ok ? "ok" : "NON trovata", s ? s->id.PID : 0);
    camOff();
    return;
  }
  if (l == "WIFI" || l.startsWith("WIFI ")) {      // diagnosi: WIFI oppure WIFI 8 (potenza in dBm)
    wifiTxQdbm = l.length() > 5 ? (int)(l.substring(5).toFloat() * 4) : 0;
    WiFi.mode(WIFI_STA); wifiPower(); WiFi.disconnect();
    int n = WiFi.scanNetworks();
    Serial.printf("reti trovate: %d (potenza TX %d qdBm)\n", n, (int)WiFi.getTxPower());
    for (int i = 0; i < n; i++) Serial.printf("  %-28s RSSI %4d  canale %2d  auth %d\n", WiFi.SSID(i).c_str(), (int)WiFi.RSSI(i), (int)WiFi.channel(i), (int)WiFi.encryptionType(i));
    WiFi.scanDelete();
    for (auto& net : loadNets()) {
      bool ok = wifiTry(net.ssid, net.pass, 15000);
      if (ok) { Serial.printf("OK connesso, RSSI %d\n", (int)WiFi.RSSI()); break; }
    }
    wifiOff();
    Serial.println("END");
    return;
  }
  char c = l[0];
  if (l.length() != 1) { Serial.println("ERR comando"); return; }
  if (c == 'i') {
    for (int k = 0; k < 30; k++) {
      float gv[3];
      if (imuRead(gv)) Serial.printf("x %+.2f  y %+.2f  z %+.2f\n", gv[0], gv[1], gv[2]);
      delay(100);
    }
  } else if (c == 't') {
    navReset();
    for (int k = 0; k < 40; k++) {
      for (int j = 0; j < 10; j++) { imuUpdate(); delay(10); }
      Serial.printf("tiltX %+.2f  tiltY %+.2f   acc %+.2f %+.2f %+.2f\n", tiltX(), tiltY(), acc[0], acc[1], acc[2]);
    }
  } else if (c == 'c') {
    Serial.printf("calibrazione: X=asse %d (%+d), Y=asse %d (%+d), soglia %.2f g\n", axX, sgX, axY, sgY, NAV_DEAD);
  } else if (c == 'b') { readPower(); Serial.printf("Vbat %.2f V, USB %d\n", vbat, usb); }
  else if (c == 'z') goSleep();
  else if (c == 'h') Serial.println("i = IMU, t = inclinazione, c = taratura, b = batteria, z = deep sleep, NOTES / ADD / SET / DEL, WIFI, CAM, SNAP");
}

void serialCmd() {
  static String buf;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') { if (buf.length()) serialLine(buf); buf = ""; }
    else if (buf.length() < 600) buf += c;
  }
}

// =====================================================================================
// Avvio e ciclo principale
// =====================================================================================
void setup() {
  Serial.begin(115200);
  camOff();                         // camera spenta
  btnInit();
  Wire.begin(I2C_PIN_SDA, I2C_PIN_SCL);
  Wire.setClock(400000);
  g.setI2CAddress(OLED_I2C_ADDR << 1);
  g.setBusClock(400000);
  g.begin();
  g.setPowerSave(0);
  prefs.begin("pen", true);
  uint8_t rot = prefs.getUChar("rot", 0);
  bool cal = prefs.getBool("cal", false);
  prefs.end();
  g.setDisplayRotation(rot ? U8G2_R2 : U8G2_R0);
  WiFi.onEvent(onWifiEvent);
  WiFi.mode(WIFI_OFF);
  fsOk = LittleFS.begin(true);
  if (!fsOk) Serial.println("LittleFS non montato");
  if (loadNets().empty()) rememberNet(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASS);
  imuBegin();
  loadImuCal();
  readPower();
  activity();
  Serial.printf("SneakyPen v%s, reset %d, Vbat %.2f, USB %d\n", FW_VERSION, (int)esp_reset_reason(), vbat, usb);
  bootAnim();
  for (int i = 0; i < 20; i++) { imuUpdate(); delay(10); }
  if (!cal) calibrate();
}

void loop() {
  static int sel = 0;
  static bool first = true;
  sel = mainMenu(sel, first);
  first = false;
  switch (sel) {
    case 0: askFlow(); break;
    case 1: photoFlow(); break;
    case 2: notesMenu(); break;
    case 3: wifiMenu(); break;
    case 4: settingsMenu(); break;
    case 5: infoScreen(); break;
    case 6: goSleep(); break;
  }
}
