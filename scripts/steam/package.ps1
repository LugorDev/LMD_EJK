# Add a user-supplied Valve runtime to a local LugormodJK Windows player ZIP.
# Keep the signed updater archives and the original player ZIP untouched.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PlayerZip,
    [Parameter(Mandatory)][string]$RuntimeDirectory,
    [Parameter(Mandatory)][string]$OutputZip
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$source = (Resolve-Path -LiteralPath $PlayerZip).Path
$archive = [System.IO.Compression.ZipFile]::OpenRead($source)
try {
    $has32 = $null -ne $archive.GetEntry('GameData/lugormodjk.x86.exe')
    $has64 = $null -ne $archive.GetEntry('GameData/lugormodjk.x86_64.exe')
    if ($has32 -eq $has64) { throw 'Expected a player ZIP for one Windows architecture.' }
    $name = if ($has64) { 'steam_api64.dll' } else { 'steam_api.dll' }
    foreach ($entry in 'steam_api.dll','steam_api64.dll','steam_appid.txt') {
        if ($archive.GetEntry("GameData/$entry")) { throw "Already packaged $entry" }
    }
} finally {
    $archive.Dispose()
}
$dll = (Resolve-Path -LiteralPath (Join-Path $RuntimeDirectory $name)).Path
$app = (Resolve-Path -LiteralPath (Join-Path $RuntimeDirectory 'steam_appid.txt')).Path
if ((Get-Content -LiteralPath $app -Raw).Trim() -ne '6020') { throw 'Expected Jedi Academy App ID 6020.' }
$signature = Get-AuthenticodeSignature -LiteralPath $dll
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch '^CN=Valve(?: Corporation)?,') {
    throw "Expected a valid Valve signature on $name"
}
$bytes = [System.IO.File]::ReadAllBytes($dll)
$machine = [BitConverter]::ToUInt16($bytes, [BitConverter]::ToInt32($bytes, 60) + 4)
if (($has64 -and $machine -ne 0x8664) -or ($has32 -and $machine -ne 0x14c)) {
    throw "$name has the wrong architecture."
}
$dest = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputZip)
[System.IO.File]::Copy($source, $dest, $false)
$archive = [System.IO.Compression.ZipFile]::Open($dest, 'Update')
try {
    [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $dll, "GameData/$name")
    [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $app, 'GameData/steam_appid.txt')
} finally {
    $archive.Dispose()
}
Write-Output $dest
