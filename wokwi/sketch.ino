// =====================================================================
//  ESP32 防霉提醒器 — 第一版韌體
//  板子：Circus Pi EZ Start Kit+（ESP-32S）
//  功能依「ESP32 防霉提醒器 產品規劃書」第 4 節第一版（必做）。
//
//  需要的程式庫（Arduino IDE「程式庫管理員」搜尋安裝）：
//    DHT sensor library（Adafruit）＋ Adafruit Unified Sensor
//    U8g2（olikraus）
//    ArduinoJson（Benoit Blanchon，v7）
//    Adafruit NeoPixel
//  腳位與硬體選項都在 config.h。
// =====================================================================
#include "app.h"
#include <DHT.h>

State st;
static DHT dht(PIN_DHT, DHT22);   // Wokwi 模擬專用：Wokwi 只有 DHT22，實機版是 DHT11

static uint32_t lastSensor = 0;
static uint32_t lastDraw = 0;

// ---------- 露點（Magnus 近似，b = 17.62、c = 243.12°C） ----------
float dewPoint(float t, float rh) {
  if (isnan(t) || isnan(rh) || rh <= 0) return NAN;
  const float b = 17.62f, c = 243.12f;
  float g = logf(rh / 100.0f) + b * t / (c + t);
  return c * g / (b - g);
}

bool isPaused() {
  return st.pausedUntil && (int32_t)(millis() - st.pausedUntil) < 0;
}

void alertReset() {
  st.cond = -1;
  st.outSince = 0;
  st.notified = false;
}

void applySceneChange(uint8_t s) {
  if (s >= SCENE_COUNT) return;
  if (s != cfg.scene) {
    cfg.scene = s;
    settingsSaveScene();
    alertReset();
    Serial.printf("[scene] 切換到 %s\n", SCENES[s].name);
  }
}

String condMessage(int cond) {
  const Scene& sc = SCENES[cfg.scene];
  switch (cond) {
    case 0: return sc.msgHLo[0] ? sc.msgHLo : "濕度太低";
    case 1: return sc.msgHHi[0] ? sc.msgHHi : "濕度太高";
    case 2: return sc.msgTLo[0] ? sc.msgTLo : "溫度太低";
    case 3: return sc.msgTHi[0] ? sc.msgTHi : "溫度太高";
    case 4: return "接近結露，物品表面可能凝結水氣";
  }
  return "";
}

// 判斷目前違反哪一個條件；已經在超標中的條件要回到門檻內側緩衝才算恢復
static int evaluate(float t, float h) {
  uint8_t i = cfg.scene;
  float hl = cfg.hLo[i], hh = cfg.hHi[i], tl = cfg.tLo[i], th = cfg.tHi[i];
  bool keep = st.cond >= 0;
  auto out = [&](int c, bool raw, bool recovered) -> bool {
    if (keep && st.cond == c) return !recovered;
    return raw;
  };
  if (!isnan(hh) && out(1, h > hh, h <= hh - HUM_HYST)) return 1;
  if (!isnan(hl) && out(0, h < hl, h >= hl + HUM_HYST)) return 0;
  if (!isnan(th) && out(3, t > th, t <= th - TEMP_HYST)) return 3;
  if (!isnan(tl) && out(2, t < tl, t >= tl + TEMP_HYST)) return 2;
  if (cfg.dewWarn) {
    float gap = t - dewPoint(t, h);
    if (out(4, gap <= DEW_MARGIN_C, gap > DEW_MARGIN_C + 0.5f)) return 4;
  }
  return -1;
}

static String thresholdText(int cond) {
  uint8_t i = cfg.scene;
  switch (cond) {
    case 0: return "下限 " + String(cfg.hLo[i], 0) + "%";
    case 1: return "上限 " + String(cfg.hHi[i], 0) + "%";
    case 2: return "下限 " + String(cfg.tLo[i], 1) + "°C";
    case 3: return "上限 " + String(cfg.tHi[i], 1) + "°C";
    case 4: return "露點 " + String(dewPoint(st.temp, st.hum), 1) + "°C";
  }
  return "";
}

static uint32_t lastAlertTry = 0;
static void sendAlert() {
  // 推播失敗（例如網路不通）時，至少隔 1 分鐘再試，不要每 10 秒卡一次
  if (lastAlertTry && millis() - lastAlertTry < 60000UL) return;
  lastAlertTry = millis();
  String title = String("防霉提醒｜") + SCENES[cfg.scene].name;
  String msg = condMessage(st.cond) + "\n目前 " + String(st.temp, 1) + "°C、濕度 " +
               String(st.hum, 0) + "%（" + thresholdText(st.cond) + "）";
  if (ntfyPublish(title, msg, 4, "warning")) { st.notified = true; lastAlertTry = 0; }
}

static void sensorTick() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (isnan(h) || isnan(t)) {
    Serial.println("[dht] 讀取失敗");
    if (millis() - st.lastReadOk > 60000UL) { st.temp = NAN; st.hum = NAN; st.level = LV_NONE; }
    return;
  }
  st.temp = t; st.hum = h; st.lastReadOk = millis();
  Serial.printf("[dht] %.1f°C %.0f%%\n", t, h);

  int c = evaluate(t, h);
  uint32_t now = millis();
  if (c < 0) {
    alertReset();
    st.level = LV_OK;
    return;
  }
  if (c != st.cond) {          // 新的超標（或換了一種超標）重新計時
    st.cond = c; st.outSince = now; st.notified = false;
  }
  bool held = now - st.outSince >= ALERT_HOLD_MS;
  Level prev = st.level;
  st.level = held ? LV_ALERT : LV_WARN;
  if (held && prev != LV_ALERT && !isPaused()) buzzerPattern(3);   // 進入紅燈時短響三聲
  if (held && !st.notified && !isPaused()) sendAlert();            // 暫停中延到暫停結束後
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== 防霉提醒器 v1 ===");
  settingsLoad();
  // Wokwi 模擬專用：沒設定過 WiFi 時直接連 Wokwi 內建的開放網路 Wokwi-GUEST，
  // 跳過設定熱點（模擬器裡手機連不到熱點），開機後就進溫濕度主畫面。實機版沒有這段。
  if (cfg.ssid.length() == 0) { cfg.ssid = "Wokwi-GUEST"; cfg.pass = ""; }
  ioBegin();
  displayBegin();
  st.screen = SCR_BOOT;
  displayDraw();
  dht.begin();
  netBegin();
  if (st.screen == SCR_BOOT) st.screen = SCR_MAIN;
  lastSensor = millis() - SENSOR_INTERVAL_MS + 2000;   // 開機 2 秒後第一次讀取
}

void loop() {
  uint32_t now = millis();
  ioLoop();
  netLoop();
  if (now - lastSensor >= SENSOR_INTERVAL_MS) {
    lastSensor = now;
    sensorTick();
  }
  if (st.pausedUntil && !isPaused()) {
    st.pausedUntil = 0;
    // 暫停結束還在超標、但還沒推播過 → 現在補推
    if (st.level == LV_ALERT && !st.notified) sendAlert();
  }
  ioSetLevel(st.level);
  weatherLoop();
  ntfyLoop();
  if (st.screen == SCR_IP && now - st.ipShownAt > 8000) st.screen = SCR_MAIN;
  if (now - lastDraw >= 200) { lastDraw = now; displayDraw(); }
  delay(5);
}
