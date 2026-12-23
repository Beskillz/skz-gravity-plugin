#include "Biblioteca.h"

namespace grav
{
using namespace skz;
namespace
{
    juce::String notaTexto (int n, bool en)
    {
        static const char* es[12] { "DO", "DO#", "RE", "RE#", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "LA#", "SI" };
        static const char* in[12] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return n < 0 || n > 11 ? juce::String() : juce::String (en ? in[n] : es[n]);
    }
    const juce::String RAYA = juce::String::fromUTF8 ("\xe2\x80\x94");
    const char* const AUDIO = "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg";
    juce::String bpmTexto (const Vista& v, float bpm)
    {
        if (bpm <= 0.0f) return RAYA;
        return std::abs (bpm - std::round (bpm)) < 0.05f ? juce::String (juce::roundToInt (bpm)) : v.num (bpm, 1);
    }
}

CajaBiblio::CajaBiblio (Vista& v) : vista (v)
{
    lista.setModel (this);
    lista.setMultipleSelectionEnabled (true);
    lista.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    lista.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    lista.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, juce::Colour (0x669fc4ff));
    addAndMakeVisible (lista);
    buscar.setMultiLine (false);
    buscar.setSelectAllWhenFocused (true);
    buscar.setJustification (juce::Justification::centredLeft);
    buscar.onTextChange = [this] { armar(); };
    buscar.onEscapeKey = [this] { if (buscar.isEmpty()) { if (alCerrar) alCerrar(); } else { buscar.clear(); armar(); } };
    buscar.onReturnKey = [this] { if (! vistas.empty()) { lista.selectRow (0); lista.grabKeyboardFocus(); } };
    addAndMakeVisible (buscar);
    ponerTipo (cGenero, "agua", 14.0f);
    cGenero.onChange = [this]
    {
        const int id = cGenero.getSelectedId();
        filtroGenero = id == 2 ? juce::String ("-") : (id >= 10 && id - 10 < generos.size() ? generos[id - 10] : juce::String());
        armar();
    };
    addAndMakeVisible (cGenero);
    for (auto* b : { &bCargar, &bZona, &bDatos, &bBorrar }) { ponerTipo (*b, "agua", 14.0f); addAndMakeVisible (b); }
    ponerTipo (bUsar, "cta", 15.0f);
    addAndMakeVisible (bUsar);
    ponerTipo (bCerrar, "chico", 15.0f);
    addAndMakeVisible (bCerrar);
    bCerrar.onClick = [this] { if (alCerrar) alCerrar(); };
    bCargar.onClick = [this] { if (midiendo.isEmpty()) cargar ({}); else if (sePuedeCortar && alCortar) alCortar(); };
    bUsar.onClick = [this] { usar(); };
    bZona.onClick = [this] { menuZonas(); };
    bDatos.onClick = [this] { menuDatos (false); };
    bBorrar.onClick = [this] { borrar(); };
    for (auto* b : { &bCargar, &bZona, &bDatos, &bBorrar, &bUsar, &bCerrar }) b->setMouseClickGrabsKeyboardFocus (false);
    cGenero.setMouseClickGrabsKeyboardFocus (false);
    setWantsKeyboardFocus (true);
    textos();
}

CajaBiblio::~CajaBiblio() { lista.setModel (nullptr); }

void CajaBiblio::abrir (int zona)
{
    paraZona = zona;
    leer();
    textos();
}

void CajaBiblio::textos()
{
    const auto& v = vista;
    buscar.setTextToShowWhenEmpty (v.T ("Buscar: nombre, género, BPM o tono", "Search: name, genre, BPM or key"), tinta::cielo);
    buscar.setTooltip (v.T ("Un número busca por BPM (128, o de tanto a tanto: 124-130). Una nota, por tono (FA#).", "A number searches by BPM (128, or a range: 124-130). A note, by key (F#)."));
    bCerrar.setButtonText (U ("\xc3\x97"));
    bCerrar.setTooltip (v.T ("Cerrar", "Close"));
    bZona.setButtonText (v.T ("Usar en una zona", "Use on one zone"));
    bZona.setTooltip (v.T ("Solo para una zona (los platos de un tema, los graves de otro): el resto sigue mirando al estilo elegido.",
                           "Only for one zone (one track's cymbals, another's lows): the rest keeps looking at the chosen style."));
    bDatos.setButtonText (v.T ("Género, BPM, tono…", "Genre, BPM, key…"));
    bDatos.setTooltip (v.T ("Poné el género y corregí el BPM o el tono si le erró. Queda guardado en la referencia.", "Set the genre and fix the BPM or the key if it got them wrong. It is saved in the reference."));
    bBorrar.setButtonText (v.T ("Borrar", "Delete"));
    bBorrar.setTooltip (v.T ("La saca de tus referencias (va a la papelera). Tus temas no se tocan.", "Removes it from your references (goes to the bin). Your tracks are not touched."));
    cGenero.setTooltip (v.T ("Ver solo las de un género.", "Show only one genre."));
    llenarGeneros();
    botones();
    repaint();
}

