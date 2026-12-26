@echo off
setlocal
cd /d "%~dp0"
chcp 65001 >nul
title Ardennes - Play on phone
node tools\phone.mjs
if errorlevel 1 pause
