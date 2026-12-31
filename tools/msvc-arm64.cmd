@echo off
rem tools\msvc.cmd with the Visual Studio tools that make programs for Windows on ARM (they run here, their programs do not), e.g.:
rem   tools\msvc-arm64.cmd cmake --preset windows-msvc-arm64
setlocal
set "REBORN_MSVC_ARCH=arm64"
call "%~dp0msvc.cmd" %*
exit /b %ERRORLEVEL%