void CajaBiblio::llenarGeneros()
{
    cGenero.clear (juce::dontSendNotification);
    cGenero.addItem (vista.T ("Todos los géneros", "Every genre"), 1);
    for (int k = 0; k < generos.size(); ++k) cGenero.addItem (generos[k], 10 + k);
    bool sinGenero = false;
    for (const auto& o : todas) sinGenero = sinGenero || o.genero.isEmpty();
    if (sinGenero && ! generos.isEmpty()) cGenero.addItem (vista.T ("Sin género", "No genre"), 2);
    int id = 1;
    if (filtroGenero == "-") id = sinGenero && ! generos.isEmpty() ? 2 : 1;
    else if (filtroGenero.isNotEmpty()) { const int k = generos.indexOf (filtroGenero, true); id = k >= 0 ? 10 + k : 1; }
    if (id == 1) filtroGenero = {};
    cGenero.setSelectedId (id, juce::dontSendNotification);
}

juce::StringArray CajaBiblio::archivosElegidos() const
{
    juce::StringArray a;
    for (int i : elegidas()) a.add (todas[(size_t) i].archivo);
    return a;
}

void CajaBiblio::elegirArchivos (const juce::StringArray& cuales)
{
    juce::SparseSet<int> s;
    for (int f = 0; f < (int) vistas.size(); ++f)
        if (cuales.contains (todas[(size_t) vistas[(size_t) f]].archivo)) s.addRange ({ f, f + 1 });
    lista.setSelectedRows (s, juce::dontSendNotification);
}

void CajaBiblio::leer()
{
    const auto antes = archivosElegidos();
    vistas.clear();
    lista.deselectAllRows();
    todas = Objetivos::biblioteca();
    generos.clear();
    for (const auto& o : todas) if (o.genero.isNotEmpty()) generos.addIfNotAlreadyThere (o.genero, true);
    generos.sortNatural();
    llenarGeneros();
    armar();
    elegirArchivos (antes);
    botones();
}

void CajaBiblio::armar()
{
    const auto antes = archivosElegidos();
    const auto texto = buscar.getText().trim();
    // un número busca por BPM («128», o de tanto a tanto: «124-130»); lo demás, por nombre, género o tono
    bool porBpm = false;
    double bpmDe = 0.0, bpmA = 0.0;
    if (texto.containsOnly ("0123456789., -") && texto.containsAnyOf ("0123456789"))
    {
        auto numero = [] (const juce::String& s) { return s.trim().replaceCharacter (',', '.').getDoubleValue(); };
        porBpm = true;
        bpmDe = bpmA = numero (texto.upToFirstOccurrenceOf ("-", false, false));
        if (texto.containsChar ('-')) { bpmA = numero (texto.fromFirstOccurrenceOf ("-", false, false)); if (bpmA <= 0.0) bpmA = 1000.0; }
    }
    vistas.clear();
    for (int i = 0; i < (int) todas.size(); ++i)
    {
        const auto& o = todas[(size_t) i];
        if (filtroGenero == "-" ? o.genero.isNotEmpty() : (filtroGenero.isNotEmpty() && ! o.genero.equalsIgnoreCase (filtroGenero))) continue;
        if (texto.isNotEmpty())
        {
            const bool enBpm = porBpm && o.bpm > 0.0f
                               && (bpmA > bpmDe ? ((double) o.bpm >= bpmDe - 0.5 && (double) o.bpm <= bpmA + 0.5)
                                                : (std::abs ((double) o.bpm - bpmDe) <= 1.5 || juce::String (juce::roundToInt (o.bpm)).startsWith (texto)));
            const bool enTono = o.tono >= 0 && (notaTexto (o.tono, false).equalsIgnoreCase (texto) || notaTexto (o.tono, true).equalsIgnoreCase (texto));
            if (! (o.nombre.containsIgnoreCase (texto) || o.genero.containsIgnoreCase (texto) || enBpm || enTono)) continue;
        }
        vistas.push_back (i);
    }
    // lo que no se sabe (sin género, sin BPM, sin tono) va siempre al final
    auto clave = [this] (const Objetivo& o, bool& falta) -> double
    {
        switch (orden)
        {
            case colBpm:  falta = o.bpm <= 0.0f; return o.bpm;
            case colTono: falta = o.tono < 0; return o.tono;
            case colLufs: falta = ! std::isfinite (o.lufs); return falta ? 0.0 : (double) o.lufs;
            default:    falta = false; return (double) o.fecha;
        }
    };
    std::stable_sort (vistas.begin(), vistas.end(), [&] (int a, int b)
    {
        const auto& x = todas[(size_t) a];
        const auto& y = todas[(size_t) b];
        if (orden == colNombre || orden == colGenero)
        {
            const auto& sx = orden == colNombre ? x.nombre : x.genero;
            const auto& sy = orden == colNombre ? y.nombre : y.genero;
            if (sx.isEmpty() != sy.isEmpty()) return sy.isEmpty();
            int c = sx.compareNatural (sy, false);
            if (c == 0 && orden == colGenero) return x.nombre.compareNatural (y.nombre, false) < 0;
            return alReves ? c > 0 : c < 0;
        }
        bool fx = false, fy = false;
        const double kx = clave (x, fx), ky = clave (y, fy);
        if (fx != fy) return fy;
        if (kx == ky) return x.nombre.compareNatural (y.nombre, false) < 0;
        return alReves ? kx > ky : kx < ky;
    });
    lista.updateContent();
    elegirArchivos (antes);
    botones();
    lista.repaint();
    repaint();
}

