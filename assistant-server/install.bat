@echo off
rem Installe le serveur de l'assistant. Rejouable. Exemple : install.bat --langues anglais,japonais
chcp 65001 >nul
set PYTHONUTF8=1
cd /d "%~dp0"
set "LOCAL_PY=%LOCALAPPDATA%\Programs\Python\Python313\python.exe"

call :try ".venv\Scripts\python.exe" && goto run
call :try py -3 && goto run
call :try python && goto run
call :try "%LOCAL_PY%" && goto run

where winget >nul 2>&1
if errorlevel 1 goto manual
echo Installation de Python...
winget install -e --id Python.Python.3.13 --scope user --silent --accept-package-agreements --accept-source-agreements
call :try "%LOCAL_PY%" && goto run

:manual
echo Python 3.10 ou plus recent est introuvable.
echo Installe-le depuis https://www.python.org/downloads/ puis relance install.bat.
pause
exit /b 1

:run
%PY% setup.py %*
set CODE=%errorlevel%
pause
exit /b %CODE%

:try
%* -c "import sys; sys.exit(0 if sys.version_info >= (3, 10) else 1)" >nul 2>&1
if errorlevel 1 exit /b 1
set PY=%*
exit /b 0
