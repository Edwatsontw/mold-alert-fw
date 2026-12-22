# 共用設定。工具一律裝在使用者自己的資料夾（%LOCALAPPDATA%\mold-alert-arduino），
# 不需要系統管理員權限，也不會動到教室電腦原本的 Arduino IDE。
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
try { [Console]::OutputEncoding = [System.Text.Encoding]::UTF8 } catch {}

$RepoRoot    = Split-Path -Parent $PSScriptRoot
$SketchDir   = Join-Path $RepoRoot 'mold-alert-fw'
$FirmwareDir = Join-Path $RepoRoot 'firmware'
$ToolRoot    = Join-Path $env:LOCALAPPDATA 'mold-alert-arduino'
$Cli         = Join-Path $ToolRoot 'arduino-cli.exe'
$CliConfig   = Join-Path $ToolRoot 'arduino-cli.yaml'
$BuildDir    = Join-Path $ToolRoot 'build'

# ESP32 Dev Module + Huge APP (3MB No OTA/1MB SPIFFS)
$Fqbn        = 'esp32:esp32:esp32:PartitionScheme=huge_app'
$CoreVersion = 'esp32:esp32@3.3.13'
# U8g2：README 寫 2.37.1，但 Arduino 官方程式庫索引最新只有 2.36.19
$Libraries   = @(
    'DHT sensor library@1.4.7',
    'Adafruit Unified Sensor@1.2.0',
    'U8g2@2.36.19',
    'ArduinoJson@7.4.2',
    'Adafruit NeoPixel@1.16.0'
)

# USB 轉序列晶片：CH340 / CP210x / FTDI / ESP32 原生 USB / PL2303
$UsbSerialVidPattern = 'VID_(1A86|10C4|0403|303A|067B)'

function Invoke-Cli {
    & $Cli --config-file $CliConfig @args
    if ($LASTEXITCODE -ne 0) { throw "arduino-cli $($args -join ' ') 失敗（代碼 $LASTEXITCODE）" }
}

function Assert-Installed {
    if (-not (Test-Path $Cli)) { throw '還沒安裝工具，請先執行 install.bat' }
}

function Find-Esptool {
    $dir = Join-Path $ToolRoot 'data\packages\esp32\tools\esptool_py'
    $exe = Get-ChildItem $dir -Recurse -Filter 'esptool.exe' -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending | Select-Object -First 1
    if (-not $exe) { throw '找不到 esptool，請先執行 install.bat' }
    return $exe.FullName
}

function Find-BoardPort {
    param([string]$Port)
    if ($Port) { return $Port }

    $found = @()
    try {
        Get-CimInstance Win32_PnPEntity -ErrorAction Stop |
            Where-Object { $_.PNPDeviceID -match $UsbSerialVidPattern -and $_.Name -match '\((COM\d+)\)' } |
            ForEach-Object { if ($_.Name -match '\((COM\d+)\)') { $found += [pscustomobject]@{ Port = $Matches[1]; Name = $_.Name } } }
    } catch {}

    if ($found.Count -eq 1) {
        Write-Host "找到板子：$($found[0].Name)"
        return $found[0].Port
    }

    $all = [System.IO.Ports.SerialPort]::GetPortNames() | Sort-Object
    if ($found.Count -gt 1) {
        Write-Host '找到不只一個 USB 序列裝置：'
        $found | ForEach-Object { Write-Host "  $($_.Port)  $($_.Name)" }
    } else {
        Write-Host '沒有找到 ESP32 板子的 USB 序列埠（CH340 / CP210x）。'
        Write-Host "目前的序列埠：$($all -join ', ')"
        Write-Host '請確認：1. USB 線能傳資料（不是只能充電的線） 2. 插在主機上的 USB 孔 3. 裝置管理員「連接埠」有出現新的 COM'
    }
    $answer = Read-Host '請輸入 COM 號碼（例如 COM5），直接按 Enter 取消'
    if (-not $answer) { throw '已取消' }
    if ($answer -match '^\d+$') { $answer = "COM$answer" }
    return $answer.ToUpper()
}
