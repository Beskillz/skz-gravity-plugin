# Arma el instalador de SKZ GRAVITY con Inno Setup 6, a partir de lo que dejó armar.ps1 en C:\dev\skzg-build.
# Uso: powershell -ExecutionPolicy Bypass -File instalador\armar_instalador.ps1 [-Config Release] [-Previa]
# No instala nada: deja el .exe en instalador\out. -Previa arma una copia que no instala nada (para mirar las pantallas).
# El arte (fondo, lateral y los cuadros del avatar) sale de instalador\armar_arte.py: si falta, lo arma.
param([string]$Config = 'Release', [switch]$Previa)
$ErrorActionPreference = 'Stop'
$raiz = Split-Path $PSScriptRoot -Parent
$version = (Get-Content (Join-Path $raiz 'VERSION') -TotalCount 1).Trim()
$artefactos = "C:\dev\skzg-build\SKZGravity_artefacts\$Config"
if (-not $Previa) {
  foreach ($p in @("$artefactos\VST3\SKZ GRAVITY.vst3", "$artefactos\CLAP\SKZ GRAVITY.clap", "$artefactos\Standalone\SKZ GRAVITY.exe")) {
    if (-not (Test-Path $p)) { throw "Falta $p : corré primero armar.ps1" }
  }
}
if (-not (Test-Path 'C:\dev\skzg-build\instalador-arte\av095.bmp')) {
  & py (Join-Path $PSScriptRoot 'armar_arte.py')
  if ($LASTEXITCODE) { throw "armar_arte.py: $LASTEXITCODE" }
}
$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'No encuentro ISCC.exe (Inno Setup 6)' }
$extra = @(); if ($Previa) { $extra += '/DPrevia' }
& $iscc "/DAppVersion=$version" "/DArtefactos=$artefactos" @extra (Join-Path $PSScriptRoot 'skz-gravity.iss')
if ($LASTEXITCODE) { throw "ISCC: $LASTEXITCODE" }
$nombre = if ($Previa) { 'SKZ-GRAVITY-previa.exe' } else { "SKZ-GRAVITY-$version-instalador.exe" }
Get-Item (Join-Path $PSScriptRoot "out\$nombre") | Select-Object FullName, Length
