// netsvc.cpp — WiFi 連線、設定熱點、設定網頁、網路對時
#include "app.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <esp_mac.h>
#include <time.h>

extern const char* const COUNTIES[];
extern const int COUNTY_COUNT;

static WebServer server(80);
static DNSServer dns;
static bool apForced = false;
static uint32_t staConnectedAt = 0;
static uint32_t lastStaRetry = 0;
static bool pendingRestart = false;
static uint32_t restartAt = 0;

String apSSID() {
  // 直接讀晶片出廠的 WiFi STA MAC。不能用 WiFi.macAddress()：
  // 熱點模式（WIFI_AP）下 STA 介面沒啟動，3.x 版核心會讀到全 0，
  // OLED 會顯示 MoldAlert-0000，和實際廣播的熱點名稱對不起來。
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char buf[24];
  snprintf(buf, sizeof(buf), "%s%02X%02X", AP_SSID_PREFIX, mac[4], mac[5]);
  return buf;
}

bool timeValid() { return time(nullptr) > 1700000000; }

String deviceIP() {
  if (st.staConnected) return WiFi.localIP().toString();
  if (st.apActive) return WiFi.softAPIP().toString();
  return "0.0.0.0";
}

// ---------------- 小工具 ----------------
static String esc(const String& s) {
  String o; o.reserve(s.length() + 8);
  for (char c : s) {
    switch (c) {
      case '&': o += "&amp;"; break;  case '<': o += "&lt;"; break;
      case '>': o += "&gt;"; break;   case '"': o += "&quot;"; break;
      case '\'': o += "&#39;"; break; default: o += c;
    }
  }
  return o;
}
static String fnum(float v, int d) { return isnan(v) ? String("") : String(v, d); }
static float parseNum(const String& s) {
  String t = s; t.trim();
  if (t.length() == 0) return NAN;
  return t.toFloat();
}
static bool validTopic(const String& t) {
  if (t.length() == 0) return true;              // 空白 = 不使用
  if (t.length() > 64) return false;
  for (char c : t) if (!isalnum((unsigned char)c) && c != '-' && c != '_') return false;
  return true;
}

