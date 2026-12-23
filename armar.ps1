# Arma SKZ GRAVITY (VST3, CLAP y la app) en una ruta corta fuera del proyecto, con Visual Studio Build Tools + Ninja.
# Uso: powershell -ExecutionPolicy Bypass -File armar.ps1 [-Config Release|Debug] [-SoloApp] [-Prueba] [-Daw]
#   -SoloApp arma solo la app (más rápido, para probar); -Prueba, solo el programa de pruebas de consola; -Daw, el VST3 y el DAW de
#   prueba (herramientas\daw); sin nada arma las tres cosas.
param([string]$Config = 'Release', [switch]$SoloApp, [switch]$Prueba, [switch]$Daw)
$ErrorActionPreference = 'Stop'
$fuente = $PSScriptRoot
$build = 'C:\dev\skzg-build'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw 'No está Visual Studio Build Tools (vswhere).' }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio está, pero sin el compilador de C++.' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
# toma el entorno de vcvars64 en esta sesión
cmd /c "`"$vcvars`" >nul && set" | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($matches[1])" -Value $matches[2] } }
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) { $cmake = 'C:\Program Files\CMake\bin\cmake.exe' }
# JUCE no rehace la ficha de versión de Windows (Propiedades > Detalles) cuando cambia VERSION: si quedó vieja, se borra y sale de nuevo.
$version = (Get-Content (Join-Path $fuente 'VERSION') -Raw).Trim()
Get-ChildItem $build -Recurse -Filter 'SKZGravity_resources.rc' -ErrorAction SilentlyContinue |
    Where-Object { -not (Select-String -Path $_.FullName -SimpleMatch "`"$version" -Quiet) } | Remove-Item -Force
& $cmake -S $fuente -B $build -G Ninja "-DCMAKE_BUILD_TYPE=$Config"
if ($LASTEXITCODE) { throw "cmake configurar: $LASTEXITCODE" }
$objetivos = if ($Prueba) { @('SKZGravityPrueba') } elseif ($Daw) { @('SKZGravity_VST3', 'SKZGravityDaw') } elseif ($SoloApp) { @('SKZGravity_Standalone') } else { @('SKZGravity_VST3', 'SKZGravity_Standalone', 'SKZGravity_CLAP') }
& $cmake --build $build --target $objetivos
if ($LASTEXITCODE) { throw "cmake armar: $LASTEXITCODE" }
Get-ChildItem "$build\SKZGravity_artefacts\$Config" -Recurse -Include *.vst3,*.clap,*.exe | Select-Object FullName, Length
