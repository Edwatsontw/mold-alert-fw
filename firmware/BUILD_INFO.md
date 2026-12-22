# 預先編譯好的韌體

| 項目 | 值 |
|---|---|
| 編譯日期 | 2026-12-22 |
| 開發板 | ESP32 Dev Module（`esp32:esp32:esp32`） |
| Partition Scheme | Huge APP (3MB No OTA/1MB SPIFFS)（`PartitionScheme=huge_app`） |
| ESP32 核心 | esp32:esp32 3.3.13（Espressif） |
| 工具 | arduino-cli 1.6.1 |
| Flash | 4MB、DIO、80MHz |
| 程式大小 | 1,279,048 bytes（Huge APP 3,145,728 的 40%） |
| 全域變數 | 56,804 bytes（17%），剩 270,876 bytes |
| 編譯結果 | 0 錯誤、0 警告 |
| 原始碼 | 與 `mold-alert-fw/` 相同，`config.h` 腳位未修改 |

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
39e71bab706501fb914614615e351d27f333c46a200fb69de73fd37433d8cefd  mold-alert-fw.bin
3710548b4c7b3269856cc18545b777dad00fc0c6f35b1604d53b7410ccc00cda  mold-alert-fw.merged.bin
```

**注意：這個版本還沒在板子上實際跑過**（編譯時電腦偵測不到板子）。
