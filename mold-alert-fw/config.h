// =====================================================================
//  config.h — 腳位與可調參數（所有腳位都集中在這裡，改這一個檔就好）
//
//  板子：Circus Pi EZ Start Kit+（ESP-32S 模組）
//  腳位依規劃書第 3 節（規劃書註明來自板子背面對照表）。
//  板子正面印的是「IO 編號」（例如 OLED 印 SCL(IO17)），和 ESP32 的 GPIO
//  編號不同，這裡填的一律是 GPIO 編號。
// =====================================================================
#pragma once

// ---------- 腳位（GPIO 編號） ----------
#define PIN_DHT        15   // 溫濕度 DHT11      （正面印 IO7）
#define PIN_OLED_SDA   21   // OLED I2C SDA      （正面印 IO18）
#define PIN_OLED_SCL   22   // OLED I2C SCL      （正面印 IO17）
#define PIN_RGB        26   // RGB 燈串資料腳     （正面印 RGB(IO16)）
#define PIN_BUZZER     14   // 蜂鳴器             （正面印 IO0）
#define PIN_BTN_A       5   // 按鍵 A：模式選單／確定（正面印 IO11）
#define PIN_BTN_B      36   // 按鍵 B：暫停警報 1 小時（正面印 IO15）
                            // 注意：GPIO36 只能輸入、沒有內建上拉，靠板子上的電阻
#define PIN_POT        34   // 可變電阻（ADC1）   （正面印 IO2）
#define PIN_LIGHT      39   // 光敏電阻（第一版不用）（正面印 IO1）
#define PIN_IR         33   // 紅外線接收（不用）
#define PIN_RELAY      25   // 繼電器（第一版不用，開機時固定輸出 LOW）（IO13）
#define PIN_LED_G      13   // 單色綠燈（IO6）
#define PIN_LED_Y      12   // 單色黃燈（IO5）※GPIO12 是開機設定腳，只在開機後才驅動
#define PIN_LED_R      16   // 單色紅燈（IO4）

// ---------- 硬體型式 ----------
// RGB：照片上是三顆共用一支資料腳的 5050 燈珠，判斷為 WS2812 類可定址燈串。
#define RGB_COUNT        3
#define RGB_LEVEL  40      // 0–255，太亮可調低
#define RGB_ORDER       (NEO_GRB + NEO_KHZ800)

// 單色 LED 是否跟著 RGB 一起亮（綠／黃／紅）
#define USE_MONO_LEDS    1

// OLED：規劃書先以 128×64 規劃。0.96 吋多為 SSD1306；若畫面錯位或雜訊，
// 改成 1 試試 SH1106（常見於 1.3 吋）。
#define OLED_USE_SH1106  0
// 畫面方向：0 = 正常，1 = 旋轉 180 度
#define OLED_FLIP        0

// 蜂鳴器：1 = 無源蜂鳴器（用 PWM 發聲），0 = 有源蜂鳴器（給高電位就響）
// 不確定時保持 1，有源蜂鳴器用 PWM 也會響，只是音色不同。
#define BUZZER_PASSIVE   1
#define BUZZER_FREQ   2700

// 按鍵：開機時自動偵測「沒按」是高電位還是低電位（開機時請不要按著按鍵）。
// 按鍵 A 另外開內建上拉；按鍵 B（GPIO36）沒有內建上拉。
#define BTN_AUTO_DETECT  1
// 若關掉自動偵測，用這兩個值：1 = 按下是低電位，0 = 按下是高電位
#define BTN_A_ACTIVE_LOW 1
#define BTN_B_ACTIVE_LOW 1

// 可變電阻方向：轉的方向和選單順序相反時改成 1
#define POT_REVERSED     0

// ---------- 時間與門檻參數 ----------
#define SENSOR_INTERVAL_MS     10000UL          // 每 10 秒讀一次溫濕度
#define ALERT_HOLD_MS          (10UL*60*1000)   // 超標持續 10 分鐘才推播
#define PAUSE_MS               (60UL*60*1000)   // 按鍵 B 暫停 1 小時
#define WEATHER_INTERVAL_MS    (60UL*60*1000)   // 天氣每小時更新
#define WEATHER_RETRY_MS       (5UL*60*1000)    // 抓天氣失敗 5 分鐘後重試
#define MODE_TIMEOUT_MS        30000UL          // 模式畫面 30 秒沒按確定就取消
#define SETUP_LONGPRESS_MS     5000UL           // 長按 A 5 秒：開設定熱點
#define HUM_HYST               2.0f             // 回到正常需再往內 2%RH，避免來回跳
#define TEMP_HYST              0.5f             // 溫度回正常的緩衝 0.5°C
#define DEW_MARGIN_C           2.0f             // 結露風險：溫度與露點差 ≤ 2°C
#define POT_HYST               80               // 旋鈕格與格交界的緩衝（ADC 讀值）

// ---------- 網路 ----------
#define DEVICE_HOSTNAME   "mold-alert"          // 區網可用 http://mold-alert.local
#define AP_SSID_PREFIX    "MoldAlert-"
#define NTP_SERVER_1      "time.stdtime.gov.tw"
#define NTP_SERVER_2      "pool.ntp.org"
#define TZ_INFO           "CST-8"               // UTC+8
#define DEFAULT_NTFY_SERVER "https://ntfy.sh"
#define CWA_API_BASE      "https://opendata.cwa.gov.tw/api/v1/rest/datastore/"
