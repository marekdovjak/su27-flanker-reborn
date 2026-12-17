@echo off
rem Builds the M0 probe with compiler A, GCCE4Symbian's GCC 14.2 (arm-none-symbianelf), against the Nokia Symbian
rem Belle SDK 1.0, by the steps Raptor runs for GCCE 4.4.1 (compile, link, elf2e32), then packs and self-signs it.
rem Runs in the Symbian VM (tools/symbian/vm). The GCC is copied once from %GCC14_SOURCE% (default: the unpacked
rem gcc-14.2.0 in Downloads, Z:\gcce4symbian\gcc-14.2.0) to C:\gcc-14.2.0. Its fixed SDK headers are used from a
rem copy in the work folder, never written into the SDK. Result: build\symbian\reborn_probe_gcc14.sisx and the
rem header table build\probe\gcc14-headers.txt. Details: .claude/docs/architecture.md "Building for Symbian".
setlocal

set NAME=reborn_probe_gcc14
set UID3=0xE5270002
set TAG=gcc14
set SDK=C:\Nokia\devices\Nokia_Symbian_Belle_SDK_v1.0
set E=C:/Nokia/devices/Nokia_Symbian_Belle_SDK_v1.0/epoc32
set GCC=C:\gcc-14.2.0
if "%GCC14_SOURCE%"=="" set GCC14_SOURCE=Z:\gcce4symbian\gcc-14.2.0
set WORK=C:\reborn-build\probe-gcc14
set KEYS=C:\reborn-keys
set REPO=%~dp0..\..\..
set OUT=%REPO%\build\symbian
set TABLE=%REPO%\build\probe\gcc14-headers.txt

if not exist "%GCC%\bin\arm-none-symbianelf-g++.exe" (
    robocopy "%GCC14_SOURCE%" "%GCC%" /E /NFL /NDL /NJH /NJS /NP >nul
    if not exist "%GCC%\bin\arm-none-symbianelf-g++.exe" (echo GCC 14.2 not found in %GCC14_SOURCE% & exit /b 1)
)
set PATH=%GCC%\bin;%PATH%

if exist "%WORK%" rmdir /s /q "%WORK%"
mkdir "%WORK%\obj" || exit /b 1
robocopy "%~dp0." "%WORK%\src" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the sources failed & exit /b 1)

rem GCCE4Symbian's replacements of e32cmn.h and gcce.h, fixed in a copy (the SDK is never written).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0fix-gcce4symbian-headers.ps1" -Source "%GCC%\fixed_headers" -Destination "%WORK%\fix"
if not "%errorlevel%"=="0" (echo fixing the headers failed & exit /b 1)

set ARCH=-march=armv5t -mthumb-interwork -mthumb -mfloat-abi=soft
set DEFS=-D__MARM_THUMB__ -D__MARM_INTERWORK__ -D_UNICODE -D__SYMBIAN32__ -D__EPOC32__ -D__MARM__ -D__EABI__ -D__MARM_ARMV5__ -D__GCCE__ -D__EXE__ -DNDEBUG -D__Nokia_Symbian_Belle_SDK_v1_0__ -D__PRODUCT_INCLUDE__=\"%E%/include/variant/Symbian_OS.hrh\"
set SYSINC=-I%WORK%/fix -I%E%/include -I%E%/include/mw -I%E%/include/platform/mw -I%E%/include/platform -I%E%/include/variant
set PREINC=-include %WORK%/fix/gcce/gcce.h
set CXX=arm-none-symbianelf-g++ -std=c++20 -O2 -Wall -Wno-unknown-pragmas -ffp-contract=off %ARCH% %DEFS%

rem The portable core: no exceptions, no RTTI, only the compiler's own (freestanding) headers. Open C's C headers
rem shadow GCC's stddef.h and stdint.h, and the SDK's gcce.h clashes with libstdc++'s <new> (std::nothrow_t).
%CXX% -fno-exceptions -fno-rtti -c "%WORK%\src\core\probe_core.cpp" -o "%WORK%\obj\probe_core.o"
if not "%errorlevel%"=="0" (echo compiling the core failed & exit /b 1)

