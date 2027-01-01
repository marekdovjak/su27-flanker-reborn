@echo off
rem Builds the portable unit tests, the headless simulation (tools\symbian\headless\) and the demo-track player
rem (tools\symbian\player\) for Symbian with compiler A,
rem GCCE4Symbian's GCC 14.2, against the Nokia Symbian Belle SDK 1.0, by the steps of the M0 programs
rem (tools/symbian/budget/build-gcc14.cmd; GCCE4Symbian's SDK headers fixed in a copy by
rem tools/symbian/probe/fix-gcce4symbian-headers.ps1). Runs natively on Windows 11 with the Symbian tools in C:\Symbian
rem (GCC 14.2 in C:\Symbian\gcc-14.2.0, the Qt SDK 1.2.1's Belle SDK in C:\Symbian\SymbianSR1Qt474, the keys in
rem C:\Symbian\keys: build.md "Building for Symbian"), else in the Symbian VM (the Nokia Belle SDK 1.0).
rem Results: build\symbian\reborn_unit_gcc14.sisx, reborn_headless_gcc14.sisx and reborn_player_gcc14.sisx, each with
rem its ELF and symbols beside it (.elf).
rem   build-gcc14.cmd player [debug]
rem only the player, for the work on it (the solution vs\symbian\; build.md "A Visual Studio solution for Symbian"): the
rem sources compiled where they lie, only what changed since the last time and several at a time
rem (tools\symbian\compile-changed.py; REBORN_JOBS, 4), with the debugger's information in the .elf alone. Its work folder is
rem build\symbian\player-gcc14. `debug`: -Og in place of -O2, into build\symbian\debug.
setlocal

