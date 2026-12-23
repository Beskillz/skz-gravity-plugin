# -*- coding: utf-8 -*-
"""Los textos del instructivo de SKZ GRAVITY (castellano e inglés). BORRADOR del 22/12/2026: sale el miércoles 23/12/2026.
Se arma con armar.py (el mismo molde que el de SKZ BINARY y el de SKZ COSMOS). Lo que se nombra acá tiene que existir en el plugin
con ese mismo nombre. Revisado el 22/12 contra la ventana de la 0.5.0 («Tus referencias» y «En tu tono» incluidos), y de nuevo a la
noche con la página «Dos modos» (Normal · Drop y break, y Bajo rendimiento).
El código abierto (AGPLv3) quedó confirmado el 22/12 a la noche; la dirección del repositorio público (CODIGO) se sumó el 23/12,
el día de la salida."""

# Las fotos (HUECOS): fotos/<idioma>/<nombre>.jpg. Mientras falten, armar.py dibuja un recuadro con lo que va.
# nombre: (qué tiene que mostrar, de qué captura sale y qué recorte en la ventana de 1180 × 758)
# La dirección del código abierto (sin «https://», como se lee en la hoja). Vacía, la frase sale sin dirección.
CODIGO = 'github.com/Beskillz/skz-gravity-plugin'
def _codigo(): return (': <span style="white-space:nowrap">' + CODIGO + '</span>') if CODIGO else ''

FOTOS = {
    'ventana': ('SENCILLO entero, con un tema sonando y la frase grande a la vista', 'sencillo.png entera (1500 px de ancho)'),
    'biblioteca': ('La ventana con la lista de referencias abierta y una elegida', 'biblioteca.png entera (1500 px de ancho)'),
    'tono': ('El renglón del tono (ej. RE# → DO#) con el selector al lado', 'tono.png, de (790, 92) a (1160, 224)'),
    'luna': ('La luna con SHAPE y, abajo, la marea', 'sencillo.png, de (300, 80) a (880, 500)'),
    'avanzado': ('AVANZADO entero: las siete bolas con su imán', 'avanzado.png entera (1500 px de ancho)'),
    'drop': ('SENCILLO con drop y break: Aprender el drop, Aprender el break y Volver al modo normal', 'drop.png, de (780, 118) a (1160, 340)'),
    'mas': ('El panel Más con Normal · Drop y break arriba y Bajo rendimiento abajo', 'mas.png, de (780, 8) a (1172, 696)'),
}

PORTADA = {
    'es': {'titulo': 'Instructivo', 'bajada': 'Tu mezcla, contra tu referencia. Y una perilla para acercarla: la luna.',
           'nota': 'Se lee en cinco minutos. Para empezar alcanza con la página 2.'},
    'en': {'titulo': 'Manual', 'bajada': 'Your mix against your reference. And one knob to bring it closer: the moon.',
           'nota': 'A five-minute read. Page 2 is enough to get going.'},
}

