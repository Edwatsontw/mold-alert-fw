// io.cpp — 按鍵 A/B、可變電阻、RGB 燈、單色燈、蜂鳴器
#include "app.h"
#include <Adafruit_NeoPixel.h>

static Adafruit_NeoPixel rgb(RGB_COUNT, PIN_RGB, RGB_ORDER);

// ---------------- 按鍵 ----------------
struct Button {
  uint8_t pin;
  bool activeLow;
  bool stable = false;        // 已去彈跳的「按下」狀態
  bool lastRaw = false;
  uint32_t changedAt = 0;
  uint32_t pressedAt = 0;
  bool longFired = false;
};
static Button btnA{PIN_BTN_A, true}, btnB{PIN_BTN_B, true};

static bool readPressed(Button& b) {
  bool level = digitalRead(b.pin);
  return b.activeLow ? !level : level;
}

// 開機時取樣 20 次，多數值視為「沒按」的電位
static bool detectActiveLow(uint8_t pin) {
  int highs = 0;
  for (int i = 0; i < 20; i++) { highs += digitalRead(pin); delay(1); }
  return highs >= 10;   // 平時高電位 → 按下是低電位
}

// 回傳事件：0 無、1 短按放開、2 長按到達
static uint8_t updateButton(Button& b, uint32_t longMs) {
  uint32_t now = millis();
  bool raw = readPressed(b);
  if (raw != b.lastRaw) { b.lastRaw = raw; b.changedAt = now; }
  uint8_t ev = 0;
  if (now - b.changedAt > 30 && raw != b.stable) {
    b.stable = raw;
    if (raw) { b.pressedAt = now; b.longFired = false; }
    else if (!b.longFired) ev = 1;
  }
  if (b.stable && !b.longFired && longMs && now - b.pressedAt >= longMs) {
    b.longFired = true; ev = 2;
  }
  return ev;
}

// ---------------- 可變電阻 ----------------
static float potSmooth = -1;
static int modeEntryRaw = 0;
static bool modeArmed = false;
static uint32_t modeEnteredAt = 0;

int potRead() {
  int raw = 0;
  for (int i = 0; i < 8; i++) raw += analogRead(PIN_POT);
  raw /= 8;
#if POT_REVERSED
  raw = 4095 - raw;
#endif
  potSmooth = (potSmooth < 0) ? raw : potSmooth * 0.7f + raw * 0.3f;
  return (int)potSmooth;
}

static const int ZONE_W = 4096 / SCENE_COUNT;   // 每格約 455

int potZoneFromRaw(int raw) {
  int z = raw / ZONE_W;
  return constrain(z, 0, SCENE_COUNT - 1);
}

static void modeUpdate() {
  int raw = potRead();
  if (!modeArmed) {
    // 進選單後要轉超過一格的距離才開始換，避免一進來就跳走
    if (abs(raw - modeEntryRaw) > ZONE_W) {
      modeArmed = true;
      st.modeSel = potZoneFromRaw(raw);
    }
    return;
  }
  // 格與格交界加緩衝：要超出目前這格 POT_HYST 才換
  int lo = st.modeSel * ZONE_W - POT_HYST;
  int hi = (st.modeSel + 1) * ZONE_W + POT_HYST;
  if (raw < lo || raw > hi) st.modeSel = potZoneFromRaw(raw);
}

// ---------------- 燈號與蜂鳴器 ----------------
static Level curLevel = LV_NONE;
static uint32_t flashUntil = 0;
static uint32_t flashColor = 0;

static uint8_t beepsLeft = 0;
static bool beepOn = false;
static uint32_t beepNext = 0;
static uint16_t beepOnMs = 120, beepOffMs = 120;

static void buzzer(bool on) {
#if BUZZER_PASSIVE
  if (on) tone(PIN_BUZZER, BUZZER_FREQ); else noTone(PIN_BUZZER);
#else
  digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
#endif
}

void buzzerPattern(uint8_t beeps, uint16_t onMs, uint16_t offMs) {
  beepsLeft = beeps; beepOnMs = onMs; beepOffMs = offMs;
  beepOn = false; beepNext = millis();
}

void rgbFlash(uint8_t r, uint8_t g, uint8_t b, uint16_t ms) {
  flashColor = rgb.Color(r, g, b);
  flashUntil = millis() + ms;
}

void ioSetLevel(Level lv) { curLevel = lv; }

