# SKZ GRAVITY

**El balance tonal de tu mezcla contra tus referencias, en una perilla.** Plugin gratis y de código abierto de
[BE SKILLZ](https://soundcloud.com/beskillz), productor y DJ de Córdoba, Argentina. VST3, CLAP, Audio Unit y app, para Windows y Mac.

![La ventana de SKZ GRAVITY](herramientas/instructivo/fotos/es/ventana.jpg)

- **Mide y corrige:** compara tu mezcla con un estilo o con tus temas de referencia en siete zonas (de SUB a PLATOS) y la acerca
  con una sola perilla, la luna. Sin demora: no agrega latencia.
- **Tus referencias, en tu tono:** cargás tus temas una vez y quedan en una biblioteca, con género, BPM, tono y LUFS. La referencia
  se pasa al tono de tu tema antes de comparar.
- **Todo se calcula en tu computadora:** guarda la medida de cada referencia, no el audio, y tus temas no salen de ahí.

**Bajalo:** [skillzacademy.art/gravity](https://skillzacademy.art/gravity) · **Instructivo:** [en castellano](instructivo/SKZ-GRAVITY-instructivo.pdf) ·
[in English](instructivo/SKZ-GRAVITY-manual-en.pdf) · **Si algo no anda:** el botón FIX del plugin.

*In English: a free, open source tonal balance plugin. It measures your mix against a style or your own reference tracks across
seven zones and brings it closer with one knob (the moon), with no latency. Your references live in a library (genre, BPM, key,
LUFS) and are moved to your track's key before comparing. The code and its comments are in Spanish; the plugin and the manual are
in both languages.*

## Compilar

Hace falta [JUCE 8.0.17](https://github.com/juce-framework/JUCE) y [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions)
(con sus submódulos) en `libs/JUCE` y `libs/clap-juce-extensions`, más CMake y Ninja. Los commits exactos están en
`.github/workflows/mac.yml`.

- **Windows** (Visual Studio 2022 Build Tools): `powershell -ExecutionPolicy Bypass -File armar.ps1` (arma en `C:\dev\skzg-build`)
- **Mac:** `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build`, y `instalador/armar_pkg.sh build` para el .pkg

El dibujo del instalador de Windows (el fondo y los cuadros del avatar que baila) no está acá: `instalador/armar_instalador.ps1` lo
necesita. El plugin se compila igual sin eso.

El programa de pruebas (`armar.ps1 -Prueba`, y después `SKZGravityPrueba.exe tema.wav carpeta`) pasa audio por el mismo motor del
plugin y comprueba cada cosa con números. `armar.ps1 -Daw` arma un DAW de prueba que carga el VST3 ya armado, sin instalar nada.

| Dónde | Qué |
|---|---|
| `src/Analizador.*`, `src/Bandas.h` | lo que se mide: las curvas en 125 bandas, las siete zonas, los picos y los LUFS |
| `src/Shape.*`, `src/Motor.*` | SHAPE: las cuentas de la corrección y lo que suena |
| `src/Objetivos.*` | los estilos y las referencias contra los que se compara |
| `src/Biblioteca.*`, `src/Tono.*`, `src/Tempo.*` | la biblioteca de referencias, el tono y el BPM de cada tema |
| `src/Marea.*`, `src/Mar.*`, `src/MarSimple.cpp`, `recursos/mar/` | la ventana: el mar y la luna (en la placa de video, o el dibujo simple si no hay) |
| `src/Editor.*`, `src/Paneles.*`, `src/Piezas.h`, `src/Guia.h` | los botones, los paneles y la ayuda paso a paso |
| `src/Soporte.h` | los botones FIX y ACTUALIZAR |
| `herramientas/prueba/`, `herramientas/daw/` | las pruebas |

## Licencia

Copyright © 2026 Jose Manuel Castelli (BE SKILLZ).

El código es libre: se puede usar, estudiar, cambiar y compartir con la **[GNU Affero General Public License, versión 3](LICENSE)**. Si
repartís una versión cambiada, su código también tiene que quedar abierto con la misma licencia. Va sin ninguna garantía.

Los nombres **SKZ GRAVITY**, **SKZ MACHINES** y **BE SKILLZ**, el logo y el avatar no entran en esa licencia: si hacés tu versión,
ponele otro nombre, otro ícono y otros códigos de plugin. El código de otros que lleva adentro y las letras (Bodoni Moda y Jost),
con sus licencias, están en [TERCEROS.txt](TERCEROS.txt).

---

Seguime: [Instagram](https://www.instagram.com/beskillz.music) · [SoundCloud](https://soundcloud.com/beskillz) ·
[Spotify](https://open.spotify.com/artist/3Nhg1M2RXA1gwTpSnS7TW2)