INICIO = {
    'es': {
        'titulo': 'Antes de empezar', 'sub': 'en un minuto',
        'pasos': [
            ('Ponelo al final de tu mezcla', 'En el máster o en el grupo que quieras medir, en Ableton Live, FL Studio o cualquier programa que abra VST3, CLAP o (en Mac) AU. Aparece como <b>SKZ MACHINES → SKZ GRAVITY</b>. Si no lo ves: en Ableton, Preferencias → Plug-ins → Volver a escanear; en FL Studio, Opciones → Administrar plugins → Buscar plugins.'),
            ('Decile a qué tiene que sonar', 'En <b>Tiene que sonar a</b> elegís un estilo o una referencia tuya (páginas 4 y 5).'),
            ('Dale play y tocá Aprender', 'En la parte más llena del tema. Escucha un rato y te dice, en una frase y zona por zona, qué te falta y qué te sobra.'),
            ('Girá la luna', 'Es <b>SHAPE</b>, la única perilla: acerca tu mezcla a la referencia. Con <b>Sin SHAPE</b> escuchás cómo estaba.'),
        ],
        'a_t': 'Sencillo o Avanzado',
        'a': 'Abre siempre en <b>SENCILLO</b>: la frase, la luna, a qué tiene que sonar, Aprender y Sin SHAPE. Con <b>Avanzado</b> te hundís en el mar: ahí están las siete bolas con su imán y todo lo demás. Se vuelve con <b>Volver a lo simple</b> y no se pierde nada.',
        'b_t': 'También es una app',
        'b': 'Con el plugin se instala la app <b>SKZ GRAVITY</b>: con <b>Abrir un tema</b> (o soltándolo en la ventana) medís un tema sin abrir tu programa de música, y con <b>Guardar WAV</b> te llevás el resultado.',
        'indice_t': 'Qué hay en este instructivo',
    },
    'en': {
        'titulo': 'Before you start', 'sub': 'in one minute',
        'pasos': [
            ('Put it at the end of your mix', 'On the master or on the group you want to measure, in Ableton Live, FL Studio or any program that opens VST3, CLAP or (on Mac) AU. It shows up as <b>SKZ MACHINES → SKZ GRAVITY</b>. Not there? Ableton: Preferences → Plug-ins → Rescan; FL Studio: Options → Manage plugins → Find plugins.'),
            ('Tell it what it has to sound like', 'In <b>It has to sound like</b> pick a style or one of your own references (pages 4 and 5).'),
            ('Press play and click Learn', 'On the fullest part of the track. It listens for a while and tells you, in one phrase and zone by zone, what you need more of and what is too much.'),
            ('Turn the moon', 'It is <b>SHAPE</b>, the only knob: it brings your mix closer to the reference. <b>Without SHAPE</b> lets you hear how it was.'),
        ],
        'a_t': 'Simple or Advanced',
        'a': 'It always opens in <b>SIMPLE</b>: the phrase, the moon, what it has to sound like, Learn and Without SHAPE. <b>Advanced</b> dives into the sea: the seven balls with their magnet and everything else live there. <b>Back to simple</b> brings you back; nothing is lost.',
        'b_t': 'It is also an app',
        'b': 'The plugin comes with the <b>SKZ GRAVITY</b> app: <b>Open a track</b> (or drop it on the window) measures a track without opening your music program, and <b>Save WAV</b> gives you the result.',
        'indice_t': 'What is in this manual',
    },
}

# x, y en la ventana de 1180 × 758, sobre la captura de la 0.5.0.
SENCILLO_MARCAS = {
    'es': [(22, 128), (492, 130), (786, 150), (786, 198), (786, 247), (1132, 247), (60, 440), (22, 628), (975, 74), (828, 44), (1152, 44)],
    'en': [(22, 128), (492, 130), (786, 150), (786, 198), (786, 247), (1150, 247), (60, 440), (22, 628), (975, 74), (828, 44), (1152, 44)]}
