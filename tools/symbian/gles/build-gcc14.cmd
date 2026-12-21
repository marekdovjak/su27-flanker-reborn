@echo off
rem Builds the M0 window test with compiler A, GCCE4Symbian's GCC 14.2, against the Nokia Symbian Belle SDK 1.0, by the
rem same steps as tools/symbian/probe/build-gcc14.cmd (it fixes GCCE4Symbian's SDK headers in a copy with that
rem folder's fix-gcce4symbian-headers.ps1), with the shared window (tools\symbian\shared\AppWindow.cpp). Runs natively
rem on Windows 11 with the Symbian tools in C:\Symbian (as tests\symbian\build-gcc14.cmd), else in the Symbian VM.
rem Result: build\symbian\reborn_gles_gcc14.sisx.
setlocal

set NAME=reborn_gles_gcc14
set UID3=0xE5270004
set TAG=gcc14
set WORK=C:\reborn-build\gles-gcc14
if exist "C:\Symbian\gcc-14.2.0\bin\arm-none-symbianelf-g++.exe" if exist "C:\Symbian\SymbianSR1Qt474\epoc32\tools\elf2e32.exe" goto native
set SDK=C:\Nokia\devices\Nokia_Symbian_Belle_SDK_v1.0
set E=C:/Nokia/devices/Nokia_Symbian_Belle_SDK_v1.0/epoc32
set GCC=C:\gcc-14.2.0
if "%GCC14_SOURCE%"=="" set GCC14_SOURCE=Z:\gcce4symbian\gcc-14.2.0
set KEYS=C:\reborn-keys
set KEYNAME=reborn-dev
set PRODUCT=%E%/include/variant/Symbian_OS.hrh
set RSSCPP=%SDK%\epoc32\tools\sbs\win32\mingw\bin\cpp.exe
goto paths_set
:native
rem Windows 11: the Qt SDK 1.2.1's Belle SDK, GCC's own preprocessor for the resource, the keys made by makekeys once.
set SDK=C:\Symbian\SymbianSR1Qt474
set E=C:/Symbian/SymbianSR1Qt474/epoc32
set GCC=C:\Symbian\gcc-14.2.0
set KEYS=C:\Symbian\keys
set KEYNAME=dev
set PRODUCT=%E%/include/symbian_os.hrh
set RSSCPP=%GCC%\bin\arm-none-symbianelf-cpp.exe -x c -P
:paths_set
set REPO=%~dp0..\..\..
set OUT=%REPO%\build\symbian

if not exist "%GCC%\bin\arm-none-symbianelf-g++.exe" (
    robocopy "%GCC14_SOURCE%" "%GCC%" /E /NFL /NDL /NJH /NJS /NP >nul
    if not exist "%GCC%\bin\arm-none-symbianelf-g++.exe" (echo GCC 14.2 not found in %GCC14_SOURCE% & exit /b 1)
)
set PATH=%GCC%\bin;%SDK%\epoc32\tools;%PATH%

if exist "%WORK%" rmdir /s /q "%WORK%"
mkdir "%WORK%\obj" || exit /b 1
robocopy "%~dp0." "%WORK%\src" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the sources failed & exit /b 1)
robocopy "%~dp0..\shared" "%WORK%\shared" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the shared sources failed & exit /b 1)

rem GCCE4Symbian's replacements of e32cmn.h and gcce.h, fixed in a copy (the SDK is never written).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\probe\fix-gcce4symbian-headers.ps1" -Source "%GCC%\fixed_headers" -Destination "%WORK%\fix"
if not "%errorlevel%"=="0" (echo fixing the headers failed & exit /b 1)

set ARCH=-march=armv5t -mthumb-interwork -mthumb -mfloat-abi=soft
set DEFS=-D__MARM_THUMB__ -D__MARM_INTERWORK__ -D_UNICODE -D__SYMBIAN32__ -D__EPOC32__ -D__MARM__ -D__EABI__ -D__MARM_ARMV5__ -D__GCCE__ -D__EXE__ -DNDEBUG -D__Nokia_Symbian_Belle_SDK_v1_0__ -D__PRODUCT_INCLUDE__=\"%PRODUCT%\"
set SYSINC=-I%WORK%/fix -I%E%/include -I%E%/include/mw -I%E%/include/platform/mw -I%E%/include/platform -I%E%/include/variant
set PREINC=-include %WORK%/fix/gcce/gcce.h
set CXX=arm-none-symbianelf-g++ -std=c++20 -O2 -Wall -Wno-unknown-pragmas -ffp-contract=off %ARCH% %DEFS%

