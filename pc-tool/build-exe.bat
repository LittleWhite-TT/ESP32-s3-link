@echo off
rem 一键把 pc-agent.py 打包成单文件 pc-agent.exe（需要本机已装 Python 3.10+）
cd /d "%~dp0"
python -m pip install --upgrade pyinstaller pyserial psutil pillow soundcard numpy
if errorlevel 1 goto :fail
python -m PyInstaller --noconfirm --clean --onefile --console --name pc-agent ^
  --hidden-import serial.tools.list_ports ^
  --collect-submodules serial ^
  --collect-submodules psutil ^
  --collect-submodules PIL ^
  --collect-all soundcard ^
  --collect-all numpy ^
  pc-agent.py
if errorlevel 1 goto :fail
echo.
echo 打包完成：%~dp0dist\pc-agent.exe
pause
exit /b 0
:fail
echo 打包失败，请查看上面的报错信息。
pause
exit /b 1
