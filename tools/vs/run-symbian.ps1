# What Ctrl+F5 starts in the solution vs/symbian (build.md "A Visual Studio solution for Symbian"): the package
# installed on the phone by CODA and the player started (tools/symbian/coda/coda.py). -Phone comes from vs/local.props.
param([string]$Package, [string]$Phone)
$ErrorActionPreference = 'Stop'
$program = [IO.Path]::GetFileNameWithoutExtension($Package)

function Stop-WithMessage([string]$text) {
    Write-Host $text -ForegroundColor Red
    Write-Host 'Enter closes this window.'
    [void][Console]::In.ReadLine()
    exit 1
}

if (-not (Test-Path $Package)) { Stop-WithMessage "No $Package`: build the solution first." }
if (-not $Phone) { Stop-WithMessage 'No phone: RebornSymbianPhone in vs\local.props (local.props.example), the address CODA shows, as 192.168.1.50:1534.' }

$coda = Join-Path $PSScriptRoot '..\symbian\coda\coda.py'
& python -I $coda $Phone install $Package
if ($LASTEXITCODE -ne 0) { Stop-WithMessage 'Not installed.' }
Write-Host 'The player runs; this window closes when it ends. Closed before, it leaves the player running.'
& python -I $coda $Phone run "$program.exe" --timeout 86400
if ($LASTEXITCODE -ne 0) { Stop-WithMessage 'The player did not start or CODA was lost.' }
