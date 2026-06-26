@echo off
call "%~dp0env.bat"
cd /d "%~dp0.."
if "%1"=="" (
    echo Usage: monitor.bat [PORT]
    echo Example: monitor.bat COM3
    exit /b 1
)
idf.py -p %1 monitor