void CajaBiblio::ordenarPor (int columna)
{
    if (columna < 0 || columna >= COLUMNAS) return;
    if (orden == columna) alReves = ! alReves;
    else { orden = columna; alReves = columna == colFecha; }   // por fecha, lo último primero; lo demás, de menor a mayor
    armar();
}

void CajaBiblio::filtrar (const juce::String& texto, const juce::String& genero)
{
    filtroGenero = genero;
    llenarGeneros();
    buscar.setText (texto, false);
    armar();
}

std::vector<int> CajaBiblio::elegidas() const
{
    std::vector<int> v;
    const auto s = lista.getSelectedRows();
    for (int i = 0; i < s.size(); ++i)
        if (const int f = s[i]; f >= 0 && f < (int) vistas.size()) v.push_back (vistas[(size_t) f]);
    return v;
}

void CajaBiblio::ponerMidiendo (const juce::String& s, bool cortable)
{
    if (s == midiendo && cortable == sePuedeCortar) return;
    midiendo = s;
    sePuedeCortar = cortable;
    botones();
    repaint();
}

void CajaBiblio::botones()
{
    const auto& v = vista;
    const int n = (int) elegidas().size();
    bUsar.setEnabled (n == 1);
    bZona.setEnabled (n == 1);
    bDatos.setEnabled (n >= 1);
    bBorrar.setEnabled (n >= 1);
    auto decir = [] (juce::TextButton& b, const juce::String& s) { if (b.getButtonText() != s) b.setButtonText (s); };
    const bool cortando = midiendo.isNotEmpty() && sePuedeCortar;
    bCargar.setEnabled (midiendo.isEmpty() || sePuedeCortar);   // mientras se mide otra cosa (un estilo, la referencia de una zona), espera
    decir (bCargar, cortando ? v.T ("Cortar", "Stop") : v.T ("Cargar temas…", "Load tracks…"));
    bCargar.setTooltip (cortando ? v.T ("Deja de medir: los que ya entraron, quedan.", "Stops measuring: the ones already in stay.")
                                              : v.T ("Elegí los temas que te gustan cómo suenan (o soltalos acá): cada uno queda guardado como una referencia tuya, con su tono y su BPM.",
                                                     "Pick the tracks whose sound you like (or drop them here): each one is saved as a reference of yours, with its key and BPM."));
    decir (bUsar, paraZona >= 0 ? v.T ("Usar en ", "Use on ") + v.nombreZona (paraZona) : v.T ("Usar en todo el tema", "Use on the whole track"));
    bUsar.setTooltip (paraZona >= 0 ? v.T ("Esa zona pasa a mirar a esta referencia (doble clic hace lo mismo).", "That zone starts looking at this reference (double click does the same).")
                                    : v.T ("Tu tema pasa a compararse con esta referencia (doble clic hace lo mismo).", "Your track is now compared against this reference (double click does the same)."));
    acomodar();
}

std::array<CajaBiblio::Tramo, CajaBiblio::COLUMNAS> CajaBiblio::columnas() const
{
    const float W = (float) lista.getWidth() - 14.0f * u, m = 26.0f * u;   // m: el lugar del punto «en uso»
    const float wg = 176.0f * u, wb = 72.0f * u, wt = 72.0f * u, wl = 78.0f * u, wf = 92.0f * u;
    const float wn = std::max (120.0f * u, W - m - wg - wb - wt - wl - wf);
    std::array<Tramo, COLUMNAS> c {};
    float x = m;
    c[colNombre] = { x, wn }; x += wn;
    c[colGenero] = { x, wg }; x += wg;
    c[colBpm] = { x, wb }; x += wb;
    c[colTono] = { x, wt }; x += wt;
    c[colLufs] = { x, wl }; x += wl;
    c[colFecha] = { x, wf };
    return c;
}

juce::String CajaBiblio::titulo (int c) const
{
    const auto& v = vista;
    switch (c)
    {
        case colNombre: return v.T ("NOMBRE", "NAME");
        case colGenero: return v.T ("GÉNERO", "GENRE");
        case colBpm:    return "BPM";
        case colTono:   return v.T ("TONO", "KEY");
        case colLufs:   return "LUFS";
        default:      return v.T ("CARGADA", "LOADED");
    }
}

juce::String CajaBiblio::celda (const Objetivo& o, int c) const
{
    switch (c)
    {
        case colNombre: return o.nombre;
        case colGenero: return o.genero.isNotEmpty() ? o.genero : RAYA;
        case colBpm:    return bpmTexto (vista, o.bpm);
        case colTono:   return o.tono >= 0 ? notaTexto (o.tono, vista.en) : RAYA;
        case colLufs:   return std::isfinite (o.lufs) ? vista.num (o.lufs, 1) : RAYA;
        default:
        {
            if (o.fecha <= 0) return RAYA;
            const juce::Time t (o.fecha);
            const auto dos = [] (int n) { return juce::String (n).paddedLeft ('0', 2); };
            return vista.en ? dos (t.getMonth() + 1) + "/" + dos (t.getDayOfMonth()) + "/" + dos (t.getYear() % 100)
                            : dos (t.getDayOfMonth()) + "/" + dos (t.getMonth() + 1) + "/" + dos (t.getYear() % 100);
        }
    }
}

