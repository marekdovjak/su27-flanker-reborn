# Setting up a machine

## Overview

What a development PC needs, in order, with a check after each part: the Windows host (the game's build, the
agents' tools), Symbian's two compilers (B in WSL, A in the Windows 7 VM), the phones over CODA, the emulator, and
the Mac for macOS and the Apple devices, and Android. State: Windows and Symbian as used in M0 and M1;
the Mac, the iPad and the iPhone as used in M7; Android in the emulator and on a tablet.

## Scope

Owns: what to install on a machine, where it goes, what is copied from another machine and what never leaves one,
and how to check each part. Does not own: how to build and test the game (`build.md`), how the Symbian toolchains,
CODA and the emulator work and their traps (`architecture.md` "Building for Symbian"), the decisions behind them
(`decisions.md`).

## Key Files

- `tools/msvc.cmd` — the Visual Studio environment for a command (`build.md`).
- `tools/android/common.sh` — finds Android's SDK, NDK and Java on the machine; `tools/android/emulator.sh` — this
  project's virtual devices.
- `tools/symbian/vm/setup-vm.ps1` — registers and prepares the Symbian VM on a PC.
- `tools/symbian/vm/install-autostart.cmd` — starts the VM's command runner at every logon.

## What never goes into the repository or to anyone

- The game's files and anything made from them (`.claude/rules/original.md`).
- Nokia's SDKs, the Windows 7 VM, Carbide, PC Suite: Nokia's and Microsoft's; they move from one of Marek's machines
  to another, never into the repository or a published image.
- The phones' firmware (the emulator's input) and its imports in `~/.symbian/firmware`.
- The signing keys: A's self-signed key in the VM (`C:\reborn-keys`), B's identity `reborn-dev` in WSL
  (`~/.symbian/signing`). Each machine makes its own: a phone takes any self-signed package. An update of a program
  installed with another machine's key may be refused (**guess**, not tried): then the old one is removed first.
- The machine's own notes for agents: `.claude/rules/local-*.md`, `.claude/local/`, `.claude/settings.local.json`.

## Windows: the host

1. **Git**, and the repository cloned.
2. **Visual Studio 2022 or later** with the C++ desktop workload (its CMake and Ninja are used). Building and testing:
   `build.md` "Building on Windows". Check: `tools\msvc.cmd ctest --preset windows-msvc-x64-debug` passes.
   For the package for Windows on ARM also its component "MSVC Build Tools for ARM64/ARM64EC (Latest)"
   (`Microsoft.VisualStudio.Component.VC.Tools.ARM64`, about 1 GB to download, 3.2 GB on the disk), by the Visual Studio
   Installer. Check: `tools\msvc-arm64.cmd cmake --preset windows-msvc-arm64` ends with 0.
3. **Python 3** (the Microsoft Store's or python.org's) for the tools in `tools/symbian/` (`coda.py`, `compare.py`,
   `e32_debuggable.py`); run with `-I`.
4. **Git Bash** (comes with Git) for the `.sh` tools run from Windows (`tools/symbian/vm/send.sh`,
   `run-on-phone.sh`).
5. **For the agents** (optional): Claude Code; the Codex CLI (`codex`) for the reviews of the implement-plan skill.

## Linux: Docker in WSL

