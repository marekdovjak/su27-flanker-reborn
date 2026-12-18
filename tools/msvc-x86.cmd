@echo off
rem tools\msvc.cmd with the Visual Studio x86 tools, e.g.:
rem   tools\msvc-x86.cmd cmake --preset windows-msvc-x86
setlocal
set "REBORN_MSVC_ARCH=x86"
call "%~dp0msvc.cmd" %*
exit /b %ERRORLEVEL%