rem The Symbian part, as Raptor compiles user code (exceptions on, the SDK's gcce.h first).
%CXX% -fexceptions -D__SUPPORT_CPP_EXCEPTIONS__ -DPROBE_TAG=\"%TAG%\" %PREINC% %SYSINC% -c "%WORK%\src\symbian\probe_symbian.cpp" -o "%WORK%\obj\probe_symbian.o"
if not "%errorlevel%"=="0" (echo compiling the Symbian part failed & exit /b 1)

set R=%E%/release/armv5
arm-none-symbianelf-g++ %ARCH% -Wl,-Ttext,0x8000 -Wl,--no-undefined -nodefaultlibs -Wl,--strip-debug -Wl,-shared -Wl,-Tdata,0x400000 -Wl,--default-symver "-Wl,-soname=%NAME%{000a0000}[%UID3:~2%].exe" -Wl,--entry=_E32Startup -Wl,-u,_E32Startup,%R%/urel/eexe.lib -o "%WORK%\%NAME%.exe.sym" "-Wl,-Map=%WORK%\%NAME%.exe.map" "%WORK%\obj\probe_symbian.o" "%WORK%\obj\probe_core.o" -Wl,--start-group %R%/urel/usrt3_1.lib -Wl,--end-group %R%/lib/euser.dso %R%/lib/efsrv.dso %R%/lib/libm.dso %R%/lib/libc.dso %R%/lib/scppnwdl.dso %R%/lib/drtaeabi.dso %R%/lib/dfpaeabi.dso -lsupc++ -lgcc
if not "%errorlevel%"=="0" (echo linking failed & exit /b 1)

%SDK%\epoc32\tools\elf2e32.exe --sid=%UID3% --version=10.0 --capability=+none "--linkas=%NAME%{000a0000}[%UID3:~2%].exe" --fpu=softvfp --targettype=EXE "--output=%WORK%\%NAME%.exe" "--elfinput=%WORK%\%NAME%.exe.sym" --uid1=0x1000007a --uid2=0x00000000 --uid3=%UID3% --vid=0x00000000 --stack=0x10000 --codepaging=default --datapaging=default --compressionmethod=inflate --libpath=%R%/lib
if not "%errorlevel%"=="0" (echo elf2e32 failed & exit /b 1)

set RINC=-I%E%/include -I%E%/include/mw -I%E%/include/platform/mw -I%E%/include/platform -I%E%/include/variant
%SDK%\epoc32\tools\sbs\win32\mingw\bin\cpp.exe -DLANGUAGE_sc -DLANGUAGE_SC -nostdinc -undef -Wno-trigraphs -D_UNICODE -include %E%/include/variant/Symbian_OS.hrh -DPROBE_APP_FILE=\"%NAME%\" -DPROBE_UID3=%UID3% %RINC% "%WORK%\src\data\reborn_probe_reg.rss" -o "%WORK%\reg.rpp"
if not "%errorlevel%"=="0" (echo preprocessing the registration failed & exit /b 1)
%SDK%\epoc32\tools\rcomp.exe -m045,046,047 -u "-o%WORK%\%NAME%_reg.rsc" "-s%WORK%\reg.rpp"
if not "%errorlevel%"=="0" (echo rcomp failed & exit /b 1)

(
    echo ^&EN
    echo #{"Reborn probe %TAG%"},^(%UID3%^),1,0,0
    echo %%{"Su-27 Flanker Reborn"}
    echo :"Su-27 Flanker Reborn"
    echo [0x20022E6D], 0, 0, 0, {"Symbian3ProductID"}
    echo "%WORK%\%NAME%.exe" - "!:\sys\bin\%NAME%.exe"
    echo "%WORK%\%NAME%_reg.rsc" - "!:\private\10003a3f\import\apps\%NAME%_reg.rsc"
) > "%WORK%\%NAME%.pkg"
cd /d "%WORK%" || exit /b 1
makesis "%NAME%.pkg" "%NAME%.sis" || (echo makesis failed & exit /b 1)
if not exist "%KEYS%\reborn-dev.key" (echo the key of tools\symbian\build-hello.cmd is missing: run it once & exit /b 1)
signsis -s "%NAME%.sis" "%NAME%.sisx" "%KEYS%\reborn-dev.cer" "%KEYS%\reborn-dev.key" || (echo signsis failed & exit /b 1)
if not exist "%OUT%" mkdir "%OUT%"
copy /y "%NAME%.sisx" "%OUT%\" >nul || exit /b 1
echo built %OUT%\%NAME%.sisx

rem Which standard headers compile and link with this compiler (each in a program of its own).
if not exist "%REPO%\build\probe" mkdir "%REPO%\build\probe"
setlocal enabledelayedexpansion
> "%TABLE%" echo # compiler A, GCCE4Symbian GCC 14.2: header, compile, link
for /f "usebackq eol=# tokens=1" %%h in ("%WORK%\src\headers\headers.txt") do (
    set COMPILE=no
    set LINK=no
    %CXX% -fno-exceptions -fno-rtti -DPROBE_H_%%h -c "%WORK%\src\headers\header_probe.cpp" -o "%WORK%\obj\h.o" >"%WORK%\obj\h_%%h.log" 2>&1
    if "!errorlevel!"=="0" (
        set COMPILE=yes
        arm-none-symbianelf-g++ %ARCH% -Wl,-Ttext,0x8000 -Wl,--no-undefined -nodefaultlibs -Wl,-shared -Wl,-Tdata,0x400000 -Wl,--default-symver -Wl,-soname=h{000a0000}[e5270002].exe -Wl,--entry=_E32Startup -Wl,-u,_E32Startup,%R%/urel/eexe.lib -o "%WORK%\obj\h.sym" "%WORK%\obj\h.o" -Wl,--start-group %R%/urel/usrt3_1.lib -Wl,--end-group %R%/lib/euser.dso %R%/lib/libm.dso %R%/lib/libc.dso %R%/lib/libpthread.dso %R%/lib/scppnwdl.dso %R%/lib/drtaeabi.dso %R%/lib/dfpaeabi.dso -lstdc++ -lsupc++ -lgcc >>"%WORK%\obj\h_%%h.log" 2>&1
        if "!errorlevel!"=="0" set LINK=yes
    )
    >> "%TABLE%" echo %%h !COMPILE! !LINK!
)
echo header table %TABLE%
rem The last header tried may have failed; the build itself did not.
exit /b 0
