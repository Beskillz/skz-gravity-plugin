#!/bin/bash
# Arma el instalador de SKZ GRAVITY para Mac (un .pkg) con lo que dejó la compilación. Se corre EN UNA MAC (lo corre la receta
# .github/workflows/mac.yml):
#     instalador/armar_pkg.sh <carpeta de compilación>
# Instala el VST3, el Audio Unit y el CLAP en las carpetas de plugins de la Mac y la app en Aplicaciones. Con ellos van las
# licencias y el instructivo en PDF (castellano e inglés), que se abre solo al terminar de instalar, como en Windows.
# OJO: sale SIN la firma de Apple (hace falta la cuenta de desarrollador de Apple, que es paga). Sin firma, la Mac no lo deja
# abrir a la primera: se cierra el aviso, se va a Ajustes del Sistema > Privacidad y seguridad y abajo se toca «Abrir igualmente»
# (en las Mac viejas alcanzaba con clic derecho > Abrir).
# Es el instalador común de la Mac: no lleva la página de «seguime» ni el avatar del de Windows.
set -euo pipefail
BUILD="${1:?falta la carpeta de compilación}"
AQUI="$(cd "$(dirname "$0")/.." && pwd)"
VERSION="$(head -n 1 "$AQUI/VERSION" | tr -d '\r\n ')"
ART="$BUILD/SKZGravity_artefacts/Release"
RAIZ="$(mktemp -d)"
mkdir -p "$RAIZ/Library/Audio/Plug-Ins/VST3" "$RAIZ/Library/Audio/Plug-Ins/Components" "$RAIZ/Library/Audio/Plug-Ins/CLAP" "$RAIZ/Applications"
cp -R "$ART/VST3/SKZ GRAVITY.vst3" "$RAIZ/Library/Audio/Plug-Ins/VST3/"
cp -R "$ART/AU/SKZ GRAVITY.component" "$RAIZ/Library/Audio/Plug-Ins/Components/"
cp -R "$ART/CLAP/SKZ GRAVITY.clap" "$RAIZ/Library/Audio/Plug-Ins/CLAP/"
cp -R "$ART/Standalone/SKZ GRAVITY.app" "$RAIZ/Applications/"
# las licencias del código de otros y de las letras (Bodoni Moda y Jost): tienen que ir con cada copia
mkdir -p "$RAIZ/Library/Application Support/SKZ GRAVITY"
cp "$AQUI/recursos/licencias.txt" "$RAIZ/Library/Application Support/SKZ GRAVITY/"
# código abierto (AGPLv3): la licencia y el código de otros que lleva adentro, como en SKZ BINARY
cp "$AQUI/LICENSE" "$RAIZ/Library/Application Support/SKZ GRAVITY/LICENSE.txt"
cp "$AQUI/TERCEROS.txt" "$RAIZ/Library/Application Support/SKZ GRAVITY/"
# (0.5.0) el instructivo en PDF, los dos idiomas: mismo lugar que en SKZ COSMOS y SKZ BINARY
cp "$AQUI/instructivo/SKZ-GRAVITY-instructivo.pdf" "$AQUI/instructivo/SKZ-GRAVITY-manual-en.pdf" "$RAIZ/Library/Application Support/SKZ GRAVITY/"
# Al terminar de instalar se abre el instructivo para quien está sentado en la Mac (igual que en SKZ COSMOS). No se abre si se
# instaló por línea de comandos (el botón Actualizar o las pruebas).
SCRIPTS="$(mktemp -d)"
cat > "$SCRIPTS/postinstall" <<'FIN'
#!/bin/bash
if [ -z "${COMMAND_LINE_INSTALL:-}" ]; then
  USUARIO="$(stat -f %Su /dev/console 2>/dev/null || true)"
  if [ -n "$USUARIO" ] && [ "$USUARIO" != "root" ]; then
    sudo -u "$USUARIO" open "/Library/Application Support/SKZ GRAVITY/SKZ-GRAVITY-instructivo.pdf" || true
  fi
fi
exit 0
FIN
chmod +x "$SCRIPTS/postinstall"
mkdir -p "$AQUI/instalador/out"
SALIDA="$AQUI/instalador/out/SKZ-GRAVITY-$VERSION-mac.pkg"
# Los paquetes vienen «relocatable» de fábrica: si en la Mac ya había otra copia del plugin en otra carpeta, el instalador
# «actualizaba» esa y la nueva no llegaba a /Library/Audio/Plug-Ins. Con esto cada cosa va siempre a su lugar. Si este paso no
# sale, el instalador se arma igual, a la manera de SKZ COSMOS.
PLIST="$(mktemp -d)/componentes.plist"
fijos=0
if pkgbuild --analyze --root "$RAIZ" "$PLIST"; then
  while /usr/libexec/PlistBuddy -c "Print :$fijos" "$PLIST" >/dev/null 2>&1; do
    /usr/libexec/PlistBuddy -c "Set :$fijos:BundleIsRelocatable false" "$PLIST" 2>/dev/null \
      || /usr/libexec/PlistBuddy -c "Add :$fijos:BundleIsRelocatable bool false" "$PLIST" || { fijos=0; break; }
    fijos=$((fijos + 1))
  done
fi
echo "Paquetes fijos en su carpeta: $fijos"
/usr/libexec/PlistBuddy -c "Print" "$PLIST" || true
if [ "$fijos" -gt 0 ] && pkgbuild --root "$RAIZ" --component-plist "$PLIST" --scripts "$SCRIPTS" --identifier com.beskillz.skzgravity --version "$VERSION" --install-location / "$SALIDA"; then
  echo "Instalador armado con los paquetes fijos"
else
  echo "Instalador armado a la manera común"
  rm -f "$SALIDA"
  pkgbuild --root "$RAIZ" --scripts "$SCRIPTS" --identifier com.beskillz.skzgravity --version "$VERSION" --install-location / "$SALIDA"
fi
echo "Listo: $SALIDA"
shasum -a 256 "$SALIDA"
