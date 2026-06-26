@echo off
call "%~dp0env.bat"
cd /d "%~dp0.."
if "%1"=="" (
    echo Usage: flash.bat [PORT]
    echo Example: flash.bat COM3
    exit /b 1
)
idf.py -p %1 flash