SENCILLO = {
    'es': {
        'titulo': 'La ventana', 'sub': 'dónde está cada cosa',
        'marcas': [
            '<b>La frase</b>: lo que más le falta o le sobra a tu mezcla contra la referencia, y cuántos dB.',
            '<b>La luna es SHAPE</b>: arrastrala. A más luna, más se acerca tu mezcla a la referencia.',
            '<b>Tiene que sonar a</b>: el estilo o la referencia contra la que se mide.',
            '<b>Tus referencias</b>: tu biblioteca (página 5). Al lado, <b>En tu tono</b>: a qué nota pasó la referencia (página 6).',
            '<b>Aprender</b>: escucha tu tema para saber qué corregir. Si cambiaste la mezcla, <b>Aprender de nuevo</b>.',
            '<b>Sin SHAPE</b>: sale exactamente lo que entra, como si el plugin no estuviera.',
            '<b>La marea</b>: la línea dorada es la referencia y la blanca, tu mezcla. Azul donde falta, rojo donde sobra.',
            '<b>Las siete zonas</b>: SUB, BOMBO, BAJO, CUERPO, VOZ, PRESENCIA y PLATOS, cada una con sus dB de más o de menos.',
            '<b>Avanzado</b>: las siete bolas con su imán. Página 8.',
            '<b>?</b> abre la ayuda. <b>FIX</b>: contame algo que no anda o una idea. El idioma. Y <b>Actualizar</b>, al lado de la versión.',
            'Las redes de BE SKILLZ.',
        ],
        'bloques_t': 'Con el mouse',
        'bloques': ['<b>Dejá el mouse quieto</b> sobre cualquier cosa y te dice qué es.',
                    '<b>La luna y las zonas se arrastran</b> directo, sin buscar otra perilla.',
                    '<b>Agrandá la ventana</b> arrastrando la esquina de abajo a la derecha.'],
    },
    'en': {
        'titulo': 'The window', 'sub': 'where everything is',
        'marcas': [
            '<b>The phrase</b>: what your mix needs most, or has too much of, against the reference, and by how many dB.',
            '<b>The moon is SHAPE</b>: drag it. More moon, closer to the reference.',
            '<b>It has to sound like</b>: the style or reference you are measured against.',
            '<b>Your references</b>: your library (page 5). Next to it, <b>In your key</b>: the note the reference was moved to (page 6).',
            '<b>Learn</b>: listens to your track to know what to correct. If you changed the mix, <b>Learn again</b>.',
            '<b>Without SHAPE</b>: the output is exactly the input, as if the plugin were not there.',
            '<b>The tide</b>: the golden line is the reference and the white one is your mix. Blue where it is short, red where there is too much.',
            '<b>The seven zones</b>: SUB, KICK, BASS, BODY, VOICE, PRESENCE and CYMBALS, each with its dB over or under.',
            '<b>Advanced</b>: the seven balls with their magnet. Page 8.',
            '<b>?</b> opens the help. <b>FIX</b>: tell me something that does not work, or an idea. The language. And <b>Update</b>, next to the version.',
            'BE SKILLZ links.',
        ],
        'bloques_t': 'With the mouse',
        'bloques': ['<b>Rest the mouse</b> on anything and it tells you what it is.',
                    '<b>The moon and the zones are dragged</b> directly; there is no other knob to look for.',
                    '<b>Resize the window</b> by dragging the bottom right corner.'],
    },
}

