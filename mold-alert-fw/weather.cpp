// weather.cpp — 每小時向氣象署開放資料抓鄉鎮預報（天氣現象、3小時降雨機率）
//  資料集：F-D0047 系列「鄉鎮天氣預報－未來 3 天」，每個縣市一個編號，
//  依下面 COUNTIES 的順序從 F-D0047-001 起每 4 號遞增（宜蘭縣 001、桃園市 005 …）。
#include "app.h"
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <ArduinoJson.h>
#include <time.h>

extern const char* const COUNTIES[];
extern const int COUNTY_COUNT;
const char* const COUNTIES[] = {
  "宜蘭縣", "桃園市", "新竹縣", "苗栗縣", "彰化縣", "南投縣", "雲林縣", "嘉義縣",
  "屏東縣", "臺東縣", "花蓮縣", "澎湖縣", "基隆市", "新竹市", "嘉義市", "臺北市",
  "高雄市", "新北市", "臺中市", "臺南市", "連江縣", "金門縣"};
const int COUNTY_COUNT = sizeof(COUNTIES) / sizeof(COUNTIES[0]);

static uint32_t nextFetch = 0;
static bool fetchSoon = true;

void weatherRequestNow() { fetchSoon = true; }

static String datasetFor(const String& county) {
  for (int i = 0; i < COUNTY_COUNT; i++) {
    if (county == COUNTIES[i]) {
      char buf[16];
      snprintf(buf, sizeof(buf), "F-D0047-%03d", 1 + 4 * i);
      return buf;
    }
  }
  return "";
}

static String urlEncode(const String& s) {
  String o;
  const char* hex = "0123456789ABCDEF";
  for (unsigned char c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
  }
  return o;
}

// 天氣文字 → 四種圖示：0 晴 1 多雲 2 陰 3 雨（雷雨歸入雨）
static uint8_t classify(const String& w) {
  if (w.indexOf("雨") >= 0 || w.indexOf("雷") >= 0) return 3;
  if (w.indexOf("陰") >= 0) return 2;
  if (w.indexOf("雲") >= 0) return 1;
  if (w.indexOf("晴") >= 0) return 0;
  return 2;   // 其他（例如有霧）用陰天圖示
}

static String nowStamp() {
  if (!timeValid()) return "";
  time_t now = time(nullptr);
  struct tm t; localtime_r(&now, &t);
  char buf[24];
  strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &t);
  return buf;
}

// 從某個天氣要素的 Time 陣列中，挑出「現在還沒結束」的第一個時段
static JsonObject pickSlot(JsonArray times, const String& now) {
  for (JsonObject slot : times) {
    const char* end = slot["EndTime"] | "";
    if (now.length() == 0 || strncmp(end, now.c_str(), 19) > 0) return slot;
  }
  return JsonObject();
}

static bool fetchWeather() {
  String ds = datasetFor(cfg.county);
  if (ds.length() == 0) { Serial.println("[wx] 縣市沒有設定或名稱不符"); return false; }

  String url = String(CWA_API_BASE) + ds + "?locationName=" + urlEncode(cfg.town) +
               "&ElementName=" + urlEncode("天氣現象,3小時降雨機率");

  NetworkClientSecure client;
#if ESP_ARDUINO_VERSION_MAJOR >= 4
  client.useBuiltinCACertBundle();
#else
  client.setInsecure();   // 舊版核心沒有內建憑證庫：只加密、不驗證伺服器身分
#endif
  HTTPClient http;
  http.useHTTP10(true);   // 避免 chunked 編碼，才能邊收邊解析
  http.setTimeout(15000);
  if (!http.begin(client, url)) return false;
  http.addHeader("Authorization", cfg.cwaKey);   // 授權碼放標頭，不出現在網址
  int code = http.GET();
  if (code != 200) {
    Serial.printf("[wx] HTTP %d\n", code);
    http.end();
    return false;
  }

  // 只留需要的欄位，回傳的 JSON 再大，ESP32 也只存這些
  JsonDocument filter;
  JsonObject loc = filter["records"]["Locations"][0]["Location"][0].to<JsonObject>();
  loc["LocationName"] = true;
  JsonObject el = loc["WeatherElement"][0].to<JsonObject>();
  el["ElementName"] = true;
  JsonObject tm = el["Time"][0].to<JsonObject>();
  tm["StartTime"] = true;
  tm["EndTime"] = true;
  tm["ElementValue"][0]["Weather"] = true;
  tm["ElementValue"][0]["ProbabilityOfPrecipitation"] = true;

  JsonDocument doc;
  DeserializationError e = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
  http.end();
  if (e) { Serial.printf("[wx] JSON 錯誤：%s\n", e.c_str()); return false; }

  JsonArray locs = doc["records"]["Locations"][0]["Location"];
  JsonObject target;
  for (JsonObject l : locs) {
    if (cfg.town == (l["LocationName"] | "")) { target = l; break; }
  }
  if (target.isNull()) {
    Serial.printf("[wx] 找不到鄉鎮「%s」，請確認寫法\n", cfg.town.c_str());
    return false;
  }

  String now = nowStamp();
  String weather; int pop = -1; bool gotWx = false;
  for (JsonObject w : target["WeatherElement"].as<JsonArray>()) {
    String name = w["ElementName"] | "";
    JsonObject slot = pickSlot(w["Time"], now);
    if (slot.isNull()) continue;
    if (name == "天氣現象") {
      weather = slot["ElementValue"][0]["Weather"] | "";
      gotWx = weather.length() > 0;
    } else if (name == "3小時降雨機率") {
      const char* p = slot["ElementValue"][0]["ProbabilityOfPrecipitation"] | "-";
      if (isdigit((unsigned char)p[0])) pop = atoi(p);   // 可能是 "-"（沒有資料）
    }
  }
  if (!gotWx) { Serial.println("[wx] 回傳裡沒有天氣現象"); return false; }

  st.wx.raw = weather;
  st.wx.kind = classify(weather);
  st.wx.pop = pop;
  st.wx.valid = true;
  st.wx.fetchedAt = millis();
  Serial.printf("[wx] %s 降雨 %d%%\n", weather.c_str(), pop);
  return true;
}

void weatherLoop() {
  // 斷網時右半邊顯示「--」
  if (!st.staConnected) { st.wx.valid = false; fetchSoon = true; return; }
  if (cfg.cwaKey.length() == 0 || cfg.county.length() == 0 || cfg.town.length() == 0) {
    st.wx.valid = false; return;
  }
  uint32_t now = millis();
  if (!fetchSoon && (int32_t)(now - nextFetch) < 0) return;
  // 剛連上網時先等 NTP 對時（最多 10 秒），才知道該取哪個時段
  if (fetchSoon && !timeValid() && now - st.ipShownAt < 10000) return;
  fetchSoon = false;
  bool ok = fetchWeather();
  nextFetch = now + (ok ? WEATHER_INTERVAL_MS : WEATHER_RETRY_MS);
  // 太久沒更新成功（3 小時）就不顯示舊資料
  if (!ok && st.wx.valid && now - st.wx.fetchedAt > 3 * WEATHER_INTERVAL_MS) st.wx.valid = false;
}
