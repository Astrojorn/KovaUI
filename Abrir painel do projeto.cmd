@echo off
chcp 65001 >nul
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0painel-tecnico\atualizar.ps1"
if errorlevel 1 (
  echo Falha ao atualizar o painel. Consulte painel-tecnico\index.html.
  pause
  exit /b 1
)
start "" "%~dp0painel-tecnico\index.html"
