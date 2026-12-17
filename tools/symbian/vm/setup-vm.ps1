<#
.SYNOPSIS
    Prepares the Symbian build VM (VirtualBox, Windows 7 with the Nokia SDKs) on this PC.

.DESCRIPTION
    Registers the VM from its .vbox file (dropping a stale registration of the same machine left behind by a moved
    folder), sets its memory and CPUs, and shares this repository as R: and, when given, the folder of the Symbian
    dev tools as T: (read only). The VM must be powered off. Afterwards start it and run the runner once in it:
    Win+R, R:\tools\symbian\vm\runner.cmd. Details: .claude/docs/architecture.md "Building for Symbian".

.EXAMPLE
    tools\symbian\vm\setup-vm.ps1 -Vbox "$env:USERPROFILE\Desktop\S60\W7.vbox" -DevTools "D:\Symbian dev tools"
#>
param(
    [Parameter(Mandatory)] [string] $Vbox,
    [string] $DevTools,
    [int] $MemoryMB = 16384,
    [int] $Cpus = 6
)

$ErrorActionPreference = 'Stop'
$manage = Join-Path $env:ProgramFiles 'Oracle\VirtualBox\VBoxManage.exe'
if (-not (Test-Path $manage)) { throw "VirtualBox is not installed: $manage" }
$Vbox = (Resolve-Path $Vbox).Path
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path

function Invoke-VBox { & $manage @args; if ($LASTEXITCODE) { throw "VBoxManage $($args -join ' ') failed" } }

$uuid = ([xml](Get-Content $Vbox -Raw)).VirtualBox.Machine.uuid.Trim('{}')
$name = ([xml](Get-Content $Vbox -Raw)).VirtualBox.Machine.name
$registered = & $manage list vms | Where-Object { $_ -match [regex]::Escape($uuid) }

# A moved folder leaves the registration "<inaccessible>": that one is dropped. A registration of the same machine from
# another, readable file is left alone: it may be the VM in use.
if ($registered -match '^"<inaccessible>"') {
    Write-Host "Dropping the inaccessible registration of $name ($uuid), left by a moved folder"
    Invoke-VBox unregistervm $uuid
    $registered = $null
}
elseif ($registered) {
    $cfg = (& $manage showvminfo $uuid --machinereadable | Select-String '^CfgFile=').Line
    if (-not $cfg) { throw "Cannot read the registration of $name ($uuid)" }
    $registeredFile = $cfg.Substring('CfgFile='.Length).Trim('"').Replace('\\', '\')
    if ($registeredFile -ne $Vbox) {
        throw "$name ($uuid) is registered from $registeredFile; unregister it in VirtualBox first if $Vbox is the one to use"
    }
}
if (-not $registered) {
    Write-Host "Registering $Vbox"
    Invoke-VBox registervm $Vbox
}

$state = ((& $manage showvminfo $uuid --machinereadable) | Select-String '^VMState=').Line
if ($state -notmatch '^VMState="(poweroff|aborted)"$') { throw "$name must be shut down, not running or saved ($state)" }

Invoke-VBox modifyvm $uuid --memory $MemoryMB --cpus $Cpus

$info = & $manage showvminfo $uuid --machinereadable
foreach ($share in 'reborn', 'devtools') {
    if ($info | Select-String "^SharedFolderNameMachineMapping\d+=`"$share`"") { Invoke-VBox sharedfolder remove $uuid --name $share }
}
Invoke-VBox sharedfolder add $uuid --name reborn --hostpath $repo --automount --auto-mount-point 'R:'
if ($DevTools) {
    Invoke-VBox sharedfolder add $uuid --name devtools --hostpath (Resolve-Path $DevTools).Path --readonly --automount --auto-mount-point 'T:'
}

Write-Host "$name ready: $MemoryMB MB, $Cpus CPUs, R: = $repo$(if ($DevTools) { ", T: = $DevTools" })"
Write-Host 'Start it, then in the VM: Win+R, R:\tools\symbian\vm\runner.cmd'
