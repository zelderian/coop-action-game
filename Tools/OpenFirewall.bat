@echo off
rem Відкриває UDP 7777 у брандмауері Windows для хоста. Запускати від імені адміністратора
netsh advfirewall firewall add rule name="igrulia UDP 7777" dir=in action=allow protocol=UDP localport=7777
pause
