@echo off
rem Called inside the launcher's setlocal. Keep the selected root for the caller.
if defined UE_ROOT goto validate
if exist "%~dp0..\Saved\UE_ROOT.txt" set /p "UE_ROOT="<"%~dp0..\Saved\UE_ROOT.txt"
if defined UE_ROOT goto validate
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.8" /v InstalledDirectory 2^>nul') do if /i "%%A"=="REG_SZ" set "UE_ROOT=%%B"
if not defined UE_ROOT if exist "%ProgramFiles%\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" set "UE_ROOT=%ProgramFiles%\Epic Games\UE_5.8"
:validate
if not defined UE_ROOT goto missing
if not exist "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" goto missing
if /i "%~1"=="print" <nul set /p "=%UE_ROOT%"
exit /b 0
:missing
echo Set UE_ROOT or put the UE 5.8 root directory in Saved\UE_ROOT.txt. 1>&2
exit /b 1
