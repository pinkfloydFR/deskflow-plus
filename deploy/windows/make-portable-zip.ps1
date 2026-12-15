# Builds the portable zip a release carries, which the in-app updater downloads:
#   deskflow-plus-<version>-win-x64-portable.zip
# The zip holds the program files and an empty settings\Deskflow Plus.conf, whose presence makes the copy
# portable (settings next to the program). The updater never overwrites settings\.
#
#   .\make-portable-zip.ps1 -BinDir D:\build\bin -Version 1.0.2 [-OutDir .]
param(
  [Parameter(Mandatory = $true)][string]$BinDir,
  [Parameter(Mandatory = $true)][string]$Version,
  [string]$OutDir = "."
)
$ErrorActionPreference = 'Stop'
$stage = Join-Path $env:TEMP "dfp-portable-$Version"
Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory $stage | Out-Null
Copy-Item (Join-Path $BinDir '*') $stage -Recurse -Force
New-Item -ItemType Directory (Join-Path $stage 'settings') | Out-Null
Set-Content -Path (Join-Path $stage 'settings\Deskflow Plus.conf') -Value "[gui]`r`nupdateMode=ask`r`n" -Encoding ascii
$zip = Join-Path $OutDir "deskflow-plus-$Version-win-x64-portable.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
Write-Host "Created $zip"
Get-FileHash $zip -Algorithm SHA256 | Format-List