# páginas con una foto y bloques
PAGINAS = [
    {'id': 'referencia', 'foto': None,
     'es': {'titulo': 'A qué tiene que sonar', 'sub': 'el estilo o tu referencia',
            'bloques': [
                ('Tres maneras', ['<b>Un estilo</b> de la lista: una curva de ese género, para arrancar.',
                                  '<b>Tu estilo propio</b>: lo armás con varios temas tuyos o que te gusten, y queda guardado.',
                                  '<b>Una referencia tuya</b>: un tema que cargaste en tu biblioteca (página siguiente).']),
                ('Aprender', 'SKZ GRAVITY no corrige a ciegas: primero escucha tu tema. Dale play en la parte más llena y tocá <b>Aprender</b>. Si el drop y el break son muy distintos, con <b>Drop y break</b> aprende cada uno por separado y corrige cada uno a su manera (página 9).'),
                ('Qué te dice', ['<b>La frase</b>: lo más importante, en palabras.', '<b>Cada zona</b>: cuántos dB tiene de más o de menos contra la referencia.',
                                 'Si con la corrección el pico pasa de 0, te avisa en rojo: bajá lo que entra o dejá un limitador después.']),
                ('Un consejo', 'La referencia manda. Elegí una que suene como querés sonar vos, no la más fuerte.'),
            ]},
     'en': {'titulo': 'What it has to sound like', 'sub': 'the style or your reference',
            'bloques': [
                ('Three ways', ['<b>A style</b> from the list: a curve for that genre, to get going.',
                                '<b>Your own style</b>: build it from several tracks, yours or ones you like, and it is saved.',
                                '<b>One of your references</b>: a track you loaded into your library (next page).']),
                ('Learn', 'SKZ GRAVITY does not correct blindly: it listens to your track first. Press play on the fullest part and click <b>Learn</b>. If the drop and the break are very different, <b>Drop and break</b> learns them separately and corrects each its own way (page 9).'),
                ('What it tells you', ['<b>The phrase</b>: the main thing, in words.', '<b>Each zone</b>: how many dB over or under the reference.',
                                       'If the correction pushes the peak over 0, it warns you in red: lower the input or leave a limiter after it.']),
                ('A tip', 'The reference rules. Pick one that sounds the way you want to sound, not the loudest one.'),
            ]}},
    {'id': 'biblioteca', 'foto': 'biblioteca', 'ancho': 82,
     'es': {'titulo': 'Tus referencias', 'sub': 'tu biblioteca',
            'bloques': [
                ('Qué es', 'La música a la que querés sonar, guardada y ordenada. No trae temas de fábrica: la armás vos. Se abre con <b>Tus referencias</b>, debajo de «Tiene que sonar a».'),
                ('Cargar', 'Con <b>Cargar temas…</b>, o soltando los archivos en la lista: los que quieras, todos juntos. Te pregunta el género (podés dejarlo vacío) y mide cada uno.'),
                ('La lista', ['Cada una con su <b>nombre</b>, <b>género</b>, <b>BPM</b>, <b>tono</b>, <b>LUFS</b> y el día que la cargaste.',
                              'El <b>BPM</b> y el <b>tono</b> los saca solo al medir. Si le erró, clic derecho (o <b>Género, BPM, tono…</b>) y lo corregís: el doble, la mitad, o el que vos digas.']),
                ('Encontrar una', ['<b>Buscás</b> por nombre, género, BPM (128, o de tanto a tanto: 124-130) o tono (FA#).', '<b>Filtrás</b> por género.', '<b>Ordenás</b> tocando el título de cualquier columna.']),
                ('Trabajar con una', 'Doble clic, o <b>Usar en todo el tema</b>, y es tu referencia. Con <b>Usar en una zona</b> va solo a SUB, BOMBO, BAJO… o a los graves, los medios o los agudos. Y se pasa sola al tono de tu tema: es la página que sigue.'),
                ('Dónde quedan', 'En tu compu, en <b>Documentos › SKZ GRAVITY › referencias</b>. Se guarda la medida, no el audio: tu archivo no se copia ni se toca. El plugin no sube nada.'),
            ]},
     'en': {'titulo': 'Your references', 'sub': 'your library',
            'bloques': [
                ('What it is', 'The music you want to sound like, saved and sorted. There are no factory tracks: you build it. Open it with <b>Your references</b>, under «It has to sound like».'),
                ('Loading', '<b>Load tracks…</b>, or drop the files on the list: as many as you like, all at once. It asks for the genre (you can leave it empty) and measures each one.'),
                ('The list', ['Each one with its <b>name</b>, <b>genre</b>, <b>BPM</b>, <b>key</b>, <b>LUFS</b> and the day you loaded it.',
                              '<b>BPM</b> and <b>key</b> are worked out when it measures. If one is wrong, right click (or <b>Genre, BPM, key…</b>) and fix it: double, half, or whatever you say.']),
                ('Finding one', ['<b>Search</b> by name, genre, BPM (128, or a range: 124-130) or key (F#).', '<b>Filter</b> by genre.', '<b>Sort</b> by clicking any column title.']),
                ('Working with one', 'Double click, or <b>Use on the whole track</b>, and it is your reference. <b>Use on one zone</b> sends it only to SUB, KICK, BASS… or to the lows, the mids or the highs. And it is moved to your track\'s key by itself: see the next page.'),
                ('Where they live', 'On your computer, in <b>Documents › SKZ GRAVITY › referencias</b>. It keeps the measurement, not the audio: your file is not copied or touched. The plugin uploads nothing.'),
            ]}},
    {'id': 'tono', 'foto': 'tono',
     'es': {'titulo': 'En tu tono', 'sub': 'la referencia, a tu nota',
            'bloques': [
                ('Para qué', 'Una referencia en otra nota tiene el bombo y el bajo en otro lugar que los tuyos, y la comparación de los graves te pide cosas que no van. Por eso SKZ GRAVITY pasa la referencia al tono de tu tema antes de comparar.'),
                ('Lo hace solo', 'Cuando elegís la referencia, corre sus notas a las de tu tema y te lo muestra al lado de «Tus referencias»: <b>En tu tono: RE# → DO#</b> (la nota de la referencia → la de tu tema). Lo que no es nota (los golpes, los platos, el aire) queda donde estaba.'),
                ('El tono de tu tema', 'Lo saca cuando tocás <b>Aprender</b>. Hasta entonces dice «Tono: falta aprender tu tema».'),
                ('En Avanzado', 'Es el botón <b>Tono: RE# → DO#</b>, arriba, al lado de <b>Tus referencias</b>. La referencia propia de una zona también se pasa (de SUB a VOZ; más arriba no hay notas).'),
                ('Hasta dónde', 'La corre por el camino más corto y nunca más de 7 semitonos. Los estilos de muestra de la lista no tienen notas: con ellos el renglón no aparece.'),
                ('Si le erró', 'Tocá ese renglón. Ahí podés poner vos el tono de tu tema (<b>Lo pongo yo</b>), corregir el de la referencia, o apagar <b>Pasar las referencias al tono de mi tema</b>.'),
            ]},
     'en': {'titulo': 'In your key', 'sub': 'the reference, on your note',
            'bloques': [
                ('What for', 'A reference in another key has its kick and bass in a different place from yours, so comparing the low end asks for things that do not fit. That is why SKZ GRAVITY converts the reference to your track\'s key before comparing.'),
                ('It does it by itself', 'When you pick the reference, it moves its notes to your track\'s and shows it next to «Your references»: <b>In your key: D# → C#</b> (the reference\'s note → your track\'s). What is not a note (hits, cymbals, air) stays where it was.'),
                ('Your track\'s key', 'It works it out when you click <b>Learn</b>. Until then it says «Key: learn your track first».'),
                ('In Advanced', 'It is the <b>Key: D# → C#</b> button, at the top, next to <b>Your references</b>. A zone\'s own reference is moved too (from SUB to VOICE; above that there are no notes).'),
                ('How far', 'It takes the shortest way and never moves more than 7 semitones. The sample styles in the list have no notes: with them the line does not show.'),
                ('If it got it wrong', 'Click that line. There you can set your track\'s key yourself (<b>I set it</b>), fix the reference\'s, or turn off <b>Move the references to my track\'s key</b>.'),
            ]}},
    {'id': 'shape', 'foto': 'luna', 'ancho': 62,
     'es': {'titulo': 'SHAPE', 'sub': 'la luna',
            'bloques': [
                ('Cuánto', 'Arranca en 40 %. Subila hasta que tu mezcla se acerque a la referencia sin dejar de ser la tuya; si tenés que llevarla al tope, conviene volver a la mezcla.'),
                ('Comparar de verdad', ['<b>AUTO GAIN</b> empareja el volumen de antes y después, para que no te gane el más fuerte.',
                                        '<b>Escuchar: Con / Sin / Solo el cambio</b> (en Avanzado). «Solo el cambio» es lo que SHAPE agrega o saca.',
                                        '<b>Ajuste A / B</b>: dos ajustes distintos para ir y volver.']),
                ('Cuánto puede mover', '<b>Máximo</b> es el tope de dB por zona y <b>Alisado</b>, qué tan fina o tan ancha es la corrección. Están en Avanzado.'),
                ('No agrega demora', 'Latencia 0: se puede dejar puesto mientras producís.'),
            ]},
     'en': {'titulo': 'SHAPE', 'sub': 'the moon',
            'bloques': [
                ('How much', 'It starts at 40 %. Raise it until your mix gets close to the reference while still being yours; if you need it all the way up, go back to the mix.'),
                ('Comparing fairly', ['<b>AUTO GAIN</b> matches the level before and after, so the louder one does not win.',
                                      '<b>Listen: With / Without / Only the change</b> (in Advanced). «Only the change» is what SHAPE adds or removes.',
                                      '<b>Setting A / B</b>: two different settings to go back and forth.']),
                ('How far it can go', '<b>Maximum</b> is the dB limit per zone and <b>Smoothing</b>, how fine or how broad the correction is. Both are in Advanced.'),
                ('No added delay', 'Zero latency: you can leave it on while you produce.'),
            ]}},
    {'id': 'avanzado', 'foto': 'avanzado',
     'es': {'titulo': 'Avanzado', 'sub': 'abajo del mar, el imán',
            'bloques': [
                ('Las siete bolas', 'Una por zona, agarrada por su imán. <b>Arrastrá una</b> y la retocás vos: un boost para esa zona (o se lo sacás). <b>REF</b> la manda sola a la referencia. <b>Borrar retoques</b> las devuelve a donde las deja SHAPE.'),
                ('Cada zona, su referencia', 'Debajo de cada zona dice a qué mira: <b>la del estilo</b> o una tuya. Tocá ahí (o clic derecho en la zona) y, en <b>LA REFERENCIA DE ESTA ZONA</b>, la elegís de tus referencias o cargás un archivo: los platos de un tema, el bajo de otro, la voz de un stem.'),
                ('Los graves, afinados', ['Con clic derecho en SUB, BOMBO o BAJO le decís <b>en qué nota está tu bombo y tu bajo</b>, y el retoque va a esa nota.',
                                          'Ahí mismo, tres seteos de graves de un clic: <b>BOMBO ADELANTE</b>, <b>BAJO ADELANTE</b> y <b>CADA UNO EN SU NOTA</b>.']),
                ('Más', 'En <b>Más</b> están los armónicos (opcionales: agregan lo que el ecualizador solo no puede), la velocidad de la medida, centro y costados, los estilos y la curva de cerca. También <b>Normal · Drop y break</b> y <b>Bajo rendimiento</b>: es la página que sigue.'),
            ]},
     'en': {'titulo': 'Advanced', 'sub': 'under the sea, the magnet',
            'bloques': [
                ('The seven balls', 'One per zone, held by its magnet. <b>Drag one</b> to boost that zone (or cut it). <b>REF</b> sends it to the reference by itself. <b>Clear tweaks</b> puts them back where SHAPE leaves them.'),
                ('Each zone, its reference', 'Under each zone it says what it looks at: <b>the style\'s</b> or one of yours. Click there (or right click the zone) and, under <b>THIS ZONE\'S REFERENCE</b>, pick it from your references or load a file: the cymbals of one track, the bass of another, the voice from a stem.'),
                ('The low end, in tune', ['Right click SUB, KICK or BASS to tell it <b>which note your kick and your bass are on</b>, and the tweak goes to that note.',
                                          'Right there, three one-click low-end presets: kick forward, bass forward, and each one on its own note.']),
                ('More', '<b>More</b> has the harmonics (optional: they add what the equalizer alone cannot), the measuring speed, mid and sides, the styles and the close-up curve. Also <b>Normal · Drop and break</b> and <b>Low performance</b>: see the next page.'),
            ]}},
    {'id': 'modos', 'foto': 'drop', 'ancho': 46, 'costado': (3, 'mas', 3),
     'es': {'titulo': 'Dos modos', 'sub': 'drop y break · bajo rendimiento',
            'bloques': [
                ('Drop y break: para qué', 'Si el drop y el break de tu tema son muy distintos, una sola corrección no les queda bien a los dos. Con <b>Drop y break</b>, SKZ GRAVITY aprende una corrección para cada parte y usa sola la de la parte que está sonando. El modo de siempre, con una sola corrección para todo el tema, es <b>Normal</b>.'),
                ('Cómo se prende', 'En <b>Avanzado › Más</b>, arriba de todo, están las dos opciones: <b>Normal</b> y <b>Drop y break</b>. La que está en amarillo es el modo en el que estás. Tocá <b>Drop y break</b> y el botón de aprender pasa a ser dos: poné a sonar el drop y tocá <b>Aprender el drop</b>; después el break, y <b>Aprender el break</b>.'),
                ('Cómo se apaga', ['En <b>Sencillo</b>: <b>Volver al modo normal</b>, al lado de «Aprender el break» (la foto de arriba).',
                                   'En <b>Avanzado</b>: <b>Modo normal</b>, al lado de los botones de aprender, o <b>Normal</b> en <b>Más</b>.',
                                   'No se pierde nada: lo que aprendió de cada parte queda guardado. Entrás y salís cuando quieras.']),
                ('Bajo rendimiento: para qué', 'Para compus flojas, o si la ventana se mueve a los saltos. El mar se dibuja con menos detalle y menos veces por segundo, y la ventana gasta bastante menos. <b>El sonido y la corrección no cambian.</b>'),
                ('Cómo se prende y se apaga', ['En <b>Avanzado › Más › Ver</b>: <b>Bajo rendimiento</b>. En amarillo está prendido; se apaga tocándolo de nuevo.',
                                               'Mientras está puesto, arriba a la izquierda (al lado de Actualizar) dice <b>Bajo rendimiento: puesto</b>, también en Sencillo. Tocás ahí y se apaga.',
                                               'Si SKZ GRAVITY nota que tu compu no llega, ahí mismo te lo ofrece: <b>¿Va lenta? Probá bajo rendimiento</b>.',
                                               'Queda guardado en esa compu, no en el proyecto.']),
                ('Lo que ya hace solo', 'Aunque no lo prendas, SKZ GRAVITY baja solo el detalle del mar cuando la placa de video no da abasto, y si la compu no tiene con qué dibujarlo usa un dibujo más simple.'),
            ]},
     'en': {'titulo': 'Two modes', 'sub': 'drop and break · low performance',
            'bloques': [
                ('Drop and break: what for', 'If the drop and the break of your track are very different, one correction does not suit both. With <b>Drop and break</b>, SKZ GRAVITY learns one correction for each part and uses whichever is playing. The usual mode, with one correction for the whole track, is <b>Normal</b>.'),
                ('Turning it on', 'In <b>Advanced › More</b>, at the very top, there are two options: <b>Normal</b> and <b>Drop and break</b>. The yellow one is the mode you are in. Click <b>Drop and break</b> and the learn button becomes two: play the drop and click <b>Learn the drop</b>; then the break, and <b>Learn the break</b>.'),
                ('Turning it off', ['In <b>Simple</b>: <b>Back to normal mode</b>, next to «Learn the break» (the picture above).',
                                    'In <b>Advanced</b>: <b>Normal mode</b>, next to the learn buttons, or <b>Normal</b> in <b>More</b>.',
                                    'Nothing is lost: what it learned for each part is kept. Go in and out whenever you like.']),
                ('Low performance: what for', 'For slower computers, or if the window moves in jumps. The sea is drawn with less detail and fewer times per second, and the window uses a lot less. <b>The sound and the correction do not change.</b>'),
                ('Turning it on and off', ['In <b>Advanced › More › Show</b>: <b>Low performance</b>. Yellow means on; click it again to turn it off.',
                                           'While it is on, the top left (next to Update) says <b>Low performance: on</b>, in Simple too. Click there and it turns off.',
                                           'If SKZ GRAVITY notices your computer is struggling, it offers it right there: <b>Running slow? Try low performance</b>.',
                                           'It is saved on that computer, not in the project.']),
                ('What it already does by itself', 'Even if you never turn it on, SKZ GRAVITY lowers the detail of the sea by itself when the graphics card cannot keep up, and if the computer has nothing to draw it with it uses a simpler drawing.'),
            ]}},
    {'id': 'ayuda', 'foto': None,
     'es': {'titulo': 'Si algo no anda', 'sub': 'lo primero que hay que mirar',
            'bloques': [
                ('No aparece en mi programa', 'Volvé a escanear los plugins (página 2). Se llama SKZ GRAVITY y está en la carpeta SKZ MACHINES. En Mac, si usás AU, prendé Audio Units.'),
                ('No me dice nada', 'Tiene que estar sonando el tema, y tenés que haber tocado <b>Aprender</b>. En silencio no mide.'),
                ('El pico pasa de 0', 'Es el aviso en rojo: SHAPE subió algo y el pico se pasó. Bajá lo que entra o dejá un limitador después.'),
                ('Le erró al tono', 'Tocá el renglón «En tu tono» y corregilo: el de tu tema o el de la referencia (página 6).'),
                ('Le erró al BPM', 'Suele ser el doble o la mitad. En Tus referencias, clic derecho → BPM (página 5).'),
                ('Cambié la mezcla y sigue corrigiendo lo de antes', 'Tocá <b>Aprender de nuevo</b>.'),
                ('Quedé en drop y break y quiero volver', 'Tocá <b>Volver al modo normal</b> (en Avanzado, <b>Modo normal</b> o <b>Más › Normal</b>). Página 9.'),
                ('La ventana va lenta o a los saltos', 'Prendé <b>Bajo rendimiento</b>: Avanzado › Más › Ver (página 9). El sonido no cambia.'),
                ('La ayuda de la ventana', 'El botón <b>?</b> te lleva paso a paso por la ventana.'),
            ]},
     'en': {'titulo': 'If something is off', 'sub': 'the first things to check',
            'bloques': [
                ('It does not show up in my program', 'Rescan your plugins (page 2). It is called SKZ GRAVITY and lives in the SKZ MACHINES folder. On Mac, if you use AU, turn Audio Units on.'),
                ('It tells me nothing', 'The track has to be playing, and you have to click <b>Learn</b>. It does not measure silence.'),
                ('The peak goes over 0', 'That is the red warning: SHAPE raised something and the peak went over. Lower the input or leave a limiter after it.'),
                ('It got the key wrong', 'Click the «In your key» line and fix it: your track\'s or the reference\'s (page 6).'),
                ('It got the BPM wrong', 'It is usually double or half. In Your references, right click → BPM (page 5).'),
                ('I changed the mix and it still corrects the old one', 'Click <b>Learn again</b>.'),
                ('I am stuck in drop and break and want to go back', 'Click <b>Back to normal mode</b> (in Advanced, <b>Normal mode</b> or <b>More › Normal</b>). Page 9.'),
                ('The window is slow or moves in jumps', 'Turn on <b>Low performance</b>: Advanced › More › Show (page 9). The sound does not change.'),
                ('The help in the window', 'The <b>?</b> button walks you through the window.'),
            ]}},
]

