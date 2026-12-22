// ntfy.cpp — ntfy 推播（發到通知主題）與指令訂閱（聽指令主題的 JSON 串流）
//  指令只做讀取：收到「狀態」就把溫度、濕度、露點發回通知主題。
#include "app.h"
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <ArduinoJson.h>
#include <WiFi.h>

// ---------- 伺服器網址拆解 ----------
struct ServerInfo { bool tls; String host; uint16_t port; };
static ServerInfo parseServer() {
  ServerInfo s{true, "", 443};
  String u = cfg.ntfyServer;
  if (u.startsWith("http://")) { s.tls = false; s.port = 80; u = u.substring(7); }
  else if (u.startsWith("https://")) u = u.substring(8);
  int slash = u.indexOf('/'); if (slash >= 0) u = u.substring(0, slash);
  int colon = u.indexOf(':');
  if (colon >= 0) { s.port = u.substring(colon + 1).toInt(); u = u.substring(0, colon); }
  s.host = u;
  return s;
}

static void secureSetup(NetworkClientSecure& c) {
#if ESP_ARDUINO_VERSION_MAJOR >= 4
  c.useBuiltinCACertBundle();
#else
  c.setInsecure();
#endif
}

// ---------- 發送 ----------
bool ntfyPublish(const String& title, const String& msg, int priority, const char* tag) {
  if (!st.staConnected || cfg.topicNotify.length() == 0) return false;
  JsonDocument d;
  d["topic"] = cfg.topicNotify;
  d["title"] = title;
  d["message"] = msg;
  d["priority"] = priority;
  if (tag && tag[0]) d["tags"][0] = tag;
  if (cfg.topicCmd.length()) {          // 「查詢現況」按鈕：按下會對指令主題送出「狀態」
    JsonObject a = d["actions"][0].to<JsonObject>();
    a["action"] = "http";
    a["label"] = "查詢現況";
    a["url"] = cfg.ntfyServer + "/" + cfg.topicCmd;
    a["method"] = "POST";
    a["body"] = "狀態";
  }
  String body; serializeJson(d, body);

  ServerInfo si = parseServer();
  HTTPClient http;
  NetworkClientSecure sc; NetworkClient pc;
  bool ok;
  String url = cfg.ntfyServer + "/";      // JSON 發送要打伺服器根網址
  if (si.tls) { secureSetup(sc); ok = http.begin(sc, url); }
  else ok = http.begin(pc, url);
  if (!ok) return false;
  http.setTimeout(10000);
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(body);
  http.end();
  Serial.printf("[ntfy] 發送「%s」→ HTTP %d\n", title.c_str(), code);
  return code == 200;
}

String statusText() {
  String s;
  if (isnan(st.temp)) s += "溫濕度還沒讀到資料\n";
  else {
    s += "溫度 " + String(st.temp, 1) + "°C、濕度 " + String(st.hum, 0) + "%\n";
    s += "露點 " + String(dewPoint(st.temp, st.hum), 1) + "°C\n";
  }
  s += "場景：" + String(SCENES[cfg.scene].name) + "\n";
  if (st.level == LV_ALERT || st.level == LV_WARN) {
    uint32_t mins = (millis() - st.outSince) / 60000;
    s += "狀態：" + condMessage(st.cond) + "（已 " + String(mins) + " 分鐘）\n";
  } else if (st.level == LV_OK) s += "狀態：正常\n";
  if (isPaused()) s += "警報暫停中，剩 " + String((st.pausedUntil - millis()) / 60000 + 1) + " 分鐘\n";
  if (st.wx.valid) {
    s += "天氣：" + st.wx.raw;
    if (st.wx.pop >= 0) s += "，降雨機率 " + String(st.wx.pop) + "%";
    s += "\n";
  }
  s += "設定網頁：http://" + WiFi.localIP().toString();
  return s;
}

