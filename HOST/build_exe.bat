@echo off
chcp 65001 >nul
echo 正在安装/检查 PyInstaller...
python -m pip install pyinstaller
echo.
echo 正在打包 exe，请稍等...
pyinstaller -F -w -n BMP_SerialScope_App BMP_SerialScope_App.py
echo.
echo 打包完成。exe 文件在 dist 文件夹中。
pause
