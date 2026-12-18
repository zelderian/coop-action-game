@echo off
rem Перезбирає тестовий рівень Content/Maps/Lvl_FortressYard зі скрипта. Редактор має бути закритий
set UE=D:\prog\unrealeng\UE_5.8
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0..\igrulia.uproject" -run=pythonscript -script="%~dp0BuildFortressYard.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nosplash -stdout
