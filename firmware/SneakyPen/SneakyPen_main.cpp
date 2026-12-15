// SneakyPen firmware v0.6.0 (formule LaTeX sul display; menu col tasto, tastiera con inclinazione; camera; Wi-Fi a 5 dBm)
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
#include "driver/gpio.h"
#include "soc/gpio_periph.h"    // GPIO_PIN_MUX_REG: per rileggere XCLK nella diagnosi della camera
#include "soc/io_mux_reg.h"
#include "esp_wifi.h"
#include "esp_private/wifi.h"   // esp_wifi_internal_set_log_level: log del driver Wi-Fi (solo diagnosi)
#include "esp_phy_init.h"
#include "esp_timer.h"
#include "esp_log.h"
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

struct AxisNav { bool active = false, repeating = false; uint32_t since = 0, last = 0, farSince = 0; };
AxisNav nvX, nvY;

void navReset() {
  for (int i = 0; i < 3; i++) refAcc[i] = acc[i];
  nvX = AxisNav(); nvY = AxisNav();
}

// Un'inclinazione = un passo (+-1). Per il passo dopo bisogna tornare dritti.
// Con repeat = true (tastiera), finche' l'inclinazione resta forte (oltre NAV_FAR) il passo si ripete
// ogni NAV_REPEAT_MS; n.repeating dice se l'ultimo passo e' una ripetizione. Tornando dritti si ferma.
static int navAxis(float d, AxisNav& n, bool repeat = false) {
  float a = fabsf(d);
  uint32_t now = millis();
  int dir = d > 0 ? 1 : -1;
  if (n.active) {
    if (a < NAV_DEAD * 0.5f) { n.active = n.repeating = false; n.farSince = 0; return 0; }
    if (!repeat || a < NAV_FAR) { n.farSince = 0; return 0; }
    if (!n.farSince) { n.farSince = now; return 0; }
    if (now - n.farSince < NAV_HOLD_MS || now - n.last < NAV_REPEAT_MS) return 0;
    n.last = now;
    n.repeating = true;
    activity();
    return dir;
  }
  if (a < NAV_DEAD) { n.since = 0; return 0; }
  if (!n.since) { n.since = now; return 0; }
  if (now - n.since < NAV_HOLD_MS) return 0;
  n.since = 0;
  n.active = true;
  n.repeating = false;
  n.last = now;
  activity();
  return dir;
}
float tiltX() { return sgX * (acc[axX] - refAcc[axX]); }
float tiltY() { return sgY * (acc[axY] - refAcc[axY]); }
int navX() { return navAxis(tiltX(), nvX); }   // +1 = destra
int navXRep() { return navAxis(tiltX(), nvX, true); }   // come navX, ma tenendo forte il passo si ripete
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
// Comandi col tasto: EV_SHORT = clic (avanti), EV_DOUBLE = doppio clic veloce (OK), EV_LONG = lungo (indietro).
// Il clic singolo arriva BTN_DOUBLE_MS dopo il rilascio, perche' bisogna vedere se ne arriva un secondo.
enum Ev { EV_NONE, EV_SHORT, EV_LONG, EV_DOUBLE };
bool btnStable = false, btnLastRaw = false, btnLongFired = false, btnIgnore = false;
uint32_t btnChange = 0, btnPress = 0;
uint32_t btnClickAt = 0;   // rilascio del primo clic in attesa del secondo (0 = nessuno)
bool btnDoubleOn = true;   // false nella tastiera: il clic arriva subito, senza aspettare un secondo clic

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
      if (!btnLongFired) {
        activity();
        if (!btnDoubleOn) { btnClickAt = 0; return EV_SHORT; }
        if (btnClickAt) { btnClickAt = 0; return EV_DOUBLE; }   // secondo clic in tempo
        btnClickAt = now ? now : 1;
      }
    }
  }
  if (btnStable && !btnLongFired && !btnIgnore && now - btnPress > BTN_LONG_MS) {
    btnLongFired = true; btnClickAt = 0; activity(); return EV_LONG;
  }
  // clic singolo: nessun secondo clic entro BTN_DOUBLE_MS (e il tasto non e' di nuovo giu')
  if (btnClickAt && !btnStable && now - btnClickAt > BTN_DOUBLE_MS) { btnClickAt = 0; return EV_SHORT; }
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
#if AUTO_SLEEP
    if (!usb && vbat > 2.5f && vbat * 1000 < VBAT_LOW_MV) goSleep("Batteria scarica");
#endif
  }
#if AUTO_SLEEP
  if (millis() - lastActivity > SLEEP_AFTER_MS) goSleep();
#endif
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

uint32_t notesVer = 0;   // cresce a ogni modifica delle note dal cavo: la lista aperta sulla penna si ridisegna
int listSel = 0;         // voce su cui era listSelect quando e' uscita con -2