set TAG=gcc14
set ONLY=
set OPTIMISE=-O2
if "%~1"=="" goto wanted
if /i not "%~1"=="player" (echo build-gcc14.cmd [player [debug]], not %1 & exit /b 2)
set ONLY=player
set OPTIMISE=-O2 -g
if /i "%~2"=="debug" set OPTIMISE=-Og -g
:wanted
if exist "C:\Symbian\gcc-14.2.0\bin\arm-none-symbianelf-g++.exe" if exist "C:\Symbian\SymbianSR1Qt474\epoc32\tools\elf2e32.exe" goto native
rem The VM: the Nokia Belle SDK 1.0, GCC copied from the host's share, the SDK's own preprocessor for the resource.
set SDK=C:\Nokia\devices\Nokia_Symbian_Belle_SDK_v1.0
set E=C:/Nokia/devices/Nokia_Symbian_Belle_SDK_v1.0/epoc32
set GCC=C:\gcc-14.2.0
if "%GCC14_SOURCE%"=="" set GCC14_SOURCE=Z:\gcce4symbian\gcc-14.2.0
set WORK=C:\reborn-build\unit-gcc14
set KEYS=C:\reborn-keys
set KEYNAME=reborn-dev
set SDKDEF=-D__Nokia_Symbian_Belle_SDK_v1_0__
set PRODUCT=%E%/include/variant/Symbian_OS.hrh
set RSSCPP=%SDK%\epoc32\tools\sbs\win32\mingw\bin\cpp.exe
goto paths_set
:native
rem Windows 11: the Qt SDK 1.2.1's Belle SDK (its product header in include\, not include\variant\), GCC's own
rem preprocessor for the resource (the SDK's cpp.exe crashes on Windows 11), the keys made by makekeys once.
set SDK=C:\Symbian\SymbianSR1Qt474
set E=C:/Symbian/SymbianSR1Qt474/epoc32
set GCC=C:\Symbian\gcc-14.2.0
set WORK=C:\reborn-build\unit-gcc14
set KEYS=C:\Symbian\keys
set KEYNAME=dev
rem The platform's define GCCE4Symbian's e32cmn.h asks for: the same Belle as the VM's SDK.
set SDKDEF=-D__Nokia_Symbian_Belle_SDK_v1_0__
set PRODUCT=%E%/include/symbian_os.hrh
set RSSCPP=%GCC%\bin\arm-none-symbianelf-cpp.exe -x c -P
:paths_set
set REPO=%~dp0..\..
set OUT=%REPO%\build\symbian
rem The project's version, from CMakeLists.txt's project(... VERSION x.y.z ...).
set VERSION=
for /f "tokens=3" %%v in ('findstr /b /c:"project(Su27FlankerReborn VERSION" "%REPO%\CMakeLists.txt"') do set VERSION=%%v
if "%VERSION%"=="" (echo the project's version not found in CMakeLists.txt & exit /b 1)

if not exist "%GCC%\bin\arm-none-symbianelf-g++.exe" (
    robocopy "%GCC14_SOURCE%" "%GCC%" /E /NFL /NDL /NJH /NJS /NP >nul
    if not exist "%GCC%\bin\arm-none-symbianelf-g++.exe" (echo GCC 14.2 not found in %GCC14_SOURCE% & exit /b 1)
)
set PATH=%GCC%\bin;%SDK%\epoc32\tools;%PATH%
if defined ONLY goto work_in_place

if exist "%WORK%" rmdir /s /q "%WORK%"
mkdir "%WORK%\obj" || exit /b 1
robocopy "%REPO%\src" "%WORK%\src" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the sources failed & exit /b 1)
robocopy "%REPO%\tests" "%WORK%\tests" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the tests failed & exit /b 1)
robocopy "%REPO%\tools\symbian\headless" "%WORK%\headless" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the headless program failed & exit /b 1)
robocopy "%REPO%\tools\symbian\player" "%WORK%\player" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the player failed & exit /b 1)
robocopy "%REPO%\tools\symbian\shared" "%WORK%\shared" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (echo copying the shared sources failed & exit /b 1)
set ROOT=%WORK%
set PLAYER=%WORK%\player
set SHARED=%WORK%\shared
goto work_set
:work_in_place
rem The Symbian tools take no spaces in a path.
for %%i in ("%REPO%") do set REPO=%%~fi
if not "%REPO%"=="%REPO: =%" (echo the repository's path has a space, which Symbian's tools do not take: %REPO% & exit /b 1)
set OUT=%REPO%\build\symbian
set WORK=%OUT%\player-gcc14
if /i "%~2"=="debug" set WORK=%OUT%\player-gcc14-debug
if /i "%~2"=="debug" set OUT=%OUT%\debug
set ROOT=%REPO%
set PLAYER=%REPO%\tools\symbian\player
set SHARED=%REPO%\tools\symbian\shared
if not exist "%WORK%\obj" mkdir "%WORK%\obj" || exit /b 1
del /q "%WORK%\*.rsp" "%WORK%\compile.txt" 2>nul
if exist "%WORK%\fix\gcce\gcce.h" goto headers_fixed
:work_set

rem GCCE4Symbian's replacements of e32cmn.h and gcce.h, fixed in a copy (the SDK is never written).
powershell -NoProfile -ExecutionPolicy Bypass -File "%REPO%\tools\symbian\probe\fix-gcce4symbian-headers.ps1" -Source "%GCC%\fixed_headers" -Destination "%WORK%\fix"
if not "%errorlevel%"=="0" (echo fixing the headers failed & exit /b 1)
:headers_fixed

rem ARM instructions of ARMv6, the phones' own processors (ARM11), not Thumb: a third less of the processor's time. A
rem word is read only from its own boundary (build.md "Building for Symbian").
set ARCH=-march=armv6 -mthumb-interwork -marm -mno-unaligned-access -mfloat-abi=soft
set DEFS=-D__MARM_INTERWORK__ -D_UNICODE -D__SYMBIAN32__ -D__EPOC32__ -D__MARM__ -D__EABI__ -D__MARM_ARMV5__ -D__GCCE__ -D__EXE__ -DNDEBUG %SDKDEF% -D__PRODUCT_INCLUDE__=\"%PRODUCT%\"
set SYSINC=-I%WORK%/fix -I%E%/include -I%E%/include/mw -I%E%/include/platform/mw -I%E%/include/platform -I%E%/include/variant
set PREINC=-include %WORK%/fix/gcce/gcce.h
set CXX=arm-none-symbianelf-g++ -std=c++20 %OPTIMISE% -Wall -Wno-unknown-pragmas -Wno-psabi -ffp-contract=off -Werror=address-of-packed-member %ARCH% %DEFS%

