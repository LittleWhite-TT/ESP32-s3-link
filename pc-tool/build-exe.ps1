# 一键把 pc-agent.py 打包成单文件 pc-agent.exe（PowerShell 版）
Set-Location $PSScriptRoot
python -m pip install --upgrade pyinstaller pyserial psutil pillow soundcard numpy
if ($LASTEXITCODE -ne 0) { Write-Host '依赖安装失败'; exit 1 }
python -m PyInstaller --noconfirm --clean --onefile --console --name pc-agent `
  --hidden-import serial.tools.list_ports `
  --collect-submodules serial `
  --collect-submodules psutil `
  --collect-submodules PIL `
  --collect-all soundcard `
  --collect-all numpy `
  pc-agent.py
if ($LASTEXITCODE -ne 0) { Write-Host '打包失败'; exit 1 }
Write-Host "打包完成：$PSScriptRoot\dist\pc-agent.exe"
