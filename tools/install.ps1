# 安裝 arduino-cli、ESP32 核心 3.3.13 和 5 個程式庫（只有「從原始碼編譯」或「用 flash.bat 燒錄」才需要）。
# 全部裝在 %LOCALAPPDATA%\mold-alert-arduino，不需要系統管理員權限。下載量約數百 MB。
. "$PSScriptRoot\common.ps1"

New-Item -ItemType Directory -Force $ToolRoot | Out-Null

if (-not (Test-Path $Cli)) {
    Write-Host '[1/4] 下載 arduino-cli ...'
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $zip = Join-Path $ToolRoot 'arduino-cli.zip'
    Invoke-WebRequest -UseBasicParsing -Uri 'https://downloads.arduino.cc/arduino-cli/arduino-cli_latest_Windows_64bit.zip' -OutFile $zip
    Expand-Archive -Path $zip -DestinationPath $ToolRoot -Force
    Remove-Item $zip
} else {
    Write-Host '[1/4] arduino-cli 已存在，略過'
}

# 設定檔：資料、下載暫存、程式庫都放在 $ToolRoot 底下（UTF-8 無 BOM）
$root = $ToolRoot -replace '\\', '/'
$yaml = @"
board_manager:
  additional_urls:
    - https://espressif.github.io/arduino-esp32/package_esp32_index.json
directories:
  data: $root/data
  downloads: $root/staging
  user: $root/sketchbook
"@
[System.IO.File]::WriteAllText($CliConfig, $yaml, (New-Object System.Text.UTF8Encoding $false))

Write-Host "[2/4] 安裝 ESP32 核心 $CoreVersion（會比較久）..."
Invoke-Cli core update-index
Invoke-Cli core install $CoreVersion

Write-Host '[3/4] 安裝程式庫 ...'
Invoke-Cli lib update-index
Invoke-Cli lib install @Libraries

Write-Host '[4/4] 檢查 ...'
Invoke-Cli core list
Invoke-Cli lib list
$null = Find-Esptool
Write-Host ''
Write-Host '安裝完成。接著可以執行 flash.bat（燒錄預先編譯好的韌體）或 build.bat（從原始碼編譯）。'
