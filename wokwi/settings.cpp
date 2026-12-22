// settings.cpp — 用 Preferences 把設定存進 NVS
#include "app.h"
#include <Preferences.h>
#include <esp_random.h>

Settings cfg;
static Preferences prefs;

static String key(const char* p, uint8_t i) { return String(p) + i; }

void settingsLoad() {
  prefs.begin("moldcfg", true);
  cfg.ssid        = prefs.getString("ssid", "");
  cfg.pass        = prefs.getString("pass", "");
  cfg.cwaKey      = prefs.getString("cwa", "");
  cfg.county      = prefs.getString("county", "");
  cfg.town        = prefs.getString("town", "");
  cfg.ntfyServer  = prefs.getString("nsrv", DEFAULT_NTFY_SERVER);
  cfg.topicNotify = prefs.getString("tn", "");
  cfg.topicCmd    = prefs.getString("tc", "");
  cfg.scene       = prefs.getUChar("scene", 0);
  cfg.dewWarn     = prefs.getBool("dew", false);
  cfg.apPass      = prefs.getString("appass", "");
  if (cfg.scene >= SCENE_COUNT) cfg.scene = 0;
  for (uint8_t i = 0; i < SCENE_COUNT; i++) {
    // 沒存過就用 scenes.h 的預設值
    cfg.hLo[i] = prefs.getFloat(key("hl", i).c_str(), SCENES[i].hLo);
    cfg.hHi[i] = prefs.getFloat(key("hh", i).c_str(), SCENES[i].hHi);
    cfg.tLo[i] = prefs.getFloat(key("tl", i).c_str(), SCENES[i].tLo);
    cfg.tHi[i] = prefs.getFloat(key("th", i).c_str(), SCENES[i].tHi);
  }
  prefs.end();

  if (cfg.ntfyServer.length() == 0) cfg.ntfyServer = DEFAULT_NTFY_SERVER;
  if (cfg.apPass.length() < 8) {
    // 第一次開機：產生 8 位數熱點密碼並存起來（顯示在 OLED 設定畫面）
    char buf[9];
    for (int i = 0; i < 8; i++) buf[i] = '0' + (esp_random() % 10);
    buf[8] = 0;
    cfg.apPass = buf;
    prefs.begin("moldcfg", false);
    prefs.putString("appass", cfg.apPass);
    prefs.end();
  }
}

void settingsSave() {
  prefs.begin("moldcfg", false);
  prefs.putString("ssid", cfg.ssid);
  prefs.putString("pass", cfg.pass);
  prefs.putString("cwa", cfg.cwaKey);
  prefs.putString("county", cfg.county);
  prefs.putString("town", cfg.town);
  prefs.putString("nsrv", cfg.ntfyServer);
  prefs.putString("tn", cfg.topicNotify);
  prefs.putString("tc", cfg.topicCmd);
  prefs.putUChar("scene", cfg.scene);
  prefs.putBool("dew", cfg.dewWarn);
  for (uint8_t i = 0; i < SCENE_COUNT; i++) {
    prefs.putFloat(key("hl", i).c_str(), cfg.hLo[i]);
    prefs.putFloat(key("hh", i).c_str(), cfg.hHi[i]);
    prefs.putFloat(key("tl", i).c_str(), cfg.tLo[i]);
    prefs.putFloat(key("th", i).c_str(), cfg.tHi[i]);
  }
  prefs.end();
}

void settingsSaveScene() {
  prefs.begin("moldcfg", false);
  prefs.putUChar("scene", cfg.scene);
  prefs.end();
}

void settingsResetSceneThresholds(uint8_t i) {
  if (i >= SCENE_COUNT) return;
  cfg.hLo[i] = SCENES[i].hLo; cfg.hHi[i] = SCENES[i].hHi;
  cfg.tLo[i] = SCENES[i].tLo; cfg.tHi[i] = SCENES[i].tHi;
}
