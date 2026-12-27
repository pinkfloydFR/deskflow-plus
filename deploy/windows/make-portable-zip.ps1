# Builds the portable zip a release carries, which the in-app updater downloads:
#   deskflow-plus-files-<version>-win-x64-portable.zip
# The zip holds the program files and a blank settings\Deskflow Plus Files.conf, whose presence makes the copy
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
# the build leaves the app's own translations next to bin, only Qt's are in it
Copy-Item (Join-Path $BinDir '..\translations\deskflow_*.qm') (Join-Path $stage 'translations')
if (-not (Test-Path (Join-Path $stage 'translations\deskflow_fr.qm'))) { throw 'The translations are missing, build them first' }
New-Item -ItemType Directory (Join-Path $stage 'settings') | Out-Null
Set-Content -Path (Join-Path $stage 'settings\Deskflow Plus Files.conf') -Value "[gui]`r`nupdateMode=ask`r`n" -Encoding ascii
$zip = Join-Path $OutDir "deskflow-plus-files-$Version-win-x64-portable.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
Write-Host "Created $zip"
Get-FileHash $zip -Algorithm SHA256 | Format-List
