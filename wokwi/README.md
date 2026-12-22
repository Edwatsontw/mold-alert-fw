# Wokwi 模擬

在 [Wokwi](https://wokwi.com) 線上模擬防霉提醒器，不用接板子就能看開機訊息、OLED 畫面、燈號和按鍵反應。

## 和實機版的差異

這個資料夾是**模擬專用的副本**，實機請用 `../mold-alert-fw/`。

| 項目 | 實機版 | 模擬版 |
|---|---|---|
| 溫濕度感測器 | DHT11 | **DHT22**（Wokwi 沒有 DHT11） |
| 第一次開機 | 進設定模式，開熱點讓手機填 WiFi | **自動連 Wokwi 內建的 `Wokwi-GUEST`**，直接進溫濕度主畫面（模擬器裡手機連不到熱點） |
| 腳位 | `config.h` | 相同，接線照 `config.h` |

差異只在 `sketch.ino` 的兩處（都有註解）；其他檔案和實機版相同。

**模擬驗證不了**：Circus Pi 板子實際的腳位對應（Wokwi 照 GPIO 編號接線）、設定網頁（熱點）、天氣與 ntfy 推播（需要氣象署授權碼和 ntfy 主題）。

## 怎麼跑

Wokwi 網頁版自己編譯會失敗（`Sketch too big`）：它不支援選 Huge APP 分割表，預設的程式區放不下。所以要上傳**已經編譯好的韌體**：

1. 開 <https://wokwi.com/projects/new/esp32>
2. 把 `diagram.json` 的內容貼進編輯器的 `diagram.json` 分頁（接線圖）
3. 在程式編輯區按 **F1** → 選 **Upload Firmware and Start Simulation...** → 選 `mold-alert-fw-sim.merged.bin`
4. 模擬開始後，下方的序列埠會顯示開機訊息；約 8 秒後 OLED 進入溫濕度主畫面

## 操作

| 動作 | 怎麼做 |
|---|---|
| 改溫濕度 | 點 DHT22，用滑桿調整 |
| 超標 | 濕度調到門檻以上：燈變黃，滿 10 分鐘變紅並響蜂鳴器 |
| 選場景 | 按一下藍色按鍵 A → 轉可變電阻 → 再按 A 確定 |
| 暫停警報 | 按一下紅色按鍵 B（藍燈閃一下） |
| 開設定熱點 | 長按按鍵 A 5 秒（OLED 顯示熱點名稱、密碼） |

## 已驗證（2026-12-22）

- 開機無錯誤；按鍵電位偵測正確（A、B 都是按下=低電位）
- 每 10 秒讀溫濕度，數值與 Wokwi 設定一致
- OLED 中文字型正常（U8g2 2.36.19）
- 連上 `Wokwi-GUEST` 後 NTP 對時成功，主畫面顯示時間與 WiFi 訊號
- 長按 A 開熱點：OLED 與序列埠顯示的熱點名稱一致（修正前 OLED 會顯示 `MoldAlert-0000`）

## 重新產生模擬韌體

`sketch.ino` 或其他檔案改過後：

```powershell
# 資料夾名稱要和 .ino 同名，所以先複製到 sketch\
New-Item -ItemType Directory -Force $env:TEMP\sketch | Out-Null
Copy-Item wokwi\*.ino, wokwi\*.h, wokwi\*.cpp $env:TEMP\sketch -Force
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" --build-path $env:TEMP\sketch-build $env:TEMP\sketch
Copy-Item $env:TEMP\sketch-build\sketch.ino.merged.bin wokwi\mold-alert-fw-sim.merged.bin -Force
```
