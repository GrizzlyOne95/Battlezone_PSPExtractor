@echo off
rem Starts Battlezone. The first start sets it up from the disc image in the disc folder.
cd /d "%~dp0"
call setup-player.bat player1
if errorlevel 2 goto failed
set "BZPSP_DATA_DIR=%CD%\player1"
set "BZPSP_LOG=%CD%\logs\player1.txt"
title Battlezone (this window closes with the game)
BattlezoneNative.exe
rem 0 and 4 are a normal end.
if %errorlevel%==0 exit /b 0
if %errorlevel%==4 exit /b 0
echo.
echo The game stopped with an error. The end of logs\player1.txt:
echo.
powershell -NoProfile -Command "Get-Content logs\player1.txt -Tail 15"
:failed
pause
