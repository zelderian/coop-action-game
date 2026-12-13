@echo off
rem Запуск хоста (Listen Server) на порту 7777. Другу потрібна ваша IP-адреса
rem Локальна адреса (одна мережа): ipconfig, рядок IPv4. Через інтернет: зовнішня IP і відкритий UDP 7777
start "" "%~dp0igrulia.exe" /Game/ThirdPerson/Lvl_ThirdPerson?listen -port=7777 -log -windowed -ResX=1280 -ResY=720
