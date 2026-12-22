# 序列埠監看（預設 115200）。直接用 .NET 開序列埠，不需要安裝任何工具。
#   monitor.bat                自動找板子、先重新開機再開始看（才看得到開機訊息）
#   monitor.bat -Port COM5
#   monitor.bat -NoReset       不重新開機
# 畫面上的內容同時存到 logs\serial-時間.log，方便回報問題。按 Ctrl+C 結束。
param(
    [string]$Port,
    [int]$Baud = 115200,
    [switch]$NoReset
)
. "$PSScriptRoot\common.ps1"

$Port = Find-BoardPort $Port
$logDir = Join-Path $RepoRoot 'logs'
New-Item -ItemType Directory -Force $logDir | Out-Null
$log = Join-Path $logDir ('serial-{0:yyyyMMdd-HHmmss}.log' -f (Get-Date))
$utf8 = New-Object System.Text.UTF8Encoding $false

$sp = New-Object System.IO.Ports.SerialPort $Port, $Baud, ([System.IO.Ports.Parity]::None), 8, ([System.IO.Ports.StopBits]::One)
$sp.Encoding = [System.Text.Encoding]::UTF8
# DTR/RTS 都放開：IO0 維持高電位、EN 不拉低，板子正常執行
$sp.DtrEnable = $false
$sp.RtsEnable = $false
$sp.Open()

if (-not $NoReset) {
    # 拉一下 RTS（接到 EN）讓板子重新開機，才看得到完整開機訊息
    $sp.RtsEnable = $true
    Start-Sleep -Milliseconds 120
    $sp.RtsEnable = $false
}

Write-Host "監看 $Port @ $Baud，按 Ctrl+C 結束。紀錄：$log"
Write-Host ('-' * 60)
try {
    while ($true) {
        $s = $sp.ReadExisting()
        if ($s) {
            [Console]::Write($s)
            [System.IO.File]::AppendAllText($log, $s, $utf8)
        } else {
            Start-Sleep -Milliseconds 30
        }
    }
} finally {
    $sp.Close()
    Write-Host ''
    Write-Host "已關閉 $Port。紀錄：$log"
}
