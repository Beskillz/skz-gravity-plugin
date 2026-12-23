param([string]$Extra='',[switch]$SinTema,[string]$Exe='C:\dev\skzg-build\SKZGravity_artefacts\Release\Standalone\SKZ GRAVITY.exe')
$datos='C:\dev\skzg-pruebas\marea\fotos\datos'
$v=@{SKZ_GRAVITY_CARPETA=$datos;SKZ_MUDO='1';SKZ_CAPTURA='C:\dev\skzg-pruebas\marea\fotos\total.png';SKZ_ESPERA='19';SKZ_FIX_CARPETA="$datos\fix";SKZ_TAMANO='1180x758'}
if(-not $SinTema){$v['SKZ_TEMA']='C:\dev\skzg-pruebas\boost\antes\real-entrada.wav'}
foreach($p in ($Extra -split ';')){if($p -match '^([^=]+)=(.*)$'){$v[$matches[1]]=$matches[2]}}
foreach($k in $v.Keys){[Environment]::SetEnvironmentVariable($k,$v[$k],'Process')}
$p=Start-Process $Exe -PassThru
Start-Sleep -Seconds 7; $p.Refresh(); $a=$p.TotalProcessorTime.TotalMilliseconds; $t=Get-Date
Start-Sleep -Seconds 10; $p.Refresh(); $b=$p.TotalProcessorTime.TotalMilliseconds
'{0,-40} {1:N1} % de un nucleo' -f "$Extra $SinTema", (100*($b-$a)/((Get-Date)-$t).TotalMilliseconds)
$null=$p.WaitForExit(60000)
