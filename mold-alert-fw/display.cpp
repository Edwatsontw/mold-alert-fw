// display.cpp — OLED 畫面（U8g2）
//  主畫面：左半邊溫濕度、右半邊天氣、底部時間與 WiFi
//  模式畫面：右上小字「模式」、中間大字場景名、底部列不變
#include "app.h"
#include <U8g2lib.h>
#include <Wire.h>
#include <time.h>
#include "fonts.h"

#if OLED_USE_SH1106
static U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(OLED_FLIP ? U8G2_R2 : U8G2_R0, U8X8_PIN_NONE);
#else
static U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(OLED_FLIP ? U8G2_R2 : U8G2_R0, U8X8_PIN_NONE);
#endif

String apSSID();
static const char* WX_TEXT[] = {"晴", "多雲", "陰", "雨"};

void displayBegin() {
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  u8g2.begin();
  u8g2.enableUTF8Print();
  u8g2.setFontMode(1);
}

static void centerUTF8(int cx, int y, const char* s) {
  int w = u8g2.getUTF8Width(s);
  u8g2.drawUTF8(cx - w / 2, y, s);
}

// ---------- 天氣圖示（約 30×24，中心 cx, cy） ----------
static void drawSun(int cx, int cy, int r) {
  u8g2.drawCircle(cx, cy, r);
  for (int i = 0; i < 8; i++) {
    float a = i * PI / 4;
    u8g2.drawLine(cx + cos(a) * (r + 3), cy + sin(a) * (r + 3),
                  cx + cos(a) * (r + 6), cy + sin(a) * (r + 6));
  }
}
static void drawCloud(int cx, int cy, bool solid) {
  // 用三個圓加一個方塊拼出雲
  u8g2.setDrawColor(1);
  u8g2.drawDisc(cx - 7, cy + 2, 5);
  u8g2.drawDisc(cx, cy - 2, 7);
  u8g2.drawDisc(cx + 8, cy + 2, 5);
  u8g2.drawBox(cx - 7, cy + 2, 16, 6);
  if (!solid) {          // 空心雲：內縮一圈挖空
    u8g2.setDrawColor(0);
    u8g2.drawDisc(cx - 7, cy + 2, 3);
    u8g2.drawDisc(cx, cy - 2, 5);
    u8g2.drawDisc(cx + 8, cy + 2, 3);
    u8g2.drawBox(cx - 7, cy + 2, 16, 4);
    u8g2.setDrawColor(1);
  }
}
static void drawWeatherIcon(int cx, int cy, uint8_t kind) {
  switch (kind) {
    case 0: drawSun(cx, cy, 5); break;                       // 晴
    case 1:                                                   // 多雲：太陽 + 空心雲
      drawSun(cx - 6, cy - 2, 3);
      u8g2.setDrawColor(0); u8g2.drawBox(cx - 9, cy - 2, 22, 13); u8g2.setDrawColor(1);
      drawCloud(cx + 2, cy + 2, false);
      break;
    case 2: drawCloud(cx, cy, true); break;                   // 陰：實心雲
    default:                                                  // 雨：雲 + 雨絲
      drawCloud(cx, cy - 3, true);
      for (int i = -6; i <= 6; i += 6) u8g2.drawLine(cx + i + 1, cy + 8, cx + i - 1, cy + 12);
      break;
  }
}

// ---------- 底部狀態列（y 54–63） ----------
static void drawStatusBar() {
  u8g2.drawHLine(0, 53, 128);
  u8g2.setFont(u8g2_font_6x10_tf);
  char buf[8] = "--:--";
  if (timeValid()) {
    time_t now = time(nullptr);
    struct tm t; localtime_r(&now, &t);
    snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
  }
  u8g2.drawStr(0, 63, buf);

  if (isPaused()) {                       // 暫停中：兩條直線（像暫停鍵）
    u8g2.drawBox(103, 56, 2, 7);
    u8g2.drawBox(107, 56, 2, 7);
  }
  if (st.staConnected) {                  // WiFi 連線：三格訊號
    u8g2.drawBox(116, 61, 2, 2);
    u8g2.drawBox(120, 59, 2, 4);
    u8g2.drawBox(124, 56, 2, 7);
  } else {                                // 斷線：叉叉
    u8g2.drawLine(117, 56, 124, 63);
    u8g2.drawLine(124, 56, 117, 63);
  }
  if (st.apActive) u8g2.drawStr(80, 63, "AP");
}