juce::Rectangle<float> CajaBiblio::cabecera() const
{
    return { (float) lista.getX(), (float) lista.getY() - 28.0f * u, (float) lista.getWidth(), 26.0f * u };
}

void CajaBiblio::acomodar()
{
    const float W = (float) getWidth(), H = (float) getHeight(), m = 22.0f * u;
    if (W < 10.0f) return;
    auto en = [] (juce::Component& c, float x, float y, float w, float h) { c.setBounds (juce::Rectangle<float> (x, y, w, h).toNearestInt()); };
    auto mide = [this] (const juce::TextButton& b) { return AspectoMarea::anchoBoton (b, b.getButtonText(), u); };
    en (bCerrar, W - 46.0f * u, 14.0f * u, 32.0f * u, 32.0f * u);
    const float yf = 74.0f * u, alto = 32.0f * u;
    const float wCargar = mide (bCargar), wBuscar = std::min (320.0f * u, W * 0.34f), wGenero = std::min (230.0f * u, W * 0.24f);
    en (buscar, m, yf, wBuscar, alto);
    en (cGenero, m + wBuscar + 10.0f * u, yf, wGenero, alto);
    en (bCargar, W - m - wCargar, yf, wCargar, alto);
    buscar.setFont (letra (sans, 14.0f * u));
    buscar.applyFontToAllText (letra (sans, 14.0f * u));
    buscar.setIndents (juce::roundToInt (10.0f * u), 0);
    const float yl = yf + alto + 40.0f * u, pie = 58.0f * u;
    en (lista, m, yl, W - 2.0f * m, std::max (40.0f, H - yl - pie));
    lista.setRowHeight (juce::roundToInt (31.0f * u));
    // abajo, de derecha a izquierda: usar (el que importa), en una zona, los datos y borrar
    float x = W - m;
    const float yb = H - 46.0f * u;
    for (auto* b : { &bUsar, &bZona, &bDatos, &bBorrar })
    {
        const float w = mide (*b);
        x -= w;
        en (*b, x, yb, w, b == &bUsar ? 36.0f * u : alto);
        x -= 8.0f * u;
    }
}

void CajaBiblio::paint (juce::Graphics& g)
{
    const auto& v = vista;
    g.setColour (juce::Colour (0xff080d15));   // acá hay una lista para leer: el mar no se adivina atrás
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f * u);
    pintarCaja (g, getLocalBounds().toFloat(), 10.0f * u);
    const float m = 22.0f * u;
    escribir (g, paraZona >= 0 ? v.T ("Una referencia para ", "A reference for ") + v.nombreZona (paraZona) : v.T ("Tus referencias", "Your references"),
              m, 40.0f * u, letra (serif, 27.0f * u), tinta::blanca);
    {   // cuántas hay y cuántas se ven
        const int n = (int) todas.size(), ve = (int) vistas.size();
        juce::String s;
        if (n > 0)
            s = ve < n ? juce::String (ve) + v.T (" de ", " of ") + juce::String (n)
                       : juce::String (n) + v.T (n == 1 ? " referencia" : " referencias", n == 1 ? " reference" : " references")
                             + (generos.size() > 1 ? U (" \xc2\xb7 ") + juce::String (generos.size()) + v.T (" géneros", " genres") : juce::String());
        escribir (g, s, m, 60.0f * u, letra (sans, 13.0f * u), tinta::cielo);
    }
    // la cabecera: un clic ordena por esa columna (otro, al revés)
    const auto cab = cabecera();
    const auto cols = columnas();
    const auto f = letra (sansMedia, 11.5f * u);
    for (int c = 0; c < COLUMNAS; ++c)
    {
        const bool activa = c == orden;
        const auto col = activa ? tinta::oro : (c == encima ? juce::Colours::white : tinta::refe);
        const auto s = titulo (c);
        const float x = cab.getX() + cols[(size_t) c].x, y = cab.getCentreY() + 4.0f * u;
        escribir (g, s, x, y, f, col);
        if (activa)
        {
            const float tx = x + ancho (f, s) + 7.0f * u, ty = y - 4.0f * u, q = 3.5f * u;
            juce::Path p;
            if (alReves) p.addTriangle (tx, ty - q * 0.6f, tx + 2.0f * q, ty - q * 0.6f, tx + q, ty + q * 0.8f);
            else p.addTriangle (tx, ty + q * 0.8f, tx + 2.0f * q, ty + q * 0.8f, tx + q, ty - q * 0.6f);
            g.setColour (col);
            g.fillPath (p);
        }
    }
    g.setColour (juce::Colour (0x24ffffff));
    g.fillRect (juce::Rectangle<float> (cab.getX(), cab.getBottom(), cab.getWidth(), 1.0f));
    if (vistas.empty())
    {
        g.setColour (tinta::clara);
        g.setFont (letra (sans, 16.0f * u));
        const auto donde = lista.getBounds().reduced (juce::roundToInt (40.0f * u), juce::roundToInt (20.0f * u));
        g.drawFittedText (todas.empty() ? v.T ("Todavía no cargaste ninguna referencia.\nTocá «Cargar temas…» o soltá acá los temas que te gustan cómo suenan: "
                                               "cada uno queda guardado con su tono y su BPM, y le ponés el género para encontrarlo después.",
                                               "You have not loaded any reference yet.\nClick «Load tracks…» or drop here the tracks whose sound you like: "
                                               "each one is saved with its key and BPM, and you set its genre to find it later.")
                                        : v.T ("Ninguna coincide con lo que buscás.", "None matches what you are looking for."),
                          donde, juce::Justification::centred, 5, 1.0f);
    }
    // abajo a la izquierda: cómo va la medición, o cómo se usa
    const bool mide = midiendo.isNotEmpty();
    g.setColour (mide ? tinta::oro : tinta::cielo);
    g.setFont (letra (sans, 13.0f * u));
    const float hasta = (float) bBorrar.getX() - 14.0f * u;
    g.drawFittedText (mide ? midiendo : v.T ("Doble clic: usarla. Clic derecho: género, BPM y tono. También podés soltar temas acá.",
                                             "Double click: use it. Right click: genre, BPM and key. You can also drop tracks here."),
                      juce::Rectangle<float> (m, (float) getHeight() - 46.0f * u, std::max (40.0f, hasta - m), 32.0f * u).toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
}

