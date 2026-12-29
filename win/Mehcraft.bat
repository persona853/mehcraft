@echo off
rem MEHCRAFT for Windows 10/11, 64-bit. Double-click me. I look for updates, then start the game.
rem   Mehcraft.bat       Mehcraft's own renderer draws everything on the processor
rem   Mehcraft.bat gpu   the graphics card draws, to compare
rem Everything lives in %LOCALAPPDATA%\Mehcraft. Delete that folder and this file and it is gone.
title Mehcraft
set "MEH=%LOCALAPPDATA%\Mehcraft"
if not exist "%MEH%" mkdir "%MEH%"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ProgressPreference='SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol='Tls12'; try { Invoke-WebRequest -UseBasicParsing -TimeoutSec 20 'https://github.com/persona853/mehcraft/raw/main/win/mehcraft.ps1' -OutFile ($env:MEH + '\new.ps1'); Move-Item -Force ($env:MEH + '\new.ps1') ($env:MEH + '\mehcraft.ps1') } catch { Write-Host 'No update check, is the internet on?' }"
if exist "%MEH%\mehcraft.ps1" (powershell -NoProfile -ExecutionPolicy Bypass -File "%MEH%\mehcraft.ps1" %1) else echo The first start needs the internet.
echo.
pause
