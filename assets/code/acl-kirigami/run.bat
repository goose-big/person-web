@echo off
setlocal

rem ==== Pick the correct Python interpreter ====
rem The GUI libs (PyQt6/pyqtgraph/numpy) are installed in the Microsoft Store
rem Python 3.11. The plain "python" on PATH here is the ESP-IDF python, so we
rem must point at the Store one explicitly.
set "PY=%LOCALAPPDATA%\Microsoft\WindowsApps\python.exe"
if not exist "%PY%" set "PY=python"

rem ==== Ensure dependencies ====
"%PY%" -c "import PyQt6, pyqtgraph, numpy" >nul 2>&1
if errorlevel 1 (
  echo Dependencies missing. Installing from internet, please wait...
  "%PY%" -m pip install PyQt6 pyqtgraph numpy
  if errorlevel 1 (
    echo [ERROR] Failed to install dependencies. Check your network and retry.
    pause
    exit /b 1
  )
)

rem ==== Run ====
echo Starting Kirigami visualizer...
"%PY%" "%~dp0main.py"
echo.
echo Program exited. Press any key to close.
pause