void CajaBiblio::paintListBoxItem (int fila, juce::Graphics& g, int w, int h, bool elegida)
{
    if (fila < 0 || fila >= (int) vistas.size()) return;
    const auto& o = todas[(size_t) vistas[(size_t) fila]];
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w - 14.0f * u, (float) h).reduced (0.0f, 1.0f);
    if (elegida) { g.setColour (juce::Colour (0x3a9fc4ff)); g.fillRoundedRectangle (r, 5.0f * u); }
    else if (fila % 2 == 1) { g.setColour (juce::Colour (0x09ffffff)); g.fillRoundedRectangle (r, 5.0f * u); }
    juce::StringArray zs;
    for (int z = 0; z < NZ; ++z) if (enZonas[(size_t) z].isNotEmpty() && enZonas[(size_t) z] == o.id) zs.add (vista.nombreZona (z));
    const bool puesta = enUso.isNotEmpty() && o.id == enUso, usada = puesta || ! zs.isEmpty();
    if (usada)
    {
        g.setColour (tinta::oro);
        g.fillEllipse (juce::Rectangle<float> (7.0f * u, 7.0f * u).withCentre ({ 13.0f * u, (float) h * 0.5f }));
    }
    const auto cols = columnas();
    for (int c = 0; c < COLUMNAS; ++c)
    {
        const auto s = celda (o, c);
        const auto f = letra (c == colNombre ? sansMedia : sans, 14.0f * u);
        auto donde = juce::Rectangle<float> (cols[(size_t) c].x, 0.0f, cols[(size_t) c].w - 12.0f * u, (float) h);
        g.setFont (f);
        if (c != colNombre)
        {
            g.setColour (s == RAYA ? tinta::refe.withAlpha (0.55f) : tinta::nombre);
            g.drawText (s, donde.toNearestInt(), juce::Justification::centredLeft, true);
            continue;
        }
        // el nombre; al lado, en chico, de cuántos temas es (un estilo) y dónde está puesta
        juce::String cola;
        if (o.temas > 1) cola << juce::String (o.temas) << vista.T (" temas", " tracks");
        if (puesta) cola << (cola.isEmpty() ? "" : U (" \xc2\xb7 ")) << vista.T ("en todo el tema", "on the whole track");
        if (! zs.isEmpty()) cola << (cola.isEmpty() ? "" : U (" \xc2\xb7 ")) << vista.T ("en ", "on ") << zs.joinIntoString (", ");
        const auto fc = letra (sans, 12.0f * u);
        const float wCola = cola.isEmpty() ? 0.0f : std::min (donde.getWidth() * 0.5f, ancho (fc, cola) + 14.0f * u);
        const float wNombre = std::min (donde.getWidth() - wCola, ancho (f, s) + 6.0f * u);
        g.setColour (usada ? tinta::oro : tinta::blanca);
        g.drawText (s, donde.withWidth (std::max (20.0f, donde.getWidth() - wCola)).toNearestInt(), juce::Justification::centredLeft, true);
        if (cola.isNotEmpty())
        {
            g.setFont (fc);
            g.setColour (usada ? tinta::oro.withAlpha (0.8f) : tinta::cielo);
            g.drawText (cola, juce::Rectangle<float> (donde.getX() + wNombre + 6.0f * u, 0.0f, wCola, (float) h).toNearestInt(), juce::Justification::centredLeft, true);
        }
    }
}

void CajaBiblio::listBoxItemClicked (int fila, const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    if (! lista.isRowSelected (fila)) lista.selectRow (fila);
    menuDatos (true);
}

