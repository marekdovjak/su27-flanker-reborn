@echo off
rem Runs a command in the environment of the newest Visual Studio's x64 C++ tools (cl, link, and the CMake and
rem Ninja that come with Visual Studio), e.g. from the repository's root:
rem   tools\msvc.cmd cmake --preset windows-msvc-x64
rem   tools\msvc.cmd cmake --build --preset windows-msvc-x64-debug
rem   tools\msvc.cmd ctest --preset windows-msvc-x64-debug
rem Ends with the command's exit code. With REBORN_MSVC_ARCH=x86 (tools\msvc-x86.cmd) the x86 tools instead: the
rem 64-bit compiler that makes 32-bit programs, as the 32-bit one runs out of memory (C1060) at the largest classes.
rem With REBORN_MSVC_ARCH=arm64 (tools\msvc-arm64.cmd) the tools for Windows on ARM, a component of its own.
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo msvc.cmd: vswhere.exe not found: is Visual Studio installed? 1>&2
    exit /b 1
)
set "TOOLS=Microsoft.VisualStudio.Component.VC.Tools.x86.x64"
if /i "%REBORN_MSVC_ARCH%"=="arm64" set "TOOLS=Microsoft.VisualStudio.Component.VC.Tools.ARM64"
set "VS="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires %TOOLS% -property installationPath`) do set "VS=%%i"
if not defined VS (
    echo msvc.cmd: no Visual Studio with %TOOLS% found 1>&2
    exit /b 1
)
rem vcvars64.bat runs vswhere.exe by name: its folder goes on the PATH first.
for %%d in ("%VSWHERE%") do set "PATH=%%~dpd;%PATH%"
set "VCVARS=vcvars64.bat"
if /i "%REBORN_MSVC_ARCH%"=="x86" set "VCVARS=vcvarsamd64_x86.bat"
if /i "%REBORN_MSVC_ARCH%"=="arm64" set "VCVARS=vcvarsamd64_arm64.bat"
call "%VS%\VC\Auxiliary\Build\%VCVARS%" >nul
if errorlevel 1 (
    echo msvc.cmd: %VCVARS% failed 1>&2
    exit /b 1
)
%*
exit /b %ERRORLEVEL%