FINAL = {
    'es': {'titulo': 'FIX y BE SKILLZ', 'sub': 'para que siga mejorando', 'version': 'versión',
           'bloques': [
               ('FIX', 'Si algo no anda o se te ocurre una idea, tocá FIX y escribilo. Con MANDAR me llega lo que escribas, la versión, tu sistema y una foto de la ventana; nada más, y solo cuando tocás el botón. Fuera de eso, SKZ GRAVITY no manda nada.'),
               ('Actualizar', 'Arriba, al lado de la versión: te dice si hay una versión nueva y la instalás desde ahí.'),
               ('En Mac', 'La versión de Mac está menos probada que la de Windows. Si la usás, un FIX tuyo vale doble.'),
               ('Gratis y abierto', 'SKZ GRAVITY es gratis y el código es abierto (licencia AGPLv3)' + _codigo() + '. Lo hace SKZ MACHINES, la línea de plugins de BE SKILLZ, productor y DJ de Córdoba, Argentina.'),
           ],
           'seguime': 'Seguime: es gratis y me ayuda un montón'},
    'en': {'titulo': 'FIX and BE SKILLZ', 'sub': 'so it keeps getting better', 'version': 'version',
           'bloques': [
               ('FIX', 'If something does not work or you have an idea, press FIX and write it. SEND delivers what you write, the version, your system and a picture of the window; nothing else, and only when you press the button. Other than that, SKZ GRAVITY sends nothing.'),
               ('Update', 'At the top, next to the version: it tells you if there is a new version and you install it from there.'),
               ('On Mac', 'The Mac version is less tested than the Windows one. If you use it, your FIX counts double.'),
               ('Free and open', 'SKZ GRAVITY is free and the code is open source (AGPLv3)' + _codigo() + '. Made by SKZ MACHINES, the plugin line of BE SKILLZ, producer and DJ from Córdoba, Argentina.'),
           ],
           'seguime': 'Follow me: it is free and it helps me a lot'},
}
REDES = [('Instagram', '@beskillz.music', 'https://www.instagram.com/beskillz.music'), ('SoundCloud', 'soundcloud.com/beskillz', 'https://soundcloud.com/beskillz'),
         ('Spotify', 'BE SKILLZ', 'https://open.spotify.com/artist/3Nhg1M2RXA1gwTpSnS7TW2')]