The whole program for Linux is built and tested in a container (`build.md` "Building for Linux"), so WSL needs Docker alone
(`docker run hello-world` works for the user without `sudo`); the image is built by the first `tools/check.sh --only
linux-app` (about 3 GB, a few minutes, from Debian's servers).

To see the program in a window on Windows' own screen, with its sound, WSL (WSLg) needs what a desktop has and a bare Ubuntu
lacks; Marek's command, for it asks for the password: `sudo apt-get install -y libgl1 libegl1 libgles2 libpulse0
libdecor-0-plugin-1-gtk zenity`. The graphics card then draws with `GALLIUM_DRIVER=d3d12` set
(**tried** by Marek 2026-12-31 with the package: the window and the sound).

**A button in Windows' taskbar and no window**, with `[WARN:COPY MODE]` in its title: a fault of WSL's own, not the program's
(**seen** 2026-12-31 with WSL 2.7.14). WSLg got no memory shared with Windows (`/mnt/wslg/weston.log`:
`rdp_allocate_shared_memory: Failed to open`), and the windows of all Linux programs stay empty, by X11 and by Wayland; the
program draws all the same. `wsl --update`, then `wsl --shutdown` cured it here: WSL 3.0.5 shows the window (microsoft/WSL
issue 41903 says solved in 3.0.3).

## Symbian, compiler B: symbian-platform in WSL

The main Symbian build (`decisions.md`). Everything lives in the WSL user's home, nothing in the repository.

1. **WSL 2 with Ubuntu** (24.04): `wsl --install -d Ubuntu-24.04` (or `Ubuntu`); the scripts run in the default
   distribution (`wsl.exe -e`), so it is the default one (`wsl -l -v` marks it with `*`). A user with a password (sudo asks for it; agents do
   not type it: the commands with `sudo` are Marek's).
2. **Python's venv**: `sudo apt-get install -y python3-venv`, then `python3 -m venv ~/symbian/venv` and
   `~/symbian/venv/bin/pip install symbian-platform` (the version the M0 work used: 0.3.0).
3. **Its native SDK**: the release asset `symbian-sdk-<version>-linux-x86_64.tar.gz` of
   github.com/hpnkv/symbian-platform (about 330 MB) unpacked into `~/symbian/sdk`, so that `~/symbian/sdk/bin/cmake`,
   `~/symbian/sdk/bin/ninja` and `~/symbian/sdk/cmake/symbian-arm.cmake` exist (the build scripts expect these paths;
   `SYMBIAN_SDK` and `SYMBIAN_VENV` point elsewhere).
4. **Signing**: nothing to do; the first build makes the identity `reborn-dev` (`symbian signing create`).
5. **The packager** (`symbian package`) finds the SDK by its manifest: the build scripts give it
   `SYMBIAN_SDK_MANIFEST=<the SDK>/sdk.json` themselves, so nothing is set up (without it, on a machine where `symbian
   sdk install` never ran: "Install a local SDK with symbian sdk install or pass --sdk").
6. **Check**: `wsl.exe -e bash tools/symbian/probe/build-clang.sh` (from Git Bash with
   `MSYS_NO_PATHCONV=1`, the path as `/mnt/c/...`) ends with `built .../build/symbian/reborn_probe_clang.sisx`.

### The emulator, EKA2L1

1. `sudo apt-get install -y libopengl0` (its Qt front end needs `libOpenGL.so.0`; without it the install fails
   with exit status 127). Its window shows on the Windows desktop through WSLg (Windows 11 has it).
2. `symbian emu install`. If it fails, the same file by hand: the release asset
   `symbian-emulator-<version>-linux-x86_64.tar.gz` of github.com/hpnkv/symbian-platform (about 126 MB), then
   `symbian emu install --archive <file> --sha256 <its digest from the release>`. Check: `symbian emu doctor` says
   "Sdk compatible: Yes".
3. **Firmware**: the official firmware files of one of the player's own phones (the `.vpl` with its `.fpsx`, `.dcp`
   and `_signature.bin`, as Nokia's flashing tools had them), unpacked in WSL (for example `~/reborn-firmware/e7`),
   then `symbian firmware import --vpl <the .vpl> --name e7-belle-refresh --use global --timeout 1800`. M0 used the
   E7's RM-626 111.040.1511; symbian-platform also knows the 808 (RM-807 113.010.1508). CODA cannot copy a phone's
   drive Z:, so a phone is no source of firmware.
4. **Check**: `tools/symbian/emu/run-in-emulator.sh e7-belle-refresh build/symbian/reborn_crash_clang.sisx
   reborn_crash_clang.exe 30 build/emu/check log` (in WSL, from the repository) shows the five `RDebug` lines in
   `build/emu/check/run.log` and ends with 0.

## Symbian, compiler A: GCC 14.2 on Windows 11 (or in the Windows 7 VM)

The second build. **Natively on Windows 11** (no VM): the Symbian tools in `C:\Symbian`, as Marek's own Symbian
devkit sets them up: GCCE4Symbian's GCC 14.2 in `C:\Symbian\gcc-14.2.0`, the Qt SDK 1.2.1's Belle SDK in
`C:\Symbian\SymbianSR1Qt474` (its `epoc32\tools` with `elf2e32`, `makesis`, `signsis`, `rcomp`), the self-signed keys
`C:\Symbian\keys\dev.key` and `dev.cer` (made once by the SDK's `makekeys`). `tests/symbian/build-gcc14.cmd` and
`tools/check.sh` use them when they are there (**verified** 2026-12-20: built, and passing in EKA2L1). Without
them, the VM below; the official toolchain (GCCE 4.4, Carbide) lives in the same VM.

1. **VirtualBox** on the PC.
2. **The VM**: its folder (`W7.vbox` and the disks, with the Nokia Belle, Symbian^3 and S60 5th Edition SDKs, Perl,
   Carbide, PC Suite) copied from Marek's other machine; the folder of the Symbian dev tools too, if wanted.
3. The VM shut down: `tools\symbian\vm\setup-vm.ps1 -Vbox <W7.vbox> [-DevTools <folder>]` (16 GB, 6 CPUs; the
   repository as `R:`, the dev tools as `T:`). Then in the VM once: Win+R, `R:\tools\symbian\vm\runner.cmd`, and
   through the runner `R:\tools\symbian\vm\install-autostart.cmd`, so the runner starts at every logon.
4. **GCC 14.2**: GCCE4Symbian's `gcc-14.2.0_win32.zip` (SourceForge) unpacked into a folder the VM sees (a shared
   folder); the build scripts copy it once to `C:\gcc-14.2.0` from `GCC14_SOURCE` (default
   `Z:\gcce4symbian\gcc-14.2.0`; set `GCC14_SOURCE` in the command for another place).
5. **The signing key**: `tools/symbian/build-hello.cmd` through the runner once makes `C:\reborn-keys`.
6. **USB**: the VM's USB filters for the phones off (`VBoxManage usbfilter modify <n> --target W7 --active no`), so
   the phones stay with the host; the work goes over WLAN or the host's USB.
7. **Check**: `printf 'call R:\\tools\\symbian\\probe\\build-gcc14.cmd\n' | tools/symbian/vm/send.sh probe 600`
   ends with 0 and leaves `build/symbian/reborn_probe_gcc14.sisx`. The runner takes a command within seconds; when it
   does not for a minute, its window in the VM has stopped: close it and start `runner.cmd` again.

## The phones

1. **CODA** on each phone (`public_coda_installer_1-0-6_build1_signed.sis`, Nokia-signed), its connection set to
   WLAN; it shows the address, the port is 1534. The PC and the phone on the same network. Or over USB, when the
   phone's WLAN drops: Nokia's cable driver on Windows, the phone in "Nokia Suite" mode, CODA's connection set to USB,
   `python -I tools/symbian/coda/usb_bridge.py COM3` left running (the number of "Nokia ... USB Serial Port" in the
   Device Manager), and 127.0.0.1:1534 as the address everywhere below (`architecture.md` "Running on the phone
   without hands: CODA").
   Which phone answers: `coda.py <address>:1534 call SymbianOSData getHalInfo '["EMachineUid"]'` gives 0x2002BF96 on the E7,
   0x20029A6F on the X7, 0x2003AB64 on the 808, 0x20029A73 on the N8, 0x20023767 on the E6, 0x2002BF94 on the 701 (read
   2026-12-29).
2. **Self-signed packages**: each phone needs ROMPatcher with the InstallServer patch on (on the 808 it also lets the
   unsigned debuggable packages of B install). A phone that restarted (an empty battery) has it off until ROMPatcher
   applies it again: set the patch to apply at start, or the install fails with "Certificate is invalid or expired".
3. **The display lock** at its longest (5 minutes): a locked phone gives the program no focus (the window tests stop).
4. **Check**: `python -I tools/symbian/coda/coda.py <address>:1534 hello` lists the phone's services;
   `tools/symbian/probe/run-on-phone.sh <address>:1534 <name>` installs and runs both probes and compares them with
   the PC (`build/probe/host/msvc-x64.txt` first, from the probe's host build).
   **Tidying up**: the project's programs are packages with UIDs `E5270001`..`E5270011`;
   `coda.py <address>:1534 uninstall E5270001 E5270002 ...` removes them (CODA's SymbianInstall `uninstall`, the UID as
   eight hex digits; one not installed is skipped); the checks install what they run again.
5. **The game's files on the memory card** (allowed by Marek, 2026-12-19, `decisions.md`): in
   `E:\Data\Su27FlankerReborn\Game\`, laid out as the PC's game folder (`architecture.md` "Data": the program's
   folders on Symbian). `tools/symbian/headless/run-flights.sh phone` puts there only what the flights need (the five
   libraries, the cockpit's pictures and `su27.ini`, the flights' files in `MISSION\`, the budget's `TB_VS_MB`
   tracks among them, by their own names), when missing or of another size, through CODA (which makes the
   folders); nothing else on the card is touched. Never into the repository.

## A Mac

A Mac on the network builds; the agents stay on the Windows PC (`architecture.md` "Building for the Mac and the Apple
devices"). It builds and tests with Apple Clang (`tools/check.sh --mac`, `build.md` "The local check") and makes the
player's package (`tools/package-mac.sh`, `build.md` "The package"), and builds the
application for the iPad and the iPhone.

1. **Remote Login** on (System Settings, General, Sharing) and the PC's key in the Mac user's
   `~/.ssh/authorized_keys`, once with the Mac's password, typed by Marek:
   `type $env:USERPROFILE\.ssh\id_ed25519.pub | ssh USER@HOST "mkdir -p ~/.ssh && chmod 700 ~/.ssh && cat >> ~/.ssh/authorized_keys && chmod 600 ~/.ssh/authorized_keys"`.
   The Mac's address and user go into the machine's local notes, never into the repository.
2. **Xcode** (or only its command-line tools: `xcode-select --install`): Apple Clang.
3. **CMake and Ninja** without administrator rights: `python3 -m pip install --user "cmake>=3.28" ninja` (Xcode's
   Python) and the folder `$(python3 -m site --user-base)/bin` put on the `PATH` in `~/.zprofile`.
4. **Check**: `ssh USER@HOST 'zsh -lc "clang --version; cmake --version; ninja --version"'`, then
   `bash tools/check.sh --only mac --mac USER@HOST`. The check copies the reference traces (about 47 GB with
   M6g's survey, once: later only what changed) and the game's own files (not the shim's, the CD's music or the intro) to
   `~/reborn-check/` on the Mac, the game only when it changed: the Mac is Marek's own machine, and the files never leave it.

For its screen: the tests that open a window need somebody signed in there, the Mac awake and its screen unlocked: behind
a locked screen no window is drawn, a flight in one stands still and its test ends at its time limit. The check asks
(`ioreg`, `IOConsoleLocked`), leaves these tests out behind a locked screen and says so under its line of the table.

For the iPad and the iPhone: Xcode with iOS's SDK, the device paired with it and in its developer mode; for a device, a
development certificate in the keychain and a profile that names the device, made and downloaded by the account's owner
(`build.md` "The application on the iPad and the iPhone"). A device must be unlocked for a launch from the Mac, not for
an installation or a copy of its files.

## Android

On Windows; nothing here needs an administrator once the SDK is installed. The scripts in `tools/android/` find each part
in its usual place or by the variable named.

1. **Android's SDK** (`ANDROID_HOME`): platform tools (`adb`), build tools 35 or later (`aapt2`, `d8`, `zipalign`,
   `apksigner`), a platform (`android.jar`), the emulator and a system image for x86-64 (Android 15 and 17 are tried; the newest
   there is gets used, also one with Google's shop: no root is needed). Visual Studio's
   setup for .NET MAUI brings all of these (`C:\Program Files (x86)\Android\android-sdk`), Android Studio its own
   (`%LOCALAPPDATA%\Android\Sdk`).
2. **The NDK** (`ANDROID_NDK_HOME`), release 28 or later (r30 is used): in the SDK's `ndk\` or in `~/Android/ndk/`,
   unpacked from Google's zip.
3. **Java 17 or later** (`JAVA_HOME`): Visual Studio's (`C:\Program Files\Android\openjdk\`) or Android Studio's.
4. **The processor's virtualisation** for the emulator: "Windows Hypervisor Platform" among Windows' features;
   `emulator -accel-check` says whether it is used.
5. **Check**: `bash tools/android/emulator.sh start`, `bash tools/android/sdl-test.sh`, then `bash
   tools/android/check.sh` (`build.md` "Building for Android"); the application itself: `bash tools/android/app.sh build`,
   `install` and `check <the game folder>` (`build.md` "The application on Android"); at the end `bash
   tools/android/emulator.sh stop`. The desktop program must have been built once (SDL's source comes from there).

Gradle and Android Studio are not needed. The virtual devices (`reborn_tablet`, `reborn_phone`) are made in
the main checkout's `build/android/avd` (a worktree uses the same ones), 16 GB at most each; those in the user's
`~/.android/avd` are not touched, and `adb` runs on a port of its own (5047), so that an IDE's keeps running.
