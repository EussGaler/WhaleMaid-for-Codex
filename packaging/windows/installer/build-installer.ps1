param(
    [Parameter(Mandatory=$true)][string]$Payload,
    [Parameter(Mandatory=$true)][string]$Output,
    [string]$Compiler = 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
)
$ErrorActionPreference = 'Stop'
foreach ($file in @('app\WhaleMaidPet.exe','app\WhaleMaidHook.exe','uninstall.exe','scripts\install-whalemaid.ps1')) {
    if (-not (Test-Path -LiteralPath (Join-Path $Payload $file))) { throw "Missing payload file: $file" }
}
& $Compiler "/DPayload=$([IO.Path]::GetFullPath($Payload))" "/DOutput=$([IO.Path]::GetFullPath($Output))" (Join-Path $PSScriptRoot 'WhaleMaid.iss')
if ($LASTEXITCODE -ne 0) { throw "Inno Setup compiler exited with $LASTEXITCODE" }
