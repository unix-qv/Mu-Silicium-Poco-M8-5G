@echo off
cd /d "%~dp0"
python -u receive-shot.py --watch
if errorlevel 1 pause
