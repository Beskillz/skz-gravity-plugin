# Prueba la app de SKZ GRAVITY sin tocar nada guardado: todo lo que escribe va a una carpeta temporal (SKZ_GRAVITY_CARPETA).
# Abre un tema muteado, espera, saca una foto de la ventana, vuelca los números y la cierra. Además mide cuánto procesador usó.
# Uso: powershell -File herramientas\probar.ps1 -Tema archivo.wav -Salida carpeta [-Espera 10] [-Extra 'SKZ_AVANZADO=1;SKZ_VELOCIDAD=tema']
param([string]$Tema, [Parameter(Mandatory)][string]$Salida, [double]$Espera = 10, [string]$Extra = '', [string]$Nombre = 'prueba',
      [string]$Exe = 'C:\dev\skzg-build\SKZGravity_artefacts\Release\Standalone\SKZ GRAVITY.exe')
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $Salida | Out-Null
$datos = Join-Path $Salida 'datos'
New-Item -ItemType Directory -Force $datos | Out-Null
$vars = @{ SKZ_GRAVITY_CARPETA = $datos; SKZ_MUDO = '1'; SKZ_CAPTURA = (Join-Path $Salida "$Nombre.png"); SKZ_ESPERA = "$Espera";
           SKZ_VOLCAR = (Join-Path $Salida "$Nombre.json"); SKZ_FIX_CARPETA = (Join-Path $datos 'fix') }
if ($Tema) { $vars['SKZ_TEMA'] = $Tema }
foreach ($par in ($Extra -split ';')) { if ($par -match '^([^=]+)=(.*)$') { $vars[$matches[1]] = $matches[2] } }
$antes = @{}
foreach ($k in $vars.Keys) { $antes[$k] = [Environment]::GetEnvironmentVariable($k, 'Process'); [Environment]::SetEnvironmentVariable($k, $vars[$k], 'Process') }
try {
  $t0 = Get-Date
  $p = Start-Process -FilePath $Exe -PassThru
  # atada a los núcleos rápidos (como en SKZ COSMOS: esta PC mezcla rápidos y lentos y, sin atarla, la misma prueba baila 10 puntos)
  try { $p.ProcessorAffinity = [IntPtr]0xFFF } catch {}
  # el gasto en régimen: entre los 4 s y un segundo antes de la foto (sin el arranque)
  Start-Sleep -Milliseconds 4000; $p.Refresh(); $c1 = $p.TotalProcessorTime.TotalSeconds; $r1 = Get-Date
  Start-Sleep -Milliseconds ([int](($Espera - 5) * 1000)); $p.Refresh(); $c2 = $p.TotalProcessorTime.TotalSeconds; $r2 = Get-Date
  $regimen = 100 * ($c2 - $c1) / ($r2 - $r1).TotalSeconds
  if (-not $p.WaitForExit([int](($Espera + 60) * 1000))) { Stop-Process -Id $p.Id -Force; throw 'La app no se cerró sola' }
  $seg = ((Get-Date) - $t0).TotalSeconds
  $cpu = $p.TotalProcessorTime.TotalSeconds
  "{0}: {1:N1} s, procesador {2:N2} s = {3:N1} % de un núcleo; en régimen {4:N1} %" -f $Nombre, $seg, $cpu, (100 * $cpu / $seg), $regimen
}
finally {
  foreach ($k in $vars.Keys) { [Environment]::SetEnvironmentVariable($k, $antes[$k], 'Process') }
}
