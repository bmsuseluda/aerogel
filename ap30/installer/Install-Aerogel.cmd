@echo off
rem Double-click to start the Aerogel installer (Windows 10/11).
title Aerogel installer
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install-Aerogel.ps1" %*
echo.
pause
