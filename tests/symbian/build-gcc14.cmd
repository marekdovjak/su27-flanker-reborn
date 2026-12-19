@echo off
rem Builds the portable unit tests for Symbian with compiler A, GCCE4Symbian's GCC 14.2, against the Nokia Symbian
rem Belle SDK 1.0, by the steps of the M0 programs (tools/symbian/budget/build-gcc14.cmd; GCCE4Symbian's SDK headers
rem fixed in a copy by tools/symbian/probe/fix-gcce4symbian-headers.ps1). Runs in the Symbian VM.
rem Results: build\symbian\reborn_unit_gcc14.sisx and the ELF with its symbols, build\symbian\reborn_unit_gcc14.elf.
setlocal

set NAME=reborn_unit_gcc14
set UID3=0xE527000A
set TAG=gcc14
set SDK=C:\Nokia\devices\Nokia_Symbian_Belle_SDK_v1.0
set E=C:/Nokia/devices/Nokia_Symbian_Belle_SDK_v1.0/epoc32
set GCC=C:\gcc-14.2.0
if "%GCC14_SOURCE%"=="" set GCC14_SOURCE=Z:\gcce4symbian\gcc-14.2.0
set WORK=C:\reborn-build\unit-gcc14
set KEYS=C:\reborn-keys
set REPO=%~dp0..\..
set OUT=%REPO%\build\symbian

if not exist "%GCC%\bin\arm-none-symbianelf-g++.exe" (
    robocopy "%GCC14_SOURCE%" "%GCC%" /E /NFL /NDL /NJH /NJS /NP >nul
    if not exist "%GCC%\bin\arm-none-symbianelf-g++.exe" (echo GCC 14.2 not found in %GCC14_SOURCE% & exit /b 1)
)
set PATH=%GCC%\bin;%PATH%

if exist "%WORK%" rmdir /s /q "%WORK%"
mkdir "%WORK%\obj" || exit /b 1
robocopy "%REPO%\src" "%WORK%\src" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the sources failed & exit /b 1)
robocopy "%REPO%\tests" "%WORK%\tests" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the tests failed & exit /b 1)

rem GCCE4Symbian's replacements of e32cmn.h and gcce.h, fixed in a copy (the SDK is never written).
powershell -NoProfile -ExecutionPolicy Bypass -File "%REPO%\tools\symbian\probe\fix-gcce4symbian-headers.ps1" -Source "%GCC%\fixed_headers" -Destination "%WORK%\fix"
if not "%errorlevel%"=="0" (echo fixing the headers failed & exit /b 1)

set ARCH=-march=armv5t -mthumb-interwork -mthumb -mfloat-abi=soft
set DEFS=-D__MARM_THUMB__ -D__MARM_INTERWORK__ -D_UNICODE -D__SYMBIAN32__ -D__EPOC32__ -D__MARM__ -D__EABI__ -D__MARM_ARMV5__ -D__GCCE__ -D__EXE__ -DNDEBUG -D__Nokia_Symbian_Belle_SDK_v1_0__ -D__PRODUCT_INCLUDE__=\"%E%/include/variant/Symbian_OS.hrh\"
set SYSINC=-I%WORK%/fix -I%E%/include -I%E%/include/mw -I%E%/include/platform/mw -I%E%/include/platform -I%E%/include/variant
set PREINC=-include %WORK%/fix/gcce/gcce.h
set CXX=arm-none-symbianelf-g++ -std=c++20 -O2 -Wall -Wno-unknown-pragmas -ffp-contract=off -Werror=address-of-packed-member %ARCH% %DEFS%

