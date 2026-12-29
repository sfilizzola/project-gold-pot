@echo off
rem Builds the game for another Windows computer: Saved\Package\Windows, to copy as a whole.
rem Set ENGINE_ROOT to the engine's folder first, such as C:\Program Files\Epic Games\UE_5.9
setlocal
if not exist "%ENGINE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" (
    echo Set ENGINE_ROOT to the Unreal Engine 5.9 folder.
    exit /b 1
)
set "PROJECT_DIR=%~dp0.."
call "%ENGINE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%PROJECT_DIR%\SkirmishSandbox.uproject" -noP4 -utf8output ^
    -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive -archivedirectory="%PROJECT_DIR%\Saved\Package"
exit /b %ERRORLEVEL%
