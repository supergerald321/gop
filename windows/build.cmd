@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "GopPlatform=x86"
set "GopOutput=out\Win32\Release"
if /i "%~1"=="x64" (
    set "GopPlatform=x64"
    set "GopOutput=out\x64\Release"
) else if not "%~1"=="" if /i not "%~1"=="x86" (
    echo Usage: build.cmd [x86^|x64]
    exit /b 1
)
where msbuild.exe >nul 2>nul
if errorlevel 1 (
    echo Run this command in Developer Command Prompt for VS 2019.
    exit /b 1
)
msbuild.exe gop.sln /m /t:Build /p:Configuration=Release /p:Platform=%GopPlatform%
if errorlevel 1 exit /b 1
"%GopOutput%\test_gop.exe" "%GopOutput%\model\en-us" "%GopOutput%\goforward.raw"
if errorlevel 1 exit /b 1
echo Speech test passed. Output: %CD%\%GopOutput%
