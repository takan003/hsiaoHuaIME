@echo off
powershell -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0uninstall.ps1"
pause
