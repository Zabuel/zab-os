@echo off
rem Serveur de l'assistant du Cardputer : laisser cette fenetre ouverte.
chcp 65001 >nul
set PYTHONUTF8=1
cd /d "%~dp0"
if not exist .venv\Scripts\python.exe (
    echo Lance d'abord : python setup.py
    pause
    exit /b 1
)
.venv\Scripts\python.exe -W ignore::DeprecationWarning server.py
pause
