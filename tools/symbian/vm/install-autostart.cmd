@echo off
rem Makes the Symbian build VM start its command runner at logon: puts vm-runner.cmd into the user's Startup folder.
rem That starter waits until the share R: is there (up to two minutes), then opens the runner's window. Run it once
rem in the VM (by hand, or through the runner itself: tools/symbian/vm/send.sh).
setlocal
set STARTUP=%APPDATA%\Microsoft\Windows\Start Menu\Programs\Startup
(
    echo @echo off
    echo rem Starts the Symbian build VM's command runner; written by R:\tools\symbian\vm\install-autostart.cmd.
    echo for /l %%%%i in ^(1,1,60^) do if not exist R:\tools\symbian\vm\runner.cmd ping -n 3 127.0.0.1 ^>nul
    echo start "vm-runner" cmd /k R:\tools\symbian\vm\runner.cmd
) > "%STARTUP%\vm-runner.cmd"
type "%STARTUP%\vm-runner.cmd"
