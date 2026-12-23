@echo off
setlocal
call "%~dp0Scripts\ResolveEngine.cmd" || exit /b 1
cd /d "%~dp0"
if not exist Binaries\Win64\UnrealEditor-FalconView.dll (
 call Build.cmd
 if errorlevel 1 exit /b 1
)
start "" "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0FalconView.uproject" -game -windowed -ResX=2400 -ResY=1350 -NoSplash -NoScreenMessages %*
