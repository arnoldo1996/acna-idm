# Builds the ACNA IDM Windows installer with Inno Setup 6.
#
#   powershell -ExecutionPolicy Bypass -File installer\build-installer.ps1
#
# The portable package must exist under dist\ACNA_IDM_0.1.0 first; rebuild it
# with the packaging step in the release notes before running this script.

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$package = Join-Path $root "dist\ACNA_IDM_0.1.0"
if (-not (Test-Path (Join-Path $package "ACNA IDM.exe"))) {
  throw "Portable package missing at $package. Build it before the installer."
}

$candidates = @(
  (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe"),
  (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe"),
  (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
  "C:\Program Files (x86)\Inno Setup 6\ISCC.exe"
)

$iscc = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) {
  $iscc = (Get-Command iscc.exe -ErrorAction SilentlyContinue).Source
}
if (-not $iscc) {
  throw "Inno Setup 6 not found. Install it with: winget install JRSoftware.InnoSetup"
}

Write-Host "Using $iscc"
& $iscc (Join-Path $PSScriptRoot "ACNA_IDM.iss")
if ($LASTEXITCODE -ne 0) {
  throw "Inno Setup failed with exit code $LASTEXITCODE"
}

$setup = Join-Path $root "dist\ACNA_IDM_0.1.0_Setup.exe"
$hash = (Get-FileHash $setup -Algorithm SHA256).Hash.ToLower()
"$hash  ACNA_IDM_0.1.0_Setup.exe" | Add-Content (Join-Path $root "dist\SHA256SUMS.txt") -Encoding utf8
Get-Item $setup | Select-Object FullName, @{n = 'MB'; e = { [math]::Round($_.Length / 1MB, 2) } }
Write-Host "SHA-256: $hash"
