@echo off
chcp 65001 >nul
title Hava Monitoru - Firebase kurulumu
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0kurulum.ps1"
echo.
pause
