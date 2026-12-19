@echo off
REM load_webcam.bat - turn the IT5031 into a webcam for this session (Windows).
REM Loads into RAM ONLY - nothing is written to the phone's flash.
REM
REM 1. Run this file (a console window opens and waits up to 300 s).
REM 2. Remove the battery for 10 s, put it back.
REM 3. HOLD the boot key (try: center key, call key, *, 0, 9) and plug in
REM    the USB cable while holding it.
REM 4. The tool disconnecting right after loading = SUCCESS signal.
REM    The phone then shows up as a webcam (1782:4D80) with a test image.
REM 5. Unplug, battery out, power on = normal phone again, unchanged.
cd /d "%~dp0"
echo ------------------------------------------------------------
echo  IT5031 -^> webcam (RAM load, no flash write)
echo ------------------------------------------------------------
windows\spd_dump.exe fdl nor_fdl1.bin 0x40004000 fdl uvc_beacon.bin 0x14000000
echo.
echo Done. Open the camera with any app (Camera, OBS, ffmpeg) and pick
echo "IT5031 PC Camera". See README-FIRST.md for validation steps.
pause
