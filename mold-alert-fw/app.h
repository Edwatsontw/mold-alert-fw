// =====================================================================
//  app.h — 共用資料結構與各模組函式宣告
// =====================================================================
#pragma once
#include <Arduino.h>
#include "config.h"
#include "scenes.h"

// ---------- 設定（存在 NVS，斷電不遺失） ----------
struct Settings {
  String ssid, pass;          // WiFi
  String cwaKey;              // 氣象署授權碼
  String county, town;        // 縣市、鄉鎮市區（例如 花蓮縣、壽豐鄉）
  String ntfyServer;          // 預設 https://ntfy.sh
  String topicNotify;         // 通知主題（裝置發、手機收）
  String topicCmd;            // 指令主題（手機發、裝置收）
  uint8_t scene = 0;          // 目前場景 0–8
  float hLo[SCENE_COUNT], hHi[SCENE_COUNT], tLo[SCENE_COUNT], tHi[SCENE_COUNT];
  bool dewWarn = false;       // 結露風險推播（規劃書第 8 節尚未決定，預設關閉）
  String apPass;              // 設定熱點密碼（第一次開機自動產生）
};
extern Settings cfg;

// ---------- 執行中的狀態 ----------
enum Level : uint8_t { LV_NONE, LV_OK, LV_WARN, LV_ALERT };
enum Screen : uint8_t { SCR_BOOT, SCR_MAIN, SCR_MODE, SCR_AP, SCR_IP };

struct Weather {
  bool valid = false;
  uint8_t kind = 0;           // 0 晴 1 多雲 2 陰 3 雨
  int pop = -1;               // 降雨機率 %，-1 = 沒資料
  String raw;                 // 氣象署原始天氣現象文字（查詢回覆用）
  uint32_t fetchedAt = 0;
};

struct State {
  float temp = NAN, hum = NAN; // 最新讀值
  uint32_t lastReadOk = 0;
  Level level = LV_NONE;
  int cond = -1;              // 目前超標的條件：0 濕度低 1 濕度高 2 溫度低 3 溫度高 4 結露
  uint32_t outSince = 0;      // 開始超標的時間
  bool notified = false;      // 這一輪超標是否已推播
  uint32_t pausedUntil = 0;   // 暫停警報到何時（0 = 沒暫停）
  Weather wx;
  Screen screen = SCR_BOOT;
  uint8_t modeSel = 0;        // 模式畫面目前選到的場景
  bool apActive = false;
  bool staConnected = false;
  uint32_t ipShownAt = 0;
};
extern State st;

// ---------- settings.cpp ----------
void settingsLoad();
void settingsSave();
void settingsSaveScene();
void settingsResetSceneThresholds(uint8_t i);

// ---------- io.cpp ----------
void ioBegin();
void ioLoop();                // 按鍵、旋鈕、燈號、蜂鳴器
void ioSetLevel(Level lv);
void buzzerPattern(uint8_t beeps, uint16_t onMs = 120, uint16_t offMs = 120);
void rgbFlash(uint8_t r, uint8_t g, uint8_t b, uint16_t ms);
int  potZoneFromRaw(int raw);
int  potRead();

// ---------- display.cpp ----------
void displayBegin();
void displayDraw();

// ---------- netsvc.cpp ----------
void netBegin();
void netLoop();
void netStartAP();
bool timeValid();
String deviceIP();

// ---------- weather.cpp ----------
void weatherLoop();
void weatherRequestNow();

// ---------- ntfy.cpp ----------
void ntfyLoop();
void ntfyRestart();
bool ntfyPublish(const String& title, const String& msg, int priority, const char* tag);
String statusText();

// ---------- 主程式 ----------
float dewPoint(float t, float rh);
void  alertReset();
void  applySceneChange(uint8_t newScene);
bool  isPaused();
String condMessage(int cond);
