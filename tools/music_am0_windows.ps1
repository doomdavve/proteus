# AM0 Windows preparation only. Run in an x64 Visual Studio developer PowerShell.
# This script qualifies the C ABI and a relocated offline probe, never the device mixer.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$SdkArchive,
    [string]$OutputDirectory = "build/music-am0-windows",
    [string]$Python = "python"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest
if ($env:OS -ne "Windows_NT") {
    throw "Run this probe on Windows; cross-compilation does not qualify MSVC execution."
}
if ($env:VSCMD_ARG_TGT_ARCH -ne "x64") {
    throw "Use an x64 Visual Studio developer PowerShell (VSCMD_ARG_TGT_ARCH=x64)."
}
Get-Command cl.exe -ErrorAction Stop | Out-Null
Get-Command $Python -ErrorAction Stop | Out-Null
$root = Split-Path -Parent $PSScriptRoot
$archive = (Resolve-Path -LiteralPath $SdkArchive).Path
$expected = "abe851de9d65a10e06673bf33257154591a2ff63ad2bb298488a5941cc5f4057"
$actual = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
if ($actual -ne $expected) {
    throw "SDK archive does not match pinned SunVox 2.1.4d."
}
if (Test-Path -LiteralPath $OutputDirectory) {
    throw "Output already exists; choose a new -OutputDirectory to preserve earlier evidence."
}
$output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory)
if ($output -notmatch '^[A-Za-z]:[\\/]') {
    throw "Use a local drive output path; the isolated C smoke accepts drive-rooted DLL paths."
}
New-Item -ItemType Directory -Path $output | Out-Null
& $Python "$root/tools/music_am0_sdk.py" $archive "$output/sdk" |
    Tee-Object -FilePath "$output/extract.log"
if ($LASTEXITCODE -ne 0) { throw "SDK extraction failed. See extract.log." }
$sdk = "$output/sdk/sunvox_lib/sunvox_lib"
$package = "$output/relocated package with spaces"
$foreign = "$output/unrelated working directory"
New-Item -ItemType Directory -Path $package, $foreign | Out-Null

Push-Location $output
try {
    $compilerArgs = @(
        "/nologo", "/std:c17", "/W4", "/O2", "/MT",
        "/I$sdk/headers", "$root/tools/music_am0_msvc.c",
        "/Fo$output/music_am0_msvc.obj", "/Fe$package/music_am0_msvc.exe",
        "user32.lib"
    )
    & cl.exe @compilerArgs 2>&1 | Tee-Object -FilePath "$output/compile.log"
    if ($LASTEXITCODE -ne 0) { throw "MSVC compilation failed. See compile.log." }
} finally {
    Pop-Location
}

Copy-Item -LiteralPath "$sdk/windows/lib_x86_64/sunvox.dll" -Destination $package
Copy-Item -LiteralPath "$sdk/docs/license" -Destination "$package/sunvox-license" -Recurse
@"
AM0 offline C ABI probe; this is not a Wake Velocity release package.
Powered by SunVox (modular synth & tracker)
Copyright (c) 2008 - 2026, Alexander Zolotov <nightradio@gmail.com>, WarmPlace.ru
SunVox and dependency notices: sunvox-license/
"@ | Set-Content -LiteralPath "$package/README.txt" -Encoding UTF8

Push-Location $foreign
try {
    & "$package/music_am0_msvc.exe" "$package/sunvox.dll" 2>&1 |
        Tee-Object -FilePath "$output/relocated-offline.log"
    $probeExit = $LASTEXITCODE
} finally {
    Pop-Location
}
$qualified = $probeExit -eq 0
[ordered]@{
    sdkArchiveSha256 = $actual
    sunvoxDllSha256 = (Get-FileHash -LiteralPath "$package/sunvox.dll" -Algorithm SHA256).Hash.ToLowerInvariant()
    platform = [System.Environment]::OSVersion.VersionString
    target = $env:VSCMD_ARG_TGT_ARCH
    msvcVersion = $env:VCToolsVersion
    offlineAbiAndRelocationPassed = $qualified
    probeExitCode = $probeExit
    windowsRaylibMixer = "NOT RUN: this helper builds only the offline ABI probe"
    releasePackaging = "NOT QUALIFIED: isolated probe relocation only"
    humanListening = "NOT RUN"
    next = "Build/run the shared SunVox and actual raylib engine/water mixer on Windows; then qualify the production relocatable package. See docs/MUSIC_AM0.md."
} | ConvertTo-Json | Set-Content -LiteralPath "$output/result.json" -Encoding UTF8
if (-not $qualified) { throw "Relocated offline probe failed. See relocated-offline.log and result.json." }
Write-Output "Offline ABI and isolated relocation passed. Windows raylib mixing remains unqualified."
Write-Output "Evidence: $output/result.json"
