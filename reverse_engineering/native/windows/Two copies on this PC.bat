@echo off
rem Starts two copies of the game that can play each other on this PC.
cd /d "%~dp0"
call setup-player.bat player1
if errorlevel 1 goto failed
call setup-player.bat player2
if errorlevel 1 goto failed
start "Battlezone server (close this when you are done)" /min BattlezoneNative.exe --adhoc-server 27400
set BZPSP_ADHOC=1
set BZPSP_ADHOC_SERVER=127.0.0.1:27400
set BZPSP_ADHOC_MAC=02:42:5a:00:00:01
set BZPSP_ADHOC_NICKNAME=Player1
set "BZPSP_DATA_DIR=%CD%\player1"
set "BZPSP_LOG=%CD%\logs\player1.txt"
start "" BattlezoneNative.exe
set BZPSP_ADHOC_MAC=02:42:5a:00:00:02
set BZPSP_ADHOC_NICKNAME=Player2
set "BZPSP_DATA_DIR=%CD%\player2"
set "BZPSP_LOG=%CD%\logs\player2.txt"
start "" BattlezoneNative.exe
exit /b 0
:failed
echo.
echo Put your disc image (the .iso file) in the disc folder, then start this again.
pause