void CajaBiblio::mouseDown (const juce::MouseEvent& e)
{
    const auto cab = cabecera().expanded (0.0f, 3.0f * u);
    if (! cab.contains (e.position)) return;
    const auto cols = columnas();
    for (int c = 0; c < COLUMNAS; ++c)
        if (const float x = e.position.x - cab.getX(); x >= cols[(size_t) c].x - 6.0f * u && x < cols[(size_t) c].x + cols[(size_t) c].w - 6.0f * u) { ordenarPor (c); return; }
}

void CajaBiblio::mouseMove (const juce::MouseEvent& e)
{
    int c = -1;
    if (const auto cab = cabecera().expanded (0.0f, 3.0f * u); cab.contains (e.position))
    {
        const auto cols = columnas();
        for (int k = 0; k < COLUMNAS; ++k)
            if (const float x = e.position.x - cab.getX(); x >= cols[(size_t) k].x - 6.0f * u && x < cols[(size_t) k].x + cols[(size_t) k].w - 6.0f * u) c = k;
    }
    if (c != encima) { encima = c; setMouseCursor (c >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); }
}

void CajaBiblio::mouseExit (const juce::MouseEvent&)
{
    if (encima >= 0) { encima = -1; setMouseCursor (juce::MouseCursor::NormalCursor); repaint(); }
}

bool CajaBiblio::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { if (alCerrar) alCerrar(); return true; }
    return false;
}

// ───────────── usarla ─────────────
void CajaBiblio::usar()
{
    const auto el = elegidas();
    if (el.size() != 1) return;
    const auto o = todas[(size_t) el[0]];
    if (paraZona >= 0) { if (alUsarEnZonas) alUsarEnZonas (o, 1u << paraZona); }
    else if (alUsar) alUsar (o);
}

void CajaBiblio::menuZonas()
{
    if (elegidas().size() != 1) return;
    juce::PopupMenu m;
    m.setLookAndFeel (&aspectoDeCarteles());
    m.addSectionHeader (vista.T ("USARLA SOLO EN", "USE IT ONLY ON"));
    for (int z = 0; z < NZ; ++z) m.addItem (100 + z, vista.nombreZona (z));
    m.addSeparator();
    for (int k = 0; k < 3; ++k) m.addItem (110 + k, vista.nombreGrupo (k));
    juce::Component::SafePointer<CajaBiblio> yo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (bZona), [yo] (int r) { if (r != 0 && yo != nullptr) yo->hacer (r); });
}

// ───────────── sus datos ─────────────
void CajaBiblio::menuDatos (bool conUsar)
{
    const auto el = elegidas();
    if (el.empty()) return;
    const auto& v = vista;
    const auto& o = todas[(size_t) el[0]];
    const bool una = el.size() == 1;
    juce::PopupMenu m;
    m.setLookAndFeel (&aspectoDeCarteles());
    m.addSectionHeader (una ? o.nombre.substring (0, 60) : juce::String ((int) el.size()) + v.T (" referencias", " references"));
    if (conUsar)
    {
        m.addItem (1, paraZona >= 0 ? v.T ("Usarla en ", "Use it on ") + v.nombreZona (paraZona) : v.T ("Usarla en todo el tema", "Use it on the whole track"), una);
        juce::PopupMenu mz;
        for (int z = 0; z < NZ; ++z) mz.addItem (100 + z, v.nombreZona (z));
        mz.addSeparator();
        for (int k = 0; k < 3; ++k) mz.addItem (110 + k, v.nombreGrupo (k));
        m.addSubMenu (v.T ("Usarla solo en una zona", "Use it only on one zone"), mz, una);
        m.addSeparator();
    }
    {
        juce::PopupMenu mg;
        for (int k = 0; k < generos.size() && k < 150; ++k) mg.addItem (30 + k, generos[k], true, una && o.genero.equalsIgnoreCase (generos[k]));
        if (! generos.isEmpty()) mg.addSeparator();
        mg.addItem (20, v.T ("Otro (escribirlo)…", "Another (type it)…"));
        mg.addItem (21, v.T ("Sin género", "No genre"), true, una && o.genero.isEmpty());
        m.addSubMenu (v.T ("Género: ", "Genre: ") + (una ? (o.genero.isNotEmpty() ? o.genero : v.T ("sin poner", "not set")) : U ("\xe2\x80\xa6")), mg);
    }
    {
        juce::PopupMenu mb;
        if (una && o.bpm > 0.0f)
        {
            mb.addItem (201, v.T ("Es el doble: ", "It is double: ") + bpmTexto (v, o.bpm * 2.0f), o.bpm * 2.0f <= 300.0f);
            mb.addItem (202, v.T ("Es la mitad: ", "It is half: ") + bpmTexto (v, o.bpm * 0.5f), o.bpm * 0.5f >= 30.0f);
        }
        mb.addItem (203, v.T ("Escribirlo…", "Type it…"));
        mb.addItem (200, v.T ("El que encontró solo", "The one it found") + (una && o.bpmMedido > 0.0f ? ": " + bpmTexto (v, o.bpmMedido) : juce::String()), ! una || o.bpmAMano, una && ! o.bpmAMano && o.bpm > 0.0f);
        m.addSubMenu ("BPM: " + (una ? (o.bpm > 0.0f ? bpmTexto (v, o.bpm) : v.T ("no se sabe", "unknown")) : U ("\xe2\x80\xa6")), mb);
    }
    {
        juce::PopupMenu mt;
        for (int n = 0; n < 12; ++n) mt.addItem (301 + n, notaTexto (n, v.en), true, una && o.tonoAMano && o.tono == n);
        mt.addSeparator();
        mt.addItem (300, v.T ("El que encontró solo", "The one it found"), ! una || o.tonoAMano, una && ! o.tonoAMano && o.tono >= 0);
        m.addSubMenu (v.T ("Tono: ", "Key: ") + (una ? (o.tono >= 0 ? notaTexto (o.tono, v.en) : v.T ("no se sabe", "unknown")) : U ("\xe2\x80\xa6")), mt);
    }
    m.addItem (10, v.T ("Cambiarle el nombre…", "Rename…"), una);
    m.addSeparator();
    m.addItem (2, v.T ("Borrar de la biblioteca", "Delete from the library"));
    juce::Component::SafePointer<CajaBiblio> yo (this);
    auto opciones = juce::PopupMenu::Options();
    opciones = conUsar ? opciones.withTargetComponent (lista).withMousePosition() : opciones.withTargetComponent (bDatos);
    m.showMenuAsync (opciones, [yo] (int r) { if (r != 0 && yo != nullptr) yo->hacer (r); });
}