rem The portable libraries, their tests and the headless program's portable part: no exceptions, no RTTI, only the
rem compiler's own (freestanding) headers; warnings are errors here (not in the Symbian part: the SDK's own headers
rem warn).
set PORTABLE=%CXX% -Wextra -Werror -fno-exceptions -fno-rtti -DREBORN_TEST_MINIMAL -DREBORN_VERSION=\"%VERSION%\" -I%ROOT%/src -I%ROOT%/tests -I%SHARED%
rem The objects go into response files (cmd's line is limited to 8,191 characters): lib.rsp, tests.rsp, headless.rsp.
set LIST=%WORK%\lib.rsp
for %%f in (src\data\Sha256 src\data\GameFiles src\data\PeImage src\data\FsimTables src\data\Library src\data\FileLookup src\data\Palette src\data\Pcx src\data\Picture src\data\Font src\data\Trace src\data\TraceCompare src\data\GameText src\data\MissionSummary src\data\SharedFile src\menu\MissionList src\menu\SettingsPages src\menu\ControlsPage src\menu\DebriefingPage src\menu\SharePage src\menu\Encyclopedia src\menu\EncyclopediaPage src\menu\Menu src\ui\Font src\ui\Canvas src\ui\GlyphAtlas src\ui\TextArea src\ui\Ui src\data\TraceKeys src\data\Frame src\data\FrameCompare src\data\FrameManifest src\data\Mission src\data\Debriefing src\data\DebriefingSummary src\data\TrackSteps src\data\TrackWriter src\data\MissionWriter src\data\Corrections src\data\Controls src\data\EditorTables src\data\TechTexts src\data\Map src\data\MirrorFile src\sim\Ground src\data\SimTables src\data\ObjectKinds src\data\GroundUnitTypes src\data\WeaponTables src\data\Model src\data\Symbol src\data\PictureTables src\data\TimeOfDay src\data\HudLayout src\data\Settings src\data\ProgramSettings src\data\JoystickCalibration src\data\FrameTimes src\data\Png src\data\ViewTables src\data\OverlayTables src\data\MapTables src\data\InstrumentTables src\data\Sound src\sim\ObjectList src\sim\Events src\sim\GameData src\sim\MapCells src\sim\GroundObjects src\sim\UnitChannel src\sim\UnitMount src\sim\GroundUnitSteps src\sim\Airfields src\sim\Stations src\sim\FlightGroup src\sim\Atmosphere src\sim\Engines src\sim\Controls src\sim\Aircraft src\sim\RemoteAircraft src\sim\Collision src\sim\AiAircraft src\sim\AiAttack src\sim\AiCombat src\sim\AiDefence src\sim\AiFlight src\sim\AiMessages src\sim\AiModes src\sim\AiPursuit src\sim\AiWeapons src\sim\Navigation src\sim\FireControl src\sim\FireControlRadar src\sim\FireControlAim src\sim\BombFall src\sim\GroundRay src\sim\GunLead src\sim\SeekerPick src\sim\PlayerAircraft src\sim\PlayerStep src\sim\PlayerRegimes src\sim\PlayerCommand src\sim\PlayerMessages src\sim\SideContacts src\sim\Sensors src\sim\Radio src\sim\RadarScreenContacts src\sim\Input src\sim\Joystick src\sim\Keys src\sim\Trail src\sim\Effect src\sim\MovingObject src\sim\Weapon src\sim\Shell src\sim\DropBody src\sim\GuidedBody src\sim\TerrainAhead src\sim\WeaponStore src\sim\SmokePlume src\sim\EjectionSeat src\sim\Hits src\sim\DebriefingLog src\sim\TrackPlayer src\sim\FrameClock src\sim\World src\sim\TraceRecorder src\sim\HeadlessFlight src\sim\TimeOfDay src\scene\Views src\scene\ChaseView src\scene\TowerView src\scene\MapView src\scene\Mirrors src\scene\FlightViews src\scene\ScreenPalette src\scene\FrameSnapshot src\scene\Scene src\scene\TextFormat src\scene\Overlay src\scene\OverlayData src\scene\Hud src\scene\HudModes src\scene\Instruments src\scene\RadarScreen src\scene\Padlock src\scene\Overlay2D src\scene\ObjectModels src\scene\TerrainBlocks src\scene\ModelColours src\scene\ModelParts src\scene\PictureLooks src\scene\PoseSmoothing src\render\classic\Rasteriser src\render\classic\RasteriserFill src\render\classic\RasteriserBlit src\render\classic\Camera src\render\classic\Clipper src\render\classic\DrawList src\render\classic\OverlayDraw src\render\classic\SmallOverlay src\render\classic\Primitives src\render\classic\WorldDraw src\render\classic\WorldObjects src\render\classic\WorldTrails src\render\classic\WorldSmoke src\render\classic\Shading src\render\classic\FlightPictures src\render\classic\ScreenPicture src\render\classic\PicturePlace src\render\classic\SmoothPicture src\render\classic\ConvexTiles src\render\classic\SpanCopy src\scene\GlyphTrace src\scene\GroundMeshes src\scene\CockpitSides src\scene\OutsideLook src\scene\Notice src\scene\LateFlight src\render\modern\PictureFade src\render\modern\ModernCamera src\render\modern\SkyBackdrop src\render\modern\Stars src\render\modern\SmoothMotion src\render\modern\OverlayLayout src\render\modern\ModelMeshes src\render\modern\ModernObjects src\render\modern\GatheredObjects src\render\modern\GroundCells src\render\modern\HillRelief src\render\modern\SeaLook src\render\modern\SmokeLook src\render\modern\FlameLook src\render\modern\CloudLook src\render\modern\ShadowGround src\render\modern\PackedCorners src\render\modern\PictureTiles src\audio\SampleRoutines src\audio\SoundBank src\audio\OriginalSound src\audio\ModernSound src\audio\FlightSound src\audio\SoundRecording src\scene\GamepadControls src\scene\TouchControls src\scene\TouchLayout src\scene\TouchLettering src\scene\TouchPicture src\scene\VirtualStick src\scene\MenuScene) do (
    call :compile %%f || exit /b 1
)
rem What draws through OpenGL ES 2.0: the player alone links it (its GlFunctions gives the layer the phone's functions).
set LIST=%WORK%\gl.rsp
for %%f in (src\render\gl\Gl src\render\gl\MeshParts src\render\ui\UiPainter src\render\touch\TouchPainter src\render\modern\ModernRenderer src\render\modern\ModernOverlay src\render\modern\ModernGround src\render\modern\ObjectPainter src\render\modern\SmokePainter) do (
    call :compile %%f || exit /b 1
)
if defined ONLY goto player_sources
set LIST=%WORK%\tests.rsp
for %%f in (tests\unit\TestRunner tests\unit\BuildTests tests\unit\core\X86Tests tests\unit\core\FixedMathTests tests\unit\core\RandomTests tests\unit\core\PoseTests tests\unit\data\Sha256Tests tests\unit\data\FsimTablesTests tests\unit\data\LibraryTests tests\unit\data\PictureTests tests\unit\data\FontTests tests\unit\data\TraceTests tests\unit\data\TraceCompareTests tests\unit\data\MissionTests tests\unit\data\MissionSummaryTests tests\unit\data\DebriefingSummaryTests tests\unit\data\TechTextsTests tests\unit\ui\FontTests tests\unit\ui\UiTests tests\unit\menu\MissionListTests tests\unit\menu\MenuTests tests\unit\menu\EncyclopediaTests tests\unit\menu\SettingsPagesTests tests\unit\data\TrackWriterTests tests\unit\data\MapTests tests\unit\sim\GroundTests tests\unit\data\SimTablesTests tests\unit\data\GroundUnitTypesTests tests\unit\data\WeaponTablesTests tests\unit\data\ObjectKindsTests tests\unit\sim\WorldTests tests\unit\sim\AiAircraftTests tests\unit\sim\AiCombatTests tests\unit\sim\GroundObjectsTests tests\unit\sim\SensorsTests tests\unit\sim\UnitFireTests tests\unit\sim\NavigationTests tests\unit\sim\FireControlTests tests\unit\sim\KeysTests tests\unit\sim\TrailTests tests\unit\sim\EffectTests tests\unit\sim\WeaponsTests tests\unit\sim\EjectionSeatTests tests\unit\sim\HitsTests tests\unit\sim\DebriefingTests tests\unit\sim\FlightModelTests tests\unit\sim\JoystickTests tests\unit\data\TraceKeysTests tests\unit\data\ProgramFilesTests tests\unit\data\FrameTests tests\unit\data\FrameCompareTests tests\unit\data\ModelTests tests\unit\data\PictureDataTests tests\unit\data\InstrumentTablesTests tests\unit\render\RasteriserTests tests\unit\render\CameraTests tests\unit\render\ClipperTests tests\unit\render\DrawListTests tests\unit\render\ScreenPictureTests tests\unit\render\SmallOverlayTests tests\unit\render\PicturePlaceTests tests\unit\render\SmoothPictureTests tests\unit\render\ConvexTilesTests tests\unit\render\WorldDrawTests tests\unit\render\WorldObjectsTests tests\unit\scene\ViewsTests tests\unit\scene\OverlayTests tests\unit\scene\PictureDataTests tests\unit\scene\SmoothingTests tests\unit\scene\GlyphTraceTests tests\unit\scene\HudWorldTests tests\unit\scene\HudModesTests tests\unit\scene\InstrumentsTests tests\unit\scene\PadlockTests tests\unit\scene\WeaponViewsTests tests\unit\scene\OtherViewsTests tests\unit\scene\MapViewTests tests\unit\scene\GroundMeshesTests tests\unit\scene\CockpitSidesTests tests\unit\scene\OutsideLookTests tests\unit\scene\MenuSceneTests tests\unit\render\ModernCameraTests tests\unit\render\SmoothMotionTests tests\unit\render\OverlayLayoutTests tests\unit\render\ModernObjectsTests tests\unit\audio\AudioTests tests\unit\scene\GamepadControlsTests tests\unit\scene\TouchControlsTests) do (
    call :compile %%f || exit /b 1
)
set LIST=%WORK%\headless.rsp
call :compile headless\HeadlessRun || exit /b 1
:player_sources
set LIST=%WORK%\player.rsp
for %%f in (player\PlayerRun player\PlayerMenu player\ModelBook player\PagePainter player\LiveScene player\ModernFlight player\PlayerControls player\PlayerSound player\PlayerKeys player\HandScript player\TouchLayer src\app\VirtualJoystick) do (
    call :compile %%f || exit /b 1
)
set LIST=%WORK%\shared.rsp
call :compile shared\FlightIo || exit /b 1

rem The Symbian parts, as Raptor compiles user code (exceptions on, the SDK's gcce.h first).
set SYMBIAN=%CXX% -fexceptions -D__SUPPORT_CPP_EXCEPTIONS__ %PREINC% %SYSINC% -I%ROOT%/tests -I%SHARED%
if defined ONLY goto player_parts
set MORE=-DREBORN_UNIT_TAG=\"%TAG%\"
call :symbian tests\symbian\UnitTestsSymbian || exit /b 1
set MORE=-DREBORN_HEADLESS_TAG=\"%TAG%\"
call :symbian headless\HeadlessSymbian || exit /b 1
:player_parts
set MORE=-DREBORN_PLAYER_TAG=\"%TAG%\" -DREBORN_PLAYER_UID3=0xE527000E
call :symbian player\PlayerSymbian || exit /b 1
set MORE=
for %%f in (player\ScreenGl player\GlFunctions player\SoundStream player\SoundSpeaker shared\SymbianIo shared\AppWindow) do (
    call :symbian %%f || exit /b 1
)

if not exist "%KEYS%\%KEYNAME%.key" (echo the key %KEYS%\%KEYNAME%.key is missing: build.md "Building for Symbian" & exit /b 1)
if not exist "%OUT%" mkdir "%OUT%"
if not defined ONLY goto programs
rem What was gathered is compiled now; 10: nothing changed and the package is newer than all of it.
python -I "%REPO%\tools\symbian\compile-changed.py" "%WORK%\compile.txt" "%OUT%\reborn_player_gcc14.sisx" "%~f0" "%ROOT%\tests\symbian\data\reborn_unit_reg.rss"
if "%errorlevel%"=="10" exit /b 0
if not "%errorlevel%"=="0" exit /b 1
goto player_program
:programs
set PORTOBJ="@%WORK%\lib.rsp" "@%WORK%\tests.rsp"
set MORELIBS=
call :program reborn_unit_gcc14 0xE527000A "Reborn unit tests %TAG%" "%WORK%\obj\UnitTestsSymbian.o" || exit /b 1
set PORTOBJ="@%WORK%\lib.rsp" "@%WORK%\shared.rsp" "@%WORK%\headless.rsp" "%WORK%\obj\SymbianIo.o"
set MORELIBS=%E%/release/armv5/lib/hal.dso
call :program reborn_headless_gcc14 0xE527000C "Reborn headless %TAG%" "%WORK%\obj\HeadlessSymbian.o" || exit /b 1
:player_program
set PORTOBJ="@%WORK%\lib.rsp" "@%WORK%\shared.rsp" "@%WORK%\player.rsp" "@%WORK%\gl.rsp" "%WORK%\obj\ScreenGl.o" "%WORK%\obj\GlFunctions.o" "%WORK%\obj\SoundStream.o" "%WORK%\obj\SoundSpeaker.o" "%WORK%\obj\SymbianIo.o" "%WORK%\obj\AppWindow.o"
set MORELIBS=%E%/release/armv5/lib/hal.dso %E%/release/armv5/lib/ws32.dso %E%/release/armv5/lib/fbscli.dso %E%/release/armv5/lib/apgrfx.dso %E%/release/armv5/lib/libegl.dso %E%/release/armv5/lib/libglesv2.dso %E%/release/armv5/lib/mediaclientaudiostream.dso %E%/release/armv5/lib/remconcoreapi.dso %E%/release/armv5/lib/remconinterfacebase.dso
call :program reborn_player_gcc14 0xE527000E "Reborn player %TAG%" "%WORK%\obj\PlayerSymbian.o" || exit /b 1
exit /b 0

rem Compiles one portable source (its path from the work folder, without .cpp) and adds its object to LIST's response
rem file (forward slashes: GCC reads a backslash there as an escape).
:compile
set FILE=%1
set OBJ=%WORK%\obj\%FILE:\=_%.o
rem What only the picture is made of counts by the processor's floating-point unit (cmake\RebornLibraries.cmake,
rem PICTURE_FLOATS: src\scene, src\render\modern and src\audio).
set FLOATS=
if "%FILE:~0,10%"=="src\scene\" set FLOATS=-mfpu=vfpv2 -mfloat-abi=softfp
if "%FILE:~0,18%"=="src\render\modern\" set FLOATS=-mfpu=vfpv2 -mfloat-abi=softfp
if "%FILE:~0,10%"=="src\audio\" set FLOATS=-mfpu=vfpv2 -mfloat-abi=softfp
set COMMAND=%PORTABLE% %FLOATS%
call :one || exit /b 1
set OBJF=%OBJ:\=/%
>>"%LIST%" echo "%OBJF%"
exit /b 0

rem Compiles one source of a program's Symbian part, with MORE's words; its object under its own name alone.
:symbian
set FILE=%1
set OBJ=%WORK%\obj\%~n1.o
set COMMAND=%SYMBIAN% %MORE%

rem FILE by COMMAND into OBJ: now, or with the player alone written down for compile-changed.py.
:one
set SOURCE=%ROOT%\%FILE%.cpp
if "%FILE:~0,7%"=="player\" set SOURCE=%PLAYER%\%FILE:~7%.cpp
if "%FILE:~0,7%"=="shared\" set SOURCE=%SHARED%\%FILE:~7%.cpp
if defined ONLY goto gather
%COMMAND% -c "%SOURCE%" -o "%OBJ%"
if not "%errorlevel%"=="0" (echo compiling %FILE% failed & exit /b 1)
exit /b 0
:gather
>>"%WORK%\compile.txt" echo %OBJ%
>>"%WORK%\compile.txt" echo %SOURCE%
>>"%WORK%\compile.txt" echo %COMMAND%
exit /b 0

rem Links, converts, registers, packs and signs one program:
rem   :program NAME UID3 "CAPTION" SYMBIAN_OBJECT, with PORTOBJ (the portable objects) and MORELIBS set
rem Open C's libc.dso: the compiler calls memcmp and memcpy for the portable code's comparisons and copies.
:program
set NAME=%~1
set UID3=%~2
set CAPTION=%~3
set MAINOBJ=%~4
set R=%E%/release/armv5
arm-none-symbianelf-g++ %ARCH% -Wl,-Ttext,0x8000 -Wl,--no-undefined -nodefaultlibs -Wl,-shared -Wl,-Tdata,0x400000 -Wl,--default-symver "-Wl,-soname=%NAME%{000a0000}[%UID3:~2%].exe" -Wl,--entry=_E32Startup -Wl,-u,_E32Startup,%R%/urel/eexe.lib -o "%WORK%\%NAME%.exe.sym" "-Wl,-Map=%WORK%\%NAME%.exe.map" "%MAINOBJ%" %PORTOBJ% -Wl,--start-group %R%/urel/usrt3_1.lib -Wl,--end-group %R%/lib/euser.dso %R%/lib/efsrv.dso %MORELIBS% %R%/lib/libc.dso %R%/lib/scppnwdl.dso %R%/lib/drtaeabi.dso %R%/lib/dfpaeabi.dso -lsupc++ -lgcc
if not "%errorlevel%"=="0" (echo linking %NAME% failed & exit /b 1)

%SDK%\epoc32\tools\elf2e32.exe --sid=%UID3% --version=10.0 --capability=+none "--linkas=%NAME%{000a0000}[%UID3:~2%].exe" --fpu=softvfp --targettype=EXE "--output=%WORK%\%NAME%.exe" "--elfinput=%WORK%\%NAME%.exe.sym" --uid1=0x1000007a --uid2=0x00000000 --uid3=%UID3% --vid=0x00000000 --stack=0x10000 --codepaging=default --datapaging=default --compressionmethod=inflate --debuggable --libpath=%R%/lib
if not "%errorlevel%"=="0" (echo elf2e32 failed for %NAME% & exit /b 1)

set RINC=-I%E%/include -I%E%/include/mw -I%E%/include/platform/mw -I%E%/include/platform -I%E%/include/variant
%RSSCPP% -DLANGUAGE_sc -DLANGUAGE_SC -nostdinc -undef -Wno-trigraphs -D_UNICODE -include %PRODUCT% -DREBORN_UNIT_APP_FILE=\"%NAME%\" -DREBORN_UNIT_UID3=%UID3% %RINC% "%ROOT%\tests\symbian\data\reborn_unit_reg.rss" -o "%WORK%\%NAME%_reg.rpp"
if not "%errorlevel%"=="0" (echo preprocessing the registration of %NAME% failed & exit /b 1)
%SDK%\epoc32\tools\rcomp.exe -m045,046,047 -u "-o%WORK%\%NAME%_reg.rsc" "-s%WORK%\%NAME%_reg.rpp"
if not "%errorlevel%"=="0" (echo rcomp failed for %NAME% & exit /b 1)

(
    echo ^&EN
    echo #{"%CAPTION%"},^(%UID3%^),1,0,0
    echo %%{"Su-27 Flanker Reborn"}
    echo :"Su-27 Flanker Reborn"
    echo [0x20022E6D], 0, 0, 0, {"Symbian3ProductID"}
    echo "%WORK%\%NAME%.exe" - "!:\sys\bin\%NAME%.exe"
    echo "%WORK%\%NAME%_reg.rsc" - "!:\private\10003a3f\import\apps\%NAME%_reg.rsc"
) > "%WORK%\%NAME%.pkg"
pushd "%WORK%" || exit /b 1
makesis "%NAME%.pkg" "%NAME%.sis" || (popd & echo makesis failed for %NAME% & exit /b 1)
signsis -s "%NAME%.sis" "%NAME%.sisx" "%KEYS%\%KEYNAME%.cer" "%KEYS%\%KEYNAME%.key" || (popd & echo signsis failed for %NAME% & exit /b 1)
popd
copy /y "%WORK%\%NAME%.sisx" "%OUT%\" >nul || exit /b 1
copy /y "%WORK%\%NAME%.exe.sym" "%OUT%\%NAME%.elf" >nul || exit /b 1
echo built %OUT%\%NAME%.sisx
exit /b 0
