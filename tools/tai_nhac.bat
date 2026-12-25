@echo off
chcp 65001 >nul
cd /d "%~dp0"
py -m pip install -q -U yt-dlp imageio-ffmpeg
py tai_nhac.py
pause
