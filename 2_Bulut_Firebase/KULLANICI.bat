@echo off
chcp 65001 >nul
title Hava Monitoru - Panel kullanicilari
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0kullanici.ps1"
echo.
pause
