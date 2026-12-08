param(
    [string]$BuildDir = "build",
    [string]$Version = ""
)

$ErrorActionPreference = "Stop"

if (-not $Version) {
    $verFile = Join-Path $BuildDir "version.txt"
    if (Test-Path $verFile) {
        $Version = (Get-Content $verFile -Raw).Trim()
    } else {
        $Version = "1.1.29"
    }
}

$InstallerBin = Join-Path $BuildDir "installer_bin"
$WerkSetupExe = Join-Path $InstallerBin "WerkSetup.exe"
$WerkSfxExe   = Join-Path $InstallerBin "WerkSFX.exe"

if (-not (Test-Path $WerkSetupExe) -or -not (Test-Path $WerkSfxExe)) {
    throw "WerkSetup.exe or WerkSFX.exe not found in $InstallerBin"
}

$WorkRoot    = Join-Path $BuildDir "installer_staging"
$PayloadDir  = Join-Path $WorkRoot "payload"
$BundleDir   = Join-Path $WorkRoot "bundle"
$OutDir      = "out\installer"

if (Test-Path $WorkRoot) { Remove-Item $WorkRoot -Recurse -Force }
New-Item -ItemType Directory -Path $PayloadDir, $BundleDir, $OutDir -Force | Out-Null

Write-Host "==> Staging WerkLauncher payload ($Version)..."
Copy-Item (Join-Path $BuildDir "WerkLauncher.exe") $PayloadDir -Force
New-Item -ItemType Directory -Path (Join-Path $PayloadDir "branding") -Force | Out-Null
Copy-Item "branding\WerkLauncher.ico" (Join-Path $PayloadDir "branding") -Force

Get-ChildItem -Path $BuildDir -Filter "*.dll" | Where-Object {
    $_.Name -notmatch "^(Qt6Test|Qt6VirtualKeyboard|Qt6Lottie|Qt6Quick3D|zlibd1|libzd).*\.dll$"
} | ForEach-Object {
    Copy-Item $_.FullName $PayloadDir -Force
}

$subDirs = @("platforms", "imageformats", "iconengines", "styles", "tls", "networkinformation", "generic", "qml", "translations", "jars")
foreach ($dir in $subDirs) {
    $src = Join-Path $BuildDir $dir
    if (Test-Path $src) {
        Copy-Item $src (Join-Path $PayloadDir $dir) -Recurse -Force
    }
}

Write-Host "==> Compressing payload.zip..."
$PayloadZip = Join-Path $BundleDir "payload.zip"
& tar.exe -a -cf $PayloadZip -C $PayloadDir .
if ($LASTEXITCODE -ne 0) { throw "tar.exe failed creating payload.zip" }

Write-Host "==> Deploying Qt runtime for WerkSetup.exe..."
Copy-Item $WerkSetupExe $BundleDir -Force
$BuildDlls = Get-ChildItem -Path $BuildDir -Filter "zlib*.dll"
foreach ($d in $BuildDlls) {
    Copy-Item $d.FullName $BundleDir -Force
}
# Copy quazip / system dlls from build dir if present
Get-ChildItem -Path $BuildDir -Filter "*quazip*.dll" | ForEach-Object {
    Copy-Item $_.FullName $BundleDir -Force
}

$windeployqt = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
if (-not $windeployqt) {
    $candidate = "C:\Qt\6.10.2\msvc2022_64\bin\windeployqt.exe"
    if (Test-Path $candidate) { $windeployqt = $candidate }
} else {
    $windeployqt = $windeployqt.Source
}
if (-not $windeployqt) { throw "windeployqt.exe not found" }

& $windeployqt --no-translations --no-opengl-sw --no-system-d3d-compiler --qmldir "installer_app\qml" (Join-Path $BundleDir "WerkSetup.exe")
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }

Write-Host "==> Packing bundle.tar.gz..."
$BundleArchive = Join-Path $WorkRoot "bundle.tar.gz"
& tar.exe -czf $BundleArchive -C $BundleDir .
if ($LASTEXITCODE -ne 0) { throw "tar.exe failed creating bundle.tar.gz" }

Write-Host "==> Building single-file SFX installer..."
$OutExe = Join-Path $OutDir "WerkLauncher_Setup_$Version.exe"
$sfxBytes = [System.IO.File]::ReadAllBytes((Resolve-Path $WerkSfxExe))
$arcBytes = [System.IO.File]::ReadAllBytes((Resolve-Path $BundleArchive))
$sizeBytes = [System.BitConverter]::GetBytes([UInt64]$arcBytes.LongLength)
$magicBytes = [System.Text.Encoding]::ASCII.GetBytes("WERKSFX!")

$fs = [System.IO.File]::Open($OutExe, [System.IO.FileMode]::Create, [System.IO.FileAccess]::Write)
try {
    $fs.Write($sfxBytes, 0, $sfxBytes.Length)
    $fs.Write($arcBytes, 0, $arcBytes.Length)
    $fs.Write($sizeBytes, 0, $sizeBytes.Length)
    $fs.Write($magicBytes, 0, $magicBytes.Length)
} finally {
    $fs.Dispose()
}

Write-Host "==> Custom QML Installer ready: $OutExe"
