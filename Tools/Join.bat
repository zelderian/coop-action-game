@echo off
rem Підключення до хоста за IP-адресою
set /p HOSTIP=Host IP: 
start "" "%~dp0igrulia.exe" %HOSTIP%:7777 -log -windowed -ResX=1280 -ResY=720
