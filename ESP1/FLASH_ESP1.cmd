@echo off
rem ===========================================================================================================
rem  Flashes THIS folder's firmware to ESP1 over USB:  web v.4 (2026-12-02 Plan B + link fix 2 + live, fixes 3, AC on)
rem  It builds first if needed. NOTHING IS ERASED: Wi-Fi, the Firebase sign-in, schedules and settings stay.
rem  ESP1 only. ESP2 and the Nano do not change.
rem
rem  Usage:  double-click it            (uses upload_port COM9 from platformio.ini)
rem          FLASH_ESP1.cmd COM5        (another port: see Device Manager > Ports (COM & LPT))
rem ===========================================================================================================
setlocal
cd /d "%~dp0"
set "PIO=%USERPROFILE%\.platformio\penv\Scripts\pio.exe"
if not exist "%PIO%" (
  echo PlatformIO was not found at "%PIO%".
  echo Open this folder in VS Code with the PlatformIO extension and press Upload instead.
  pause
  exit /b 1
)
set "PORTARG="
if not "%~1"=="" set "PORTARG=--upload-port %~1"

echo.
echo  Before you go on: the system should be IDLE (no watering, no forced run armed, no test running).
echo  ESP1 restarts when flashing ends, and ESP2 restarts with it.
echo.
pause

"%PIO%" run -e esp32dev -t upload %PORTARG%
if errorlevel 1 (
  echo.
  echo  FLASH FAILED. Nothing was changed on ESP1 if it failed before "Writing at ...".
  echo   - Check the USB cable and the COM port: Device Manager ^> Ports. Then run: FLASH_ESP1.cmd COMx
  echo   - "Failed to connect" or "Wrong boot mode": hold ESP1's BOOT button while it says "Connecting...".
  echo   - "Access is denied" or "port is busy": close the Serial Monitor or any other program using the port.
  pause
  exit /b 1
)
echo.
echo  FLASHED. ESP1 restarts by itself. Now do the checks in AFTER_FLASHING.txt (in this folder).
echo.
pause
