@echo off
setlocal
call "%~dp0Scripts\ResolveEngine.cmd" || exit /b 1
set "UBT=%UE_ROOT%\Engine\Build\BatchFiles\Build.bat"
rem Build just this module against the local source editor, then let UBT write the project receipt.
call "%UBT%" FalconViewEditor Win64 Development "-Project=%~dp0FalconView.uproject" -WaitMutex -NoHotReloadFromIDE -Module=FalconView %*
if errorlevel 1 exit /b 1
call "%UBT%" -Mode=WriteMetadata "-Input=%~dp0Intermediate\Build\Win64\x64\FalconViewEditor\Development\TargetMetadata.json" -Version=2
exit /b %errorlevel%