void CajaBiblio::hacer (int r)
{
    const auto& v = vista;
    const auto el = elegidas();
    if (el.empty()) return;
    const auto primera = todas[(size_t) el[0]];
    if (r == 1) usar();
    else if (r == 2) borrar();
    else if (r >= 100 && r < 100 + NZ) { if (el.size() == 1 && alUsarEnZonas) alUsarEnZonas (primera, 1u << (r - 100)); }
    else if (r >= 110 && r < 113) { if (el.size() == 1 && alUsarEnZonas) alUsarEnZonas (primera, zonasDeGrupo (r - 110)); }
    else if (r == 10)
        pedirTexto (v.T ("Cambiarle el nombre", "Rename"), v.T ("¿Cómo se llama esta referencia?", "What is this reference called?"), primera.nombre,
                    [this] (juce::String s) { if (s.isNotEmpty()) cambiar ([s] (Objetivo& q) { q.nombre = s.substring (0, 80); }); });
    else if (r == 20)
        pedirTexto (v.T ("Género", "Genre"), v.T ("¿De qué género es? (como lo decís vos: techno, peak time, house, hard…)", "Which genre is it? (in your own words: techno, peak time, house, hard…)"),
                    primera.genero.isNotEmpty() ? primera.genero : ultimoGenero,
                    [this] (juce::String s) { ultimoGenero = s; cambiar ([s] (Objetivo& q) { q.genero = s.substring (0, 40); }); });
    else if (r == 21) cambiar ([] (Objetivo& q) { q.genero = {}; });
    else if (r >= 30 && r < 30 + generos.size()) { const auto s = generos[r - 30]; cambiar ([s] (Objetivo& q) { q.genero = s; }); }
    else if (r == 200) cambiar ([] (Objetivo& q) { q.bpm = q.bpmMedido; q.bpmAMano = false; });
    else if (r == 201) cambiar ([] (Objetivo& q) { if (q.bpm > 0.0f && q.bpm * 2.0f <= 300.0f) { q.bpm *= 2.0f; q.bpmAMano = true; } });
    else if (r == 202) cambiar ([] (Objetivo& q) { if (q.bpm * 0.5f >= 30.0f) { q.bpm *= 0.5f; q.bpmAMano = true; } });
    else if (r == 203)
        pedirTexto ("BPM", v.T ("¿A cuántos BPM está? (de 30 a 300)", "How many BPM is it? (30 to 300)"), primera.bpm > 0.0f ? bpmTexto (v, primera.bpm) : juce::String(),
                    [this] (juce::String s)
                    {
                        const float n = (float) s.replaceCharacter (',', '.').getDoubleValue();
                        if (n >= 30.0f && n <= 300.0f) cambiar ([n] (Objetivo& q) { q.bpm = std::round (n * 100.0f) / 100.0f; q.bpmAMano = true; });
                    });
    else if (r == 300) cambiar ([] (Objetivo& q) { q.tonoAMano = false; });   // al guardarla se busca de nuevo en sus notas
    else if (r >= 301 && r <= 312) { const int n = r - 301; cambiar ([n] (Objetivo& q) { q.tono = n; q.tonoClaro = 0.0f; q.tonoAMano = true; }); }
}

