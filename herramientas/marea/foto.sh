# foto.sh nombre espera 'K=V;K=V'
cd "$(dirname "$0")/../.."
powershell.exe -NoProfile -ExecutionPolicy Bypass -File herramientas/probar.ps1 -Tema 'C:\dev\skzg-pruebas\boost\antes\real-entrada.wav' -Salida 'C:\dev\skzg-pruebas\marea\fotos' -Nombre "$1" -Espera $2 -Extra "$3" 2>&1 | tail -4