// ---------------- 設定網頁 ----------------
static const char PAGE_HEAD[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="zh-Hant"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>防霉提醒器設定</title><style>
body{font-family:system-ui,sans-serif;max-width:560px;margin:0 auto;padding:12px;background:#f6f7f8;color:#222}
h1{font-size:1.3em}h2{font-size:1.05em;margin:18px 0 6px}
.card{background:#fff;border-radius:10px;padding:12px 14px;margin:10px 0;box-shadow:0 1px 3px #0002}
label{display:block;margin:8px 0 2px;font-size:.92em}
input,select{width:100%;box-sizing:border-box;padding:8px;font-size:1em;border:1px solid #bbb;border-radius:6px}
.row{display:flex;gap:8px}.row>div{flex:1}
input[type=checkbox]{width:auto}
button{padding:10px 14px;font-size:1em;border:0;border-radius:6px;background:#2b6cb0;color:#fff;margin-top:12px}
button.s{background:#718096;padding:6px 10px;font-size:.85em;margin:4px 0 0}
.hint{font-size:.82em;color:#666}.now{font-size:1.1em}
</style></head><body><h1>防霉提醒器設定</h1>
)HTML";

static const char PAGE_SCRIPT[] PROGMEM = R"HTML(
<script>
function q(i){return document.getElementById(i)}
function fill(){var i=+q('scene').value,s=SC[i];
 q('hlo').value=s.c[0];q('hhi').value=s.c[1];q('tlo').value=s.c[2];q('thi').value=s.c[3];}
function defs(){var i=+q('scene').value,s=SC[i];
 q('hlo').value=s.d[0];q('hhi').value=s.d[1];q('tlo').value=s.d[2];q('thi').value=s.d[3];}
function rnd(id){var a=new Uint8Array(12),c='abcdefghijkmnpqrstuvwxyz23456789',s='mold-';
 crypto.getRandomValues(a);for(var k=0;k<a.length;k++)s+=c[a[k]%c.length];q(id).value=s;}
function scan(){q('scanbtn').textContent='搜尋中…';fetch('/scan').then(r=>r.json()).then(l=>{
 var d=q('ssids');d.innerHTML='';l.forEach(n=>{var o=document.createElement('option');o.value=n;d.appendChild(o)});
 q('scanbtn').textContent='找到 '+l.length+' 個，點上方欄位選擇';}).catch(()=>q('scanbtn').textContent='搜尋失敗');}
q('scene').addEventListener('change',fill);
</script></body></html>)HTML";

static void handleRoot() {
  String h; h.reserve(9000);
  h += FPSTR(PAGE_HEAD);

  // 現況
  h += "<div class='card now'>";
  if (isnan(st.temp)) h += "溫濕度：讀取中";
  else {
    h += "溫度 " + String(st.temp, 1) + "°C　濕度 " + String(st.hum, 0) + "%　露點 " +
         String(dewPoint(st.temp, st.hum), 1) + "°C";
  }
  h += "<div class='hint'>目前場景：" + String(SCENES[cfg.scene].name);
  h += st.staConnected ? "｜WiFi 已連線（" + WiFi.localIP().toString() + "）" : "｜WiFi 未連線";
  if (isPaused()) h += "｜警報暫停中";
  h += "</div></div>";

  h += "<form method='POST' action='/save'>";

  // WiFi
  h += "<div class='card'><h2>WiFi</h2><label>名稱（SSID）</label>"
       "<input name='ssid' list='ssids' value='" + esc(cfg.ssid) + "' autocomplete='off'>"
       "<datalist id='ssids'></datalist>"
       "<button type='button' class='s' id='scanbtn' onclick='scan()'>搜尋附近 WiFi</button>"
       "<label>密碼</label><input name='pass' type='password' placeholder='" +
       String(cfg.pass.length() ? "已設定，留空表示不變" : "") + "'>"
       "<div class='hint'>ESP32 只能連 2.4GHz WiFi。</div></div>";

  // 天氣
  h += "<div class='card'><h2>天氣（氣象署開放資料）</h2><label>授權碼</label>"
       "<input name='cwa' type='password' autocomplete='off' placeholder='" +
       String(cfg.cwaKey.length() ? "已設定，留空表示不變" : "到 opendata.cwa.gov.tw 申請") + "'>";
  if (cfg.cwaKey.length()) h += "<label><input type='checkbox' name='cwaclr'> 清除已存的授權碼</label>";
  h += "<div class='row'><div><label>縣市</label><select name='county'><option value=''>（未設定）</option>";
  for (int i = 0; i < COUNTY_COUNT; i++) {
    h += "<option"; if (cfg.county == COUNTIES[i]) h += " selected";
    h += ">"; h += COUNTIES[i]; h += "</option>";
  }
  h += "</select></div><div><label>鄉鎮市區</label><input name='town' value='" + esc(cfg.town) +
       "' placeholder='例如 壽豐鄉'></div></div>"
       "<div class='hint'>縣市請用「臺」字（例如臺北市）。鄉鎮名稱要和氣象署寫法完全相同。</div></div>";

  // ntfy
  h += "<div class='card'><h2>ntfy 推播</h2><label>伺服器</label>"
       "<input name='nsrv' value='" + esc(cfg.ntfyServer) + "'>"
       "<label>通知主題（手機 App 訂閱這個）</label><input id='tn' name='tn' value='" + esc(cfg.topicNotify) + "'>"
       "<button type='button' class='s' onclick=\"rnd('tn')\">產生隨機名稱</button>"
       "<label>指令主題（裝置聽這個，用來查詢現況）</label><input id='tc' name='tc' value='" + esc(cfg.topicCmd) + "'>"
       "<button type='button' class='s' onclick=\"rnd('tc')\">產生隨機名稱</button>"
       "<div class='hint'>公開伺服器上，知道主題名稱的人都能訂閱或發送，兩個名稱都要用隨機字串，而且不要相同。只能用英文、數字、- 和 _。</div></div>";

  // 場景與門檻
  h += "<div class='card'><h2>場景與門檻</h2><label>場景</label><select id='scene' name='scene'>";
  for (int i = 0; i < SCENE_COUNT; i++) {
    h += "<option value='" + String(i) + "'"; if (i == cfg.scene) h += " selected";
    h += ">"; h += SCENES[i].name; h += "</option>";
  }
  h += "</select><div class='row'><div><label>濕度下限 %</label><input id='hlo' name='hlo' inputmode='decimal'></div>"
       "<div><label>濕度上限 %</label><input id='hhi' name='hhi' inputmode='decimal'></div></div>"
       "<div class='row'><div><label>溫度下限 °C</label><input id='tlo' name='tlo' inputmode='decimal'></div>"
       "<div><label>溫度上限 °C</label><input id='thi' name='thi' inputmode='decimal'></div></div>"
       "<button type='button' class='s' onclick='defs()'>填回這個場景的預設值</button>"
       "<div class='hint'>留空表示不檢查這一項。超標持續 10 分鐘才推播。爬蟲飼養箱沒有預設值，請依物種自行填寫。</div>"
       "<label><input type='checkbox' name='dew'" + String(cfg.dewWarn ? " checked" : "") +
       "> 結露風險也推播（溫度與露點相差 2°C 以內）</label></div>";

  h += "<button type='submit'>儲存</button></form>";

  // 給 JavaScript 的場景資料：c = 目前值、d = 預設值
  h += "<script>var SC=[";
  for (int i = 0; i < SCENE_COUNT; i++) {
    if (i) h += ",";
    h += "{c:['" + fnum(cfg.hLo[i], 0) + "','" + fnum(cfg.hHi[i], 0) + "','" + fnum(cfg.tLo[i], 1) + "','" + fnum(cfg.tHi[i], 1) +
         "'],d:['" + fnum(SCENES[i].hLo, 0) + "','" + fnum(SCENES[i].hHi, 0) + "','" + fnum(SCENES[i].tLo, 1) + "','" + fnum(SCENES[i].tHi, 1) + "']}";
  }
  h += "];</script>";
  h += FPSTR(PAGE_SCRIPT);
  h.replace("</script></body>", "fill();</script></body>");
  server.send(200, "text/html; charset=utf-8", h);
}

static void sendMsgPage(const String& title, const String& body) {
  String h = FPSTR(PAGE_HEAD);
  h += "<div class='card'><h2>" + title + "</h2><p>" + body + "</p><p><a href='/'>回設定頁</a></p></div></body></html>";
  server.send(200, "text/html; charset=utf-8", h);
}

static void handleSave() {
  String err;
  String ssid = server.arg("ssid"); ssid.trim();
  String pass = server.arg("pass");
  String tn = server.arg("tn"); tn.trim();
  String tc = server.arg("tc"); tc.trim();
  String nsrv = server.arg("nsrv"); nsrv.trim();
  while (nsrv.endsWith("/")) nsrv.remove(nsrv.length() - 1);
  if (!validTopic(tn) || !validTopic(tc)) err += "主題名稱只能用英文、數字、- 和 _，最長 64 字。<br>";
  if (tn.length() && tn == tc) err += "通知主題和指令主題不能相同。<br>";
  if (nsrv.length() && !nsrv.startsWith("https://") && !nsrv.startsWith("http://")) err += "伺服器要以 https:// 開頭。<br>";
  int sc = server.arg("scene").toInt();
  if (sc < 0 || sc >= SCENE_COUNT) err += "場景不正確。<br>";
  float hlo = parseNum(server.arg("hlo")), hhi = parseNum(server.arg("hhi"));
  float tlo = parseNum(server.arg("tlo")), thi = parseNum(server.arg("thi"));
  if (!isnan(hlo) && !isnan(hhi) && hlo >= hhi) err += "濕度下限要小於上限。<br>";
  if (!isnan(tlo) && !isnan(thi) && tlo >= thi) err += "溫度下限要小於上限。<br>";
  if (err.length()) { sendMsgPage("沒有儲存", err); return; }

  bool wifiChanged = (ssid != cfg.ssid) || pass.length();
  cfg.ssid = ssid;
  if (pass.length()) cfg.pass = pass;
  if (server.hasArg("cwaclr")) cfg.cwaKey = "";
  String cwa = server.arg("cwa"); cwa.trim();
  if (cwa.length()) cfg.cwaKey = cwa;
  cfg.county = server.arg("county");
  cfg.town = server.arg("town"); cfg.town.trim();
  cfg.ntfyServer = nsrv.length() ? nsrv : String(DEFAULT_NTFY_SERVER);
  bool topicsChanged = (tn != cfg.topicNotify) || (tc != cfg.topicCmd);
  cfg.topicNotify = tn; cfg.topicCmd = tc;
  cfg.hLo[sc] = hlo; cfg.hHi[sc] = hhi; cfg.tLo[sc] = tlo; cfg.tHi[sc] = thi;
  cfg.dewWarn = server.hasArg("dew");
  if (sc != cfg.scene) cfg.scene = sc;
  alertReset();                       // 門檻或場景可能改了，重新計時
  settingsSave();
  apForced = false;

  if (wifiChanged && cfg.ssid.length()) {
    sendMsgPage("已儲存", "裝置會重新開機並連線到「" + esc(cfg.ssid) +
                "」。連上後 OLED 會顯示新的 IP，之後用同一個網址開設定頁。");
    pendingRestart = true; restartAt = millis() + 2000;
    return;
  }
  weatherRequestNow();
  if (topicsChanged) ntfyRestart();
  sendMsgPage("已儲存", "設定已生效。");
}

static void handleScan() {
  int n = WiFi.scanNetworks();
  String j = "[";
  int cnt = 0;
  for (int i = 0; i < n && cnt < 20; i++) {
    String s = WiFi.SSID(i);
    if (!s.length()) continue;
    s.replace("\\", "\\\\"); s.replace("\"", "\\\"");
    if (cnt++) j += ",";
    j += "\"" + s + "\"";
  }
  j += "]";
  WiFi.scanDelete();
  server.send(200, "application/json", j);
}

static void handleStatusJson() {
  String j = "{\"temp\":" + (isnan(st.temp) ? String("null") : String(st.temp, 1)) +
             ",\"hum\":" + (isnan(st.hum) ? String("null") : String(st.hum, 0)) +
             ",\"scene\":" + String(cfg.scene) + ",\"level\":" + String(st.level) + "}";
  server.send(200, "application/json", j);
}

static void handleNotFound() {
  if (st.apActive && !st.staConnected) {     // 熱點模式：把所有網址導到設定頁（captive portal）
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, "text/plain", "");
  } else {
    server.send(404, "text/plain", "not found");
  }
}

// ---------------- WiFi ----------------
void netStartAP() {
  if (!st.apActive) {
    WiFi.mode(cfg.ssid.length() ? WIFI_AP_STA : WIFI_AP);
    WiFi.softAP(apSSID().c_str(), cfg.apPass.c_str());
    delay(100);
    dns.start(53, "*", WiFi.softAPIP());
    st.apActive = true;
    Serial.printf("[wifi] 設定熱點 %s 密碼 %s，網址 http://%s/\n",
                  apSSID().c_str(), cfg.apPass.c_str(), WiFi.softAPIP().toString().c_str());
  }
  apForced = true;
  st.screen = SCR_AP;
}

static void stopAP() {
  if (!st.apActive) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  st.apActive = false;
  if (st.screen == SCR_AP) st.screen = SCR_MAIN;
  Serial.println("[wifi] 關閉設定熱點");
}

static void onConnected() {
  st.staConnected = true;
  staConnectedAt = millis();
  Serial.printf("[wifi] 已連線，IP %s\n", WiFi.localIP().toString().c_str());
  configTzTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2);
  MDNS.end();
  if (MDNS.begin(DEVICE_HOSTNAME)) MDNS.addService("http", "tcp", 80);
  if (st.screen != SCR_MODE) { st.screen = SCR_IP; st.ipShownAt = millis(); }
  weatherRequestNow();
  ntfyRestart();
}

void netBegin() {
  WiFi.persistent(false);
  WiFi.setHostname(DEVICE_HOSTNAME);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/scan", HTTP_GET, handleScan);
  server.on("/api/status", HTTP_GET, handleStatusJson);
  server.onNotFound(handleNotFound);

  if (cfg.ssid.length() == 0) {           // 第一次開機：開熱點
    netStartAP();
    server.begin();
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(200);
  server.begin();
  if (WiFi.status() == WL_CONNECTED) onConnected();
  else {
    Serial.println("[wifi] 15 秒內連不上，開設定熱點，同時繼續重試");
    netStartAP();
    apForced = false;                     // 之後連上就自動關熱點
    lastStaRetry = millis();
  }
}

void netLoop() {
  if (st.apActive) dns.processNextRequest();
  server.handleClient();

  bool conn = WiFi.status() == WL_CONNECTED;
  if (conn && !st.staConnected) onConnected();
  if (!conn && st.staConnected) {
    st.staConnected = false;
    Serial.println("[wifi] 斷線，自動重連中");
  }
  // 熱點開著又連不上時，每 60 秒重試一次（避免一直掃描害手機斷線）
  if (st.apActive && !conn && cfg.ssid.length() && millis() - lastStaRetry > 60000) {
    lastStaRetry = millis();
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  }
  // 連上 60 秒後，若不是手動開的熱點就關掉
  if (st.apActive && conn && !apForced && millis() - staConnectedAt > 60000) stopAP();

  if (pendingRestart && (int32_t)(millis() - restartAt) >= 0) ESP.restart();
}
