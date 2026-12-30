@echo off
rem Used by the other two files. Sets up one player's folder from the disc image in the disc folder.
rem Leaves 0 when it is ready, 1 when there is no disc image, 2 when the setup failed.
if not exist logs mkdir logs
if exist "%~1\EBOOT.ELF" exit /b 0
set "BZ_ISO="
for %%F in (disc\*.iso) do set "BZ_ISO=%CD%\%%F"
if not defined BZ_ISO exit /b 1
echo Setting up %~1 from %BZ_ISO%
set "BZPSP_DATA_DIR=%CD%\%~1"
set "BZPSP_LOG=%CD%\logs\setup.txt"
BattlezoneNative.exe --install "%BZ_ISO%" --in-place
if errorlevel 1 goto failed
exit /b 0
:failed
echo The setup did not work. This is what it said:
type logs\setup.txt
exit /b 2