static void showLights() {
  uint32_t c;
  bool g = false, y = false, r = false;
  if (flashUntil && (int32_t)(millis() - flashUntil) < 0) {
    c = flashColor;
  } else {
    flashUntil = 0;
    switch (curLevel) {
      case LV_OK:    c = rgb.Color(0, 255, 0);   g = true; break;
      case LV_WARN:  c = rgb.Color(255, 150, 0); y = true; break;
      case LV_ALERT: c = rgb.Color(255, 0, 0);   r = true; break;
      default:       c = rgb.Color(0, 0, 40);    break;   // 還沒讀到資料：暗藍
    }
  }
  static uint32_t lastC = 1;
  if (c != lastC) {
    for (int i = 0; i < RGB_COUNT; i++) rgb.setPixelColor(i, c);
    rgb.show();
    lastC = c;
  }
#if USE_MONO_LEDS
  digitalWrite(PIN_LED_G, g);
  digitalWrite(PIN_LED_Y, y);
  digitalWrite(PIN_LED_R, r);
#endif
}

static void beepLoop() {
  uint32_t now = millis();
  if (!beepsLeft && !beepOn) return;
  if ((int32_t)(now - beepNext) < 0) return;
  if (beepOn) {
    buzzer(false); beepOn = false; beepNext = now + beepOffMs;
  } else if (beepsLeft) {
    buzzer(true); beepOn = true; beepsLeft--; beepNext = now + beepOnMs;
  }
}

// ---------------- 初始化與主迴圈 ----------------
void ioBegin() {
  pinMode(PIN_RELAY, OUTPUT); digitalWrite(PIN_RELAY, LOW);
#if BUZZER_PASSIVE
  pinMode(PIN_BUZZER, OUTPUT); noTone(PIN_BUZZER);
#else
  pinMode(PIN_BUZZER, OUTPUT); digitalWrite(PIN_BUZZER, LOW);
#endif
#if USE_MONO_LEDS
  // GPIO12 是開機設定腳：到這裡已經開機完成，才設成輸出
  pinMode(PIN_LED_G, OUTPUT); pinMode(PIN_LED_Y, OUTPUT); pinMode(PIN_LED_R, OUTPUT);
#endif
  pinMode(PIN_BTN_A, INPUT_PULLUP);
  pinMode(PIN_BTN_B, INPUT);          // GPIO36 沒有內建上拉
  pinMode(PIN_POT, INPUT);
  analogReadResolution(12);
  delay(5);
#if BTN_AUTO_DETECT
  btnA.activeLow = detectActiveLow(PIN_BTN_A);
  btnB.activeLow = detectActiveLow(PIN_BTN_B);
#else
  btnA.activeLow = BTN_A_ACTIVE_LOW;
  btnB.activeLow = BTN_B_ACTIVE_LOW;
#endif
  Serial.printf("[io] 按鍵 A %s、按鍵 B %s\n",
                btnA.activeLow ? "按下=低電位" : "按下=高電位",
                btnB.activeLow ? "按下=低電位" : "按下=高電位");
  btnA.lastRaw = btnA.stable = readPressed(btnA);
  btnB.lastRaw = btnB.stable = readPressed(btnB);
  rgb.begin();
  rgb.setBrightness(RGB_LEVEL);
  rgb.clear(); rgb.show();
}

void ioLoop() {
  uint32_t now = millis();

  // 按鍵 A：短按 = 進模式畫面／確定；長按 5 秒 = 開設定熱點
  uint8_t ea = updateButton(btnA, SETUP_LONGPRESS_MS);
  if (ea == 2) {
    buzzerPattern(2, 60, 60);
    if (st.screen == SCR_MODE) st.screen = SCR_MAIN;
    netStartAP();
  } else if (ea == 1) {
    if (st.screen == SCR_MODE) {
      applySceneChange(st.modeSel);         // 確定
      st.screen = st.apActive && !st.staConnected ? SCR_AP : SCR_MAIN;
      buzzerPattern(1, 60);
    } else {
      st.screen = SCR_MODE;                 // 進入模式畫面
      st.modeSel = cfg.scene;
      modeEntryRaw = potRead();
      modeArmed = false;
      modeEnteredAt = now;
      buzzerPattern(1, 30);
    }
  }

  if (st.screen == SCR_MODE) {
    modeUpdate();
    if (now - modeEnteredAt > MODE_TIMEOUT_MS) st.screen = SCR_MAIN; // 逾時取消
  }

  // 按鍵 B：暫停警報 1 小時（再按一次重新計時 1 小時）
  if (updateButton(btnB, 0) == 1) {
    st.pausedUntil = now + PAUSE_MS;
    if (st.pausedUntil == 0) st.pausedUntil = 1;
    beepsLeft = 0; beepOn = false; buzzer(false);
    rgbFlash(0, 0, 255, 600);               // 閃藍燈表示已暫停
    Serial.println("[io] 暫停警報 1 小時");
  }

  beepLoop();
  showLights();
}