// lista verticale con barra di selezione animata: indice scelto, -1 (indietro) oppure -2 se *watch
// cambia mentre la lista e' aperta (chi chiama ricarica le voci e riapre la lista da listSel)
int listSelect(const String& title, const std::vector<String>& items, int sel = 0, const uint32_t* watch = nullptr) {
  int n = items.size();
  if (n == 0) return -1;
  if (sel < 0 || sel >= n) sel = 0;
  int top = sel > 0 ? sel - 1 : 0;
  float barY = 10 + (sel - top) * 11;
  uint32_t last = millis();
  uint32_t w0 = watch ? *watch : 0;
  for (;;) {
    tick();
    if (watch && *watch != w0) { listSel = sel; return -2; }
    Ev e = btnPoll();
    if (e == EV_SHORT) sel = (sel + 1) % n;   // clic: voce dopo (dall'ultima torna alla prima)
    if (e == EV_DOUBLE) return sel;           // doppio clic: OK
    if (e == EV_LONG) return -1;              // lungo: indietro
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

// =====================================================================================
// Formule: un pezzetto di LaTeX disegnato sul display. Nelle risposte di matematica il worker mette ogni
// formula da sola su una riga "$$...$$"; il lettore di testo la disegna con frazioni, radici, esponenti,
// pedici, parentesi che crescono, \boxed e lettere greche (i simboli che il font non ha sono qui sotto).
// =====================================================================================
#define FONT_M0 u8g2_font_5x7_tf   // formula
#define FONT_M1 u8g2_font_4x6_tf   // esponenti, pedici, frazioni dentro frazioni

// simbolo disegnato a mano: w colonne, rows righe, asc righe sopra la linea di base, op = operatore
// (un pixel d'aria ai lati). In bits[] il bit piu' alto e' la colonna di sinistra.
struct MSym { const char* name; uint8_t w, rows, asc, op; uint8_t bits[10]; };
static const MSym MSYMS[] = {
  {"pi", 5, 5, 5, 0, {0x1F, 0x0A, 0x0A, 0x0A, 0x09}},
  {"alpha", 5, 5, 5, 0, {0x0D, 0x12, 0x12, 0x12, 0x0D}},
  {"beta", 5, 7, 6, 0, {0x0C, 0x12, 0x1C, 0x12, 0x12, 0x1C, 0x10}},
  {"gamma", 5, 6, 4, 0, {0x11, 0x11, 0x0A, 0x0A, 0x04, 0x04}},
  {"delta", 5, 6, 6, 0, {0x0E, 0x10, 0x0C, 0x12, 0x12, 0x0C}},
  {"epsilon", 5, 5, 5, 0, {0x0E, 0x10, 0x1C, 0x10, 0x0E}},
  {"varepsilon", 5, 5, 5, 0, {0x0E, 0x10, 0x1C, 0x10, 0x0E}},
  {"theta", 5, 6, 6, 0, {0x0C, 0x12, 0x1E, 0x12, 0x12, 0x0C}},
  {"lambda", 5, 6, 6, 0, {0x18, 0x04, 0x0C, 0x0A, 0x12, 0x11}},
  {"mu", 5, 5, 4, 0, {0x12, 0x12, 0x12, 0x1E, 0x10}},
  {"rho", 5, 5, 4, 0, {0x0C, 0x12, 0x12, 0x1C, 0x10}},
  {"sigma", 5, 5, 5, 0, {0x0F, 0x12, 0x12, 0x12, 0x0C}},
  {"tau", 5, 5, 5, 0, {0x1F, 0x04, 0x04, 0x04, 0x03}},
  {"phi", 5, 7, 6, 0, {0x04, 0x0E, 0x15, 0x15, 0x15, 0x0E, 0x04}},
  {"varphi", 5, 7, 6, 0, {0x04, 0x0E, 0x15, 0x15, 0x15, 0x0E, 0x04}},
  {"omega", 5, 5, 5, 0, {0x11, 0x11, 0x15, 0x15, 0x0A}},
  {"Delta", 5, 6, 6, 0, {0x04, 0x0A, 0x0A, 0x11, 0x11, 0x1F}},
  {"Sigma", 5, 6, 6, 0, {0x1F, 0x08, 0x04, 0x08, 0x10, 0x1F}},
  {"sum", 5, 6, 6, 0, {0x1F, 0x08, 0x04, 0x08, 0x10, 0x1F}},
  {"Omega", 5, 6, 6, 0, {0x0E, 0x11, 0x11, 0x11, 0x0A, 0x1B}},
  {"Pi", 5, 6, 6, 0, {0x1F, 0x11, 0x11, 0x11, 0x11, 0x11}},
  {"prod", 5, 6, 6, 0, {0x1F, 0x11, 0x11, 0x11, 0x11, 0x11}},
  {"infty", 7, 3, 4, 0, {0x22, 0x55, 0x22}},
  {"le", 5, 6, 6, 1, {0x03, 0x0C, 0x10, 0x0C, 0x03, 0x1F}},
  {"leq", 5, 6, 6, 1, {0x03, 0x0C, 0x10, 0x0C, 0x03, 0x1F}},
  {"ge", 5, 6, 6, 1, {0x18, 0x06, 0x01, 0x06, 0x18, 0x1F}},
  {"geq", 5, 6, 6, 1, {0x18, 0x06, 0x01, 0x06, 0x18, 0x1F}},
  {"ne", 5, 5, 5, 1, {0x02, 0x1F, 0x04, 0x1F, 0x08}},
  {"neq", 5, 5, 5, 1, {0x02, 0x1F, 0x04, 0x1F, 0x08}},
  {"approx", 5, 5, 5, 1, {0x0D, 0x16, 0x00, 0x0D, 0x16}},
  {"to", 6, 5, 5, 1, {0x04, 0x02, 0x3F, 0x02, 0x04}},
  {"rightarrow", 6, 5, 5, 1, {0x04, 0x02, 0x3F, 0x02, 0x04}},
  {"Rightarrow", 6, 5, 5, 1, {0x04, 0x3E, 0x01, 0x3E, 0x04}},
  {"implies", 6, 5, 5, 1, {0x04, 0x3E, 0x01, 0x3E, 0x04}},
  {"in", 5, 5, 5, 1, {0x0F, 0x10, 0x1F, 0x10, 0x0F}},
  {"int", 4, 10, 7, 0, {0x3, 0x4, 0x4, 0x4, 0x4, 0x4, 0x4, 0x4, 0x4, 0xC}},
  {"partial", 5, 6, 6, 0, {0x0C, 0x02, 0x0E, 0x12, 0x12, 0x0C}},
  {"cdot", 1, 1, 3, 1, {0x1}},
  {"times", 5, 5, 5, 1, {0x11, 0x0A, 0x04, 0x0A, 0x11}},
  {"div", 5, 5, 5, 1, {0x04, 0x00, 0x1F, 0x00, 0x04}},
  {"pm", 5, 6, 6, 1, {0x04, 0x04, 0x1F, 0x04, 0x04, 0x1F}},
  {"mp", 5, 6, 6, 1, {0x1F, 0x04, 0x04, 0x1F, 0x04, 0x04}},
  {"circ", 3, 3, 3, 0, {0x2, 0x5, 0x2}},
  {"degree", 3, 3, 6, 0, {0x2, 0x5, 0x2}},
  {"cup", 5, 5, 5, 1, {0x11, 0x11, 0x11, 0x11, 0x0E}},
  {"cap", 5, 5, 5, 1, {0x0E, 0x11, 0x11, 0x11, 0x11}},
  {"angle", 5, 5, 5, 0, {0x01, 0x02, 0x04, 0x08, 0x1F}},
};

enum MT : uint8_t { M_ROW, M_TXT, M_SYM, M_FRAC, M_SQRT, M_SCR, M_DELIM, M_SPACE, M_BOX };
struct MNode {
  MT t = M_ROW;
  uint8_t lv = 0;              // 0 = font normale, 1 = piccolo
  int8_t pl = 0, pr = 0;       // aria a sinistra e a destra (solo nel font normale)
  bool tall = false;           // M_DELIM: parentesi disegnate a mano, alte quanto il contenuto
  int16_t w = 0, asc = 0, desc = 0;
  int16_t a = -1, b = -1, c = -1;   // figli: FRAC num/den, SQRT corpo/indice, SCR base/su/giu', DELIM e BOX corpo
  char d0 = 0, d1 = 0;         // M_DELIM: parentesi di apertura e chiusura (0 = nessuna)
  const MSym* sym = nullptr;
  String s;
  std::vector<int16_t> k;      // M_ROW
};

struct TexParser {
  const String& s;
  std::vector<MNode>& n;
  unsigned i = 0;
  char rightDelim = 0;
  TexParser(const String& str, std::vector<MNode>& nodes) : s(str), n(nodes) {}
  int add(MT t) { MNode m; m.t = t; n.push_back(m); return n.size() - 1; }
  int txt(const String& v, int pad = 0) { int id = add(M_TXT); n[id].s = v; n[id].pl = n[id].pr = pad; return id; }
  int space(int w) { int id = add(M_SPACE); n[id].w = w; return id; }
  bool end() { return i >= s.length(); }
  void sp() { while (!end() && (s[i] == ' ' || s[i] == '\t')) i++; }
  String name() {   // nome del comando dopo la barra
    unsigned j = i;
    if (end()) return "";
    if (!isalpha((unsigned char)s[i])) { i++; return s.substring(j, i); }
    while (!end() && isalpha((unsigned char)s[i])) i++;
    return s.substring(j, i);
  }
  String rawGroup() {   // {testo} cosi' com'e'
    sp();
    if (end() || s[i] != '{') return "";
    unsigned j = ++i;
    int depth = 0;
    for (; !end(); i++) {
      if (s[i] == '{') depth++;
      else if (s[i] == '}') { if (!depth) break; depth--; }
    }
    String r = s.substring(j, i);
    if (!end()) i++;
    return r;
  }
  char delim() {   // la parentesi dopo \left o \right
    sp();
    if (end()) return 0;
    char ch = s[i++];
    if (ch != '\\') return ch == '.' ? 0 : ch;
    String nm = name();
    if (nm == "{" || nm == "lbrace") return '{';
    if (nm == "}" || nm == "rbrace") return '}';
    if (nm == "langle") return '<';
    if (nm == "rangle") return '>';
    if (nm == "|" || nm == "vert" || nm == "lvert" || nm == "rvert") return '|';
    if (nm == "lfloor" || nm == "lceil") return '[';
    if (nm == "rfloor" || nm == "rceil") return ']';
    return 0;
  }
  int arg() {
    sp();
    if (end()) return txt("");
    if (s[i] == '{') { i++; bool st; return row('}', st); }
    return token();
  }
  // una riga di elementi fino a 'stop': '}' graffa, ')' o ']' quel carattere, 'R' \right, 0 fine
  int row(char stop, bool& stopped) {
    std::vector<int16_t> items;
    stopped = false;
    for (;;) {
      sp();
      if (end()) break;
      char ch = s[i];
      if (ch == '}') {
        if (stop == '}') { i++; stopped = true; break; }
        if (stop) break;             // la chiude chi sta sopra
        i++; continue;               // graffa in piu': la salto
      }
      if (stop == ')' || stop == ']') if (ch == stop) { i++; stopped = true; break; }
      if (stop == 'R' && s.startsWith("\\right", i)) { i += 6; rightDelim = delim(); stopped = true; break; }
      int it = token();
      if (it < 0) continue;
      int sup = -1, sub = -1;
      for (;;) {
        sp();
        if (end() || (s[i] != '^' && s[i] != '_')) break;
        bool up = s[i] == '^';
        i++;
        int x = arg();
        if (up) sup = x; else sub = x;
      }
      if (sup >= 0 || sub >= 0) { int sc = add(M_SCR); n[sc].a = it; n[sc].b = sup; n[sc].c = sub; it = sc; }
      items.push_back(it);
    }
    int r = add(M_ROW);
    n[r].k = items;
    return r;
  }
  int token() {
    char ch = s[i];
    if (ch == '^' || ch == '_') return txt("");   // esponente senza base
    if (ch == '{') { i++; bool st; return row('}', st); }
    if (ch == '&') { i++; return -1; }
    if (ch == '~') { i++; return space(2); }
    if (ch == '(') {   // parentesi tonde: se si chiudono crescono col contenuto
      unsigned save = i;
      size_t nn = n.size();
      i++;
      bool st;
      int body = row(')', st);
      if (st) { int id = add(M_DELIM); n[id].a = body; n[id].d0 = '('; n[id].d1 = ')'; return id; }
      i = save + 1;
      n.resize(nn);
      return txt("(");
    }
    if (ch == '\\') {
      i++;
      String nm = name();
      if (nm == "frac" || nm == "dfrac" || nm == "tfrac" || nm == "cfrac") {
        int a = arg(); int b = arg();
        int id = add(M_FRAC); n[id].a = a; n[id].b = b; return id;
      }
      if (nm == "sqrt") {
        int idx = -1;
        sp();
        if (!end() && s[i] == '[') { i++; bool st; idx = row(']', st); }
        int a = arg();
        int id = add(M_SQRT); n[id].a = a; n[id].b = idx; return id;
      }
      if (nm == "boxed" || nm == "fbox") { int a = arg(); int id = add(M_BOX); n[id].a = a; return id; }
      if (nm == "left") {
        char o = delim();
        bool st;
        int body = row('R', st);
        int id = add(M_DELIM); n[id].a = body; n[id].d0 = o; n[id].d1 = st ? rightDelim : 0; return id;
      }
      if (nm == "right") { delim(); return -1; }
      if (nm == "text" || nm == "textrm" || nm == "mathrm" || nm == "textit" || nm == "mathit" || nm == "textbf" ||
          nm == "mathbf" || nm == "operatorname" || nm == "mbox") return txt(rawGroup());
      if (nm == "begin" || nm == "end") { rawGroup(); return -1; }
      if (nm == "displaystyle" || nm == "textstyle" || nm == "limits" || nm == "nolimits" || nm == "\\") return -1;
      if (nm == "overline" || nm == "bar" || nm == "vec" || nm == "hat" || nm == "tilde" || nm == "underline" ||
          nm == "mathbb" || nm == "mathcal") return arg();
      if (nm == ",") return space(1);
      if (nm == ":" || nm == ";" || nm == " ") return space(2);
      if (nm == "quad") return space(6);
      if (nm == "qquad") return space(12);
      if (nm == "!") return -1;
      if (nm == "cdots" || nm == "ldots" || nm == "dots") return txt("...");
      if (nm == "vert" || nm == "mid" || nm == "lvert" || nm == "rvert") return txt("|");
      if (nm == "lbrace") return txt("{");
      if (nm == "rbrace") return txt("}");
      if (nm.length() == 1) return txt(nm);   // \% \$ \{ \} \_ \#
      static const char* const FN[] = {"sin", "cos", "tan", "cot", "sec", "csc", "arcsin", "arccos", "arctan", "sinh",
                                       "cosh", "tanh", "log", "ln", "lg", "exp", "lim", "max", "min", "det", "mod", "sgn"};
      for (auto f : FN) if (nm == f) { int id = txt(nm); n[id].pr = 1; return id; }
      for (auto& y : MSYMS) if (nm == y.name) { int id = add(M_SYM); n[id].sym = &y; if (y.op) n[id].pl = n[id].pr = 1; return id; }
      return txt(nm);   // comando che non conosco: scrivo il nome
    }
    // un carattere (anche di piu' byte in UTF-8)
    uint8_t c0 = ch;
    unsigned len = c0 < 0x80 ? 1 : (c0 & 0xE0) == 0xC0 ? 2 : (c0 & 0xF0) == 0xE0 ? 3 : 4;
    String v = s.substring(i, min((unsigned)s.length(), i + len));
    i += len;
    int id = txt(v, (ch == '+' || ch == '-' || ch == '=' || ch == '<' || ch == '>') ? 1 : 0);
    if (ch == ',') n[id].pr = 2;
    return id;
  }
};

void mFont(int lv) { g.setFont(lv ? FONT_M1 : FONT_M0); }

// misura ogni pezzo: larghezza, righe sopra (asc) e sotto (desc) la linea di base
void mLayout(std::vector<MNode>& n, int id, int lv, bool inFrac) {
  MNode& m = n[id];
  m.lv = lv;
  int pad = lv ? 0 : m.pl + m.pr;
  switch (m.t) {
    case M_TXT:
      mFont(lv);
      if (m.s.length()) { m.w = g.getUTF8Width(m.s.c_str()) + pad; m.asc = g.getAscent(); m.desc = -g.getDescent(); }
      else m.w = m.asc = m.desc = 0;
      break;
    case M_SYM: m.w = m.sym->w + 1 + pad; m.asc = m.sym->asc; m.desc = m.sym->rows - m.sym->asc; break;
    case M_SPACE: m.asc = m.desc = 0; break;
    case M_ROW:
      m.w = m.asc = m.desc = 0;
      for (int k : m.k) {
        mLayout(n, k, lv, inFrac);
        const MNode& c = n[k];
        m.w += c.w; m.asc = max(m.asc, c.asc); m.desc = max(m.desc, c.desc);
      }
      if (m.k.empty()) { mFont(lv); m.asc = g.getAscent(); }
      break;
    case M_FRAC: {
      int cl = (lv == 0 && !inFrac) ? 0 : 1;   // la prima frazione resta grande, quelle dentro diventano piccole
      mLayout(n, m.a, cl, true);
      mLayout(n, m.b, cl, true);
      const MNode &A = n[m.a], &B = n[m.b];
      int ax = lv ? 2 : 3;   // altezza della linea di frazione sopra la base (come il segno meno)
      m.w = max(A.w, B.w) + 2 + (lv ? 0 : 2);
      m.asc = ax + 1 + A.desc + A.asc;
      m.desc = max(0, -ax + 2 + B.asc + B.desc);
      break;
    }
    case M_SQRT: {
      mLayout(n, m.a, lv, inFrac);
      const MNode& A = n[m.a];
      int ex = 0;
      m.asc = A.asc + 2;
      if (m.b >= 0) {
        mLayout(n, m.b, 1, true);
        ex = max(0, n[m.b].w - 2);
        m.asc = max<int>(m.asc, 5 - A.desc + n[m.b].asc);
      }
      m.w = ex + 5 + A.w + 1;
      m.desc = A.desc;
      break;
    }
    case M_SCR: {
      mLayout(n, m.a, lv, inFrac);
      const MNode& B = n[m.a];
      int sw = 0;
      m.asc = B.asc; m.desc = B.desc;
      if (m.b >= 0) {
        mLayout(n, m.b, 1, true);
        m.asc = max<int>(m.asc, max(B.asc - 2, 3) + n[m.b].asc);
        sw = n[m.b].w;
      }
      if (m.c >= 0) {
        mLayout(n, m.c, 1, true);
        m.desc = max<int>(m.desc, B.desc + 2 + n[m.c].desc);
        sw = max<int>(sw, n[m.c].w);
      }
      m.w = B.w + sw;
      break;
    }
    case M_DELIM: {
      mLayout(n, m.a, lv, inFrac);
      const MNode& A = n[m.a];
      mFont(lv);
      int fa = g.getAscent(), fd = -g.getDescent();
      m.tall = A.asc > fa + 1 || A.desc > fd + 1;
      if (!m.tall) {
        char o[2] = {m.d0, 0}, c[2] = {m.d1, 0};
        m.w = A.w + (m.d0 ? g.getStrWidth(o) : 0) + (m.d1 ? g.getStrWidth(c) : 0);
        m.asc = max<int>(A.asc, fa); m.desc = max<int>(A.desc, fd);
      } else {
        m.w = A.w + (m.d0 ? 4 : 0) + (m.d1 ? 4 : 0);
        m.asc = A.asc + 1; m.desc = A.desc + 1;
      }
      break;
    }
    case M_BOX: {
      mLayout(n, m.a, lv, inFrac);
      const MNode& A = n[m.a];
      m.w = A.w + 6; m.asc = A.asc + 2; m.desc = A.desc + 2;
      break;
    }
  }
}

// primitive con coordinate int tagliate al display: quelle di u8g2 sono a 8 bit e con i valori negativi
// (formula che esce in alto mentre si scorre, o che scorre di lato) le linee oblique fanno il giro
void mPix(int x, int y) { if (x >= 0 && x < W && y >= 0 && y < 32) g.drawPixel(x, y); }
void mHLine(int x, int y, int w) {
  if (y < 0 || y >= 32) return;
  if (x < 0) { w += x; x = 0; }
  if (x + w > W) w = W - x;
  if (w > 0) g.drawHLine(x, y, w);
}
void mVLine(int x, int y, int h) {
  if (x < 0 || x >= W) return;
  if (y < 0) { h += y; y = 0; }
  if (y + h > 32) h = 32 - y;
  if (h > 0) g.drawVLine(x, y, h);
}
void mLine(int x0, int y0, int x1, int y1) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
  for (;;) {
    mPix(x0, y0);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * e;
    if (e2 >= dy) { e += dy; x0 += sx; }
    if (e2 <= dx) { e += dx; y0 += sy; }
  }
}
void mFrame(int x, int y, int w, int h) { mHLine(x, y, w); mHLine(x, y + h - 1, w); mVLine(x, y, h); mVLine(x + w - 1, y, h); }

// parentesi alta disegnata a mano nella colonna x..x+3, dalla riga top alla bot
void mDelim(char d, int x, int top, int bot, bool left) {
  int h = bot - top + 1, mid = (top + bot) / 2;
  switch (d) {
    case '[': mVLine(x, top, h); mHLine(x, top, 3); mHLine(x, bot, 3); break;
    case ']': mVLine(x + 3, top, h); mHLine(x + 1, top, 3); mHLine(x + 1, bot, 3); break;
    case '|': mVLine(left ? x + 1 : x + 2, top, h); break;
    case '{':
      mPix(x + 2, top); mVLine(x + 1, top + 1, mid - top - 1); mPix(x, mid);
      mVLine(x + 1, mid + 1, bot - mid - 1); mPix(x + 2, bot); break;
    case '}':
      mPix(x + 1, top); mVLine(x + 2, top + 1, mid - top - 1); mPix(x + 3, mid);
      mVLine(x + 2, mid + 1, bot - mid - 1); mPix(x + 1, bot); break;
    case '<': mLine(x + 2, top, x, mid); mLine(x, mid, x + 2, bot); break;
    case '>': mLine(x + 1, top, x + 3, mid); mLine(x + 3, mid, x + 1, bot); break;
    default:
      if (left) { mPix(x + 2, top); mPix(x + 1, top + 1); mVLine(x, top + 2, h - 4); mPix(x + 1, bot - 1); mPix(x + 2, bot); }
      else { mPix(x + 1, top); mPix(x + 2, top + 1); mVLine(x + 3, top + 2, h - 4); mPix(x + 2, bot - 1); mPix(x + 1, bot); }
  }
}

// disegna il pezzo id con l'angolo sinistro in x e la linea di base in y
void mDraw(const std::vector<MNode>& n, int id, int x, int y) {
  const MNode& m = n[id];
  int p0 = m.lv ? 0 : m.pl;
  switch (m.t) {
    case M_TXT: if (m.s.length() && x + m.w > 0 && x < W && y > -8 && y < 40) { mFont(m.lv); g.drawUTF8(x + p0, y, m.s.c_str()); } break;
    case M_SYM: {
      const MSym* s = m.sym;
      for (int r = 0; r < s->rows; r++)
        for (int c = 0; c < s->w; c++)
          if (s->bits[r] & (1 << (s->w - 1 - c))) mPix(x + p0 + c, y - s->asc + r);
      break;
    }
    case M_SPACE: break;
    case M_ROW: for (int k : m.k) { mDraw(n, k, x, y); x += n[k].w; } break;
    case M_FRAC: {
      const MNode &A = n[m.a], &B = n[m.b];
      int ax = m.lv ? 2 : 3, p = m.lv ? 0 : 1, bar = y - ax;
      mHLine(x + p, bar, m.w - 2 * p);
      mDraw(n, m.a, x + (m.w - A.w) / 2, bar - 1 - A.desc);
      mDraw(n, m.b, x + (m.w - B.w) / 2, bar + 2 + B.asc);
      break;
    }
    case M_SQRT: {
      const MNode& A = n[m.a];
      int ex = m.b >= 0 ? max(0, n[m.b].w - 2) : 0;
      int x0 = x + ex, top = y - A.asc - 2, bot = y + A.desc - 1, mid = bot - 3;
      if (m.b >= 0) mDraw(n, m.b, x, mid - 1);
      mLine(x0, mid, x0 + 2, bot);
      mLine(x0 + 2, bot, x0 + 4, top);
      mHLine(x0 + 4, top, A.w + 2);
      mDraw(n, m.a, x0 + 5, y);
      break;
    }
    case M_SCR: {
      const MNode& B = n[m.a];
      mDraw(n, m.a, x, y);
      if (m.b >= 0) mDraw(n, m.b, x + B.w, y - max(B.asc - 2, 3));
      if (m.c >= 0) mDraw(n, m.c, x + B.w, y + B.desc + 2);
      break;
    }
    case M_DELIM: {
      const MNode& A = n[m.a];
      if (!m.tall) {
        char o[2] = {m.d0, 0}, c[2] = {m.d1, 0};
        mFont(m.lv);
        if (m.d0) { if (x > -8 && x < W) g.drawStr(x, y, o); x += g.getStrWidth(o); }
        mDraw(n, m.a, x, y);
        x += A.w;
        mFont(m.lv);
        if (m.d1 && x > -8 && x < W) g.drawStr(x, y, c);
      } else {
        int top = y - A.asc - 1, bot = y + A.desc;
        if (m.d0) { mDelim(m.d0, x, top, bot, true); x += 4; }
        mDraw(n, m.a, x, y);
        x += A.w;
        if (m.d1) mDelim(m.d1, x, top, bot, false);
      }
      break;
    }
    case M_BOX: {
      const MNode& A = n[m.a];
      mFrame(x + 1, y - A.asc - 2, A.w + 4, A.asc + A.desc + 4);
      mDraw(n, m.a, x + 3, y);
      break;
    }
  }
}

// =====================================================================================
// Lettore di testo: righe di testo da 8 px e formule (alte quanto serve)
// =====================================================================================
struct VBlock {
  bool math = false;
  String s;                    // riga di testo
  std::vector<MNode> n;        // formula
  int16_t root = -1, w = 0, h = 8, asc = 0;
};

void addMath(std::vector<VBlock>& out, const String& tex) {
  VBlock b;
  b.math = true;
  TexParser p(tex, b.n);
  bool st;
  b.root = p.row(0, st);
  mLayout(b.n, b.root, 0, false);
  const MNode& r = b.n[b.root];
  b.w = r.w; b.asc = r.asc + 1;
  b.h = max(8, r.asc + r.desc + 3);   // una riga d'aria sopra e due sotto
  out.push_back(std::move(b));
}

// le righe "$$...$$" diventano formule (spezzate a "\\"), le altre righe di testo da 25 caratteri
void buildBlocks(const String& utf8, std::vector<VBlock>& out) {
  out.clear();
  std::vector<String> lines;
  int i = 0, L = utf8.length();
  while (i <= L) {
    int j = utf8.indexOf('\n', i);
    if (j < 0) j = L;
    String line = utf8.substring(i, j);
    line.replace("\r", "");
    String t = line;
    t.trim();
    if (t.startsWith("$$")) {
      t = t.substring(2);
      if (t.endsWith("$$")) t = t.substring(0, t.length() - 2);
      int a = 0;
      for (;;) {
        int k = t.indexOf("\\\\", a);
        String part = t.substring(a, k < 0 ? t.length() : k);
        part.trim();
        if (part.length()) addMath(out, part);
        if (k < 0) break;
        a = k + 2;
      }
    } else {
      wrapLines(line, lines, 25);
      for (auto& l : lines) { VBlock b; b.s = l; out.push_back(std::move(b)); }
    }
    i = j + 1;
  }
  while (out.size() > 1 && !out.back().math && !out.back().s.length()) out.pop_back();
  if (out.empty()) out.push_back(VBlock());
}

// disegna i blocchi spostati in su di y pixel; le formule piu' larghe del display scorrono avanti e indietro
void drawBlocks(const std::vector<VBlock>& b, int y, uint32_t t) {
  int top = 0;
  for (auto& k : b) {
    int sy = top - y;
    if (sy + k.h > 0 && sy < 32) {
      if (!k.math) { g.setFont(FONT_SMALL); g.drawUTF8(0, sy + 7, k.s.c_str()); }
      else {
        int x = (126 - k.w) / 2;
        if (k.w > 126) {
          const uint32_t STOP = 1200, PX = 40;   // ferma 1,2 s ai lati, poi 25 px al secondo
          uint32_t span = k.w - 126, run = span * PX, p = t % (2 * STOP + 2 * run);
          uint32_t off = p < STOP ? 0 : p < STOP + run ? (p - STOP) / PX : p < 2 * STOP + run ? span : span - (p - 2 * STOP - run) / PX;
          x = -(int)off;
        }
        mDraw(k.n, k.root, x, sy + k.asc);
      }
    }
    top += k.h;
  }
}

// clic = pagina dopo (alla fine esce), doppio clic o lungo = esci
void textView(const String& utf8) {
  std::vector<VBlock> b;
  buildBlocks(utf8, b);
  int total = 0;
  for (auto& k : b) total += k.h;
  int maxY = max(0, total - 32), ty = 0;
  float y = 0;
  uint32_t last = millis();
  for (;;) {
    tick();
    Ev e = btnPoll();
    if (e == EV_LONG || e == EV_DOUBLE) return;
    if (e == EV_SHORT) {
      if (ty >= maxY) return;
      // pagina dopo: riparte dal primo blocco che non si vedeva tutto
      int top = 0, nt = ty + 32;
      for (auto& k : b) { if (top + k.h > ty + 32) { nt = top; break; } top += k.h; }
      if (nt <= ty) nt = ty + 32;
      ty = min(nt, maxY);
    }
    if (frameDue()) {
      uint32_t now = millis();
      y = approach(y, ty, now - last, 50);
      last = now;
      g.clearBuffer();
      drawBlocks(b, (int)lroundf(y), now);
      if (total > 32) {
        int h = max(3, 32 * 32 / total), sy = (int)((32 - h) * y / maxY);
        g.drawVLine(127, sy, h);
      }
      float lp = longProgress();
      if (lp > 0) g.drawHLine(0, 31, (int)(lp * W));
      g.sendBuffer();
    }
    delay(3);
  }
}

// TEX riga;;riga: disegna il testo come il lettore e stampa i pixel sulla seriale (per provare le formule)
void texTest(String t) {
  t.trim();
  t.replace(";;", "\n");
  std::vector<VBlock> b;
  buildBlocks(t, b);
  int total = 0;
  for (auto& k : b) {
    total += k.h;
    if (k.math) Serial.printf("formula %d x %d px%s\n", k.w, k.h, k.w > 126 ? " (piu' larga del display: scorre)" : "");
  }
  uint8_t* buf = g.getBufferPtr();
  for (int y = 0; y < max(total, 1); y += 32) {
    g.clearBuffer();
    drawBlocks(b, y, 0);
    char line[129];
    for (int r = 0; r < 32; r++) {
      for (int x = 0; x < 128; x++) line[x] = (buf[(r / 8) * 128 + x] >> (r % 8)) & 1 ? '#' : '.';
      line[128] = 0;
      Serial.println(line);
    }
    Serial.println("--");
  }
  Serial.println("END");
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
  bool snapX = false;   // il cursore ha fatto il giro della riga: salta invece di scivolare
  uint32_t last = millis(), tType = 0;
  // nella tastiera ci si muove inclinando la penna (piu' veloce del solo tasto): clic = scrive, lungo = indietro
  navReset();
  btnDoubleOn = false;
  struct DoubleBack { ~DoubleBack() { btnDoubleOn = true; } } restoreDouble;   // all'uscita torna il doppio clic
  for (;;) {
    tick();
    int dx = navXRep(), dy = navY();
    if (dx) {
      int nk = kx + dx;
      if (nk < 0 || nk >= KC) {
        if (nvX.repeating) nk = kx;   // passo ripetuto: si ferma in fondo alla riga
        else snapX = true;            // passo singolo: fa il giro e ricomincia dall'altra parte
      }
      kx = (nk + KC) % KC;
    }
    if (dy) ky = (ky + dy + KR) % KR;
    const char* const* tbl = page == 0 ? KB_LO : page == 1 ? KB_UP : KB_SY;
    Ev e = btnPoll();
    if (e == EV_LONG) return false;            // lungo: indietro
    if (e == EV_SHORT) {                        // clic: scrive il tasto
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
      // il cursore scivola da un tasto all'altro; se fa il giro della riga salta diretto
      if (snapX) { cx = kx * 8; snapX = false; }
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
int wifiFailReason = 0;          // motivo dell'ultimo wifiTry fallito (lastDiscReason poi diventa 3, la nostra disconnessione)
int wifiTxQdbm = WIFI_TX_QDBM;   // quarti di dBm (es. 20 = 5 dBm); 0 = massima (80 = 20 dBm)

// registro degli eventi Wi-Fi (lo legge la diagnosi da seriale)
struct WEv { uint32_t ms; uint16_t id; uint8_t reason; int8_t rssi; };
WEv wev[48];
volatile int wevN = 0;
void onWifiEvent(arduino_event_id_t e, arduino_event_info_t info) {
  uint8_t r = 0; int8_t rs = 0;
  if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    r = info.wifi_sta_disconnected.reason; rs = info.wifi_sta_disconnected.rssi;
    lastDiscReason = r;
  }
  int n = wevN;
  if (n < 48) { wev[n].ms = millis(); wev[n].id = e; wev[n].reason = r; wev[n].rssi = rs; wevN = n + 1; }
}

// Accende lo STA e aspetta che sia partito davvero (evento STA_START). Prima di allora
// WiFi.setTxPower() fallisce in silenzio ("Neither AP or STA has been started") e la
// potenza resta quella massima: era il motivo per cui "WIFI 8.5" non cambiava niente.
bool wifiStaOn() {
  WiFi.mode(WIFI_STA);
  uint32_t t0 = millis();
  while (!WiFi.STA.started() && millis() - t0 < 1500) delay(5);
  return WiFi.STA.started();
}
// Potenza TX (va chiamata con lo STA gia' partito). Restituisce quella letta dal driver, in quarti di dBm.
// Va impostata sempre: il driver ricorda l'ultimo valore anche a Wi-Fi spento (per esempio dopo una diagnosi).
int wifiPower() {
  esp_wifi_set_max_tx_power((int8_t)(wifiTxQdbm ? wifiTxQdbm : 80));
  int8_t p = 0;
  esp_wifi_get_max_tx_power(&p);
  return p;
}

bool wifiTry(const String& ssid, const String& pass, uint32_t timeout = 12000) {
  busyStart("Wi-Fi", ssid);
  wifiStaOn();
  int pw = wifiPower();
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
  Serial.printf("Wi-Fi %s: %s (stato %d, motivo %d, RSSI %d, potenza %d qdBm, %lu ms)\n", ssid.c_str(),
                ok ? WiFi.localIP().toString().c_str() : "non connesso", (int)WiFi.status(), lastDiscReason, (int)WiFi.RSSI(), pw,
                millis() - t0);
  wifiFailReason = ok ? 0 : lastDiscReason;
  if (!ok) WiFi.disconnect(true, false);
  return ok;
}

struct Seen { String ssid; int rssi; bool open; };
std::vector<Seen> scanNets() {
  busyStart("Cerco reti", "Wi-Fi");
  wifiStaOn();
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

// prova le reti salvate senza chiedere niente (con piu' reti, prima le piu' forti)
bool wifiSaved(const std::vector<Net>& nets) {
  if (nets.size() == 1) return wifiTry(nets[0].ssid, nets[0].pass);
  auto seen = scanNets();
  for (auto& s : seen)
    for (auto& n : nets)
      if (n.ssid == s.ssid && wifiTry(n.ssid, n.pass)) return true;
  return false;
}

bool ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  auto nets = loadNets();
  if (nets.empty()) {
    msg("Wi-Fi", "Nessuna rete salvata:", "scegline una adesso", "tasto per continuare");
    return wifiAdd();
  }
  if (wifiSaved(nets)) return true;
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
      int i = listSelect("2 clic = elimina", items);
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
  http.addHeader("X-Math", "1");   // la penna sa disegnare le formule: matematica coi passaggi in LaTeX
  int code = http.POST(q);
  if (code > 0) out = http.getString();
  else out = HTTPClient::errorToString(code);
  http.end();
  Serial.printf("ask -> %d (%u byte)\n", code, out.length());
  return code;
}

// GET al worker col token della penna; path prende il posto di "/ask" (es. "/inbox")
int workerGet(const char* path, String& body) {
  WiFiClientSecure cli;
  cli.setInsecure();
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(20000);
  String url = String(WORKER_URL);
  url.replace("/ask", path);
  if (!http.begin(cli, url)) { body = "URL non valido"; return -1; }
  http.addHeader("X-Pen-Token", PEN_TOKEN);
  int code = http.GET();
  if (code > 0) body = http.getString();
  else body = HTTPClient::errorToString(code);
  http.end();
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
bool camTestOn = false;   // "CAM on": camera alimentata e XCLK acceso con ledc, per le misure col tester

void camOff() {
  if (camTestOn) { ledcDetach(CAM_PIN_XCLK); camTestOn = false; }
  if (camOn) esp_camera_deinit();
  camOn = false;
  for (int p : CAM_IO) pinMode(p, INPUT);
  pinMode(CAM_PIN_EN_N, INPUT);   // pull-up 100k: MOSFET spento
}

esp_err_t camLastErr = ESP_OK;   // errore dell'ultimo esp_camera_init (per la diagnosi)

// siod/sioc diversi servono solo alla diagnosi (CAM): init con il bus SCCB su altri pin
bool camStart(pixformat_t fmt, framesize_t size, int quality, int fbCount, int siod = CAM_PIN_SIOD, int sioc = CAM_PIN_SIOC) {
  camOff();
  pinMode(CAM_PIN_EN_N, OUTPUT);
  digitalWrite(CAM_PIN_EN_N, CAM_POWER_ON);
  delay(CAM_POWERUP_MS);
  camera_config_t c = {};
  c.pin_pwdn = CAM_PIN_PWDN;   c.pin_reset = CAM_PIN_RESET; c.pin_xclk = CAM_PIN_XCLK;
  c.pin_sccb_sda = siod; c.pin_sccb_scl = sioc;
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
  camLastErr = e;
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
    if (e == EV_SHORT || e == EV_DOUBLE) break;   // clic o doppio clic: scatta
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
  http.addHeader("X-Math", "1");   // la penna sa disegnare le formule: matematica coi passaggi in LaTeX
  http.addHeader("X-Question", urlEncode(q));
  int code = http.POST((uint8_t*)jpg, len);
  if (code > 0) out = http.getString();
  else out = HTTPClient::errorToString(code);
  http.end();
  Serial.printf("foto -> %d (%u byte inviati, %u di risposta)\n", code, (unsigned)len, out.length());
  return code;
}

// niente domanda da scrivere: si fotografa e Gemini risponde a quello che vede (il worker, con la
// domanda vuota, legge il foglio e spiega o risolve quello che c'e')
void photoFlow() {
  for (;;) {
    size_t len;
    uint8_t* jpg = viewfinder(len);
    if (!jpg) return;
    if (!ensureWifi()) { free(jpg); wifiOff(); msg("Gemini", "Senza Wi-Fi non", "posso chiedere", "tasto per uscire"); return; }
    busyStart("Guardo la foto", "chiedo a Gemini");
    String ans;
    int code = postPhoto(jpg, len, "", ans);
    free(jpg);
    busyStop();
    wifiOff();
    activity();
    if (code == 200) {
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
  String body;
  int code = workerGet("/inbox", body);
  Serial.printf("inbox -> %d (%u byte)\n", code, body.length());
  busyStop();
  wifiOff();
  activity();
  if (code != 200) { msg("Note", "Errore " + String(code), "", "tasto per uscire"); return -1; }
  loadNotes(notes);   // ricarico: intanto le note possono essere cambiate dal cavo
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

// dove sta la nota "orig" dopo aver ricaricato: di solito ancora in "i", ma dal cavo ne possono
// essere arrivate o sparite altre mentre la penna la mostrava; -1 se non c'e' piu'
int findNote(const std::vector<String>& notes, const String& orig, int i) {
  if (i >= 0 && i < (int)notes.size() && notes[i] == orig) return i;
  for (int k = 0; k < (int)notes.size(); k++) if (notes[k] == orig) return k;
  return -1;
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
    sel = listSelect("Note (" + String(notes.size()) + ")", items, sel, &notesVer);
    if (sel == -2) { sel = listSel; Serial.println("note cambiate dal cavo: aggiorno la lista"); continue; }
    if (sel < 0) return;
    if (sel == 0) {
      if (notes.size() >= MAX_NOTES) { msg("Note", "Troppe note:", "cancellane qualcuna", "tasto per uscire"); continue; }
      if (keyboardInput("Nuova nota", draftNote, MAX_TEXT_LEN) && draftNote.length()) {
        loadNotes(notes);   // mentre scrivevi ne possono essere arrivate dal cavo: non le perdo
        if (notes.size() >= MAX_NOTES) { msg("Note", "Troppe note:", "cancellane qualcuna", "tasto per uscire"); continue; }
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
    String orig = notes[i];
    int a = listSelect("Nota", {"Leggi", "Modifica", "Elimina"});
    if (a == 0) textView(orig);
    else if (a == 1) {
      String t = orig;
      if (keyboardInput("Nota", t, 400)) {
        loadNotes(notes);
        int j = findNote(notes, orig, i);
        if (j >= 0) { if (t.length()) notes[j] = t; else notes.erase(notes.begin() + j); saveNotes(notes); }
      }
    } else if (a == 2 && confirm("Elimino la nota?")) {
      loadNotes(notes);
      int j = findNote(notes, orig, i);
      if (j >= 0) { notes.erase(notes.begin() + j); saveNotes(notes); }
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
    { Ev e = btnPoll(); if (e == EV_SHORT || e == EV_DOUBLE) break; }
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
    if (sel == 0) calibrate();   // l'inclinazione serve alla tastiera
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
  {"Chiedi a Gemini", icon_ask}, {"Foto a Gemini", icon_cam}, {"Note", icon_note}, {"Wi-Fi", icon_wifi},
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
  for (;;) {
    tick();
    Ev e = btnPoll();
    if (e == EV_SHORT) {                             // clic: voce a destra; dall'ultima si torna alla prima
      sel = (sel + 1) % MENU_N;
      if (sel == 0) pos = -1;                        // il carosello entra da destra invece di tornare indietro
    }
    if (e == EV_DOUBLE) {                            // doppio clic: apre la voce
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
      drawArrowRight(W - 4, 17);                     // col tasto si va solo a destra (e si fa il giro)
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
    { Ev e = btnPoll(); if (e == EV_SHORT || e == EV_DOUBLE) break; }   // un clic salta l'animazione
    g.clearBuffer(); drawBoot(t); g.sendBuffer();
    delay(15);
  }
}

// =====================================================================================
// Diagnosi Wi-Fi da seriale
//   WIFI [opzioni]  prova di connessione alle reti salvate, con eventi e potenza TX letta dal driver
//   AP [opzioni]    la penna fa da access point: dal PC si misura quanto trasmette davvero
//   XTAL [opzioni]  errore del quarzo (ppm) rispetto ai beacon dei router vicini
//   NET [p= n=]     prova completa come la usa la penna: Wi-Fi con le reti salvate + HTTPS al worker
//   r               motivo dell'ultimo reset e storia degli avvii (brownout)
// Opzioni (chiave=valore, separate da spazi; un numero da solo = potenza in dBm):
//   p=8.5 potenza TX in dBm (2..21)   ch=11 canale fisso   bssid  aggancia il BSSID della scansione
//   min=wpa|wpa2|wpa3|open  sicurezza minima   pmf=off|cap|req   ps=0|1|2 risparmio energetico del modem
//   proto=b|bg|bgn  no11b  bw=20|40  cc (paese IT fisso, senza 802.11d)  all (scansione di tutti i canali)
//   n=3 tentativi  t=12 secondi per tentativo  log=0..3 log del driver Wi-Fi  cal (rifa' la calibrazione RF)
//   ssid=NOME (solo quella rete)  sweep (AP: potenza a gradini)
// =====================================================================================
RTC_NOINIT_ATTR uint32_t rstMagic, rstCount, rstHist[8];   // sopravvive a reset e deep sleep, non al distacco della corrente

void noteReset() {
  if (rstMagic != 0x5EA6A1E5) { rstMagic = 0x5EA6A1E5; rstCount = 0; memset(rstHist, 0, sizeof rstHist); }
  rstHist[rstCount % 8] = (uint32_t)esp_reset_reason();
  rstCount++;
}

const char* resetName(int r) {
  static const char* n[] = {"UNKNOWN", "POWERON", "EXT", "SW", "PANIC", "INT_WDT", "TASK_WDT", "WDT", "DEEPSLEEP",
                            "BROWNOUT", "SDIO", "USB", "JTAG", "EFUSE", "PWR_GLITCH", "CPU_LOCKUP"};
  return (r >= 0 && r < 16) ? n[r] : "?";
}

void printReset() {
  int brown = 0;
  Serial.printf("reset: %s (%d), avvii dall'accensione: %u, ultimi:", resetName(esp_reset_reason()), (int)esp_reset_reason(), (unsigned)rstCount);
  for (uint32_t k = rstCount > 8 ? rstCount - 8 : 0; k < rstCount; k++) {
    int r = rstHist[k % 8];
    Serial.printf(" %s", resetName(r));
    if (r == ESP_RST_BROWNOUT) brown++;
  }
  readPower();
  Serial.printf("\nbrownout tra questi: %d, Vbat %.2f V, USB %d, acceso da %lu s\n", brown, vbat, usb, millis() / 1000);
}

// log del driver Wi-Fi sulla seriale USB (di serie va sulla UART0 ed e' spento: CONFIG_LOG_MAXIMUM_LEVEL=1)
static int serialVprintf(const char* fmt, va_list ap) {
  if (xPortInIsrContext()) return 0;
  char b[200];
  int n = vsnprintf(b, sizeof b, fmt, ap);
  if (n > 0) Serial.write((const uint8_t*)b, n < (int)sizeof b ? n : (int)sizeof b - 1);
  return n;
}
void wifiDriverLog(int lvl) {   // 0 = solo errori, 1 = info (stati), 2 = debug, 3 = verbose
  static bool hooked = false;
  if (lvl > 0 && !hooked) { esp_log_set_vprintf(serialVprintf); hooked = true; }
  esp_log_level_set("wifi", lvl > 0 ? ESP_LOG_VERBOSE : ESP_LOG_ERROR);
  esp_wifi_internal_set_log_level((wifi_log_level_t)(lvl > 0 ? (int)WIFI_LOG_INFO + lvl - 1 : (int)WIFI_LOG_ERROR));
  if (lvl > 0) esp_wifi_internal_set_log_mod(WIFI_LOG_MODULE_ALL, WIFI_LOG_SUBMODULE_ALL, true);
}

struct WOpt {
  float dbm = 0; int ch = 0; bool bssid = false; int minAuth = -1; int pmf = 1; int ps = -1;
  int proto = 0; bool no11b = false; int bw = 0; int n = 3; int t = 0; int log = 0;
  bool cal = false; bool cc = false; bool all = false; bool sweep = false; String ssid;
};

int authFromStr(const String& v) {
  if (v == "open") return WIFI_AUTH_OPEN;
  if (v == "wep") return WIFI_AUTH_WEP;
  if (v == "wpa") return WIFI_AUTH_WPA_PSK;
  if (v == "wpa2") return WIFI_AUTH_WPA2_PSK;
  if (v == "wpa3") return WIFI_AUTH_WPA3_PSK;
  return v.toInt();
}

void parseOpts(String s, WOpt& o) {
  s.trim();
  while (s.length()) {
    int sp = s.indexOf(' ');
    String tok = sp < 0 ? s : s.substring(0, sp);
    s = sp < 0 ? "" : s.substring(sp + 1);
    s.trim();
    if (!tok.length()) continue;
    int eq = tok.indexOf('=');
    String k = eq < 0 ? tok : tok.substring(0, eq), v = eq < 0 ? "" : tok.substring(eq + 1);
    k.toLowerCase();
    if (eq < 0 && (isdigit((unsigned char)k[0]) || k[0] == '.')) { o.dbm = k.toFloat(); continue; }
    if (k == "p") o.dbm = v.toFloat();
    else if (k == "ch") o.ch = v.toInt();
    else if (k == "bssid") o.bssid = v != "0";
    else if (k == "min") o.minAuth = authFromStr(v);
    else if (k == "pmf") o.pmf = v == "off" ? 0 : v == "req" ? 2 : v == "cap" ? 1 : v.toInt();
    else if (k == "ps" || k == "sleep") o.ps = constrain(v.toInt(), 0, 2);
    else if (k == "proto") {
      o.proto = 0;
      if (v.indexOf('b') >= 0) o.proto |= WIFI_PROTOCOL_11B;
      if (v.indexOf('g') >= 0) o.proto |= WIFI_PROTOCOL_11G;
      if (v.indexOf('n') >= 0) o.proto |= WIFI_PROTOCOL_11N;
    }
    else if (k == "no11b") o.no11b = v != "0";
    else if (k == "bw") o.bw = v.toInt();
    else if (k == "n") o.n = constrain(v.toInt(), 1, 30);
    else if (k == "t") o.t = constrain(v.toInt(), 2, 120);
    else if (k == "log") o.log = constrain(v.toInt(), 0, 3);
    else if (k == "cal") o.cal = v != "0";
    else if (k == "cc") o.cc = v != "0";
    else if (k == "all") o.all = v != "0";
    else if (k == "sweep") o.sweep = v != "0";
    else if (k == "ssid") o.ssid = v;
    else Serial.printf("opzione sconosciuta: %s\n", tok.c_str());
  }
}

int optQdbm(const WOpt& o) { return o.dbm > 0 ? constrain((int)lroundf(o.dbm * 4), 8, 84) : 0; }

int txNow() { int8_t p = 0; esp_wifi_get_max_tx_power(&p); return p; }

void printCountry(const char* what) {
  wifi_country_t c;
  if (esp_wifi_get_country(&c) == ESP_OK)
    Serial.printf("%s: paese %c%c, canali %d-%d, max %d dBm, policy %s\n", what, c.cc[0] ? c.cc[0] : '?', c.cc[1] ? c.cc[1] : '?',
                  c.schan, c.schan + c.nchan - 1, c.max_tx_power, c.policy == WIFI_COUNTRY_POLICY_AUTO ? "auto (802.11d)" : "manuale");
}

// stampa gli eventi arrivati dall'ultima volta; restituisce 1 = connesso con IP, 2 = disconnesso
int wevShown = 0;
int wevPrint(uint32_t t0) {
  int res = 0;
  while (wevShown < wevN) {
    WEv& e = wev[wevShown++];
    Serial.printf("  %6ld ms  %s", (long)(e.ms - t0), Network.eventName((arduino_event_id_t)e.id));
    if (e.id == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      Serial.printf("  motivo %d %s, RSSI %d", e.reason, WiFi.STA.disconnectReasonName((wifi_err_reason_t)e.reason), e.rssi);
      res |= 2;
    }
    if (e.id == ARDUINO_EVENT_WIFI_STA_GOT_IP) res |= 1;
    Serial.println();
  }
  return res;
}
void wevClear() { wevN = 0; wevShown = 0; }

struct Target { bool found = false; uint8_t bssid[6] = {0}; int ch = 0; int rssi = -127; };

// scansione con tutti i dettagli; tg = BSSID piu' forte della rete cercata
Target scanPrint(const String& want) {
  Target tg;
  int n = WiFi.scanNetworks(false, true);
  Serial.printf("reti trovate: %d (potenza TX %d qdBm)\n", n, txNow());
  for (int i = 0; i < n; i++) {
    wifi_ap_record_t* r = (wifi_ap_record_t*)WiFi.getScanInfoByIndex(i);
    if (!r) continue;
    Serial.printf("  %-24.24s %02x:%02x:%02x:%02x:%02x:%02x ch %2d%s RSSI %4d auth %d cif %d/%d phy %s%s%s%s paese %c%c max %d\n",
                  (const char*)r->ssid, r->bssid[0], r->bssid[1], r->bssid[2], r->bssid[3], r->bssid[4], r->bssid[5],
                  r->primary, r->second == WIFI_SECOND_CHAN_ABOVE ? "+" : r->second == WIFI_SECOND_CHAN_BELOW ? "-" : " ",
                  r->rssi, (int)r->authmode, (int)r->pairwise_cipher, (int)r->group_cipher,
                  r->phy_11b ? "b" : "", r->phy_11g ? "g" : "", r->phy_11n ? "n" : "", r->phy_11ax ? "ax" : "",
                  r->country.cc[0] ? r->country.cc[0] : '-', r->country.cc[1] ? r->country.cc[1] : '-', r->country.max_tx_power);
    if (want.length() && want == (const char*)r->ssid && r->rssi > tg.rssi) {
      tg.found = true; memcpy(tg.bssid, r->bssid, 6); tg.ch = r->primary; tg.rssi = r->rssi;
    }
  }
  WiFi.scanDelete();
  return tg;
}

void wifiDiag(const String& args) {
  WOpt o;
  parseOpts(args, o);
  if (!o.t) o.t = 12;
  int q = optQdbm(o);
  Serial.printf("WIFI: potenza %s%d qdBm, ch %d, bssid %d, min %d, pmf %d, ps %d, proto %d, no11b %d, bw %d, cc %d, all %d, n %d, t %d s, log %d\n",
                q ? "" : "default ", q, o.ch, o.bssid, o.minAuth, o.pmf, o.ps, o.proto, o.no11b, o.bw, o.cc, o.all, o.n, o.t, o.log);
  printReset();
  WiFi.mode(WIFI_OFF);
  delay(50);
  if (o.cal) Serial.printf("calibrazione RF cancellata (%d): all'accensione del Wi-Fi la rifa' completa\n", (int)esp_phy_erase_cal_data_in_nvs());
  if (!wifiStaOn()) { Serial.println("ERR: lo STA non parte"); Serial.println("END"); return; }
  wifiDriverLog(o.log);
  wifi_country_t cty0; esp_wifi_get_country(&cty0);
  wifi_bandwidth_t bw0 = WIFI_BW_HT20; esp_wifi_get_bandwidth(WIFI_IF_STA, &bw0);
  wifi_ps_type_t ps0 = WiFi.getSleep();
  printCountry("all'avvio");
  if (o.cc) { esp_wifi_set_country_code("IT", false); printCountry("dopo cc"); }
  if (q) esp_wifi_set_max_tx_power(q);
  Serial.printf("potenza TX dopo lo start: chiesta %d, letta %d qdBm\n", q, txNow());

  std::vector<Net> nets = loadNets();
  if (o.ssid.length()) {
    std::vector<Net> only;
    for (auto& x : nets) if (x.ssid == o.ssid) only.push_back(x);
    if (only.empty()) only.push_back({o.ssid, ""});
    nets = only;
  }
  Target tg = scanPrint(nets.empty() ? String("") : nets[0].ssid);

  for (size_t ni = 0; ni < nets.size(); ni++) {
    const Net& net = nets[ni];
    if (ni > 0) tg = scanPrint(net.ssid);
    if (tg.found) Serial.printf("rete %s: BSSID piu' forte %02x:%02x:%02x:%02x:%02x:%02x canale %d RSSI %d\n", net.ssid.c_str(),
                                tg.bssid[0], tg.bssid[1], tg.bssid[2], tg.bssid[3], tg.bssid[4], tg.bssid[5], tg.ch, tg.rssi);
    else Serial.printf("rete %s: non vista nella scansione\n", net.ssid.c_str());

    WiFi.setAutoReconnect(false);   // i tentativi li conto io
    WiFi.setMinSecurity(o.minAuth >= 0 ? (wifi_auth_mode_t)o.minAuth : WIFI_AUTH_WPA2_PSK);
    WiFi.setScanMethod(o.all ? WIFI_ALL_CHANNEL_SCAN : WIFI_FAST_SCAN);
    if (o.ps >= 0) WiFi.setSleep((wifi_ps_type_t)o.ps);
    int ch = o.ch;
    const uint8_t* bs = nullptr;
    if (o.bssid && tg.found) { bs = tg.bssid; if (!ch) ch = tg.ch; }
    WiFi.begin(net.ssid.c_str(), net.pass.length() ? net.pass.c_str() : nullptr, ch, bs, false);   // configura senza connettere

    wifi_config_t c;
    esp_wifi_get_config(WIFI_IF_STA, &c);
    if (o.pmf == 2) c.sta.pmf_cfg.required = true;
    bool restart = o.pmf == 0 || o.no11b;   // queste due si possono cambiare solo a Wi-Fi fermo
    if (restart) esp_wifi_stop();
    esp_wifi_set_config(WIFI_IF_STA, &c);
    if (o.pmf == 0) Serial.printf("PMF spento: %s\n", esp_err_to_name(esp_wifi_disable_pmf_config(WIFI_IF_STA)));
    if (o.no11b) Serial.printf("velocita' 11b spente: %s\n", esp_err_to_name(esp_wifi_config_11b_rate(WIFI_IF_STA, true)));
    if (restart) {
      esp_wifi_start();
      uint32_t t1 = millis();
      while (!WiFi.STA.started() && millis() - t1 < 1500) delay(5);
      delay(150);   // lascia passare gli eventi STOP/START
    }
    if (o.proto) Serial.printf("protocollo %d: %s\n", o.proto, esp_err_to_name(esp_wifi_set_protocol(WIFI_IF_STA, o.proto)));
    if (o.bw) Serial.printf("banda %d MHz: %s\n", o.bw, esp_err_to_name(esp_wifi_set_bandwidth(WIFI_IF_STA, o.bw == 40 ? WIFI_BW_HT40 : WIFI_BW_HT20)));
    if (q) esp_wifi_set_max_tx_power(q);
    wifi_ps_type_t psNow = WIFI_PS_NONE; esp_wifi_get_ps(&psNow);
    uint8_t protoNow = 0; esp_wifi_get_protocol(WIFI_IF_STA, &protoNow);
    Serial.printf("prima di connettere: potenza %d qdBm, ps %d, protocollo %d, canale %d, bssid %s, minimo %d, pmf req %d\n",
                  txNow(), (int)psNow, protoNow, ch, bs ? "si" : "no", (int)c.sta.threshold.authmode, (int)c.sta.pmf_cfg.required);

    int ok = 0;
    String why;
    for (int k = 1; k <= o.n; k++) {
      activity();
      wevClear();
      uint32_t t0 = millis();
      int lastPw = txNow();
      Serial.printf("tentativo %d/%d\n", k, o.n);
      esp_err_t e = esp_wifi_connect();
      if (e != ESP_OK) Serial.printf("  esp_wifi_connect: %s\n", esp_err_to_name(e));
      int res = 0;
      while (millis() - t0 < (uint32_t)o.t * 1000UL && !res) {
        delay(20);
        int p2 = txNow();
        if (p2 != lastPw) { Serial.printf("  %6ld ms  potenza TX cambiata: %d -> %d qdBm\n", (long)(millis() - t0), lastPw, p2); lastPw = p2; }
        res = wevPrint(t0);
      }
      if (res & 1) {
        IPAddress dns;
        bool d = WiFi.hostByName("sneakypen-ai.fedefas-210.workers.dev", dns);
        wifi_phy_mode_t pm = WIFI_PHY_MODE_11B; esp_wifi_sta_get_negotiated_phymode(&pm);
        Serial.printf("  OK connesso in %lu ms: IP %s, RSSI %d, canale %d, phy %d, potenza %d qdBm, DNS worker %s\n", millis() - t0,
                      WiFi.localIP().toString().c_str(), (int)WiFi.RSSI(), (int)WiFi.channel(), (int)pm, txNow(), d ? dns.toString().c_str() : "fallito");
        ok++;
        why += " OK";
        esp_wifi_disconnect();
        delay(300);
        wevPrint(t0);
        break;   // basta un successo
      }
      if (!res) { Serial.println("  nessuna risposta entro il tempo"); why += " T"; esp_wifi_disconnect(); }
      else why += " " + String(lastDiscReason);
      delay(300);
      wevPrint(t0);
    }
    Serial.printf("RIASSUNTO %s: connesso %d volte, esiti:%s\n", net.ssid.c_str(), ok, why.c_str());
  }

  // rimette tutto com'era
  esp_wifi_disconnect();
  delay(100);
  if (o.proto) esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N);
  if (o.bw) esp_wifi_set_bandwidth(WIFI_IF_STA, bw0);
  esp_wifi_set_country(&cty0);
  WiFi.setAutoReconnect(true);
  WiFi.setMinSecurity(WIFI_AUTH_WPA2_PSK);
  WiFi.setScanMethod(WIFI_FAST_SCAN);
  WiFi.setSleep(ps0);
  wifiDriverLog(0);
  wifiOff();
  if (o.no11b) esp_wifi_config_11b_rate(WIFI_IF_STA, false);   // a Wi-Fi fermo
  activity();
  Serial.println("END");
}

// La penna fa da access point (rete "SneakyPen-TEST" con password casuale): dal PC si legge
// l'RSSI dei suoi beacon (1 Mbit/s, come le trame di autenticazione) a ogni potenza.
void apDiag(const String& args) {
  WOpt o;
  o.ch = 11;
  parseOpts(args, o);
  if (!o.t) o.t = o.sweep ? 15 : 60;
  if (!o.ch) o.ch = 11;
  WiFi.mode(WIFI_OFF);
  delay(50);
  WiFi.mode(WIFI_AP);
  uint32_t t0 = millis();
  while (!WiFi.AP.started() && millis() - t0 < 1500) delay(5);
  char pw[13];
  for (int i = 0; i < 12; i++) pw[i] = 'a' + esp_random() % 26;
  pw[12] = 0;
  bool ok = WiFi.softAP("SneakyPen-TEST", pw, o.ch, 0, 1);
  delay(300);
  Serial.printf("AP SneakyPen-TEST %s, canale %d, MAC %s, potenza %d qdBm\n", ok ? "acceso" : "ERRORE", o.ch, WiFi.softAPmacAddress().c_str(), txNow());
  static const int8_t steps[] = {84, 76, 68, 60, 52, 44, 34, 28, 20, 8};
  int nSteps = o.sweep ? (int)sizeof steps : 1;
  t0 = millis();
  for (int s = 0; s < nSteps; s++) {
    int q = o.sweep ? steps[s] : optQdbm(o);
    if (q) esp_wifi_set_max_tx_power(q);
    Serial.printf("[%5.1f s] potenza chiesta %d, letta %d qdBm\n", (millis() - t0) / 1000.0f, q, txNow());
    uint32_t t1 = millis();
    while (millis() - t1 < (uint32_t)o.t * 1000UL) { delay(100); activity(); }
  }
  Serial.printf("[%5.1f s] fine, stazioni collegate: %d\n", (millis() - t0) / 1000.0f, WiFi.softAPgetStationNum());
  WiFi.softAPdisconnect(true);
  wifiOff();
  Serial.println("END");
}

// Errore del quarzo: in modalita' promiscua registro i beacon dei router (TSF del router, tempo locale della penna).
// La pendenza TSF/tempo locale dice di quanti ppm il quarzo della penna differisce da quello del router.
// 802.11 ammette +-25 ppm per lato: se la penna e' molto fuori, il router non decodifica quello che trasmette.
struct Bcn { uint8_t ap; int8_t rssi; uint32_t lt; int64_t et; uint64_t tsf; };
struct BAp { uint8_t mac[6]; char ssid[33]; uint8_t ch; };
static Bcn* bcn = nullptr;
static const int BCN_MAX = 3000;
static volatile int bcnN = 0;
static BAp bAps[24];
static volatile int bApN = 0;
static volatile uint8_t bCh = 0;

static void promCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT || !bcn) return;
  const wifi_promiscuous_pkt_t* p = (const wifi_promiscuous_pkt_t*)buf;
  const uint8_t* f = p->payload;
  int len = p->rx_ctrl.sig_len;
  if (len < 40 || f[0] != 0x80 || p->rx_ctrl.rx_state) return;   // solo beacon ricevuti senza errori
  int64_t et = esp_timer_get_time();
  int ap = -1;
  for (int i = 0; i < bApN; i++) if (!memcmp(bAps[i].mac, f + 16, 6)) { ap = i; break; }
  if (ap < 0) {
    if (bApN >= 24) return;
    ap = bApN;
    memcpy(bAps[ap].mac, f + 16, 6);
    int sl = (f[36] == 0) ? (f[37] < 32 ? f[37] : 32) : 0;   // elemento 0 = SSID
    if (38 + sl > len) sl = 0;
    memcpy(bAps[ap].ssid, f + 38, sl);
    bAps[ap].ssid[sl] = 0;
    bAps[ap].ch = bCh;
    bApN = ap + 1;
  }
  int n = bcnN;
  if (n >= BCN_MAX) return;
  uint64_t tsf;
  memcpy(&tsf, f + 24, 8);
  bcn[n].ap = ap; bcn[n].rssi = p->rx_ctrl.rssi; bcn[n].lt = p->rx_ctrl.timestamp; bcn[n].et = et; bcn[n].tsf = tsf;
  bcnN = n + 1;
}

void xtalReport() {
  for (int a = 0; a < bApN; a++) {
    int n = 0; long rs = 0;
    uint32_t lt0 = 0; int64_t et0 = 0; uint64_t tsf0 = 0;
    double mx = 0, my = 0, me = 0, xmax = 0;
    for (int i = 0; i < bcnN; i++) {
      if (bcn[i].ap != a) continue;
      if (!n) { lt0 = bcn[i].lt; et0 = bcn[i].et; tsf0 = bcn[i].tsf; }
      double x = (double)(uint32_t)(bcn[i].lt - lt0);
      mx += x; my += (double)(int64_t)(bcn[i].tsf - tsf0); me += (double)(bcn[i].et - et0);
      if (x > xmax) xmax = x;
      rs += bcn[i].rssi; n++;
    }
    if (n < 30) continue;
    mx /= n; my /= n; me /= n;
    double sxx = 0, sxy = 0, see = 0, sey = 0;
    for (int i = 0; i < bcnN; i++) {
      if (bcn[i].ap != a) continue;
      double x = (double)(uint32_t)(bcn[i].lt - lt0) - mx, y = (double)(int64_t)(bcn[i].tsf - tsf0) - my, e = (double)(bcn[i].et - et0) - me;
      sxx += x * x; sxy += x * y; see += e * e; sey += e * y;
    }
    double b1 = sxy / sxx, b2 = sey / see, r2 = 0;
    for (int i = 0; i < bcnN; i++) {
      if (bcn[i].ap != a) continue;
      double x = (double)(uint32_t)(bcn[i].lt - lt0) - mx, y = (double)(int64_t)(bcn[i].tsf - tsf0) - my;
      r2 += (y - b1 * x) * (y - b1 * x);
    }
    BAp& A = bAps[a];
    Serial.printf("  %-22.22s %02x:%02x:%02x:%02x:%02x:%02x ch %2d  beacon %4d in %5.1f s  RSSI %4ld  quarzo penna %+8.2f ppm (timer %+8.2f)  scarto %.1f us\n",
                  A.ssid, A.mac[0], A.mac[1], A.mac[2], A.mac[3], A.mac[4], A.mac[5], A.ch, n, xmax / 1e6, rs / n,
                  -(b1 - 1.0) * 1e6, -(b2 - 1.0) * 1e6, sqrt(r2 / n));
  }
}

void xtalDiag(const String& args) {
  WOpt o;
  parseOpts(args, o);
  if (!o.t) o.t = 12;
  if (!bcn) bcn = (Bcn*)malloc(sizeof(Bcn) * BCN_MAX);
  if (!bcn) { Serial.println("ERR memoria"); Serial.println("END"); return; }
  WiFi.mode(WIFI_OFF);
  delay(50);
  wifiStaOn();
  std::vector<int> chans;
  if (o.ch) chans.push_back(o.ch);
  else {
    int n = WiFi.scanNetworks(false, true);
    std::vector<std::pair<int, int>> v;   // (rssi, canale)
    for (int i = 0; i < n; i++) v.push_back({(int)WiFi.RSSI(i), (int)WiFi.channel(i)});
    WiFi.scanDelete();
    std::sort(v.begin(), v.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first > b.first; });
    for (auto& x : v) {
      if (std::find(chans.begin(), chans.end(), x.second) == chans.end()) chans.push_back(x.second);
      if (chans.size() >= 3) break;
    }
  }
  bcnN = 0; bApN = 0;
  wifi_promiscuous_filter_t flt;
  flt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;
  esp_wifi_set_promiscuous_filter(&flt);
  esp_wifi_set_promiscuous_rx_cb(promCb);
  esp_wifi_set_promiscuous(true);
  for (int ch : chans) {
    bCh = ch;
    esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    Serial.printf("ascolto i beacon sul canale %d per %d s\n", ch, o.t);
    uint32_t t0 = millis();
    while (millis() - t0 < (uint32_t)o.t * 1000UL) { delay(100); activity(); }
  }
  esp_wifi_set_promiscuous(false);
  Serial.printf("beacon registrati: %d da %d router (quarzo penna = errore rispetto al router; tolleranza 802.11: +-25 ppm)\n", bcnN, bApN);
  xtalReport();
  wifiOff();
  Serial.println("END");
}

// Prova completa, come la usa la penna: Wi-Fi con le reti salvate (wifiTry, potenza WIFI_TX_QDBM) e poi
// HTTPS al worker con GET /inbox?peek=1, che non svuota le note in attesa. Stampa solo codice e byte, mai il contenuto.
//   NET [p=<dBm> solo per questa prova] [n=<volte>, 3 di default]
void netTest(const String& args) {
  WOpt o;
  parseOpts(args, o);
  int keep = wifiTxQdbm;
  if (optQdbm(o)) wifiTxQdbm = optQdbm(o);
  auto nets = loadNets();
  Serial.printf("NET: %u reti salvate, potenza %d qdBm, %d prove\n", (unsigned)nets.size(), wifiTxQdbm ? wifiTxQdbm : 80, o.n);
  int okW = 0, okH = 0;
  for (int k = 1; k <= o.n && nets.size(); k++) {
    wifiOff();
    delay(200);
    uint32_t t0 = millis();
    bool w = wifiSaved(nets);
    uint32_t tw = millis() - t0;
    if (!w) { Serial.printf("NET %d/%d: Wi-Fi non connesso (motivo %d) dopo %lu ms\n", k, o.n, wifiFailReason, tw); continue; }
    okW++;
    String ssid = WiFi.SSID();
    int rssi = WiFi.RSSI(), ch = WiFi.channel(), pw = txNow();
    String body;
    uint32_t t1 = millis();
    int code = workerGet("/inbox?peek=1", body);
    uint32_t th = millis() - t1;
    if (code == 200) okH++;
    Serial.printf("NET %d/%d: Wi-Fi %s in %lu ms (RSSI %d, canale %d, potenza %d qdBm), HTTPS GET -> %d, %u byte in %lu ms%s%s\n",
                  k, o.n, ssid.c_str(), tw, rssi, ch, pw, code, body.length(), th, code > 0 ? "" : ": ", code > 0 ? "" : body.c_str());
  }
  wifiOff();
  wifiTxQdbm = keep;
  Serial.printf("RIASSUNTO NET: Wi-Fi %d/%d, HTTPS 200 %d/%d\n", okW, o.n, okH, o.n);
  activity();
  Serial.println("END");
}

// FOTO [domanda]: lo stesso giro di "Foto a Gemini" senza mirino (qui la domanda si puo' dare), per provarlo dal cavo.
// Stampa byte e tempi di foto, Wi-Fi e invio, il codice HTTP e la risposta di Gemini.
void photoTest(String q) {
  q.trim();
  uint32_t t0 = millis();
  size_t len;
  uint8_t* jpg = camCapture(len);
  uint32_t t1 = millis();
  if (!jpg) { Serial.println("FOTO: camera non riuscita"); Serial.println("END"); return; }
  Serial.printf("FOTO: %u byte in %lu ms\n", (unsigned)len, (unsigned long)(t1 - t0));
  bool w = wifiSaved(loadNets());
  uint32_t t2 = millis();
  if (!w) {
    free(jpg);
    wifiOff();
    Serial.printf("FOTO: Wi-Fi non connesso (motivo %d) dopo %lu ms\n", wifiFailReason, (unsigned long)(t2 - t1));
    Serial.println("END");
    return;
  }
  Serial.printf("FOTO: Wi-Fi %s in %lu ms (RSSI %d, potenza %d qdBm)\n", WiFi.SSID().c_str(), (unsigned long)(t2 - t1), (int)WiFi.RSSI(), txNow());
  String ans;
  int code = postPhoto(jpg, len, q, ans);
  uint32_t t3 = millis();
  free(jpg);
  wifiOff();
  activity();
  Serial.printf("FOTO: invio e risposta HTTP %d in %lu ms (%u caratteri)\n", code, (unsigned long)(t3 - t2), ans.length());
  Serial.println(ans);
  Serial.println("END");
}

// Quando esp_camera_init non riconosce il sensore: accende camera e XCLK, cerca chi risponde sul bus SCCB
// (porta I2C 1) e stampa i registri di identificazione dei sensori piu' comuni, per capire che camera e'.
//   OV2640: indirizzo 0x30, banco 1 (0xFF=1) 0x0A/0x0B = 26/4x, MID 0x1C/0x1D = 7f/a2
//   OV7670 / OV7725: 0x21, 0x0A/0x0B = 76/73 / 77/21     OV3660 / OV5640: 0x3c, 0x300A/0x300B = 36/60 / 56/40
//   GC2145 / GC032A: 0x3c / 0x21, 0xF0/0xF1 = 21/45 / 23/2a     GC0308: 0x21, 0x00 = 9b
static int sccbRead8(uint8_t a, uint8_t r) {
  Wire1.beginTransmission(a); Wire1.write(r);
  if (Wire1.endTransmission(true) != 0) return -1;
  if (Wire1.requestFrom((int)a, 1) != 1) return -1;
  return Wire1.read();
}
static int sccbRead16(uint8_t a, uint16_t r) {
  Wire1.beginTransmission(a); Wire1.write(r >> 8); Wire1.write(r & 0xFF);
  if (Wire1.endTransmission(true) != 0) return -1;
  if (Wire1.requestFrom((int)a, 1) != 1) return -1;
  return Wire1.read();
}
static void sccbShow(const char* name, int v) {
  if (v < 0) Serial.printf(" %s=--", name); else Serial.printf(" %s=%02x", name, v);
}

// livelli di SIOD/SIOC senza pull-up interni: col bus fermo i pull-up 4,7k verso CAM_3V3 li tengono a 1,
// quindi 0 con la camera accesa vuol dire CAM_3V3 assente, pull-up mancanti o linea in corto
static void camLines(const char* when) {
  pinMode(CAM_PIN_SIOD, INPUT);
  pinMode(CAM_PIN_SIOC, INPUT);
  delay(5);
  Serial.printf("  %s: SIOD %d, SIOC %d\n", when, digitalRead(CAM_PIN_SIOD), digitalRead(CAM_PIN_SIOC));
}

// il sensore e' vivo? Con XCLK acceso VSYNC/HREF/PCLK cambiano di continuo anche senza configurarlo
static void camActivity() {
  const int pins[] = {CAM_PIN_VSYNC, CAM_PIN_HREF, CAM_PIN_PCLK, CAM_PIN_D7};
  const char* names[] = {"VSYNC", "HREF", "PCLK", "D7"};
  int last[4], changes[4] = {0, 0, 0, 0};
  for (int i = 0; i < 4; i++) { pinMode(pins[i], INPUT); last[i] = digitalRead(pins[i]); }
  uint32_t t0 = millis();
  while (millis() - t0 < 300)
    for (int i = 0; i < 4; i++) { int v = digitalRead(pins[i]); if (v != last[i]) { changes[i]++; last[i] = v; } }
  Serial.print("  cambi in 300 ms:");
  for (int i = 0; i < 4; i++) Serial.printf(" %s %d", names[i], changes[i]);
  Serial.println();
}

// "CAM pin": il flat tocca? Ogni pin della camera si legge col pull-up e col pull-down interni (~45k).
// "-" = segue il pull, cioe' nessuno lo tiene (pin scollegato o in alta impedenza); "0"/"1" = qualcosa lo
// tiene basso/alto. A camera spenta un pin collegato al sensore di solito da "0", perche' il pull-up si
// scarica nei diodi di protezione del sensore spento. Il confronto che conta e' con il flat tolto:
// se le righe sono uguali, il flat non tocca. Pin in ordine di connettore J3 (vedi docs/hardware.md).
static const int CAMJ_PIN[] = {3, 5, 7, 9, 12, 13, 14, 16, 17, 18, 19, 20, 21, 22};
static const int CAMJ_GPIO[] = {CAM_PIN_SIOD, CAM_PIN_SIOC, CAM_PIN_VSYNC, CAM_PIN_HREF, CAM_PIN_D7, CAM_PIN_XCLK, CAM_PIN_D6,
                                CAM_PIN_D5, CAM_PIN_PCLK, CAM_PIN_D4, CAM_PIN_D0, CAM_PIN_D3, CAM_PIN_D1, CAM_PIN_D2};
static const char* CAMJ_NAME[] = {"SIOD", "SIOC", "VSYN", "HREF", "Y9", "XCLK", "Y8", "Y7", "PCLK", "Y6", "Y2", "Y5", "Y3", "Y4"};
static const int CAMJ_N = sizeof(CAMJ_PIN) / sizeof(CAMJ_PIN[0]);

static void camPinsRow(const char* label, bool xclkOn) {
  Serial.printf("  %-22s", label);
  for (int i = 0; i < CAMJ_N; i++) {
    int g = CAMJ_GPIO[i];
    if (xclkOn && g == CAM_PIN_XCLK) { Serial.print("  clk"); continue; }
    pinMode(g, INPUT_PULLUP);   delayMicroseconds(500); int up = digitalRead(g);
    pinMode(g, INPUT_PULLDOWN); delayMicroseconds(500); int dn = digitalRead(g);
    pinMode(g, INPUT);
    Serial.printf(" %4c", (up && !dn) ? '-' : (up && dn) ? '1' : (!up && !dn) ? '0' : 'x');
  }
  Serial.println();
}

void camPins() {
  Serial.printf("  %-22s", "pin J3");
  for (int i = 0; i < CAMJ_N; i++) Serial.printf(" %4d", CAMJ_PIN[i]);
  Serial.printf("\n  %-22s", "segnale");
  for (int i = 0; i < CAMJ_N; i++) Serial.printf(" %4s", CAMJ_NAME[i]);
  Serial.println();
  camOff();
  delay(500);                                   // CAM_3V3 si scarica
  camPinsRow("camera spenta", false);
  pinMode(CAM_PIN_EN_N, OUTPUT);
  digitalWrite(CAM_PIN_EN_N, CAM_POWER_ON);
  delay(CAM_POWERUP_MS + 100);
  camPinsRow("accesa, senza XCLK", false);
  // tensioni vere sui pin con ADC (GPIO 10-18): prima scaricati col pull-down, poi caricati col pull-up.
  // Un pin scollegato da' ~0 e poi ~3100; uno tenuto da qualcosa da' due valori vicini.
  Serial.print("  mV (dopo pull-down/up):");
  for (int i = 0; i < CAMJ_N; i++) {
    int g = CAMJ_GPIO[i];
    if (g < 10 || g > 18) continue;
    pinMode(g, INPUT_PULLDOWN); delayMicroseconds(500); int a = analogReadMilliVolts(g);
    pinMode(g, INPUT_PULLUP);   delayMicroseconds(500); int b = analogReadMilliVolts(g);
    pinMode(g, INPUT);
    Serial.printf(" %s %d/%d", CAMJ_NAME[i], a, b);
  }
  Serial.println();
  bool clk = ledcAttach(CAM_PIN_XCLK, CAM_XCLK_HZ, 1);
  if (clk) ledcWrite(CAM_PIN_XCLK, 1);
  delay(100);
  camPinsRow(clk ? "accesa, con XCLK" : "accesa, XCLK NON partito", clk);
  if (clk) ledcDetach(CAM_PIN_XCLK);
  camOff();
  Serial.println("  (- = nessuno tiene il pin, 0/1 = tenuto basso/alto; confrontare con il flat tolto)");
}

void camProbe(uint32_t xclkHz, int powerupMs) {
  camOff();
  delay(200);
  camLines("camera spenta");
  pinMode(CAM_PIN_EN_N, OUTPUT);
  digitalWrite(CAM_PIN_EN_N, CAM_POWER_ON);
  delay(powerupMs);
  camLines("camera accesa");
  bool clk = ledcAttach(CAM_PIN_XCLK, xclkHz, 1);   // senza XCLK molti sensori non rispondono
  if (clk) ledcWrite(CAM_PIN_XCLK, 1);
  uint32_t tx = millis();
  bool bus = Wire1.begin(CAM_PIN_SIOD, CAM_PIN_SIOC, 100000);
  // come il driver: si cerca il sensore ~10 ms dopo XCLK, poi ancora dopo, per vedere se risponde e poi sparisce
  for (int when : {10, 100, 300}) {
    while (millis() - tx < (uint32_t)when) delay(1);
    Serial.printf("  %3d ms dopo XCLK: 0x21/0x30/0x3c ->", when);
    for (uint8_t a : {0x21, 0x30, 0x3c}) { Wire1.beginTransmission(a); Serial.printf(" %d", Wire1.endTransmission(true)); }
    Serial.println();
  }
  Serial.printf("  (0 = risponde, 2 = nessuno, 4/5 = bus bloccato); Wire1 %s\n", bus ? "ok" : "NON partito");
  // XCLK c'e' davvero sul pin? Si abilita l'ingresso del pad (l'uscita resta al ledc) e lo si legge
  PIN_INPUT_ENABLE(GPIO_PIN_MUX_REG[CAM_PIN_XCLK]);
  int xch = 0, xl = gpio_get_level((gpio_num_t)CAM_PIN_XCLK);
  for (int i = 0; i < 2000; i++) { int v = gpio_get_level((gpio_num_t)CAM_PIN_XCLK); if (v != xl) { xch++; xl = v; } }
  Serial.printf("  XCLK %.1f MHz (ledc %s) dopo %d ms di accensione: %d cambi su 2000 letture del pin\n",
                xclkHz / 1e6, clk ? "ok" : "NON partito", powerupMs, xch);
  camActivity();
  Serial.printf("SCCB: rispondono:");
  std::vector<uint8_t> found;
  for (uint8_t a = 0x08; a < 0x78; a++) {
    Wire1.beginTransmission(a);
    if (Wire1.endTransmission(true) == 0) { found.push_back(a); Serial.printf(" 0x%02x", a); }
  }
  Serial.println(found.empty() ? " nessuno (flat, alimentazione o pin SIOD/SIOC)" : "");
  for (uint8_t a : found) {
    Serial.printf("  0x%02x:", a);
    sccbShow("00", sccbRead8(a, 0x00));
    sccbShow("0A", sccbRead8(a, 0x0A));
    sccbShow("0B", sccbRead8(a, 0x0B));
    sccbShow("F0", sccbRead8(a, 0xF0));
    sccbShow("F1", sccbRead8(a, 0xF1));
    sccbShow("300A", sccbRead16(a, 0x300A));
    sccbShow("300B", sccbRead16(a, 0x300B));
    Wire1.beginTransmission(a); Wire1.write(0xFF); Wire1.write(0x01); Wire1.endTransmission(true);   // OV2640: banco sensore
    Serial.print(" | banco 1:");
    sccbShow("0A", sccbRead8(a, 0x0A));
    sccbShow("0B", sccbRead8(a, 0x0B));
    sccbShow("1C", sccbRead8(a, 0x1C));
    sccbShow("1D", sccbRead8(a, 0x1D));
    Serial.println();
  }
  Wire1.end();
  if (clk) ledcDetach(CAM_PIN_XCLK);
  camOff();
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
  activity();   // chi parla con la penna dalla seriale la sta usando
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
    bool ok = saveNotes(notes);
    if (ok) notesVer++;
    Serial.println(ok ? "OK " + String(notes.size()) : "ERR salvataggio");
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
    bool ok = saveNotes(notes);
    if (ok) notesVer++;
    Serial.println(ok ? "OK" : "ERR salvataggio");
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
  if (l == "CAM on") {      // per misurare col tester: camera alimentata e XCLK acceso finche' non arriva "CAM off"
    camOff();
    pinMode(CAM_PIN_EN_N, OUTPUT);
    digitalWrite(CAM_PIN_EN_N, CAM_POWER_ON);
    camTestOn = ledcAttach(CAM_PIN_XCLK, CAM_XCLK_HZ, 1);
    if (camTestOn) ledcWrite(CAM_PIN_XCLK, 1);
    Serial.printf("camera accesa, XCLK %s: misura CAM_3V3, 2,8 V (U6) e 1,2 V (U7), poi CAM off\n", camTestOn ? "acceso" : "NON partito");
    return;
  }
  if (l == "CAM off") { camOff(); Serial.println("camera spenta"); return; }
  if (l == "CAM pin") { camPins(); Serial.println("END"); return; }   // il flat tocca? livelli di tutti i pin
  if (l == "CAM" || l.startsWith("CAM ")) {   // la camera risponde? Se no, diagnosi del bus SCCB
    // opzioni solo per la diagnosi: CAM xclk=10 (MHz) t=500 (ms di attesa dopo l'accensione)
    uint32_t xclk = CAM_XCLK_HZ;
    int tOn = CAM_POWERUP_MS;
    int k = l.indexOf("xclk=");
    if (k > 0) xclk = (uint32_t)(l.substring(k + 5).toFloat() * 1000000);
    k = l.indexOf(" t=");
    if (k > 0) tOn = l.substring(k + 3).toInt();
    bool ok = camStart(PIXFORMAT_JPEG, FRAMESIZE_SVGA, 12, 1);
    sensor_t* s = ok ? esp_camera_sensor_get() : nullptr;
    Serial.printf("camera %s, PID 0x%02x\n", ok ? "ok" : "NON trovata", s ? s->id.PID : 0);
    camOff();
    if (!ok) {
      // controllo: lo stesso init col bus SCCB su due pin scollegati (41/42). 0x105 = nessuno risponde;
      // se esce 0x106 anche qui, lo 0x106 sui pin veri non vuol dire che li' risponde qualcuno
      esp_err_t eReal = camLastErr;
      camStart(PIXFORMAT_JPEG, FRAMESIZE_SVGA, 12, 1, 41, 42);
      camOff();
      Serial.printf("controllo: init con SCCB su 40/39 -> 0x%x, su 41/42 scollegati -> 0x%x\n", eReal, camLastErr);
      camProbe(xclk, tOn);
    }
    Serial.println("END");
    return;
  }
  if (l.startsWith("TEX ")) { texTest(l.substring(4)); return; }   // disegna formule/testo e stampa i pixel
  if (l == "FOTO" || l.startsWith("FOTO ")) { photoTest(l.substring(4)); return; }   // foto + Gemini dal cavo
  if (l == "WIFI" || l.startsWith("WIFI ")) { wifiDiag(l.substring(4)); return; }   // diagnosi Wi-Fi (opzioni sopra wifiDiag)
  if (l == "AP" || l.startsWith("AP ")) { apDiag(l.substring(2)); return; }
  if (l == "XTAL" || l.startsWith("XTAL ")) { xtalDiag(l.substring(4)); return; }
  if (l == "NET" || l.startsWith("NET ")) { netTest(l.substring(3)); return; }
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
  else if (c == 'r') printReset();
  else if (c == 'z') goSleep();
  else if (c == 'h') Serial.println("i = IMU, t = inclinazione, c = taratura, b = batteria, r = reset, z = deep sleep, NOTES / ADD / SET / DEL, WIFI / AP / XTAL / NET [opzioni], CAM, SNAP, FOTO [domanda], TEX testo;;$$formula$$");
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
  noteReset();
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
  if (loadNets().empty() && strlen(DEFAULT_WIFI_SSID)) rememberNet(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASS);   // rete di fabbrica solo se definita in secrets.h
  imuBegin();
  loadImuCal();
  readPower();
  activity();
  Serial.printf("SneakyPen v%s, reset %s, Vbat %.2f, USB %d\n", FW_VERSION, resetName(esp_reset_reason()), vbat, usb);
  bootAnim();
  for (int i = 0; i < 20; i++) { imuUpdate(); delay(10); }
  if (!cal) calibrate();            // l'inclinazione serve alla tastiera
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
