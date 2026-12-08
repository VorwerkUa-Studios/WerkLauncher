<#
.SYNOPSIS
Signs Windows PE binaries (.exe/.dll) with Authenticode via signtool.exe.
#>
param(
    [Parameter(Mandatory = $true)]
    [string[]]$Files,

    [Parameter(Mandatory = $true)]
    [string]$PfxPath,

    [string]$PfxPassword = "",

    [string]$TimestampUrl = "http://timestamp.digicert.com",

    [switch]$SkipTimestamp,

    [string]$Description = "WerkLauncher",

    [string]$DescriptionUrl = "https://werklauncher.com"
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path $PfxPath)) {
    throw "PFX certificate not found: $PfxPath"
}

function Find-SignTool {
    $cmd = Get-Command signtool.exe -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }

    $candidates = Get-ChildItem "C:\Program Files (x86)\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending
    if ($candidates) {
        return $candidates[0].FullName
    }
    throw "signtool.exe not found. Install Windows 10/11 SDK or add signtool.exe to PATH."
}

$signTool = Find-SignTool

foreach ($file in $Files) {
    if (-not (Test-Path $file)) {
        throw "File to sign not found: $file"
    }

    $args = @(
        "sign",
        "/fd", "SHA256",
        "/f", (Resolve-Path $PfxPath).Path,
        "/d", $Description,
        "/du", $DescriptionUrl
    )

    if ($PfxPassword) {
        $args += @("/p", $PfxPassword)
    }

    if (-not $SkipTimestamp -and $TimestampUrl) {
        $args += @("/tr", $TimestampUrl, "/td", "SHA256")
    }

    $args += (Resolve-Path $file).Path

    Write-Host "==> Signing $(Split-Path $file -Leaf)..."
    & $signTool @args
    if ($LASTEXITCODE -ne 0) {
        throw "signtool.exe failed for $file with exit code $LASTEXITCODE"
    }
}
