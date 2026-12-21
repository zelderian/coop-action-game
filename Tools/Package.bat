@echo off
rem Пакетна збірка гри (Win64, Development) у папку Packaged\Windows
rem Перед запуском закрийте редактор Unreal

set UE=D:\prog\unrealeng\UE_5.8
set PROJECT=%~dp0..\igrulia.uproject
set OUT=%~dp0..\Packaged

call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun ^
  -project="%PROJECT%" -platform=Win64 -clientconfig=Development ^
  -build -cook -stage -pak -archive -archivedirectory="%OUT%" ^
  -map=/Game/Maps/Lvl_Test+/Game/Maps/Lvl_FortressYard+/Game/Maps/Lvl_CathedralHall+/Game/Maps/Lvl_Crypt+/Game/Maps/Lvl_ThroneHall -utf8output
if errorlevel 1 (
  echo.
  echo ===== BUILD FAILED =====
  pause
  exit /b 1
)

copy /Y "%~dp0Host.bat" "%OUT%\Windows\Host.bat" >nul
copy /Y "%~dp0Join.bat" "%OUT%\Windows\Join.bat" >nul

echo.
echo ===== DONE: %OUT%\Windows =====
echo Copy this folder to the second PC. Host runs Host.bat, friend runs Join.bat
pause
