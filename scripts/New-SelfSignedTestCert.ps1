<#
.SYNOPSIS
Creates a temporary self-signed Code Signing PFX certificate for local/CI pipeline testing.
NOTE: Self-signed certificates do NOT bypass Windows SmartScreen for end users.
#>
param(
    [string]$OutputPfx = "out\test-codesign.pfx",
    [string]$Password = "WerkTestPass123!",
    [string]$Subject = "CN=Vorwerkua Studio (Test Self-Signed)"
)

$ErrorActionPreference = "Stop"

$outDir = Split-Path $OutputPfx -Parent
if ($outDir -and -not (Test-Path $outDir)) {
    New-Item -ItemType Directory -Path $outDir -Force | Out-Null
}

$cert = New-SelfSignedCertificate `
    -Type CodeSigningCert `
    -Subject $Subject `
    -KeyAlgorithm RSA `
    -KeyLength 2048 `
    -HashAlgorithm SHA256 `
    -CertStoreLocation "Cert:\CurrentUser\My" `
    -NotAfter (Get-Date).AddYears(1)

try {
    $securePwd = ConvertTo-SecureString -String $Password -Force -AsPlainText
    Export-PfxCertificate -Cert $cert -FilePath $OutputPfx -Password $securePwd | Out-Null
    Write-Host "==> Created test self-signed PFX: $OutputPfx"
} finally {
    # Clean up the temporary private key from the user's personal store
    Remove-Item -Path ("Cert:\CurrentUser\My\" + $cert.Thumbprint) -DeleteKey -ErrorAction SilentlyContinue
}
