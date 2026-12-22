# 安装 / 卸载 ESP32-S3 MacroPad 电脑端伴侣 pc-agent.py 的开机自启（当前用户，无需管理员）
#
# 用法（建议用 PowerShell 运行）：
#   powershell -ExecutionPolicy Bypass -File pc-tool\install-autostart.ps1
#       安装并立即启动：把 pc-agent.py 复制到 %LOCALAPPDATA%\ESP32-S3-MacroPad\，
#       在“启动”文件夹创建 MacroPadPC-Agent.vbs（隐藏窗口运行 pythonw.exe），
#       默认带 --yield-port（共享串口：每次推送后释放串口，配置工具可随时连接）。
#   powershell -ExecutionPolicy Bypass -File pc-tool\install-autostart.ps1 -Exclusive
#       独占串口模式（不加 --yield-port；适合需要持续推流 / 想少一点重连开销时）。
#   powershell -ExecutionPolicy Bypass -File pc-tool\install-autostart.ps1 -Remove
#       停止正在运行的 pc-agent.py 并移除开机自启。
#
# 同时安装「MacroPad 助手开关」（pc-agent-switch.pyw）：可随时启动 / 暂停 pc-agent.py，
# 并在开始菜单与桌面创建「MacroPad 助手开关」快捷方式（开始菜单搜索 MacroPad 即可找到）。
#
# 日志：%LOCALAPPDATA%\ESP32-S3-MacroPad\pc-agent.log（超过 2MB 时下次启动自动轮换为 .old）

param(
    [switch]$Remove,
    [switch]$Exclusive,
    [double]$Interval = 1.0,
    [switch]$NoStart
)

$ErrorActionPreference = 'Stop'
$AppName = 'ESP32-S3-MacroPad'
$InstallDir = Join-Path $env:LOCALAPPDATA $AppName
$Target = Join-Path $InstallDir 'pc-agent.py'
$LogFile = Join-Path $InstallDir 'pc-agent.log'
$StartupDir = [Environment]::GetFolderPath('Startup')
$VbsPath = Join-Path $StartupDir 'MacroPadPC-Agent.vbs'
$Source = Join-Path $PSScriptRoot 'pc-agent.py'
$SwitchSource = Join-Path $PSScriptRoot 'pc-agent-switch.pyw'
$SwitchTarget = Join-Path $InstallDir 'pc-agent-switch.pyw'
$LaunchJson = Join-Path $InstallDir 'pc-agent-launch.json'
$ProgramsDir = [Environment]::GetFolderPath('Programs')
$DesktopDir = [Environment]::GetFolderPath('Desktop')
$MenuLnk = Join-Path $ProgramsDir 'MacroPad 助手开关.lnk'
$DesktopLnk = Join-Path $DesktopDir 'MacroPad 助手开关.lnk'

function New-SwitchShortcut([string]$Path, [string]$TargetPy, [string]$ScriptPath) {
    if (-not $Path) { return }
    $dir = Split-Path -Path $Path -Parent
    if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
    $ws = New-Object -ComObject WScript.Shell
    $sc = $ws.CreateShortcut($Path)
    $sc.TargetPath = $TargetPy
    $sc.Arguments = '"' + $ScriptPath + '"'
    $sc.WorkingDirectory = Split-Path -Path $ScriptPath -Parent
    $sc.Description = 'ESP32-S3 MacroPad 桌面助手（pc-agent.py）启动 / 暂停开关'
    $sc.Save()
}

function Stop-PcAgent {
    $procs = Get-CimInstance Win32_Process -Filter "Name = 'python.exe' OR Name = 'pythonw.exe'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -and ($_.CommandLine -like '*pc-agent.py*') }
    foreach ($p in $procs) {
        try {
            Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue
            Write-Host "已停止正在运行的 pc-agent.py（PID $($p.ProcessId)）"
        } catch { }
    }
}

if ($Remove) {
    Stop-PcAgent
    if (Test-Path -LiteralPath $VbsPath) {
        Remove-Item -LiteralPath $VbsPath -Force
        Write-Host "已移除开机自启：$VbsPath"
    } else {
        Write-Host "未找到开机自启项（可能尚未安装）：$VbsPath"
    }
    foreach ($lnk in @($MenuLnk, $DesktopLnk)) {
        if ($lnk -and (Test-Path -LiteralPath $lnk)) {
            Remove-Item -LiteralPath $lnk -Force
            Write-Host "已移除快捷方式：$lnk"
        }
    }
    Write-Host "提示：$InstallDir 下的 pc-agent.py、pc-agent-switch.pyw 与日志文件保留，未删除。"
    exit 0
}

