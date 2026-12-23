# cuánto gasta cada hilo de la app, por nombre
param([string]$Extra='', [double]$Seg=6, [string]$Tema='C:\dev\skzg-pruebas\boost\antes\real-entrada.wav', [switch]$SinTema)
$datos='C:\dev\skzg-pruebas\marea\fotos\datos'
$v=@{SKZ_GRAVITY_CARPETA=$datos;SKZ_MUDO='1';SKZ_CAPTURA='C:\dev\skzg-pruebas\marea\fotos\hilos.png';SKZ_ESPERA="$($Seg+5)";SKZ_VOLCAR='C:\dev\skzg-pruebas\marea\fotos\hilos.json';SKZ_FIX_CARPETA="$datos\fix"}
if(-not $SinTema){$v['SKZ_TEMA']=$Tema}
foreach($p in ($Extra -split ';')){if($p -match '^([^=]+)=(.*)$'){$v[$matches[1]]=$matches[2]}}
foreach($k in $v.Keys){[Environment]::SetEnvironmentVariable($k,$v[$k],'Process')}
Add-Type -TypeDefinition @"
using System;using System.Runtime.InteropServices;
public static class H{[DllImport("kernel32")]public static extern IntPtr OpenThread(int a,bool b,int c);[DllImport("kernel32",CharSet=CharSet.Unicode)]public static extern int GetThreadDescription(IntPtr h,out IntPtr s);
[DllImport("kernel32")]public static extern bool CloseHandle(IntPtr h);
public static string N(int id){var h=OpenThread(0x0800,false,id);if(h==IntPtr.Zero)return "?";IntPtr s;string r="";if(GetThreadDescription(h,out s)>=0)r=Marshal.PtrToStringUni(s);CloseHandle(h);return r;}}
"@
$p=Start-Process 'C:\dev\skzg-build\SKZGravity_artefacts\Release\Standalone\SKZ GRAVITY.exe' -PassThru
try{$p.ProcessorAffinity=[IntPtr]0xFFF}catch{}
Start-Sleep -Seconds 4
$p.Refresh();$a=@{};$t1=Get-Date;foreach($h in $p.Threads){try{$a[$h.Id]=$h.TotalProcessorTime.TotalMilliseconds}catch{}}
Start-Sleep -Seconds ($Seg-1)
$p.Refresh();$ms=((Get-Date)-$t1).TotalMilliseconds
$p.Threads|%{try{[pscustomobject]@{Id=$_.Id;Pct=[math]::Round(100*($_.TotalProcessorTime.TotalMilliseconds-[double]$a[$_.Id])/$ms,1);Nombre=[H]::N($_.Id)}}catch{}}|sort Pct -desc|select -first 9|ft -auto|out-string
$null=$p.WaitForExit(60000)
