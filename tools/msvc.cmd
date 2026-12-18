@echo off
rem Runs a command in the environment of the newest Visual Studio's x64 C++ tools (cl, link, and the CMake and
rem Ninja that come with Visual Studio), e.g. from the repository's root:
rem   tools\msvc.cmd cmake --preset windows-msvc-x64
rem   tools\msvc.cmd cmake --build --preset windows-msvc-x64-debug
rem   tools\msvc.cmd ctest --preset windows-msvc-x64-debug
rem Ends with the command's exit code.
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo msvc.cmd: vswhere.exe not found: is Visual Studio installed? 1>&2
    exit /b 1
)
set "VS="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (
    echo msvc.cmd: no Visual Studio with the x64 C++ tools found 1>&2
    exit /b 1
)
rem vcvars64.bat runs vswhere.exe by name: its folder goes on the PATH first.
for %%d in ("%VSWHERE%") do set "PATH=%%~dpd;%PATH%"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo msvc.cmd: vcvars64.bat failed 1>&2
    exit /b 1
)
%*
exit /b %ERRORLEVEL%