rem All of it is Symbian code, compiled as Raptor compiles user code (exceptions on, the SDK's gcce.h first).
%CXX% -fexceptions -D__SUPPORT_CPP_EXCEPTIONS__ -DGLES_TAG=\"%TAG%\" -DGLES_UID3=%UID3% %PREINC% %SYSINC% -I%WORK%/shared -c "%WORK%\src\src\gles_symbian.cpp" -o "%WORK%\obj\gles_symbian.o"
if not "%errorlevel%"=="0" (echo compiling failed & exit /b 1)
%CXX% -fexceptions -D__SUPPORT_CPP_EXCEPTIONS__ %PREINC% %SYSINC% -c "%WORK%\shared\AppWindow.cpp" -o "%WORK%\obj\AppWindow.o"
if not "%errorlevel%"=="0" (echo compiling the shared window failed & exit /b 1)

set R=%E%/release/armv5
arm-none-symbianelf-g++ %ARCH% -Wl,-Ttext,0x8000 -Wl,--no-undefined -nodefaultlibs -Wl,--strip-debug -Wl,-shared -Wl,-Tdata,0x400000 -Wl,--default-symver "-Wl,-soname=%NAME%{000a0000}[%UID3:~2%].exe" -Wl,--entry=_E32Startup -Wl,-u,_E32Startup,%R%/urel/eexe.lib -o "%WORK%\%NAME%.exe.sym" "-Wl,-Map=%WORK%\%NAME%.exe.map" "%WORK%\obj\gles_symbian.o" "%WORK%\obj\AppWindow.o" -Wl,--start-group %R%/urel/usrt3_1.lib -Wl,--end-group %R%/lib/euser.dso %R%/lib/efsrv.dso %R%/lib/ws32.dso %R%/lib/hal.dso %R%/lib/libegl.dso %R%/lib/libglesv2.dso %R%/lib/apgrfx.dso %R%/lib/scppnwdl.dso %R%/lib/drtaeabi.dso %R%/lib/dfpaeabi.dso -lsupc++ -lgcc
if not "%errorlevel%"=="0" (echo linking failed & exit /b 1)

%SDK%\epoc32\tools\elf2e32.exe --sid=%UID3% --version=10.0 --capability=+none "--linkas=%NAME%{000a0000}[%UID3:~2%].exe" --fpu=softvfp --targettype=EXE "--output=%WORK%\%NAME%.exe" "--elfinput=%WORK%\%NAME%.exe.sym" --uid1=0x1000007a --uid2=0x00000000 --uid3=%UID3% --vid=0x00000000 --stack=0x10000 --codepaging=default --datapaging=default --compressionmethod=inflate --libpath=%R%/lib
if not "%errorlevel%"=="0" (echo elf2e32 failed & exit /b 1)

set RINC=-I%E%/include -I%E%/include/mw -I%E%/include/platform/mw -I%E%/include/platform -I%E%/include/variant
%RSSCPP% -DLANGUAGE_sc -DLANGUAGE_SC -nostdinc -undef -Wno-trigraphs -D_UNICODE -include %PRODUCT% -DGLES_APP_FILE=\"%NAME%\" -DGLES_UID3=%UID3% %RINC% "%WORK%\src\data\reborn_gles_reg.rss" -o "%WORK%\reg.rpp"
if not "%errorlevel%"=="0" (echo preprocessing the registration failed & exit /b 1)
%SDK%\epoc32\tools\rcomp.exe -m045,046,047 -u "-o%WORK%\%NAME%_reg.rsc" "-s%WORK%\reg.rpp"
if not "%errorlevel%"=="0" (echo rcomp failed & exit /b 1)

(
    echo ^&EN
    echo #{"Reborn GLES %TAG%"},^(%UID3%^),1,0,0
    echo %%{"Su-27 Flanker Reborn"}
    echo :"Su-27 Flanker Reborn"
    echo [0x20022E6D], 0, 0, 0, {"Symbian3ProductID"}
    echo "%WORK%\%NAME%.exe" - "!:\sys\bin\%NAME%.exe"
    echo "%WORK%\%NAME%_reg.rsc" - "!:\private\10003a3f\import\apps\%NAME%_reg.rsc"
) > "%WORK%\%NAME%.pkg"
cd /d "%WORK%" || exit /b 1
makesis "%NAME%.pkg" "%NAME%.sis" || (echo makesis failed & exit /b 1)
if not exist "%KEYS%\%KEYNAME%.key" (echo the key %KEYS%\%KEYNAME%.key is missing: setup.md & exit /b 1)
signsis -s "%NAME%.sis" "%NAME%.sisx" "%KEYS%\%KEYNAME%.cer" "%KEYS%\%KEYNAME%.key" || (echo signsis failed & exit /b 1)
if not exist "%OUT%" mkdir "%OUT%"
copy /y "%NAME%.sisx" "%OUT%\" >nul || exit /b 1
echo built %OUT%\%NAME%.sisx
exit /b 0
