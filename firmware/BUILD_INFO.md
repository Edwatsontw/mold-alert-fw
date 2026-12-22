# 預先編譯好的韌體

| 項目 | 值 |
|---|---|
| 編譯日期 | 2026-12-22 |
| 開發板 | ESP32 Dev Module（`esp32:esp32:esp32`） |
| Partition Scheme | Huge APP (3MB No OTA/1MB SPIFFS)（`PartitionScheme=huge_app`） |
| ESP32 核心 | esp32:esp32 3.3.13（Espressif） |
| 工具 | arduino-cli 1.6.1 |
| Flash | 4MB、DIO、80MHz |
| 程式大小 | 1,279,012 bytes（Huge APP 3,145,728 的 40%） |
| 全域變數 | 56,804 bytes（17%），剩 270,876 bytes |
| 編譯結果 | 0 錯誤、0 警告 |
| 原始碼 | 與 `mold-alert-fw/` 相同，`config.h` 腳位未修改 |

## 修改紀錄

| 日期 | 修改 |
|---|---|
| 2026-12-22 | 第一版編譯 |
| 2026-12-22 | 修正 OLED 設定畫面的熱點名稱顯示成 `MoldAlert-0000`：`netsvc.cpp` 的 `apSSID()` 改用 `esp_read_mac()` 讀晶片 MAC。原本用 `WiFi.macAddress()`，熱點模式下 STA 介面沒啟動會讀到全 0，和實際廣播的熱點名稱不一致。已在 Wokwi 模擬驗證 |

## 程式庫版本

| 程式庫 | 版本 | 備註 |
|---|---|---|
| DHT sensor library | 1.4.7 | |
| Adafruit Unified Sensor | 1.2.0 | |
| U8g2 | **2.36.19** | README 寫 2.37.1，但 Arduino 官方程式庫索引最新只有 2.36.19 |
| ArduinoJson | 7.4.2 | |
| Adafruit NeoPixel | 1.16.0 | |

## 檔案與燒錄位址

| 位址 | 檔案 |
|---|---|
| 0x1000 | `bootloader.bin` |
| 0x8000 | `partitions.bin` |
| 0xe000 | `boot_app0.bin` |
| 0x10000 | `mold-alert-fw.bin` |
| 0x0 | `mold-alert-fw.merged.bin`（上面四個合併成一個檔，網頁燒錄用這個） |

## SHA-256

```
fbcd0ee86cd2fa404128612a55ca8bb06d1ee2c7b8731fef1e20700663c3ee21  bootloader.bin
aaae2888c5a6a348004b5b436f47abb25ae32e72d9003902955a998eda723edd  partitions.bin
f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0  boot_app0.bin
c3355e747579da1f1031a92a54c6fb59aa2491b8b30fca99e3803191ae2dc2ba  mold-alert-fw.bin
3b1759cae13fd72a5d8711796286eaa4de2c418b165b63f668d9c2318ecb4836  mold-alert-fw.merged.bin
```

**注意：這個版本還沒在實體板子上跑過**（編譯時電腦偵測不到板子）。已在 Wokwi 模擬器驗證開機、溫濕度讀取、OLED 中文、燈號與設定熱點畫面，見 [`../wokwi/README.md`](../wokwi/README.md)。
