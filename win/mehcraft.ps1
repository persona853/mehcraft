# SPDX-License-Identifier: MIT. Copyright (c) 2026 persona853
# Updates Mehcraft, gets Java once, starts the game. Every download is compared with its SHA-256 before it is used.
param([string]$Mode = '')
$ErrorActionPreference = 'Stop'; $ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = 'Tls12'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$R = 'https://github.com/persona853/mehcraft/raw/main/win'
$M = Join-Path $env:LOCALAPPDATA 'Mehcraft'
if (-not [Environment]::Is64BitOperatingSystem) { Write-Host 'This version needs 64-bit Windows.'; exit 1 }

function Get-Checked($url, $sha, $file) {
  Invoke-WebRequest -UseBasicParsing $url -OutFile "$file.part"
  $got = (Get-FileHash -Algorithm SHA256 "$file.part").Hash
  if ($got -ne $sha) { Remove-Item "$file.part"; throw "the download of $url is damaged, or the update is a few minutes too new" }
  Move-Item -Force "$file.part" $file
}
# Unpack next to the old one and swap only when everything worked
function Install-Zip($zip, $name, $id, $inner) {
  $new = Join-Path $M "$name.new"; $dir = Join-Path $M $name
  if (Test-Path $new) { Remove-Item -Recurse -Force $new }
  [IO.Compression.ZipFile]::ExtractToDirectory($zip, $new); Remove-Item $zip
  if ($inner) { $src = (Get-ChildItem -Directory $new | Select-Object -First 1).FullName } else { $src = $new }
  Set-Content -Encoding ASCII (Join-Path $src 'id.txt') $id
  if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
  Move-Item $src $dir
  if (Test-Path $new) { Remove-Item -Recurse -Force $new }
}
function Get-Id($name) { $f = Join-Path $M "$name\id.txt"; if (Test-Path $f) { (Get-Content $f -TotalCount 1).Trim() } else { '' } }

if (Get-Process java -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$M\*" }) { Write-Host 'Mehcraft is already running.'; exit 1 }
try {
  # version.txt: one line per package, "name sha256"
  $lines = (Invoke-WebRequest -UseBasicParsing -TimeoutSec 20 "$R/version.txt").Content -split "`n"
  foreach ($l in $lines) {
    if ($l -notmatch '^(app|base) ([0-9a-f]{64})\s*$') { continue }
    $name = $Matches[1]; $sha = $Matches[2]
    if ((Get-Id $name) -eq $sha) { continue }
    Write-Host "Getting the newest Mehcraft ($name)..."
    $zip = Join-Path $M "$name.zip"; Get-Checked "$R/$name.zip" $sha $zip; Install-Zip $zip $name $sha $false
  }
} catch { Write-Host "Update skipped: $($_.Exception.Message)" }
if (-not (Get-Id 'java')) {
  Write-Host 'Getting Java 25 from adoptium.net (about 45 MB, once)...'
  $j = @(Invoke-RestMethod 'https://api.adoptium.net/v3/assets/latest/25/hotspot?os=windows&architecture=x64&image_type=jre&vendor=eclipse')[0].binary.package
  $zip = Join-Path $M 'java.zip'; Get-Checked $j.link $j.checksum $zip; Install-Zip $zip 'java' $j.name $true
}
if (-not (Get-Id 'app') -or -not (Get-Id 'base')) { Write-Host 'Mehcraft is not complete yet. Start it again with the internet on.'; exit 1 }
& (Join-Path $M 'java\bin\java.exe') -cp (Join-Path $M 'app\mehwin.jar') Mehcraft $M $Mode
exit $LASTEXITCODE