if (-not (Test-Path -LiteralPath $Source)) {
    throw "找不到 pc-agent.py：$Source（请在仓库的 pc-tool 目录里运行本脚本）"
}

# 1) 找到 python.exe / pythonw.exe，并确认依赖已安装
$pyCmd = Get-Command python.exe -ErrorAction SilentlyContinue
if (-not $pyCmd) { $pyCmd = Get-Command python -ErrorAction SilentlyContinue }
if (-not $pyCmd) { throw "找不到 python.exe，请先安装 Python 3 并勾选 Add to PATH。" }
$py = $pyCmd.Source
$pyw = Join-Path (Split-Path $py) 'pythonw.exe'
if (-not (Test-Path -LiteralPath $pyw)) { $pyw = $py }

& $py -c "import serial, psutil" 2>$null
if ($LASTEXITCODE -ne 0) {
    throw "当前 Python 缺少依赖，请先执行：`"$py`" -m pip install pyserial psutil"
}

# 2) 复制 pc-agent.py / pc-agent-switch.pyw 到固定位置（不依赖仓库 / 临时目录）
New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null
Stop-PcAgent
Copy-Item -LiteralPath $Source -Destination $Target -Force
if (Test-Path -LiteralPath $SwitchSource) {
    Copy-Item -LiteralPath $SwitchSource -Destination $SwitchTarget -Force
}

# 3) 生成启动参数与隐藏窗口的 VBS 启动器
$argParts = @('"' + $Target + '"')
if (-not $Exclusive) { $argParts += '--yield-port' }
$argParts += '--interval'
$argParts += $Interval.ToString([Globalization.CultureInfo]::InvariantCulture)
$argParts += '--log-file'
$argParts += '"' + $LogFile + '"'
$argText = $argParts -join ' '
# 记录启动参数，供「MacroPad 助手开关」启动 / 重建开机自启时沿用（例如 -Exclusive 模式）
$launchInfo = @{ pythonw = $pyw; args = $argParts } | ConvertTo-Json -Depth 4
Set-Content -LiteralPath $LaunchJson -Value $launchInfo -Encoding UTF8
$runLine = '"' + $pyw + '" ' + $argText
$runLineVbs = $runLine -replace '"', '""'
$vbs = @"
' ESP32-S3 MacroPad pc-agent.py 开机自启（由 install-autostart.ps1 生成）
Set sh = CreateObject("WScript.Shell")
sh.Run "$runLineVbs", 0, False
"@
if (-not (Test-Path -LiteralPath $StartupDir)) { New-Item -ItemType Directory -Path $StartupDir -Force | Out-Null }
Set-Content -LiteralPath $VbsPath -Value $vbs -Encoding Unicode

Write-Host "已安装到：$Target"
Write-Host "开机自启项：$VbsPath"
Write-Host "运行日志：$LogFile"
if (Test-Path -LiteralPath $SwitchTarget) {
    try {
        New-SwitchShortcut -Path $MenuLnk -TargetPy $pyw -ScriptPath $SwitchTarget
        if ($DesktopDir) { New-SwitchShortcut -Path $DesktopLnk -TargetPy $pyw -ScriptPath $SwitchTarget }
        Write-Host "助手开关：$SwitchTarget"
        Write-Host "快捷方式：$MenuLnk（开始菜单搜索 MacroPad 助手开关）"
        if ($DesktopLnk) { Write-Host "          $DesktopLnk" }
    } catch {
        Write-Host "创建助手开关快捷方式失败：$($_.Exception.Message)（可直接运行 $SwitchTarget）"
    }
}
if ($Exclusive) {
    Write-Host "模式：独占串口（未加 --yield-port；用配置工具前需先运行本脚本 -Remove 或手动结束 pc-agent.py）"
} else {
    Write-Host "模式：共享串口（--yield-port；每次推送后释放串口，配置工具可随时连接，断开后自动恢复推送）"
    Write-Host "      注意：共享模式下不支持 --gif 推流；要推 GIF 请先移除自启后手动运行 pc-agent.py --gif ..."
}

# 4) 立即启动（不用等下次登录）
if (-not $NoStart) {
    Start-Process -FilePath $pyw -ArgumentList $argText -WindowStyle Hidden
    Write-Host "已启动 pc-agent.py。"
}

Write-Host "完成。查看日志：Get-Content -Wait -Encoding UTF8 `"$LogFile`""
