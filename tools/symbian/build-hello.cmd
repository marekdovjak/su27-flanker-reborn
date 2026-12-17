@echo off
rem Builds the M0 hello world with the official toolchain: the Nokia Symbian Belle SDK 1.0, Raptor (sbs) and GCCE
rem 4.4.1, then packs and self-signs the SIS. Runs on the Windows machine that has the SDK (here the W7 VM); the
rem sources are copied to C: first, because the SDK's tools want the project on the SDK's drive; Carbide's
rem project files there (.project, .cproject, .settings) are kept.
rem Result: build\symbian\reborn_hello.sisx in this repository. Steps and traps: .claude/docs/architecture.md
rem "Building for Symbian".
setlocal

set SDK=C:\Nokia\devices\Nokia_Symbian_Belle_SDK_v1.0
set EPOCROOT=\Nokia\devices\Nokia_Symbian_Belle_SDK_v1.0\
set WORK=C:\reborn-build\hello
set KEYS=C:\reborn-keys
set REPO=%~dp0..\..
set OUT=%REPO%\build\symbian

robocopy "%~dp0hello" "%WORK%" /MIR /XF .project .cproject /XD .settings /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the sources failed & exit /b 1)

cd /d "%WORK%\group" || exit /b 1
rem Every step checks for any code but 0: "if errorlevel 1" would miss a tool's negative exit code.
call sbs -c armv5_urel_gcce4_4_1 --keepgoing
if not "%errorlevel%"=="0" (echo sbs failed & exit /b 1)

rem A self-signed certificate of this machine, made once, its key without a password (makekeys asks; "n" answers);
rem never in the repository.
if not exist "%KEYS%\reborn-dev.key" (
    if not exist "%KEYS%" mkdir "%KEYS%"
    echo n| makekeys -cert -expdays 3650 -len 2048 -dname "CN=Su-27 Flanker Reborn developer OU=Development O=Su-27 Flanker Reborn" "%KEYS%\reborn-dev.key" "%KEYS%\reborn-dev.cer" || (echo makekeys failed & exit /b 1)
)

cd /d "%WORK%\sis" || exit /b 1
makesis -d%SDK%\ reborn_hello.pkg reborn_hello.sis || (echo makesis failed & exit /b 1)
signsis -s reborn_hello.sis reborn_hello.sisx "%KEYS%\reborn-dev.cer" "%KEYS%\reborn-dev.key" || (echo signsis failed & exit /b 1)

if not exist "%OUT%" mkdir "%OUT%"
copy /y reborn_hello.sisx "%OUT%\" >nul || exit /b 1
echo built %OUT%\reborn_hello.sisx
