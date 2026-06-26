@echo off
call "%~dp0env.bat"
cd /d "%~dp0.."
idf.py build