rem The portable libraries and their tests: no exceptions, no RTTI, only the compiler's own (freestanding) headers;
rem warnings are errors here (not in the Symbian part: the SDK's own headers warn).
set PORTABLE=%CXX% -Wextra -Werror -fno-exceptions -fno-rtti -DREBORN_TEST_MINIMAL -I%WORK%/src -I%WORK%/tests
set OBJECTS=
for %%f in (src\data\Sha256 src\data\GameFiles src\data\PeImage src\data\FsimTables src\data\Library src\data\FileLookup src\data\Palette src\data\Pcx src\data\Picture src\data\Font src\data\Trace src\data\TraceCompare src\data\TraceKeys src\data\Mission src\data\TrackSteps src\data\Map src\sim\Ground src\data\SimTables src\data\ObjectKinds src\sim\ObjectList src\sim\Events src\sim\GameData src\sim\Airfields src\sim\Stations src\sim\FlightGroup src\sim\Atmosphere src\sim\Engines src\sim\Controls src\sim\PlayerAircraft src\sim\PlayerStep src\sim\PlayerRegimes src\sim\PlayerCommand src\sim\Input src\sim\Keys src\sim\TrackPlayer src\sim\FrameClock src\sim\World src\sim\TraceRecorder tests\unit\TestRunner tests\unit\BuildTests tests\unit\core\X86Tests tests\unit\core\FixedMathTests tests\unit\core\RandomTests tests\unit\core\PoseTests tests\unit\data\Sha256Tests tests\unit\data\FsimTablesTests tests\unit\data\LibraryTests tests\unit\data\PictureTests tests\unit\data\FontTests tests\unit\data\TraceTests tests\unit\data\TraceCompareTests tests\unit\data\MissionTests tests\unit\data\MapTests tests\unit\sim\GroundTests tests\unit\data\SimTablesTests tests\unit\data\ObjectKindsTests tests\unit\sim\WorldTests tests\unit\sim\KeysTests tests\unit\sim\FlightModelTests tests\unit\data\TraceKeysTests) do (
    call :compile %%f || exit /b 1
)

rem The Symbian part, as Raptor compiles user code (exceptions on, the SDK's gcce.h first).
%CXX% -fexceptions -D__SUPPORT_CPP_EXCEPTIONS__ -DREBORN_UNIT_TAG=\"%TAG%\" %PREINC% %SYSINC% -I%WORK%/tests -c "%WORK%\tests\symbian\UnitTestsSymbian.cpp" -o "%WORK%\obj\UnitTestsSymbian.o"
if not "%errorlevel%"=="0" (echo compiling the Symbian part failed & exit /b 1)

rem Open C's libc.dso: the compiler calls memcmp and memcpy for the portable code's comparisons and copies.
set R=%E%/release/armv5
arm-none-symbianelf-g++ %ARCH% -Wl,-Ttext,0x8000 -Wl,--no-undefined -nodefaultlibs -Wl,-shared -Wl,-Tdata,0x400000 -Wl,--default-symver "-Wl,-soname=%NAME%{000a0000}[%UID3:~2%].exe" -Wl,--entry=_E32Startup -Wl,-u,_E32Startup,%R%/urel/eexe.lib -o "%WORK%\%NAME%.exe.sym" "-Wl,-Map=%WORK%\%NAME%.exe.map" "%WORK%\obj\UnitTestsSymbian.o" %OBJECTS% -Wl,--start-group %R%/urel/usrt3_1.lib -Wl,--end-group %R%/lib/euser.dso %R%/lib/efsrv.dso %R%/lib/libc.dso %R%/lib/scppnwdl.dso %R%/lib/drtaeabi.dso %R%/lib/dfpaeabi.dso -lsupc++ -lgcc
if not "%errorlevel%"=="0" (echo linking failed & exit /b 1)

%SDK%\epoc32\tools\elf2e32.exe --sid=%UID3% --version=10.0 --capability=+none "--linkas=%NAME%{000a0000}[%UID3:~2%].exe" --fpu=softvfp --targettype=EXE "--output=%WORK%\%NAME%.exe" "--elfinput=%WORK%\%NAME%.exe.sym" --uid1=0x1000007a --uid2=0x00000000 --uid3=%UID3% --vid=0x00000000 --stack=0x10000 --codepaging=default --datapaging=default --compressionmethod=inflate --debuggable --libpath=%R%/lib
if not "%errorlevel%"=="0" (echo elf2e32 failed & exit /b 1)

set RINC=-I%E%/include -I%E%/include/mw -I%E%/include/platform/mw -I%E%/include/platform -I%E%/include/variant
%SDK%\epoc32\tools\sbs\win32\mingw\bin\cpp.exe -DLANGUAGE_sc -DLANGUAGE_SC -nostdinc -undef -Wno-trigraphs -D_UNICODE -include %E%/include/variant/Symbian_OS.hrh -DREBORN_UNIT_APP_FILE=\"%NAME%\" -DREBORN_UNIT_UID3=%UID3% %RINC% "%WORK%\tests\symbian\data\reborn_unit_reg.rss" -o "%WORK%\reg.rpp"
if not "%errorlevel%"=="0" (echo preprocessing the registration failed & exit /b 1)
%SDK%\epoc32\tools\rcomp.exe -m045,046,047 -u "-o%WORK%\%NAME%_reg.rsc" "-s%WORK%\reg.rpp"
if not "%errorlevel%"=="0" (echo rcomp failed & exit /b 1)

(
    echo ^&EN
    echo #{"Reborn unit tests %TAG%"},^(%UID3%^),1,0,0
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
copy /y "%NAME%.exe.sym" "%OUT%\%NAME%.elf" >nul || exit /b 1
echo built %OUT%\%NAME%.sisx
exit /b 0

rem Compiles one portable source (its path from the repository's root, without .cpp) and adds its object to OBJECTS.
:compile
set FILE=%1
set OBJ=%WORK%\obj\%FILE:\=_%.o
%PORTABLE% -c "%WORK%\%FILE%.cpp" -o "%OBJ%"
if not "%errorlevel%"=="0" (echo compiling %FILE% failed & exit /b 1)
set OBJECTS=%OBJECTS% "%OBJ%"
exit /b 0