// ---------- 主畫面 ----------
static void drawMain() {
  char buf[24];
  // 左半邊（x 0–63）：溫度、濕度
  u8g2.setFont(u8g2_font_logisoso18_tn);
  if (isnan(st.temp)) strcpy(buf, "--"); else snprintf(buf, sizeof(buf), "%.1f", st.temp);
  u8g2.drawStr(0, 23, buf);
  int w = u8g2.getStrWidth(buf);
  u8g2.setFont(u8g2_font_helvB10_tf);
  u8g2.drawUTF8(w + 2, 13, "°C");

  u8g2.setFont(u8g2_font_logisoso18_tn);
  if (isnan(st.hum)) strcpy(buf, "--"); else snprintf(buf, sizeof(buf), "%.0f", st.hum);
  u8g2.drawStr(0, 49, buf);
  w = u8g2.getStrWidth(buf);
  u8g2.setFont(u8g2_font_helvB10_tf);
  u8g2.drawStr(w + 2, 49, "%");

  // 右半邊（x 64–127）：天氣圖示、天氣文字、降雨機率
  u8g2.setFont(font_cjk12);
  if (st.wx.valid) {
    drawWeatherIcon(96, 12, st.wx.kind);
    centerUTF8(96, 37, WX_TEXT[st.wx.kind]);
    if (st.wx.pop >= 0) snprintf(buf, sizeof(buf), "降雨%d%%", st.wx.pop);
    else strcpy(buf, "降雨--");
    centerUTF8(96, 50, buf);
  } else {
    u8g2.setFont(u8g2_font_helvB10_tf);
    centerUTF8(96, 30, "--");
  }
  drawStatusBar();
}

// ---------- 模式畫面 ----------
static void drawMode() {
  u8g2.setFont(font_cjk12);
  u8g2.drawUTF8(128 - u8g2.getUTF8Width("模式"), 11, "模式");
  const char* name = SCENES[st.modeSel].shortName;
  u8g2.setFont(font_cjk16);
  if (u8g2.getUTF8Width(name) > 126) u8g2.setFont(font_cjk12);
  centerUTF8(64, 36, name);
  char buf[8];
  snprintf(buf, sizeof(buf), "%d/%d", st.modeSel + 1, SCENE_COUNT);
  u8g2.setFont(u8g2_font_5x7_tf);
  centerUTF8(64, 50, buf);
  drawStatusBar();
}

// ---------- 設定熱點畫面 ----------
static void drawAP() {
  u8g2.setFont(font_cjk12);
  u8g2.drawUTF8(0, 11, "設定模式");
  u8g2.drawUTF8(0, 24, (String("熱點 ") + apSSID()).c_str());
  u8g2.drawUTF8(0, 37, (String("密碼 ") + cfg.apPass).c_str());
  u8g2.drawUTF8(0, 50, "網址 192.168.4.1");
  drawStatusBar();
}

// ---------- 開機與 IP 畫面 ----------
static void drawBoot() {
  u8g2.setFont(font_cjk16);
  centerUTF8(64, 28, "防霉提醒器");
  u8g2.setFont(font_cjk12);
  centerUTF8(64, 48, "啟動中");
}
static void drawIP() {
  u8g2.setFont(font_cjk12);
  u8g2.drawUTF8(0, 12, "已連上 WiFi");
  u8g2.drawUTF8(0, 28, "設定網頁：");
  u8g2.setFont(u8g2_font_helvB10_tf);
  u8g2.drawStr(0, 46, deviceIP().c_str());
  drawStatusBar();
}

void displayDraw() {
  u8g2.clearBuffer();
  switch (st.screen) {
    case SCR_BOOT: drawBoot(); break;
    case SCR_MODE: drawMode(); break;
    case SCR_AP:   drawAP();   break;
    case SCR_IP:   drawIP();   break;
    default:       drawMain(); break;
  }
  u8g2.sendBuffer();
}
