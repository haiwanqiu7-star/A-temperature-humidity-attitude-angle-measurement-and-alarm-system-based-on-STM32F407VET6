@echo off
chcp 65001 >nul
echo 正在启动 BMP/BME 温湿度姿态波形上位机...
python BMP_SerialScope_App.py
pause
