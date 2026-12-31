# Run before the Windows artifact is archived for players and /update.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$GameData,
    [Parameter(Mandatory)][string]$RuntimeDirectory
)
$ErrorActionPreference = 'Stop'
$x64 = Test-Path -LiteralPath (Join-Path $GameData 'lugormodjk.x86_64.exe')
$x86 = Test-Path -LiteralPath (Join-Path $GameData 'lugormodjk.x86.exe')
if ($x64 -eq $x86) { throw 'Expected one Windows architecture in GameData.' }
$hashes = @{
    'steam_api.dll' = 'D782DE382ECFFE7B21206343907770BE3597517FDE730857164BE8DD3EAC88BD'
    'steam_api64.dll' = 'F1EB582E607A1E43CDB1654BFB7CB29AD46F6728B3FB89A14F7727E0E8DAAB69'
}
$name = if ($x64) { 'steam_api64.dll' } else { 'steam_api.dll' }
$dll = Join-Path $RuntimeDirectory $name
if ((Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne $hashes[$name]) {
    throw "Unexpected Steam runtime for $name"
}
Copy-Item -LiteralPath $dll -Destination $GameData