// ---------- 訂閱指令主題（HTTP 長連線 JSON 串流） ----------
static NetworkClientSecure subTls;
static NetworkClient subPlain;
static Client* sub = nullptr;
static bool inBody = false, statusOk = false, firstLine = true;
static String line;
static uint32_t lastData = 0, nextConnect = 0, backoff = 5000;
static uint32_t lastReply = 0;

static void subClose() {
  if (sub) sub->stop();
  sub = nullptr;
}

void ntfyRestart() { subClose(); nextConnect = millis() + 1000; backoff = 5000; }

static void handleCommand(String m) {
  m.trim();
  String low = m; low.toLowerCase();
  uint32_t now = millis();
  if (now - lastReply < 5000) return;      // 5 秒內只回一次，避免被洗版
  lastReply = now;
  if (low.indexOf("狀態") >= 0 || low.indexOf("現況") >= 0 || low.indexOf("查詢") >= 0 ||
      low.indexOf("status") >= 0) {
    ntfyPublish(String("現況｜") + SCENES[cfg.scene].name, statusText(), 3, "bar_chart");
  } else {
    ntfyPublish("防霉提醒器", "看不懂這個指令。目前可用：狀態", 2, "");
  }
}

static void handleLine(const String& l) {
  if (!inBody) {
    if (firstLine) { statusOk = l.indexOf(" 200") > 0; firstLine = false; }
    else if (l.length() == 0) {
      inBody = true;
      if (!statusOk) { Serial.println("[ntfy] 訂閱失敗"); subClose(); }
      else { Serial.println("[ntfy] 已訂閱指令主題"); backoff = 5000; }
    }
    return;
  }
  if (l.length() == 0) return;
  JsonDocument d;
  if (deserializeJson(d, l)) return;
  const char* ev = d["event"] | "";
  if (strcmp(ev, "message") == 0) {
    String m = d["message"] | "";
    Serial.printf("[ntfy] 收到指令：%s\n", m.c_str());
    handleCommand(m);
  }
}

void ntfyLoop() {
  uint32_t now = millis();
  if (!st.staConnected || cfg.topicCmd.length() == 0) { if (sub) subClose(); return; }

  if (!sub) {
    if ((int32_t)(now - nextConnect) < 0) return;
    ServerInfo si = parseServer();
    bool ok;
    if (si.tls) { secureSetup(subTls); subTls.setHandshakeTimeout(10); ok = subTls.connect(si.host.c_str(), si.port); sub = &subTls; }
    else { ok = subPlain.connect(si.host.c_str(), si.port); sub = &subPlain; }
    if (!ok) {
      Serial.println("[ntfy] 連不上伺服器，稍後重試");
      sub = nullptr;
      nextConnect = now + backoff;
      backoff = min<uint32_t>(backoff * 2, 300000);
      return;
    }
    // 用 HTTP/1.0 請求，伺服器就不會用 chunked 編碼，一行就是一則 JSON
    sub->print(String("GET /") + cfg.topicCmd + "/json HTTP/1.0\r\nHost: " + si.host +
               "\r\nUser-Agent: mold-alert\r\nConnection: close\r\n\r\n");
    inBody = false; statusOk = false; firstLine = true; line = "";
    lastData = now;
    nextConnect = now + backoff;
    return;
  }

  int budget = 512;                      // 每圈最多處理 512 位元組，不卡住其他工作
  while (sub && sub->available() && budget-- > 0) {
    char c = sub->read();
    lastData = now;
    if (c == '\n') { line.trim(); handleLine(line); line = ""; }
    else if (line.length() < 2048) line += c;
  }
  // 伺服器約每 45 秒送一次 keepalive；超過 2 分鐘沒資料或連線斷了就重連
  if (sub && (!sub->connected() || now - lastData > 120000)) {
    Serial.println("[ntfy] 訂閱連線中斷，重連");
    subClose();
    nextConnect = now + backoff;
    backoff = min<uint32_t>(backoff * 2, 300000);
  }
}
