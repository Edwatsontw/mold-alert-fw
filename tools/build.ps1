# 從原始碼編譯（ESP32 Dev Module、Huge APP）。第一次會比較久。
. "$PSScriptRoot\common.ps1"
Assert-Installed

Write-Host "編譯 $SketchDir"
Write-Host "開發板設定：$Fqbn"
Invoke-Cli compile --fqbn $Fqbn --build-path $BuildDir $SketchDir
Write-Host ''
Write-Host "編譯完成，產物在 $BuildDir"
Write-Host '燒錄剛編譯的版本：flash.bat -From source'
