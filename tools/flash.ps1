# 燒錄韌體。
#   flash.bat                     燒錄 firmware\ 裡預先編譯好的版本（自動找板子的 COM）
#   flash.bat -Port COM5          指定 COM
#   flash.bat -From source        燒錄 build.bat 剛編譯出來的版本
#   flash.bat -Baud 115200        921600 失敗時降速重試
param(
    [string]$Port,
    [ValidateSet('prebuilt', 'source')][string]$From = 'prebuilt',
    [int]$Baud = 921600
)
. "$PSScriptRoot\common.ps1"

$esptool = Find-Esptool

if ($From -eq 'source') {
    $dir = $BuildDir
    $files = @{ boot = 'mold-alert-fw.ino.bootloader.bin'; part = 'mold-alert-fw.ino.partitions.bin'; app0 = 'boot_app0.bin'; app = 'mold-alert-fw.ino.bin' }
} else {
    $dir = $FirmwareDir
    $files = @{ boot = 'bootloader.bin'; part = 'partitions.bin'; app0 = 'boot_app0.bin'; app = 'mold-alert-fw.bin' }
}
foreach ($k in @($files.Keys)) {
    $files[$k] = Join-Path $dir $files[$k]
    if (-not (Test-Path $files[$k])) { throw "找不到 $($files[$k])" + $(if ($From -eq 'source') { '，請先執行 build.bat' } else { '' }) }
}

$Port = Find-BoardPort $Port
Write-Host "燒錄 $From 版本到 $Port（$Baud baud）"
Write-Host '如果卡在 Connecting...，按住板子上的 IO0（BOOT）鍵，看到開始寫入再放開。'

& $esptool --chip esp32 --port $Port --baud $Baud --before default-reset --after hard-reset `
    write-flash --flash-mode dio --flash-freq 80m --flash-size 4MB `
    0x1000 $files.boot 0x8000 $files.part 0xe000 $files.app0 0x10000 $files.app

if ($LASTEXITCODE -ne 0) {
    Write-Host ''
    Write-Host '燒錄失敗。可以試試：'
    Write-Host '  1. flash.bat -Baud 115200'
    Write-Host '  2. 按住 IO0（BOOT）鍵再燒錄'
    Write-Host '  3. 關掉其他占用這個 COM 的程式（序列埠監控、Arduino IDE）'
    exit 1
}
Write-Host ''
Write-Host '燒錄完成。執行 monitor.bat 看開機訊息（115200）。'