void CajaBiblio::pedirTexto (const juce::String& tituloCartel, const juce::String& mensaje, const juce::String& inicial, std::function<void (juce::String)> listo)
{
    auto* w = new juce::AlertWindow (tituloCartel, mensaje, juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&aspectoDeCarteles());
    w->addTextEditor ("texto", inicial);
    w->addButton (vista.T ("Listo", "Done"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (vista.T ("Cancelar", "Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<CajaBiblio> yo (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([yo, w, listo] (int r)
    {
        if (r != 1 || yo == nullptr) return;
        listo (w->getTextEditorContents ("texto").trim());
    }), true);
}

void CajaBiblio::cambiar (const std::function<void (Objetivo&)>& f)
{
    juce::StringArray cambiadas;
    for (int i : elegidas())
    {
        auto o = todas[(size_t) i];
        f (o);
        if (Objetivos::guardarDatos (o)) cambiadas.add (o.archivo);
    }
    if (cambiadas.isEmpty()) return;
    leer();
    if (alCambiar) for (const auto& o : todas) if (cambiadas.contains (o.archivo)) alCambiar (o);   // como quedó guardada (con el tono vuelto a buscar, si se pidió)
}

void CajaBiblio::borrar()
{
    std::vector<Objetivo> cuales;
    for (int i : elegidas()) cuales.push_back (todas[(size_t) i]);
    if (cuales.empty()) return;
    const auto& v = vista;
    const auto que = cuales.size() == 1 ? U ("\xc2\xab") + cuales[0].nombre + U ("\xc2\xbb") : juce::String ((int) cuales.size()) + v.T (" referencias", " references");
    juce::Component::SafePointer<CajaBiblio> yo (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, v.T ("Borrar de la biblioteca", "Delete from the library"),
                                        v.T ("¿Borrar ", "Delete ") + que
                                            + v.T (" de tus referencias? Va a la papelera. Tus temas no se tocan, y los proyectos que ya la usan la conservan.",
                                                   " from your references? It goes to the bin. Your tracks are not touched, and projects already using it keep it."),
                                        v.T ("Borrar", "Delete"), v.T ("Cancelar", "Cancel"), this,
                                        juce::ModalCallbackFunction::create ([yo, cuales] (int r)
                                        {
                                            if (r != 1 || yo == nullptr) return;
                                            for (const auto& o : cuales) Objetivos::borrarDeBiblioteca (o);
                                            yo->leer();
                                            if (yo->alCambiar) yo->alCambiar ({});   // la lista cambió
                                        }));
}

// ───────────── cargar temas ─────────────
void CajaBiblio::cargar (const juce::Array<juce::File>& temas)
{
    if (midiendo.isNotEmpty()) return;
    if (! temas.isEmpty()) { preguntarGenero (temas); return; }
    selector = std::make_unique<juce::FileChooser> (vista.T ("Elegí los temas de referencia (cada uno queda guardado)", "Pick the reference tracks (each one is saved)"), juce::File(), AUDIO);
    juce::Component::SafePointer<CajaBiblio> yo (this);
    selector->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                           [yo] (const juce::FileChooser& fc) { if (yo != nullptr && ! fc.getResults().isEmpty()) yo->preguntarGenero (fc.getResults()); });
}

void CajaBiblio::preguntarGenero (const juce::Array<juce::File>& temas)
{
    juce::Array<juce::File> cuales;
    for (const auto& f : temas) if (cuales.size() < 300) cuales.add (f);
    const auto& v = vista;
    const int n = cuales.size();
    auto* w = new juce::AlertWindow (v.T ("Cargar referencias", "Load references"),
                                     v.T ("Voy a medir ", "I will measure ") + juce::String (n)
                                         + v.T (n == 1 ? " tema y guardarlo como una referencia tuya" : " temas y guardar cada uno como una referencia tuya",
                                                n == 1 ? " track and save it as a reference of yours" : " tracks and save each one as a reference of yours")
                                         + v.T (", con su tono y su BPM. ¿De qué género? (podés dejarlo vacío y ponerlo después)",
                                                ", with its key and BPM. Which genre? (you can leave it empty and set it later)"),
                                     juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&aspectoDeCarteles());
    w->addTextEditor ("genero", filtroGenero.isNotEmpty() && filtroGenero != "-" ? filtroGenero : ultimoGenero);
    w->addButton (v.T ("Medir", "Measure"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (v.T ("Cancelar", "Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<CajaBiblio> yo (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([yo, w, cuales] (int r)
    {
        if (r != 1 || yo == nullptr) return;
        const auto genero = w->getTextEditorContents ("genero").trim().substring (0, 40);
        yo->ultimoGenero = genero;
        if (yo->alCargar) yo->alCargar (cuales, genero);
    }), true);
}

// ───────────── pruebas ─────────────
juce::var CajaBiblio::estado() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("cantidad", (int) todas.size());
    o->setProperty ("seVen", (int) vistas.size());
    o->setProperty ("orden", orden);
    o->setProperty ("alReves", alReves);
    o->setProperty ("generos", generos.joinIntoString ("|"));
    o->setProperty ("paraZona", paraZona);
    juce::Array<juce::var> filas;
    for (size_t k = 0; k < vistas.size() && k < 40; ++k)
    {
        const auto& q = todas[(size_t) vistas[k]];
        juce::StringArray celdas;
        for (int c = 0; c < COLUMNAS; ++c) celdas.add (celda (q, c));
        filas.add (celdas.joinIntoString (" | "));
    }
    o->setProperty ("filas", filas);
    return juce::var (o);
}
} // namespace grav
