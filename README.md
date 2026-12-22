# 防霉提醒器 第一版韌體（mold-alert-fw）

ESP32 防霉提醒器第一版韌體，給 Circus Pi EZ Start Kit+（ESP-32S 模組）使用。

- 韌體功能、腳位、第一次設定、操作方式：看 [`mold-alert-fw/README.md`](mold-alert-fw/README.md)
- 預先編譯好的韌體與版本資訊：看 [`firmware/BUILD_INFO.md`](firmware/BUILD_INFO.md)
- 沒有板子時用 Wokwi 線上模擬：看 [`wokwi/README.md`](wokwi/README.md)

> 腳位全部照 `mold-alert-fw/config.h`，沒有修改。原作者註明 GPIO 編號是從規劃書抄的、沒有對照板子背面，燒錄後請看開機訊息確認。

---

## 在教室電腦上燒錄

### 先準備

1. **能傳資料的 USB 線**。只能充電的線會讓板子電源燈亮，但電腦完全看不到板子。
   驗證方法：用這條線接手機，電腦有跳出手機檔案或「允許存取」才是資料線。
2. 插在**主機上的 USB 孔**（不要經過集線器、螢幕或鍵盤）。
3. 打開「裝置管理員」→「連接埠 (COM 和 LPT)」，確認出現 **`USB-SERIAL CH340 (COMx)`** 或 **`Silicon Labs CP210x USB to UART Bridge (COMx)`**（依板子的 USB 晶片而定）。
   - 出現在「其他裝置」且有黃色驚嘆號：教室電腦缺 CH340 驅動，需要請老師或管理員安裝（WCH 官方的 CH341SER）。

### 方法一：網頁燒錄（最快，不用安裝任何東西）

只需要 **Chrome 或 Edge**。

1. 在 GitHub 下載 [`firmware/mold-alert-fw.merged.bin`](firmware/mold-alert-fw.merged.bin)（點檔案 → 右上角下載按鈕）。
2. 開啟 <https://espressif.github.io/esptool-js/>
3. Baudrate 選 **921600**，按 **Connect**，選 `USB-SERIAL CH340 (COMx)` 或 `CP210x (COMx)`。
   - 連不上就按住板子上的 **IO0（BOOT）** 鍵再按 Connect。
4. Flash Address 填 **`0x0`**，選剛下載的 `mold-alert-fw.merged.bin`，按 **Program**。
5. 燒完按 **Disconnect**，切到 **Console**，Baudrate 選 **115200**，按 Start 後按板子的 **EN（RST）** 鍵，就會看到開機訊息。

### 方法二：用腳本（可以看完整紀錄、也可以重新編譯）

1. 下載這個 repo：GitHub 頁面 **Code → Download ZIP**，解壓縮。
   或 `git clone`（private repo 要先登入 GitHub）。
2. 雙擊 **`install.bat`**：裝 arduino-cli、ESP32 核心 3.3.13、5 個程式庫。
   - 不需要系統管理員權限，裝在 `%LOCALAPPDATA%\mold-alert-arduino`，不會動到教室電腦原本的 Arduino IDE。
   - 下載量約數百 MB，要一點時間。
3. 雙擊 **`flash.bat`**：燒錄 `firmware/` 裡預先編譯好的版本，會自動找板子的 COM。
4. 雙擊 **`monitor.bat`**：看開機訊息（115200）。會先讓板子重新開機，內容同時存到 `logs\serial-時間.log`。按 Ctrl+C 結束。

`monitor.bat` 不需要先執行 `install.bat`，燒錄完（不管用哪個方法）都可以直接用。

#### 從原始碼重新編譯

```
install.bat
build.bat
flash.bat -From source
monitor.bat
```

#### 參數

在 PowerShell 或命令提示字元裡，從 repo 資料夾執行：

| 指令 | 用途 |
|---|---|
| `flash.bat -Port COM5` | 指定 COM（找到多個或找不到時） |
| `flash.bat -Baud 115200` | 921600 燒錄失敗時降速 |
| `flash.bat -From source` | 燒錄 `build.bat` 編譯出來的版本 |
| `monitor.bat -Port COM5` | 指定 COM |
| `monitor.bat -NoReset` | 開始監看時不重新開機 |

---

## 常見問題

| 狀況 | 原因與處理 |
|---|---|
| 板子電源燈亮，但裝置管理員沒有新的 COM | USB 線只能充電，換資料線；或換主機上的 USB 孔 |
| 有新裝置但有黃色驚嘆號 | 缺 CH340 驅動 |
| 燒錄卡在 `Connecting...` | 按住 IO0（BOOT）鍵再燒錄，看到開始寫入再放開 |
| 燒錄中途失敗 | `flash.bat -Baud 115200`；關掉其他開著這個 COM 的程式 |
| 開機一直重開、`flash read err` | GPIO12（黃燈）是開機設定腳，開機時被拉高會開不了機，回報開機訊息 |
| 序列埠一片亂碼 | 鮑率不是 115200 |
| `arduino-cli monitor` 出現 `bind: ... forbidden` | 電腦擋了本機網路連線，改用 `monitor.bat`（不需要網路連線） |
| OLED 錯位或雜點 | `config.h` 的 `OLED_USE_SH1106` 改 1，重新編譯 |

## 資料夾

```
mold-alert-fw/     韌體原始碼（Arduino 專案，config.h 為腳位設定）
firmware/          預先編譯好的韌體與版本資訊
wokwi/             Wokwi 線上模擬（沒有板子時也能看開機訊息與 OLED 畫面）
tools/             install / build / flash / monitor 的 PowerShell 腳本
*.bat              雙擊執行用
```
