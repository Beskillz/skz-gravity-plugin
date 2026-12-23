#include "Editor.h"
#include "BinaryData.h"
#include <thread>

using namespace skz;
using skz::pintar::texto;

namespace
{
    juce::String env (const char* n) { return juce::SystemStats::getEnvironmentVariable (n, {}); }
    const char* const extensiones = "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg";
    bool esAudio (const juce::String& ruta)
    {
        for (auto e : { ".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg" }) if (ruta.endsWithIgnoreCase (e)) return true;
        return false;
    }
    struct Red { const char* nombre; const char* url; };
    const Red REDES[] = {
        { "Instagram",         "https://www.instagram.com/beskillz.music" },
        { "SoundCloud",        "https://soundcloud.com/beskillz" },
        { "Spotify",           "https://open.spotify.com/artist/3Nhg1M2RXA1gwTpSnS7TW2" },
        { "YouTube",           "https://www.youtube.com/@Beskillzmusic" },
        { "Beatport",          "https://www.beatport.com/artist/be-skillz/1268777" },
        { "TikTok",            "https://www.tiktok.com/@beskillz" },
        { "beskillzmusic.com", "https://beskillzmusic.com" } };
    const int N_REDES = (int) (sizeof (REDES) / sizeof (REDES[0]));
    constexpr int VER_BIBLIO = 9001;     // y el que abre «Tus referencias»
    constexpr int ARMAR_PROPIO = 9000;   // el renglón del final de la lista de estilos: no es un estilo, arma uno nuevo
}

void Editor::menuRedes()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&skz::aspectoDeCarteles());
    m.addSectionHeader (vista.T ("BE SKILLZ · seguime: es gratis y me ayuda un montón", "BE SKILLZ · follow me: it is free and helps a lot"));
    for (int i = 0; i < N_REDES; ++i) m.addItem (1 + i, REDES[i].nombre);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (bRedes), [] (int r)
    {
        if (r >= 1 && r <= N_REDES) juce::URL (REDES[r - 1].url).launchInDefaultBrowser();
    });
}

Editor::Editor (Procesador& p)
    : AudioProcessorEditor (p), proc (p), marea (vista, p.analizador.onda), pOnda (vista, p.analizador.onda), cajaMas (vista), cajaCerca (vista), cajaBiblio (vista), pCurva (vista), pMed (vista)
{
    ++ventanasAbiertas();
    setLookAndFeel (&aspecto);
    vista.app = proc.esApp();
    addAndMakeVisible (marea);
    addAndMakeVisible (pOnda);
    // cada botón, con su pinta: el claro (cta), los subrayados (linea), los de texto solo (chico) y los de AVANZADO (agua)
    ponerTipo (bModo, "linea", 15.5f);
    for (auto* b : { &bIdioma, &bFix, &bAyuda }) ponerTipo (*b, "chico", 13.5f);
    ponerTipo (bActualizar, "chico", 11.5f);
    ponerTipo (bLento, "chico", 11.5f);
    ponerTipo (bCortina, "chico", 13.5f);
    for (auto* b : { &bBiblio, &bTono }) ponerTipo (*b, "chico", 13.5f);
    ponerTipo (cObjetivo, "cielo", 20.0f);
    for (auto* b : { &bAbrir, &bPlay, &bGuardarWav }) ponerTipo (*b, "agua", 13.5f);
    for (auto* b : { &bCon, &bDelta, &bA, &bB, &bAutoGain, &bBorrar, &bMas }) ponerTipo (*b, "agua", 14.0f);
    for (auto* b : { &bModo, &bIdioma, &bFix, &bAyuda, &bActualizar, &bCortina, &bAprender, &bAprDrop, &bAprBreak, &bCon, &bSin, &bDelta,
                     &bA, &bB, &bAutoGain, &bBorrar, &bMas }) marea.capa.addChildComponent (b);
    for (auto* b : { &bBiblio, &bTono, &bSalirPartes, &bLento }) marea.capa.addChildComponent (b);
    for (auto* r : { &rDice, &rVersion, &rOir, &rAjuste, &rAviso }) marea.capa.addChildComponent (r);
    for (auto* c : std::initializer_list<juce::Component*> { &cObjetivo, &dAlisado, &dMaximo }) marea.capa.addChildComponent (c);
    for (auto* c : std::initializer_list<juce::Component*> { &bPlay, &bAbrir, &bGuardarWav, &rTema }) addChildComponent (c);   // la tira de abajo
    rAviso.renglones = 3;
    // «Más»: lo que no entra en el agua
    addChildComponent (cajaMas);
    for (auto* b : { &bMSep, &bNormal, &bPartes, &bFino, &bCopiarAB, &bOlvidar, &bArm, &bSoloArm, &bTipo[0], &bTipo[1], &bTipo[2], &bTipo[3], &bLenta, &bRapida, &bTema, &bMs, &bReiniciar,
                     &bPropio, &bCopiar, &bPegar, &bCarpeta, &bVerCurva, &bVerOnda, &bLiviano })
    {
        ponerTipo (*b, "agua", 13.5f);
        cajaMas.addAndMakeVisible (b);
    }
    ponerTipo (bCerrarMas, "chico", 15.0f);
    cajaMas.addAndMakeVisible (bCerrarMas);
    rNota.renglones = 3;
    cajaMas.addAndMakeVisible (rNota);
    // «La curva de cerca»
    addChildComponent (cajaCerca);
    ponerTipo (bCerrarCerca, "chico", 15.0f);
    for (auto* c : std::initializer_list<juce::Component*> { &pCurva, &pMed, &bCerrarCerca }) cajaCerca.addAndMakeVisible (c);
    // «Tus referencias»: la biblioteca de lo que cargó el usuario
    addChildComponent (cajaBiblio);
    cajaBiblio.setBufferedToImage (true);
    cajaBiblio.alCerrar = [this] { abrirBiblio (false); };
    cajaBiblio.alCortar = [this] { if (proc.propioModo.load() == 2) proc.cortarMedicion(); };
    cajaBiblio.alCargar = [this] (const juce::Array<juce::File>& temas, const juce::String& genero) { if (proc.propioEstado != 1) proc.medirBiblioteca (temas, genero); };
    cajaBiblio.alUsar = [this] (const grav::Objetivo& o)   // para todo el tema: pasa a ser el estilo elegido
    {
        proc.usarDeBiblioteca (o);
        idObjetivo = o.id;
        llenarObjetivos();
        elegirObjetivo (o.id);
        abrirBiblio (false);
        refrescarShape();
    };
    cajaBiblio.alUsarEnZonas = [this] (const grav::Objetivo& o, unsigned zonas)
    {
        proc.ponerRefZona (zonas, o, -1);
        abrirBiblio (false);
        leerObjetivo();
    };
    cajaBiblio.alCambiar = [this] (const grav::Objetivo& o)   // se le corrigió un dato (o se borró alguna): lo que está en uso se entera
    {
        proc.objetivos.recargarPropios();
        if (o.id.isNotEmpty()) proc.datosDeBiblioteca (o);
        if (proc.objetivos.buscar (proc.objetivoBase.id) < 0) proc.objetivos.agregarDeProyecto (proc.objetivoBase);   // se borró la que está puesta: el proyecto la conserva
        llenarObjetivos();
        elegirObjetivo (idObjetivo);
        leerObjetivo();
    };
    bBiblio.onClick = [this] { abrirBiblio (! cajaBiblio.isVisible()); };
    bTono.onClick = [this] { menuTono(); };
    {   // el logo de BE SKILLZ: un clic y salen sus redes (como en SKZ COSMOS)
        auto normal = juce::Drawable::createFromImageData (BinaryData::logobeskillz_svg, BinaryData::logobeskillz_svgSize);
        if (normal != nullptr)
        {
            auto encima = normal->createCopy();
            normal->replaceColour (juce::Colours::white, tinta::blanca.withAlpha (0.88f));
            encima->replaceColour (juce::Colours::white, tinta::oro);
            bRedes.setImages (normal.get(), encima.get());
        }
        bRedes.setEdgeIndent (0);
        bRedes.setColour (juce::DrawableButton::backgroundColourId, juce::Colours::transparentBlack);
        bRedes.setColour (juce::DrawableButton::backgroundOnColourId, juce::Colours::transparentBlack);
        bRedes.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        bRedes.onClick = [this] { menuRedes(); };
        marea.capa.addChildComponent (bRedes);
    }
    proc.analizador.ventanaAbierta = true;

    pMed.alReiniciarMax = [this] { proc.analizador.reiniciarMax(); };
    bAbrir.onClick = [this]
    {
        selector = std::make_unique<juce::FileChooser> (vista.T ("Abrir un tema", "Open a track"), juce::File(), extensiones);
        selector->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult().existsAsFile()) proc.abrirTema (fc.getResult());
        });
    };
    bPlay.onClick = [this] { proc.alternarTema(); };
    bModo.onClick = [this]   // SENCILLO ↔ AVANZADO
    {
        const bool si = ! vista.avanzado;
        proc.ajustes.setProperty ("avanzado", si, nullptr);
        if (! si && proc.motor.escucha >= 2) { proc.motor.escucha = 0; proc.analizador.planNuevo(); }   // en SENCILLO no se ve que se está escuchando solo una parte
        abrirMas (false);
        abrirCerca (false);
        abrirBiblio (false);
        textos();
        marea.hundir (si);
    };
    bIdioma.onClick = [this] { proc.ajustes.setProperty ("idioma", vista.en ? "es" : "en", nullptr); textos(); llenarObjetivos(); ubicar(); };
    bFix.onClick = [this] { botonFix(); };
    bAyuda.onClick = [this] { abrirGuia(); };
    bActualizar.onClick = [this] { botonActualizar(); };
    bPropio.onClick = [this] { objetivoPropio ({}); };
    bCopiar.onClick = [this]
    {
        juce::SystemClipboard::copyTextToClipboard (grav::Objetivos::aTexto (vista.obj));
        copiadoHasta = juce::Time::getMillisecondCounterHiRes() + 1600.0;
        bCopiar.setButtonText (vista.T ("Copiado", "Copied"));
    };
    bPegar.onClick = [this]
    {
        const auto id = proc.objetivos.agregarDeTexto (juce::SystemClipboard::getTextFromClipboard());
        if (id.isEmpty())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, vista.T ("Pegar un estilo", "Paste a style"),
                                                    vista.T ("Lo que copiaste no es un estilo de SKZ GRAVITY. Copialo con «Copiar» y probá de nuevo.",
                                                             "What you copied is not an SKZ GRAVITY style. Copy one with «Copy» and try again."), {}, this);
            return;
        }
        llenarObjetivos();
        elegirObjetivo (id);
    };
    bCarpeta.onClick = [] { const auto c = grav::carpetaObjetivos(); c.createDirectory(); c.startAsProcess(); };
    auto velocidad = [this] (int v) { proc.ajustes.setProperty ("velocidad", v, nullptr); proc.analizador.velocidad = v; textos(); };
    bLenta.onClick = [velocidad] { velocidad (0); };
    bRapida.onClick = [velocidad] { velocidad (1); };
    bTema.onClick = [velocidad] { velocidad (2); };
    bMs.onClick = [this] { proc.ajustes.setProperty ("ms", ! (bool) proc.ajustes.getProperty ("ms"), nullptr); textos(); };
    bVerOnda.onClick = [this] { proc.ajustes.setProperty ("tira", ! conTira(), nullptr); textos(); resized(); repaint(); };
    bVerCurva.onClick = [this] { abrirCerca (! cajaCerca.isVisible()); };
    bCerrarCerca.onClick = [this] { abrirCerca (false); };
    bReiniciar.onClick = [this] { proc.analizador.reiniciar(); };
    cObjetivo.onChange = [this]
    {
        const int i = cObjetivo.getSelectedId() - 1;
        if (i == VER_BIBLIO - 1)     // tampoco: abre la biblioteca
        {
            cObjetivo.setSelectedId (proc.objetivos.buscar (idObjetivo) + 1, juce::dontSendNotification);
            abrirBiblio (true);
            return;
        }
        if (i == ARMAR_PROPIO - 1)   // no es un objetivo: es el renglón que arma uno nuevo
        {
            cObjetivo.setSelectedId (proc.objetivos.buscar (idObjetivo) + 1, juce::dontSendNotification);
            objetivoPropio ({});
            return;
        }
        if (i >= 0 && i < proc.objetivos.cantidad()) elegirObjetivo (proc.objetivos.copia (i).id);
    };
    // ── SHAPE ──
    auto aprender = [this] (int parte)
    {
        proc.aprender (proc.aprendiendo() >= 0 ? proc.aprendiendo() : parte);   // si ya estaba aprendiendo, cualquiera de los botones lo corta
        refrescarShape();
    };
    bAprender.onClick = [aprender] { aprender (0); };
    bAprDrop.onClick = [aprender] { aprender (1); };
    bAprBreak.onClick = [aprender] { aprender (2); };
    auto escuchar = [this] (int n) { proc.motor.escucha = n; proc.analizador.planNuevo(); refrescarShape(); };
    bCon.onClick = [escuchar] { escuchar (0); };
    bSin.onClick = [this, escuchar] { escuchar (! marea.hondo() && proc.motor.escucha == 1 ? 0 : 1); };   // en SENCILLO es uno solo: prende y apaga
    bDelta.onClick = [escuchar] { escuchar (2); };
    bSoloArm.onClick = [this, escuchar] { escuchar (proc.motor.escucha == 3 ? 0 : 3); };
    auto ranura = [this] (int n)
    {
        if (proc.ranuraActiva == n) return;
        proc.ranuraActiva = n;
        if (! proc.cfg().armonicos && proc.motor.escucha == 3) proc.motor.escucha = 0;
        proc.cambioShape();
        refrescarShape();
    };
    bA.onClick = [ranura] { ranura (0); };
    bB.onClick = [ranura] { ranura (1); };
    bAutoGain.onClick = [this] { proc.cfg().autoGain = ! proc.cfg().autoGain; proc.cambioShape(); refrescarShape(); };
    bArm.onClick = [this]
    {
        auto& c = proc.cfg();
        c.armonicos = ! c.armonicos;
        if (! c.armonicos && proc.motor.escucha == 3) proc.motor.escucha = 0;
        proc.cambioShape();
        refrescarShape();
    };
    bCortina.onClick = [this] { auto& c = proc.cfg(); c.cortina[0] = 15.0f; c.cortina[1] = 20500.0f; proc.cambioShape(); refrescarShape(); };
    bBorrar.onClick = [this] { elegirZona (0, 5); };
    bMas.onClick = [this] { abrirMas (! cajaMas.isVisible()); };
    bCerrarMas.onClick = [this] { abrirMas (false); };
    bMSep.onClick = [this] { elegirMas (21); };
    // drop y break: dos opciones, una prendida. «Normal» y «Drop y break» en Más; y con el modo puesto, la salida al lado de los de aprender
    bPartes.onClick = [this] { ponerPartes (true); };
    bNormal.onClick = [this] { ponerPartes (false); };
    bSalirPartes.onClick = [this] { ponerPartes (false); };
    bLiviano.onClick = [this] { ponerLiviano (! marea.liviano()); };
    bLento.onClick = [this] { ponerLiviano (! marea.liviano()); };
    bFino.onClick = [this] { elegirZona (0, 3); };
    bCopiarAB.onClick = [this] { elegirMas (41); };
    bOlvidar.onClick = [this] { elegirMas (42); };
    for (int i = 0; i < 4; ++i) bTipo[(size_t) i].onClick = [this, i] { elegirMas (31 + i); };
    dAlisado.barra.setRange (1.0 / 6.0, 1.0);
    dAlisado.barra.setDoubleClickReturnValue (true, 0.5);
    dAlisado.alMover = [this] (float v) { proc.cfg().alisado = v; shapePendiente = true; };
    dMaximo.barra.setRange (1.0, 12.0, 0.5);
    dMaximo.barra.setDoubleClickReturnValue (true, 6.0);
    dMaximo.despues = [this] (float v) { return U ("\xc2\xb1") + vista.num (v, std::abs (v - std::round (v)) > 0.01f ? 1 : 0) + " dB"; };
    dMaximo.alMover = [this] (float v) { proc.cfg().maximo = v; shapePendiente = true; };
    bGuardarWav.onClick = [this] { guardarWav(); };
    pOnda.alBuscar = [this] (double t) { proc.buscarTema (t); };
    // el mar
    marea.alShape = [this] (float v) { proc.cfg().cantidad = v; vista.sh.cantidad = v; shapePendiente = true; };
    marea.alBoost = [this] (int i, float v) { proc.cfg().zonaDb[(size_t) i] = v; shapePendiente = true; };
    marea.alRef = [this] (int i, bool prendido) { refDeZona (i, prendido); };
    marea.alMenu = [this] (int i) { menuZona (i); };
    marea.alSolo = [this] (int i) { cortinaDeZona (i); };
    marea.alCortina = [this] (float de, float a) { auto& c = proc.cfg(); c.cortina[0] = de; c.cortina[1] = a; shapePendiente = true; };
    marea.alCuadro = [this] { asomar(); };
    marea.alCambiar = [this] { refrescarShape(); };
    pCurva.alCortina = [this] (float de, float a) { auto& c = proc.cfg(); c.cortina[0] = de; c.cortina[1] = a; shapePendiente = true; };
    cajaMas.alArmonicos = [this] (int i, bool prendida) { proc.cfg().armZona[(size_t) i] = prendida; proc.cambioShape(); leerShape(); };
    cajaMas.alMezcla = [this] (int i, float v) { proc.cfg().armMezcla[(size_t) i] = v; shapePendiente = true; };
    cajaMas.setLookAndFeel (&aspectoMas);   // el mismo aspecto, con su propia escala
    cajaMas.setBufferedToImage (true);
    cajaCerca.setBufferedToImage (true);   // abiertas, no se vuelven a dibujar con cada ola
    for (auto* c : getChildren()) c->setMouseClickGrabsKeyboardFocus (false);   // la barra espaciadora es siempre play, no el último botón tocado
    for (auto* c : cajaMas.getChildren()) c->setMouseClickGrabsKeyboardFocus (false);
    for (auto* c : marea.capa.getChildren()) c->setMouseClickGrabsKeyboardFocus (false);

    {   // «instalada» o «copia de prueba»: según de dónde se abrió
        const auto yo = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
       #if JUCE_MAC
        const auto casa = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName();
        esInstalada = yo.startsWith ("/Library/Audio/Plug-Ins/") || yo.startsWith ("/Applications/") || yo.startsWith (casa + "/Library/Audio/Plug-Ins/");
       #else
        esInstalada = yo.containsIgnoreCase ("Program Files");
       #endif
        if (env ("SKZ_CAPTURA").isNotEmpty() && env ("SKZ_INSTALADA") == "1") esInstalada = true;   // las capturas para mostrar: como se ve ya instalada
    }
    idObjetivo = proc.objetivo.id;
    objetivoVisto = proc.objetivoVersion.load();
    textos();
    llenarObjetivos();
    elegirObjetivo (idObjetivo);

    const int ALTO = vista.app ? 758 : 700;   // en la app, 58 más para la tira de abajo
    int ancho = juce::jlimit (1000, 2600, (int) proc.ajustes.getProperty ("ancho", 1180));
    int alto = juce::jlimit (560, 1700, (int) proc.ajustes.getProperty ("alto", ALTO));
    const auto tam = juce::StringArray::fromTokens (env ("SKZ_TAMANO"), "x", "");
    if (tam.size() == 2) { ancho = tam[0].getIntValue(); alto = tam[1].getIntValue(); }
    setResizable (true, true);
    setResizeLimits (1000, 560, 2600, 1700);
    setSize (ancho, alto);
    marea.hundir (vista.avanzado, true);
    // La entrada entera (la luna que sale) va una vez por sesión; las demás veces se enciende y listo. En las fotos de prueba, ninguna.
    static bool yaEntro = false;
    const auto entrada = env ("SKZ_ENTRADA");
    if (env ("SKZ_CAPTURA").isEmpty() || entrada.isNotEmpty()) marea.entrar (entrada.isNotEmpty() ? entrada == "entera" : ! yaEntro && ! vista.avanzado);
    yaEntro = true;
    asomar();

    if (vista.app)   // para probar sin tocar nada: SKZ_TEMA abre un tema, SKZ_BUSCAR va a ese segundo, SKZ_PROPIO mide un objetivo propio
    {
        if (env ("SKZ_TEMA").isNotEmpty() && ! proc.hayTema())
        {
            proc.abrirTema (juce::File (env ("SKZ_TEMA")));
            if (env ("SKZ_BUSCAR").isNotEmpty()) proc.buscarTema (env ("SKZ_BUSCAR").getDoubleValue());
        }
        if (env ("SKZ_PROPIO").isNotEmpty())
        {
            juce::Array<juce::File> temas;
            for (auto& s : juce::StringArray::fromTokens (env ("SKZ_PROPIO"), "|", "")) temas.add (juce::File (s));
            proc.medirPropio (temas, "Prueba");
        }
    }
    if (env ("SKZ_CAPTURA").isNotEmpty())   // las fotos de prueba de SHAPE: se elige todo con variables (y no se guarda nada)
    {
        auto& c = proc.cfg();
        bool algo = false;
        auto hay = [&algo] (const char* n) { const bool si = env (n).isNotEmpty(); algo = algo || si; return si; };
        if (hay ("SKZ_SHAPE")) c.cantidad = juce::jlimit (0.0f, 1.0f, (float) env ("SKZ_SHAPE").getDoubleValue());
        if (hay ("SKZ_MAXIMO")) c.maximo = env ("SKZ_MAXIMO").getIntValue() >= 12 ? 12.0f : 6.0f;
        if (hay ("SKZ_ALISADO")) c.alisado = (float) juce::jlimit (1.0 / 6.0, 1.0, env ("SKZ_ALISADO").getDoubleValue());
        if (hay ("SKZ_SHAPE_MS")) c.ms = env ("SKZ_SHAPE_MS") == "1";
        if (hay ("SKZ_PARTES")) c.partes = env ("SKZ_PARTES") == "1";
        if (hay ("SKZ_AUTOGAIN")) c.autoGain = env ("SKZ_AUTOGAIN") == "1";
        if (hay ("SKZ_ARMONICOS")) c.armonicos = env ("SKZ_ARMONICOS") == "1";
        if (hay ("SKZ_ARM_TIPO")) c.armTipo = juce::jlimit (0, 3, env ("SKZ_ARM_TIPO").getIntValue());
        const auto cor = juce::StringArray::fromTokens (env ("SKZ_CORTINA"), ",", "");
        if (cor.size() == 2) { c.cortina[0] = (float) cor[0].getDoubleValue(); c.cortina[1] = (float) cor[1].getDoubleValue(); algo = true; }
        for (auto& par : juce::StringArray::fromTokens (env ("SKZ_BOOST"), ",", ""))   // «zona:dB» (la zona, de 0 a 6)
        {
            const int z = par.upToFirstOccurrenceOf (":", false, false).getIntValue();
            if (z >= 0 && z < grav::NZ) { c.zonaDb[(size_t) z] = juce::jlimit (-grav::BOOST_MAX, grav::BOOST_MAX, par.fromFirstOccurrenceOf (":", false, false).getFloatValue()); algo = true; }
        }
        for (auto& z : juce::StringArray::fromTokens (env ("SKZ_REF"), ",", ""))       // las zonas con REF
            if (z.getIntValue() >= 0 && z.getIntValue() < grav::NZ) { c.zonaRef[(size_t) z.getIntValue()] = true; algo = true; }
        const auto notas = juce::StringArray::fromTokens (env ("SKZ_NOTAS"), ",", "");   // «bombo,bajo[,a quién sigue el SUB]» (0 = DO; −1 sin afinar)
        if (notas.size() >= 2)
        {
            c.notaBombo = juce::jlimit (-1, 11, notas[0].getIntValue());
            c.notaBajo = juce::jlimit (-1, 11, notas[1].getIntValue());
            if (notas.size() > 2) c.subDe = juce::jlimit (0, 2, notas[2].getIntValue());
            algo = true;
        }
        if (hay ("SKZ_BOOST_FINO")) c.zonaFina = env ("SKZ_BOOST_FINO") == "1";
        if (algo) proc.cambioShape();
        if (env ("SKZ_ESCUCHA").isNotEmpty()) proc.motor.escucha = juce::jlimit (0, 3, env ("SKZ_ESCUCHA").getIntValue());
        for (auto& paso : juce::StringArray::fromTokens (env ("SKZ_APRENDER"), ",", ""))   // «segundo:parte:duración» (duración 0 = los 20 s enteros)
        {
            const auto trozos = juce::StringArray::fromTokens (paso, ":", "");
            PasoPrueba pp;
            pp.t = trozos[0].getDoubleValue();
            pp.parte = trozos.size() > 1 ? trozos[1].getIntValue() : 0;
            pp.dura = trozos.size() > 2 ? trozos[2].getDoubleValue() : 0.0;
            pasosPrueba.push_back (pp);
        }
    }
    if (env ("SKZ_CAPTURA").isNotEmpty()) ayuda.setMillisecondsBeforeTipAppears (100000000);   // en las fotos de prueba, sin carteles
    if (env ("SKZ_CAPTURA").isNotEmpty() && env ("SKZ_SIN_RATON") == "1") marea.setInterceptsMouseClicks (false, false);   // capturas para mostrar: que no resalte lo que quedó abajo del mouse
    // la ayuda paso a paso: la primera vez que se abre (en las pruebas, solo si se pide con SKZ_AYUDA=paso)
    if (env ("SKZ_AYUDA").isNotEmpty()) abrirGuia (env ("SKZ_AYUDA").getIntValue() - 1);
    else guiaPendiente = env ("SKZ_CAPTURA").isEmpty() && ! (bool) proc.ajustes.getProperty ("guiaMarea", false);   // sale cuando termina la entrada
    if (env ("SKZ_ZONA").isNotEmpty() || env ("SKZ_CERCA") == "1") abrirCerca (true, env ("SKZ_ZONA").isNotEmpty() ? env ("SKZ_ZONA").getIntValue() : -1);
    if (env ("SKZ_MAS") == "1" && marea.hondo()) abrirMas (true);
    inicio = juce::Time::getMillisecondCounterHiRes();
    marea.liviano ((bool) proc.ajustes.getProperty ("liviano", false));
    startTimerHz (30);
}

Editor::~Editor()
{
    stopTimer();
    proc.analizador.ventanaAbierta = false;
    proc.ajustes.setProperty ("ancho", getWidth(), nullptr);
    proc.ajustes.setProperty ("alto", getHeight(), nullptr);
    guardar();
    juce::Desktop::getInstance().getAnimator().cancelAllAnimations (false);
    cajaMas.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
    // la última ventana que se cierra suelta las letras e imágenes guardadas (ver vaciarCaches en Estilo.h)
    if (--ventanasAbiertas() <= 0) { ventanasAbiertas() = 0; vaciarCaches(); }
}

void Editor::textos()
{
    vista.en = proc.ajustes.getProperty ("idioma").toString() == "en";
    vista.avanzado = (bool) proc.ajustes.getProperty ("avanzado");
    vista.ms = (bool) proc.ajustes.getProperty ("ms");
    const auto& v = vista;
    auto decir = [] (juce::TextButton& b, const juce::String& s, const juce::String& ayuda_ = {}) { if (b.getButtonText() != s) b.setButtonText (s); b.setTooltip (ayuda_); };
    // arriba
    decir (bModo, v.avanzado ? v.T ("Volver a lo simple", "Back to simple") : v.T ("Avanzado", "Advanced"),
           v.avanzado ? v.T ("Vuelve a lo justo: la luna, Aprender y las siete zonas.", "Back to the essentials: the moon, Learn and the seven zones.")
                      : v.T ("Se hunde en el agua: las bolas con su imán, la cortina, comparar, A y B, las referencias de cada zona y Más.",
                             "Dives into the water: the balls with their magnet, the curtain, compare, A and B, each zone's references and More."));
    decir (bIdioma, v.en ? "ES" : "EN", v.en ? "Pasar al español" : "Switch to English");
    decir (bFix, "FIX", v.T ("Contale a BE SKILLZ qué anda mal o qué te gustaría (se guarda con una foto de la ventana).", "Tell BE SKILLZ what is wrong or what you would like (it is saved with a picture of the window)."));
    decir (bAyuda, "?", v.T ("La ayuda paso a paso: qué es cada parte.", "Step-by-step help: what each part is."));
    if (! buscandoActualizacion) bActualizar.setButtonText (v.T ("Actualizar", "Update"));
    bActualizar.setTooltip (v.T ("Busca si hay una versión nueva firmada por BE SKILLZ (solo cuando lo tocás).", "Checks for a new version signed by BE SKILLZ (only when you click it)."));
    bRedes.setTooltip (v.T ("Las redes de BE SKILLZ, el que hizo esto. Seguirlo es gratis y lo ayuda un montón.", "The socials of BE SKILLZ, who made this. Following is free and helps a lot."));
    rVersion.poner (juce::String (SKZ_VERSION) + U (" \xc2\xb7 ") + (esInstalada ? v.T ("instalada", "installed") : v.T ("copia de prueba", "test copy")));
    // la derecha
    rDice.poner (v.T ("Tiene que sonar a", "It has to sound like"));
    cObjetivo.setTooltip (v.T ("El estilo al que querés sonar. Al final de la lista podés armar uno con los temas que te gustan.", "The style you want to sound like. At the end of the list you can build one from tracks you like."));
    decir (bBiblio, v.T ("Tus referencias", "Your references"),
           v.T ("Los temas que cargaste como referencia, con su género, su BPM y su tono: buscás uno y trabajás con ese.",
                "The tracks you loaded as references, with their genre, BPM and key: find one and work with it."));
    bTono.setTooltip (v.T ("La referencia se pasa sola al tono de tu tema: sus notas graves caen donde caen las tuyas. Tocá para ver o corregir los tonos.",
                           "The reference is moved to your track's key by itself: its low notes fall where yours do. Click to see or fix the keys."));
    tonoDice = {};   // se arma de nuevo en el idioma elegido
    cajaBiblio.textos();
    for (auto* b : { &bAprender, &bAprDrop, &bAprBreak })
        b->setTooltip (b == &bAprender ? v.T ("SHAPE escucha unos 20 segundos de lo que suena (poné la parte más fuerte), calcula la corrección y la deja quieta, como un ecualizador. Tocá de nuevo para cortar antes.",
                                              "SHAPE listens to about 20 seconds of what is playing (play the loudest part), works out the correction and keeps it fixed, like an equalizer. Click again to stop earlier.")
                                       : v.T ("Poné a sonar esa parte y tocá: SHAPE la aprende. Después usa sola la corrección de la parte que suena.",
                                              "Play that part and click: SHAPE learns it. Afterwards it uses the correction of whichever part is playing."));
    bCortina.setTooltip (v.T ("SHAPE actúa solo ahí. Un clic y vuelve a actuar en todo.", "SHAPE only acts there. One click and it acts everywhere again."));
    // AVANZADO
    rOir.poner (v.T ("Escuchar", "Listen"));
    rAjuste.poner (v.T ("Ajuste", "Setting"));
    decir (bCon, v.T ("Con", "With"), v.T ("Lo que sale con SHAPE (con AUTO GAIN, al mismo volumen que entra).", "The output with SHAPE (with AUTO GAIN, at the same loudness as the input)."));
    bSin.setTooltip (v.T ("Sin SHAPE: sale exactamente lo que entra, como si el plugin no estuviera.", "Without SHAPE: the output is exactly the input, as if the plugin were not there."));
    decir (bDelta, v.T ("Solo el cambio", "Only the change"), v.T ("Solo lo que SHAPE agrega o saca: para escuchar qué está tocando.", "Only what SHAPE adds or removes: to hear what it is touching."));
    for (auto* b : { &bA, &bB })
        decir (*b, b == &bA ? "A" : "B", v.T ("Dos ajustes de SHAPE (cuánto, cortina, AUTO GAIN, bolas…) para comparar con un clic. Lo aprendido es el mismo para los dos.",
                                              "Two SHAPE settings (amount, curtain, AUTO GAIN, balls…) to compare with one click. What it learned is shared by both."));
    decir (bAutoGain, "AUTO GAIN", v.T ("Iguala el volumen con y sin SHAPE, para comparar sin que gane el más fuerte.", "Matches the loudness with and without SHAPE, so the louder one does not win."));
    dAlisado.antes = v.T ("Alisado", "Smoothing");
    dMaximo.antes = v.T ("Máximo", "Maximum");
    dAlisado.barra.setTooltip (v.T ("Qué tan fino corrige: a la izquierda, zona muy angosta por zona muy angosta; a la derecha, parejo y suave. Doble clic: el de fábrica.",
                                    "How fine it corrects: left, very narrow areas; right, even and smooth. Double click: factory value."));
    dMaximo.barra.setTooltip (v.T ("Lo máximo que mueve con SHAPE al 100 %. Doble clic: 6 dB.", "The most it moves with SHAPE at 100 %. Double click: 6 dB."));
    decir (bBorrar, v.T ("Borrar retoques", "Clear tweaks"), v.T ("Todas las bolas vuelven a donde las deja SHAPE (saca los retoques, los REF y el seteo de graves).", "Every ball goes back to where SHAPE leaves it (removes the tweaks, the REFs and the low-end preset)."));
    decir (bMas, v.T ("Más", "More"), v.T ("Los armónicos, la velocidad de la medida, centro y costados, los estilos y la curva de cerca.", "Harmonics, measuring speed, mid and sides, styles and the close-up curve."));
    // «Más»
    for (auto* b : { &bCerrarMas, &bCerrarCerca }) decir (*b, U ("\xc3\x97"), v.T ("Cerrar", "Close"));
    decir (bMSep, v.T ("Centro y costados", "Mid and sides"), v.T ("Corrige el centro y los costados por separado.", "Corrects the mid and the sides separately."));
    decir (bNormal, "Normal", v.T ("Modo normal: una sola corrección para todo el tema.", "Normal mode: one correction for the whole track."));
    decir (bPartes, v.T ("Drop y break", "Drop and break"), v.T ("Una corrección para el drop y otra para el break: se aprende cada una y usa sola la de la parte que suena. Para salir, tocá Normal.", "One correction for the drop and another for the break: learn each one and it uses whichever is playing. To leave, click Normal."));
    bSalirPartes.setTooltip (v.T ("Sale de drop y break: vuelve a una sola corrección para todo el tema. Lo que aprendió de cada parte queda guardado; se vuelve a entrar en Avanzado, en Más.",
                                  "Leaves drop and break: back to one correction for the whole track. What it learned for each part is kept; you go back in from Advanced, in More."));
    {
        const auto ayudaLiviano = v.T ("Para compus flojas: el mar se dibuja con menos detalle y menos veces por segundo, y la ventana gasta bastante menos. El sonido y la corrección no cambian. Queda puesto en esta compu.",
                                       "For slower computers: the sea is drawn with less detail and fewer times per second, and the window uses a lot less. The sound and the correction do not change. It stays on for this computer.");
        decir (bLiviano, v.T ("Bajo rendimiento", "Low performance"), ayudaLiviano);
        decir (bLento, marea.liviano() ? v.T ("Bajo rendimiento: puesto", "Low performance: on") : v.T ("¿Va lenta? Probá bajo rendimiento", "Running slow? Try low performance"), ayudaLiviano);
        bLiviano.setToggleState (marea.liviano(), juce::dontSendNotification);
    }
    decir (bFino, v.T ("Retoque inteligente", "Smart tweak"), v.T ("Al subir una bola, adentro de la zona sube más donde más falta contra el estilo.", "When you raise a ball, inside the zone it raises more where more is missing against the style."));
    decir (bCopiarAB, v.T ("Copiar este ajuste a ", "Copy this setting to ") + (proc.ranuraActiva == 0 ? "B" : "A"), v.T ("El otro ajuste queda igual a este.", "The other setting becomes equal to this one."));
    decir (bOlvidar, v.T ("Olvidar lo aprendido", "Forget what it learned"), v.T ("SHAPE deja de corregir hasta que aprenda de nuevo.", "SHAPE stops correcting until it learns again."));
    decir (bArm, v.T ("Prendidos", "On"), v.T ("Donde el ecualizador no alcanza (la zona está casi vacía), SHAPE agrega armónicos suaves hasta llegar a la franja. Apagados de fábrica.",
                                               "Where the equalizer is not enough (the zone is nearly empty), SHAPE adds gentle harmonics up to the band. Off by default."));
    decir (bSoloArm, v.T ("Escuchar solo esto", "Hear only this"), v.T ("Solo lo que agregan los armónicos.", "Only what the harmonics add."));
    decir (bTipo[0], v.T ("El de cada zona", "Each zone's own"), v.T ("El que mejor le va a cada zona (de fábrica).", "The one that suits each zone (factory)."));
    decir (bTipo[1], v.T ("Cálidos", "Warm"), v.T ("Armónicos pares.", "Even harmonics."));
    decir (bTipo[2], v.T ("Filosos", "Edgy"), v.T ("Armónicos impares.", "Odd harmonics."));
    decir (bTipo[3], v.T ("Mezcla", "Mix"), v.T ("Pares e impares.", "Even and odd."));
    decir (bLenta, v.T ("3 segundos", "3 seconds"), v.T ("El mar sigue lo que suena con unos 3 segundos de memoria.", "The sea follows the music with about 3 seconds of memory."));
    decir (bRapida, v.T ("Al instante", "Instant"), v.T ("Cambia casi al instante (se mueve mucho).", "It changes almost instantly (it moves a lot)."));
    decir (bTema, v.T ("El tema entero", "Whole track"), v.T ("Promedia todo lo fuerte desde que arrancó: el balance del tema entero.", "Averages everything loud since it started: the whole track's balance."));
    decir (bMs, v.T ("Ver los costados", "Show the sides"), v.T ("Suma los costados (punteados) en la curva de cerca.", "Adds the sides (dotted) on the close-up curve."));
    decir (bReiniciar, v.T ("Empezar de cero", "Start over"), v.T ("Empieza a medir de cero (la curva, los picos y los LUFS).", "Starts measuring from scratch (curve, peaks and LUFS)."));
    decir (bPropio, v.T ("Armar uno propio…", "Build your own…"), v.T ("Elegí de 1 a 20 temas que te gusten cómo suenan: SKZ GRAVITY los mide y arma tu estilo con su franja.", "Pick 1 to 20 tracks whose sound you like: SKZ GRAVITY measures them and builds your style with its band."));
    decir (bCopiar, v.T ("Copiar", "Copy"), v.T ("Copia este estilo como texto, para pasárselo a alguien.", "Copies this style as text, to share it."));
    decir (bPegar, v.T ("Pegar", "Paste"), v.T ("Pega un estilo copiado y lo guarda entre los tuyos.", "Pastes a copied style and saves it with yours."));
    decir (bCarpeta, v.T ("Carpeta", "Folder"), v.T ("Abre la carpeta donde se guardan tus estilos (Documentos › SKZ GRAVITY › objetivos).", "Opens the folder with your styles (Documents › SKZ GRAVITY › objetivos)."));
    decir (bVerCurva, v.T ("La curva de cerca", "The close-up curve"), v.T ("La curva fina con zoom, y los medidores de lo que entra y lo que sale.", "The fine curve with zoom, and the input and output meters."));
    decir (bVerOnda, v.T ("La onda", "The waveform"), v.T ("La forma de onda, abajo de todo.", "The waveform, at the very bottom."));
    const int vel = (int) proc.ajustes.getProperty ("velocidad");
    bLenta.setToggleState (vel == 0, juce::dontSendNotification);
    bRapida.setToggleState (vel == 1, juce::dontSendNotification);
    bTema.setToggleState (vel == 2, juce::dontSendNotification);
    bMs.setToggleState (v.ms, juce::dontSendNotification);
    bVerOnda.setToggleState (conTira(), juce::dontSendNotification);
    bVerCurva.setToggleState (cajaCerca.isVisible(), juce::dontSendNotification);
    // la tira de la app
    decir (bAbrir, v.T ("Abrir un tema", "Open a track"), v.T ("Abrí un tema para medirlo (también podés soltarlo en la ventana).", "Open a track to measure it (you can also drop it on the window)."));
    bPlay.setTooltip (v.T ("Play o pausa (barra espaciadora)", "Play or pause (space bar)"));
    bGuardarWav.setTooltip (v.T ("Guarda el tema entero con SHAPE como un WAV nuevo (el original no se toca).", "Saves the whole track with SHAPE as a new WAV (the original is not touched)."));
    pOnda.setTooltip (v.T ("La onda pegada al cursor: graves en rojo, medios en verde, agudos en azul. Rueda: más o menos segundos.", "The waveform locked to the playhead: lows red, mids green, highs blue. Wheel: more or fewer seconds.")
                      + (vista.app ? v.T (" Clic: ir a ese momento.", " Click: jump there.") : juce::String()));
    pCurva.setTooltip (v.T ("Tu mezcla (blanca) contra el estilo (dorado) y su franja. Azul falta, rojo sobra; la gris punteada es cómo entraba antes de SHAPE. "
                            "Las manijas doradas son la CORTINA: SHAPE actúa solo entre las dos. Rueda: zoom; Mayús + rueda: alto; doble clic: todo.",
                            "Your mix (white) against the style (gold) and its band. Blue is missing, red is too much; the dotted grey is how it came in before SHAPE. "
                            "The gold handles are the CURTAIN: SHAPE only acts between them. Wheel: zoom; Shift + wheel: height; double click: all."));
    pMed.setTooltip (v.T ("Picos reales (dBTP) de lo que entra (barras finas) y de lo que sale (anchas), los LUFS de tu tema contra los del estilo y cuánto corrige el AUTO GAIN. Un clic borra el MÁX.",
                          "True peaks (dBTP) of the input (thin bars) and the output (wide), your track's LUFS against the style's and how much AUTO GAIN corrects. Click to clear MAX."));
    refrescarShape();
}

namespace
{
    juce::String nombreEn (const grav::Objetivo& o)
    {
        if (o.id == "raw") return "Techno raw / hypnotic / deep";
        if (o.id == "house") return "House & deep house";
        if (o.id == "academia-12") return juce::String::fromUTF8 ("Class 12 · students' peak time");
        return o.nombre;
    }
}

void Editor::llenarObjetivos()
{
    cObjetivo.clear (juce::dontSendNotification);
    const int n = proc.objetivos.cantidad();
    for (const char* grupo : { "fabrica", "academia", "propio", "referencia", "proyecto" })
    {
        bool titulo = false;
        for (int i = 0; i < n; ++i)
        {
            const auto o = proc.objetivos.copia (i);
            if (o.grupo != grupo) continue;
            if (! titulo)
            {
                cObjetivo.addSectionHeading (juce::String (grupo) == "fabrica" ? vista.T ("DE FÁBRICA · DE MUESTRA", "FACTORY · SAMPLE")
                                             : juce::String (grupo) == "academia" ? vista.T ("ACADEMIA · DE MUESTRA", "ACADEMY · SAMPLE")
                                             : juce::String (grupo) == "propio" ? vista.T ("TUYOS", "YOURS")
                                             : juce::String (grupo) == "referencia" ? vista.T ("DE TUS REFERENCIAS", "FROM YOUR REFERENCES")
                                                                                : vista.T ("GUARDADO EN ESTE PROYECTO", "SAVED IN THIS PROJECT"));
                titulo = true;
            }
            cObjetivo.addItem (vista.en ? nombreEn (o) : o.nombre, i + 1);
        }
    }
    cObjetivo.addSeparator();
    cObjetivo.addItem (vista.T ("Tus referencias: elegir una…", "Your references: pick one…"), VER_BIBLIO);
    cObjetivo.addItem (vista.T ("Armar uno con los temas que te gustan…", "Build one from tracks you like…"), ARMAR_PROPIO);
    objetivosVersion = n;
    const int i = proc.objetivos.buscar (idObjetivo);
    if (i >= 0) cObjetivo.setSelectedId (i + 1, juce::dontSendNotification);
}

void Editor::elegirObjetivo (const juce::String& id)
{
    // Si ese objetivo no está en esta PC, no se cambia por otro a escondidas: queda el que había (el que guarda el proyecto).
    if (id != proc.objetivo.id) proc.elegirObjetivo (id);
    proc.anunciarObjetivo();   // para SKZ COSMOS: el objetivo de la ventana que se está mirando
    vista.obj = proc.objetivo;
    nombresDeRef();
    idObjetivo = vista.obj.id;
    cObjetivo.setSelectedId (proc.objetivos.buscar (idObjetivo) + 1, juce::dontSendNotification);
    ubicar();   // en AVANZADO, su lugar es tan ancho como el nombre
}

void Editor::objetivoPropio (const juce::Array<juce::File>& temas)
{
    if (proc.propioEstado == 1) return;
    if (temas.isEmpty())
    {
        selector = std::make_unique<juce::FileChooser> (vista.T ("Elegí de 1 a 20 temas de referencia", "Pick 1 to 20 reference tracks"), juce::File(), extensiones);
        selector->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                               [this] (const juce::FileChooser& fc) { if (! fc.getResults().isEmpty()) objetivoPropio (fc.getResults()); });
        return;
    }
    juce::Array<juce::File> lista;
    for (auto& f : temas) if (lista.size() < 20) lista.add (f);
    auto* w = new juce::AlertWindow (vista.T ("Estilo propio", "Your own style"),
                                     vista.T ("Voy a medir ", "I will measure ") + juce::String (lista.size()) + vista.T (lista.size() == 1 ? " tema" : " temas", lista.size() == 1 ? " track" : " tracks")
                                         + vista.T (". ¿Cómo se llama este estilo? (el género, el sello, el artista…)", ". What is this style called? (the genre, the label, the artist…)"),
                                     juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&skz::aspectoDeCarteles());
    w->addTextEditor ("nombre", lista.size() == 1 ? lista[0].getFileNameWithoutExtension() : vista.T ("Mis temas", "My tracks"));
    w->addButton (vista.T ("Medir", "Measure"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (vista.T ("Cancelar", "Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Editor> yo (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([yo, w, lista] (int r)
    {
        if (r != 1 || yo == nullptr) return;
        auto nombre = w->getTextEditorContents ("nombre").trim().substring (0, 60);
        if (nombre.isEmpty()) nombre = yo->vista.T ("Mis temas", "My tracks");
        yo->proc.medirPropio (lista, nombre);
    }), true);
}

// ───────────── la referencia propia de cada zona ─────────────
void Editor::nombresDeRef()
{
    for (int i = 0; i < grav::NZ; ++i)
    {
        const auto& r = proc.refZona[(size_t) i];
        vista.refNombre[(size_t) i] = r.hay ? (vista.en ? nombreEn (r.o) : r.o.nombre) : juce::String();
        vista.refNivel[(size_t) i] = r.hay && r.nivel;
    }
}

void Editor::leerObjetivo()
{
    proc.anunciarObjetivo();
    vista.obj = proc.objetivo;
    nombresDeRef();
    refrescarShape();
}

// Mide el tema o el stem (hasta 20: se promedian) y lo deja como referencia propia de esas zonas. No pide nombre: usa el del archivo.
void Editor::refDeArchivos (unsigned zonas, const juce::Array<juce::File>& temas)
{
    if (proc.propioEstado == 1 || zonas == 0) return;
    if (temas.isEmpty())
    {
        selector = std::make_unique<juce::FileChooser> (vista.T ("Elegí el tema o el stem de referencia (hasta 20: se promedian)", "Pick the reference track or stem (up to 20: they are averaged)"),
                                                        juce::File(), extensiones);
        selector->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                               [this, zonas] (const juce::FileChooser& fc) { if (! fc.getResults().isEmpty()) refDeArchivos (zonas, fc.getResults()); });
        return;
    }
    juce::Array<juce::File> lista;
    for (auto& f : temas) if (lista.size() < 20) lista.add (f);
    auto nombre = lista[0].getFileNameWithoutExtension().substring (0, 60);
    if (lista.size() > 1) nombre = nombre.substring (0, 50) + " +" + juce::String (lista.size() - 1);
    proc.medirPropio (lista, nombre, zonas);
}

void Editor::elegirRefZona (int z, int r)
{
    const auto i = (size_t) juce::jlimit (0, grav::NZ - 1, z);
    const unsigned esta = 1u << i, grupo = grav::zonasDeGrupo (grav::grupoDeZona ((int) i));
    if (r == 500 || r == 504) { refDeArchivos (r == 500 ? esta : grupo, {}); return; }
    if (r == 506) { abrirBiblio (true, (int) i); return; }
    if (r == 501) proc.nivelRefZona ((int) i, ! proc.refZona[i].nivel);
    else if (r == 502) proc.sacarRefZona (esta);
    else if (r == 503) { const auto de = proc.refZona[i]; if (de.hay) proc.ponerRefZona (grupo, de.o, de.nivel ? 1 : 0); }
    else if (r == 505) proc.sacarRefZona (0x7fu);
    else if (r >= 600 && r < 700) { const auto k = (size_t) (r - 600); if (k < refsMenu.size()) proc.ponerRefZona (esta, refsMenu[k], -1); }
    else if (r >= 700 && r < 700 + proc.objetivos.cantidad()) proc.ponerRefZona (esta, proc.objetivos.copia (r - 700), 1);   // un objetivo es una mezcla entera: con su volumen
    leerObjetivo();
}

// ───────────── la biblioteca de referencias y el tono ─────────────
void Editor::ubicarBiblio()
{
    const float UU = marea.u(), V = marea.v();
    cajaBiblio.u = UU;
    cajaBiblio.setBounds (juce::Rectangle<float> (30.0f * UU, 20.0f * V, (float) marea.getWidth() - 60.0f * UU, (float) marea.getHeight() - 40.0f * V).toNearestInt());
    cajaBiblio.acomodar();
}

void Editor::abrirBiblio (bool si, int zona)
{
    if (! si)
    {
        if (cajaBiblio.isVisible()) { cajaBiblio.setVisible (false); marea.repaint(); }
        return;
    }
    abrirMas (false);
    abrirCerca (false);
    cajaBiblio.enUso = proc.objetivoBase.id;
    for (int i = 0; i < grav::NZ; ++i) cajaBiblio.enZonas[(size_t) i] = proc.refZona[(size_t) i].hay ? proc.refZona[(size_t) i].o.id : juce::String();
    ubicarBiblio();
    cajaBiblio.abrir (zona);
    biblioVista = proc.biblioVersion.load();
    cajaBiblio.toFront (false);
    cajaBiblio.setVisible (true);
}

// De quién se mira el tono: el estilo elegido y la referencia propia de cada zona de SUB a VOZ (más arriba no hay notas que
// pasar). Las curvas de muestra no tienen notas.
std::vector<Editor::FuenteTono> Editor::fuentesTono() const
{
    std::vector<FuenteTono> f;
    auto sumar = [&f, this] (const grav::Objetivo& o, int corrido)
    {
        if (o.muestra) return;
        for (const auto& q : f) if (q.id == o.id) return;
        FuenteTono q;
        q.id = o.id;
        q.nombre = vista.en ? nombreEn (o) : o.nombre;
        q.tono = o.tono;
        q.corrido = corrido;
        q.aMano = o.tonoAMano;
        q.fina = o.hayFina;
        f.push_back (q);
    };
    sumar (proc.objetivoBase, proc.corridoBase);
    for (int i = 0; i < 5; ++i) if (proc.refZona[(size_t) i].hay) sumar (proc.refZona[(size_t) i].o, proc.corridoRef[(size_t) i]);
    return f;
}

juce::String Editor::textoTono (bool corto) const
{
    const auto f = fuentesTono();
    if (f.empty()) return {};
    const auto& v = vista;
    const auto rotulo = v.T ("Tono: ", "Key: ");
    if (! proc.convertirTono) return rotulo + (corto ? v.T ("sin pasar", "off") : v.T ("sin pasar", "not matched"));
    const auto mio = proc.tonoTema();
    const auto& r = f[0];
    if (r.tono < 0) return rotulo + (corto ? v.T ("¿referencia?", "reference?") : v.T ("falta el de la referencia", "the reference's is missing"));
    if (mio.nota < 0) return rotulo + (corto ? v.T ("falta aprender", "learn first") : v.T ("falta aprender tu tema", "learn your track first"));
    const auto notas = r.corrido != 0 ? nombreNota (r.tono) + U (" \xe2\x86\x92 ") + nombreNota (mio.nota) : nombreNota (mio.nota);
    return (corto ? rotulo : v.T ("En tu tono: ", "In your key: ")) + notas;
}

void Editor::menuTono()
{
    const auto& v = vista;
    const auto f = fuentesTono();
    const auto mio = proc.tonoTema();
    juce::PopupMenu m;
    m.setLookAndFeel (&skz::aspectoDeCarteles());
    m.addSectionHeader (v.T ("EL TONO: LA REFERENCIA SE PASA AL DE TU TEMA", "THE KEY: THE REFERENCE IS MOVED TO YOUR TRACK'S"));
    m.addItem (1, v.T ("Pasar las referencias al tono de mi tema", "Move the references to my track's key"), true, proc.convertirTono);
    m.addSectionHeader (v.T ("TU TEMA", "YOUR TRACK"));
    {
        juce::String hoy;
        if (proc.tonoPuesto < 0)
            hoy = mio.nota < 0 ? v.T (" (todavía no lo sabe: tocá Aprender)", " (it does not know yet: click Learn)")
                               : " (" + nombreNota (mio.nota)
                                     + (mio.origen == 2 ? v.T (", por la nota de tu bajo", ", from your bass note")
                                        : mio.origen == 4 ? v.T (", por la nota de tu bombo", ", from your kick note") : v.T (", por lo que aprendió", ", from what it learned")) + ")";
        m.addItem (10, v.T ("Que lo encuentre solo", "Find it by itself") + hoy, true, proc.tonoPuesto < 0);
        juce::PopupMenu mn;
        for (int n = 0; n < 12; ++n) mn.addItem (11 + n, nombreNota (n), true, proc.tonoPuesto == n);
        m.addSubMenu (v.T ("Lo pongo yo", "I set it") + (proc.tonoPuesto >= 0 ? ": " + nombreNota (proc.tonoPuesto) : juce::String()), mn, true, juce::Image(), proc.tonoPuesto >= 0);
    }
    tonoIds.clear();
    if (! f.empty()) m.addSectionHeader (f.size() == 1 ? v.T ("LA REFERENCIA", "THE REFERENCE") : v.T ("LAS REFERENCIAS", "THE REFERENCES"));
    else m.addItem (99, v.T ("El estilo elegido es una curva de muestra: no tiene notas que pasar", "The chosen style is a sample curve: it has no notes to move"), false, false);
    for (size_t k = 0; k < f.size() && k < 8; ++k)
    {
        const auto& r = f[k];
        tonoIds.push_back (r.id);
        const int base = 100 + (int) k * 20;
        juce::PopupMenu mr;
        mr.addItem (base, r.fina ? v.T ("Que lo encuentre solo", "Find it by itself")
                                 : v.T ("Que lo encuentre solo (se midió con una versión anterior: cargala de nuevo, o decilo vos)",
                                        "Find it by itself (measured with an earlier version: load it again, or set it yourself)"), r.fina, r.fina && ! r.aMano);
        mr.addSeparator();
        for (int n = 0; n < 12; ++n) mr.addItem (base + 1 + n, nombreNota (n), true, r.tono == n);
        juce::String como;
        if (r.tono < 0) como = v.T (": no se sabe en qué tono está (decilo vos)", ": its key is unknown (set it yourself)");
        else
        {
            const int cuanto = std::abs (r.corrido);
            como = v.T (" está en ", " is in ") + nombreNota (r.tono);
            if (r.corrido != 0)
                como << v.T (": la pasé ", ": moved ") << juce::String (cuanto) << v.T (cuanto == 1 ? " semitono " : " semitonos ", cuanto == 1 ? " semitone " : " semitones ")
                     << (r.corrido > 0 ? v.T ("arriba", "up") : v.T ("abajo", "down"));
            else if (proc.convertirTono && mio.nota >= 0) como << v.T (": ya está en tu tono", ": already in your key");
        }
        m.addSubMenu (U ("\xc2\xab") + r.nombre.substring (0, 44) + U ("\xc2\xbb") + como, mr);
    }
    juce::Component::SafePointer<Editor> yo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (bTono), [yo] (int r) { if (r != 0 && yo != nullptr) yo->elegirTono (r); });
}

void Editor::elegirTono (int r)
{
    if (r == 1) proc.ponerConvertir (! proc.convertirTono);
    else if (r == 10) proc.ponerTonoTema (-1);
    else if (r >= 11 && r <= 22) proc.ponerTonoTema (r - 11);
    else if (r >= 100)
    {
        const auto k = (size_t) ((r - 100) / 20);
        const int cual = (r - 100) % 20;
        if (k >= tonoIds.size() || cual > 12) return;
        proc.ponerTonoDe (tonoIds[k], cual - 1);   // 0 es «que lo encuentre solo»
        if (cajaBiblio.isVisible()) cajaBiblio.leer();
    }
    else return;
    tonoDice = {};
    leerObjetivo();
}

void Editor::paint (juce::Graphics& g)
{
    if (zonaTira.isEmpty()) return;   // lo demás lo tapa el mar
    g.setColour (juce::Colour (0xff05070b));
    g.fillRect (zonaTira);
    g.setColour (juce::Colour (0x24ffffff));
    g.fillRect (zonaTira.withHeight (1));
}

void Editor::resized()
{
    auto a = getLocalBounds();
    zonaTira = conTira() ? a.removeFromBottom (juce::roundToInt (58.0f * juce::jlimit (0.85f, 1.4f, (float) getWidth() / 1180.0f))) : juce::Rectangle<int>();
    marea.setBounds (a);
    ubicar();
    if (cajaCerca.isVisible()) abrirCerca (true, vista.zonaElegida);
    if (cajaBiblio.isVisible()) ubicarBiblio();
    proc.ajustes.setProperty ("ancho", getWidth(), nullptr);
    proc.ajustes.setProperty ("alto", getHeight(), nullptr);
    if (guia != nullptr) guia->setBounds (getLocalBounds());
}

// Anota de qué grupo es cada pieza y si toca verla; cuánto se ve lo dice el mar (asomar).
void Editor::mostrar (juce::Component& c, Grupo grupo, bool va)
{
    for (auto& p : piezas) if (p.c == &c) { p.grupo = grupo; p.va = va; return; }
    piezas.push_back ({ &c, grupo, va });
}

void Editor::asomar()
{
    const bool h = marea.hondo();
    for (auto& p : piezas)
    {
        float a = 1.0f;
        switch (p.grupo)
        {
            case arriba: a = marea.alfaArriba(); break;
            case sencillo: a = h ? 0.0f : marea.alfaDerecha(); break;
            case bajoLuna: a = h ? 0.0f : marea.alfaSolo(); break;
            case oir: a = h ? marea.alfaPanel (1) : 0.0f; break;
            case fila: a = h ? marea.alfaPanel (5) : 0.0f; break;
            case datos: a = h ? marea.alfaPanel (0) : 0.0f; break;
            case siempre: break;
        }
        const bool ve = p.va && a > 0.02f;
        if (p.c->isVisible() != ve) p.c->setVisible (ve);
        if (ve && std::abs (p.c->getAlpha() - a) > 0.004f) p.c->setAlpha (a);
    }
}

void Editor::ubicar()
{
    const float UU = marea.u(), V = marea.v(), W = (float) marea.getWidth(), H = (float) marea.getHeight(), der = W - 44.0f * UU;
    if (W < 10.0f) return;
    const bool h = marea.hondo();
    aspecto.u = UU;
    for (auto* r : { &rDice, &rVersion, &rOir, &rAjuste, &rAviso, &rTema }) r->u = UU;
    dAlisado.u = dMaximo.u = cajaCerca.u = cajaBiblio.u = UU;
    auto en = [] (juce::Component& c, float x, float cy, float w, float alto) { c.setBounds (juce::Rectangle<float> (x, cy - alto * 0.5f, w, alto).toNearestInt()); };   // cy: el medio
    auto mide = [UU] (const juce::TextButton& b) { return AspectoMarea::anchoBoton (b, b.getButtonText(), UU); };
    // arriba, en las dos vistas
    en (bRedes, der - 104.0f * UU, 43.0f * V, 104.0f * UU, 30.0f * UU);
    float x = der - 128.0f * UU - mide (bModo);
    en (bModo, x, 43.0f * V, mide (bModo), 36.0f * UU);
    x -= 12.0f * UU;
    for (auto* b : { &bIdioma, &bFix, &bAyuda }) { const float w = mide (*b); x -= w; en (*b, x, 43.0f * V, w, 30.0f * UU); x -= 6.0f * UU; }
    en (rVersion, 44.0f * UU, 65.0f * V, rVersion.anchoTexto(), 16.0f * UU);
    en (bActualizar, 44.0f * UU + rVersion.anchoTexto() + 6.0f * UU, 65.0f * V, mide (bActualizar), 18.0f * UU);
    en (bLento, 44.0f * UU + rVersion.anchoTexto() + 6.0f * UU + mide (bActualizar) + 8.0f * UU, 65.0f * V, mide (bLento), 18.0f * UU);
    // los de aprender cambian de texto mientras escuchan: su ancho es el del más largo, para que la fila no baile
    const auto largo = vista.T ("Escuchando 100 %", "Listening 100 %");
    auto deAprender = [&] (const juce::TextButton& b, int parte) { return proc.aprendiendo() == parte ? std::max (mide (b), AspectoMarea::anchoBoton (b, largo, UU)) : mide (b); };
    if (! h)
    {
        ponerTipo (cObjetivo, "cielo", 20.0f);
        cObjetivo.getProperties().set ("antes", "");
        ponerTipo (bAprender, "cta", 17.5f);
        ponerTipo (bAprDrop, "cta", 17.5f);
        ponerTipo (bAprBreak, "linea", 15.5f);
        ponerTipo (bSin, "linea", 15.5f);
        ponerTipo (bSalirPartes, "linea", 14.0f);
        x = W - 374.0f * UU;
        en (rDice, x, 140.0f * V, 330.0f * UU, 20.0f * UU);
        en (cObjetivo, x, 165.0f * V, 330.0f * UU, 30.0f * UU);
        {   // abajo del estilo: la biblioteca y, si la referencia tiene notas, a qué tono se pasó
            ponerTipo (bBiblio, "linea", 14.0f);   // subrayado, como «Avanzado»: se ve que se toca
            ponerTipo (bTono, "chico", 13.5f);
            const float wb = mide (bBiblio), xt = x + wb + 14.0f * UU;
            en (bBiblio, x, 197.0f * V, wb, 28.0f * UU);
            en (bTono, xt, 197.0f * V, std::max (0.0f, std::min (mide (bTono), W - 24.0f * UU - xt)), 24.0f * UU);
        }
        auto& primero = proc.cfg().partes ? bAprDrop : bAprender;
        float w = deAprender (primero, proc.cfg().partes ? 1 : 0);
        en (primero, x, 246.0f * V, w, 50.0f * UU);
        en (bSin, x + w + 26.0f * UU, 246.0f * V, mide (bSin), 36.0f * UU);
        float ys = 246.0f * V;
        if (proc.cfg().partes)
        {   // con drop y break: abajo, aprender el break y, al lado, la salida al modo normal
            ys = 300.0f * V;
            const float wb = deAprender (bAprBreak, 2), xs = x + wb + 24.0f * UU;
            en (bAprBreak, x, ys, wb, 36.0f * UU);
            en (bSalirPartes, xs, ys, std::max (0.0f, std::min (mide (bSalirPartes), W - 20.0f * UU - xs)), 36.0f * UU);
        }
        en (rAviso, x, ys + 52.0f * UU, 330.0f * UU, 52.0f * UU);
        en (bCortina, W * 0.5f - mide (bCortina) * 0.5f, 345.0f * V, mide (bCortina), 24.0f * UU);
    }
    else
    {
        ponerTipo (cObjetivo, "agua", 14.0f);
        cObjetivo.getProperties().set ("antes", vista.T ("Estilo: ", "Style: "));
        for (auto* b : { &bAprender, &bAprDrop, &bAprBreak, &bSin, &bSalirPartes }) ponerTipo (*b, "agua", 14.0f);
        // escuchar y A/B: de derecha a izquierda
        x = der;
        const float y = 89.0f * V, alto = 32.0f * UU;
        auto izq = [&] (juce::Component& c, float w, float aire) { x -= w; en (c, x, y, w, alto); x -= aire * UU; };
        izq (bB, mide (bB), 4.0f);
        izq (bA, mide (bA), 8.0f);
        izq (rAjuste, rAjuste.anchoTexto(), 20.0f);
        izq (bDelta, mide (bDelta), 4.0f);
        izq (bSin, mide (bSin), 4.0f);
        izq (bCon, mide (bCon), 9.0f);
        izq (rOir, rOir.anchoTexto(), 0.0f);
        {   // en la fila de «Escuchar», después del AUTO GAIN: la biblioteca y el tono. Con su fondo de botón, porque caen justo
            // arriba del reflejo de la luna y con la letra suelta no se leían
            ponerTipo (bBiblio, "agua", 13.0f);
            ponerTipo (bTono, "agua", 13.0f);
            float xl = 448.0f * UU;
            const float tope = x - 12.0f * UU, wb = mide (bBiblio);   // x: donde empieza «Escuchar»
            en (bBiblio, xl, y, std::max (0.0f, std::min (wb, tope - xl)), alto);
            xl += wb + 5.0f * UU;
            en (bTono, xl, y, std::max (0.0f, std::min (mide (bTono), tope - xl)), alto);
        }
        // la fila de abajo: repartida de punta a punta; si no entra, primero se va el «Estilo:», después se acortan los dos
        // deslizadores y recién al final se corta el nombre del estilo
        std::vector<std::pair<juce::Component*, float>> f;
        const float soloNombre = ancho (letra (sans, 14.0f * UU), cObjetivo.getText()) + 46.0f * UU, conEstilo = soloNombre + ancho (letra (sans, 14.0f * UU), cObjetivo.getProperties()["antes"].toString());
        const float hay = W - 88.0f * UU;
        float total = 0.0f;
        // con drop y break va también «Modo normal», al lado de los de aprender; si con él la fila no entra, se arma sin él
        // (la salida sigue estando en Más)
        for (int vuelta = 0; vuelta < 2; ++vuelta)
        {
            const bool conSalida = proc.cfg().partes && vuelta == 0;
            f.clear();
            f.push_back ({ &cObjetivo, conEstilo });
            if (proc.cfg().partes)
            {
                f.push_back ({ &bAprDrop, deAprender (bAprDrop, 1) });
                f.push_back ({ &bAprBreak, deAprender (bAprBreak, 2) });
                if (conSalida) f.push_back ({ &bSalirPartes, mide (bSalirPartes) });
            }
            else f.push_back ({ &bAprender, deAprender (bAprender, 0) });
            f.push_back ({ &bAutoGain, mide (bAutoGain) });
            f.push_back ({ &dAlisado, dAlisado.anchoTotal() });
            f.push_back ({ &dMaximo, dMaximo.anchoTotal() });
            f.push_back ({ &bBorrar, mide (bBorrar) });
            f.push_back ({ &bMas, mide (bMas) });
            total = 0.0f;
            for (const auto& q : f) total += q.second;
            const float minimo = (conSalida ? 8.0f : 12.0f) * UU * (float) (f.size() - 1);   // con un botón más, un poco más juntos
            auto sacar = [&] (float& de, float hasta) { const float q = juce::jlimit (0.0f, std::max (0.0f, de - hasta), total + minimo - hay); de -= q; total -= q; };
            sacar (f[0].second, soloNombre);
            const float cadaUno = std::min (46.0f * UU, std::max (0.0f, (total + minimo - hay) * 0.5f));
            for (auto& q : f) if (q.first == &dAlisado || q.first == &dMaximo) sacar (q.second, q.second - cadaUno);
            sacar (f[0].second, 110.0f * UU);
            if (! conSalida || total + minimo <= hay + 0.5f) break;
        }
        if (std::none_of (f.begin(), f.end(), [this] (const auto& q) { return q.first == &bSalirPartes; })) bSalirPartes.setBounds ({});
        if (f[0].second < conEstilo - 1.0f)   // no entra con «Estilo:» adelante: va el nombre solo
        {
            cObjetivo.getProperties().set ("antes", "");
            if (f[0].second > soloNombre) { total -= f[0].second - soloNombre; f[0].second = soloNombre; }
        }
        const float aire = std::max (4.0f * UU, (hay - total) / (float) (f.size() - 1));
        x = 44.0f * UU;
        for (const auto& q : f) { en (*q.first, x, H - 40.0f * V, q.second, alto); x += q.second + aire; }
        for (auto* d : { &dAlisado, &dMaximo }) { d->resized(); d->repaint(); }
    }
    // la tira de abajo
    if (! zonaTira.isEmpty())
    {
        auto t = zonaTira.toFloat().reduced (14.0f * UU, 9.0f * UU);
        if (vista.app)
        {
            auto pon = [&t, &mide, UU] (juce::TextButton& b, bool izq, float minimo)
            {
                const float w = std::max (mide (b), minimo * UU);
                b.setBounds ((izq ? t.removeFromLeft (w) : t.removeFromRight (w)).withSizeKeepingCentre (w, 32.0f * UU).toNearestInt());
                if (izq) t.removeFromLeft (10.0f * UU); else t.removeFromRight (8.0f * UU);
            };
            pon (bPlay, true, 68.0f);
            pon (bGuardarWav, false, 122.0f);
            pon (bAbrir, false, 60.0f);
            rTema.setBounds (t.removeFromLeft (std::min (230.0f * UU, t.getWidth() * 0.32f)).toNearestInt());
            t.removeFromLeft (10.0f * UU);
            t.removeFromRight (4.0f * UU);
        }
        pOnda.setBounds (t.toNearestInt());
    }
    pOnda.setVisible (! zonaTira.isEmpty());
    if (cajaMas.isVisible()) abrirMas (true);
    marea.repaint();
}

void Editor::abrirMas (bool si)
{
    if (! si) { cajaMas.setVisible (false); bMas.setToggleState (false, juce::dontSendNotification); return; }
    abrirBiblio (false);
    const float UU = marea.u();
    const auto donde = juce::Rectangle<float> ((float) marea.getWidth() - 396.0f * UU, 14.0f * marea.v(), 382.0f * UU, (float) marea.getHeight() - 28.0f * marea.v()).toNearestInt();
    const bool entra = ! cajaMas.isVisible();
    cajaMas.setBounds (donde);
    ubicarMas();
    bMas.setToggleState (true, juce::dontSendNotification);
    if (! entra) return;
    cajaMas.toFront (false);
    cajaMas.setVisible (true);
    if (! grav::Mar::menosMovimiento() && env ("SKZ_CAPTURA").isEmpty())
    {
        cajaMas.setBounds (donde.translated (donde.getWidth() / 3, 0));
        juce::Desktop::getInstance().getAnimator().animateComponent (&cajaMas, donde, 1.0f, 200, false, 2.0, 0.0);
    }
}

// Si no entra todo a lo alto, se achica parejo (la caja entera) hasta que entre.
void Editor::ubicarMas()
{
    float e = marea.u();
    for (int i = 0; i < 12; ++i)
    {
        const float sobra = acomodarMas (e) + 12.0f * e - (float) cajaMas.getHeight();
        if (sobra <= 0.0f || e < marea.u() * 0.62f) break;
        e *= 0.96f;
    }
    cajaMas.repaint();
}

float Editor::acomodarMas (float UU)
{
    const float W = (float) cajaMas.getWidth(), m = 22.0f * UU;
    const auto& v = vista;
    cajaMas.u = rNota.u = UU;
    aspectoMas.u = UU;
    cajaMas.titulos.clear();
    bCerrarMas.setBounds (juce::Rectangle<float> (W - 46.0f * UU, 14.0f * UU, 32.0f * UU, 32.0f * UU).toNearestInt());
    float y = 50.0f * UU;
    auto titulo = [&] (const juce::String& s) { y += 10.0f * UU; cajaMas.titulos.push_back ({ s, y + 13.0f * UU }); y += 21.0f * UU; };
    auto renglon = [&] (std::initializer_list<juce::TextButton*> bs)
    {
        float x = m;
        for (auto* b : bs)
        {
            const float w = AspectoMarea::anchoBoton (*b, b->getButtonText(), UU);
            if (x > m && x + w > W - m + 1.0f) { x = m; y += 35.0f * UU; }
            b->setBounds (juce::Rectangle<float> (x, y, w, 30.0f * UU).toNearestInt());
            x += w + 5.0f * UU;
        }
        y += 35.0f * UU;
    };
    titulo (v.T ("Cómo corrige", "How it corrects"));
    renglon ({ &bNormal, &bPartes });   // una sola corrección, o una para el drop y otra para el break: la prendida es la que está
    renglon ({ &bMSep, &bFino, &bCopiarAB, &bOlvidar });
    titulo (v.T ("Armónicos, para lo que el ecualizador no alcanza", "Harmonics, for what the equalizer cannot reach"));
    renglon ({ &bArm, &bSoloArm });
    renglon ({ &bTipo[0], &bTipo[1], &bTipo[2], &bTipo[3] });
    {   // las seis zonas en dos columnas
        const float w = (W - 2.0f * m - 12.0f * UU) * 0.5f, alto = 25.0f * UU;
        for (int k = 1; k < grav::NZ; ++k) cajaMas.filas[(size_t) k] = { m + (k > 3 ? w + 12.0f * UU : 0.0f), y + (float) ((k - 1) % 3) * alto, w, alto };
        y += 3.0f * alto + 4.0f * UU;
    }
    titulo (v.T ("Qué mide el mar", "What the sea measures"));
    renglon ({ &bLenta, &bRapida, &bTema, &bMs, &bReiniciar });
    titulo (v.T ("El estilo", "The style"));
    renglon ({ &bPropio, &bCopiar, &bPegar, &bCarpeta });
    rNota.setBounds (juce::Rectangle<float> (m, y, W - 2.0f * m, 48.0f * UU).toNearestInt());
    y += 46.0f * UU;
    titulo (v.T ("Ver", "Show"));
    renglon ({ &bVerCurva, &bVerOnda, &bLiviano });
    return y;
}

void Editor::abrirCerca (bool si, int zona)
{
    vista.zonaElegida = si ? zona : -1;
    if (si)
    {
        const float UU = marea.u(), V = marea.v();
        const auto r = juce::Rectangle<float> (30.0f * UU, 112.0f * V, (float) marea.getWidth() - 60.0f * UU, (float) marea.getHeight() - 184.0f * V).toNearestInt();
        cajaCerca.setBounds (r);
        auto a = r.withZeroOrigin().reduced (juce::roundToInt (16.0f * UU));
        a.removeFromTop (juce::roundToInt (50.0f * UU));
        pMed.setBounds (a.removeFromRight (juce::roundToInt (236.0f * UU)));
        a.removeFromRight (juce::roundToInt (10.0f * UU));
        pCurva.setBounds (a);
        bCerrarCerca.setBounds (juce::Rectangle<float> ((float) r.getWidth() - 46.0f * UU, 12.0f * UU, 32.0f * UU, 32.0f * UU).toNearestInt());
        pCurva.mostrarZona (zona);
        abrirMas (false);
        abrirBiblio (false);
        cajaCerca.toFront (false);
    }
    cajaCerca.setVisible (si);
    bVerCurva.setToggleState (si, juce::dontSendNotification);
}

bool Editor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey && cajaBiblio.isVisible()) { abrirBiblio (false); return true; }
    if (k == juce::KeyPress::spaceKey && vista.app) { proc.alternarTema(); return true; }
    if (k == juce::KeyPress::escapeKey && (cajaCerca.isVisible() || cajaMas.isVisible())) { if (cajaCerca.isVisible()) abrirCerca (false); else abrirMas (false); return true; }
    return false;
}

bool Editor::isInterestedInFileDrag (const juce::StringArray& archivos)
{
    for (auto& a : archivos) if (esAudio (a)) return true;
    return false;
}

void Editor::filesDropped (const juce::StringArray& archivos, int x, int y)
{
    juce::Array<juce::File> temas;
    for (auto& a : archivos) if (esAudio (a)) temas.add (juce::File (a));
    if (temas.isEmpty()) return;
    if (cajaBiblio.isVisible()) { cajaBiblio.cargar (temas); return; }   // con la biblioteca abierta, lo que se suelta entra ahí
    const int z = marea.zonaEn ((float) (x - marea.getX()));
    const bool enZona = marea.zona (z).contains ((float) (x - marea.getX()), (float) (y - marea.getY())) && ! cajaMas.isVisible() && ! cajaCerca.isVisible();
    if (vista.app) proc.abrirTema (temas[0]);   // en la app, soltar un tema lo abre
    else if (enZona && proc.propioEstado != 1)
    {
        // en el plugin, soltados sobre una zona: ¿la referencia de esa zona, la de su grupo, o un estilo propio entero?
        juce::PopupMenu m;
        m.setLookAndFeel (&skz::aspectoDeCarteles());
        m.addSectionHeader (temas.size() == 1 ? temas[0].getFileNameWithoutExtension().substring (0, 60) : juce::String (temas.size()) + vista.T (" temas", " tracks"));
        m.addItem (1, vista.T ("Referencia propia de ", "Own reference of ") + vista.nombreZona (z));
        m.addItem (2, vista.T ("Referencia propia de los ", "Own reference of the ") + vista.nombreGrupo (grav::grupoDeZona (z)));
        m.addItem (3, vista.T ("Un estilo nuevo, para todas las zonas", "A new style, for every zone"));
        juce::Component::SafePointer<Editor> yo (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (marea).withMousePosition(), [yo, z, temas] (int r)
        {
            if (yo == nullptr || r == 0) return;
            if (r == 3) yo->objetivoPropio (temas);
            else yo->refDeArchivos (r == 1 ? 1u << z : grav::zonasDeGrupo (grav::grupoDeZona (z)), temas);
        });
    }
    else objetivoPropio (temas);                               // en el plugin, los temas soltados arman un objetivo propio
}

void Editor::timerCallback()
{

    auto& v = vista;
    if (const int ver = proc.objetivoVersion.load(); ver != objetivoVisto)   // se abrió un proyecto con la ventana a la vista
    {
        objetivoVisto = ver;
        llenarObjetivos();
        elegirObjetivo (proc.objetivo.id);
        textos();
        if (v.avanzado != marea.hondo() && marea.quieta()) marea.hundir (v.avanzado, true);   // el proyecto se guardó en la otra vista
        resized();
    }
    v.foto = proc.analizador.foto();
    v.hayTema = proc.hayTema();
    if (v.app && v.hayTema) { v.tiempo = proc.temaPosicion(); v.duracion = proc.temaDuracion(); v.sonando = proc.temaSonando(); }
    else { v.tiempo = proc.analizador.tiempoAhora.load(); v.duracion = 0.0; v.sonando = proc.analizador.sonandoAhora.load(); }
    v.ondaAvance = proc.ondaAvance.load();
    // SHAPE: lo que se movió con el mouse se aplica acá (una vez por cuadro) y la vista se entera de lo que quedó
    if (shapePendiente) { shapePendiente = false; proc.cambioShape(); }
    if (const int sv = proc.shapeVersion.load(); sv != shapeVisto) { shapeVisto = sv; resShape = proc.resultados(); refrescarShape(); }
    leerShape();
    v.calcular();
    marea.leer();
    if (static const double hundirEn = env ("SKZ_HUNDIR").getDoubleValue(); hundirEn > 0.0 && ! hundido && juce::Time::getMillisecondCounterHiRes() - inicio > hundirEn * 1000.0)
    {   // pruebas: pasar a la otra vista a esa hora (para las fotos de la animación)
        hundido = true;
        if (bModo.onClick) bModo.onClick();
    }
    if (guiaPendiente && marea.quieta() && isShowing()) { guiaPendiente = false; abrirGuia(); }
    // El mar se dibuja solo, con cada cuadro de la pantalla. Acá, lo demás: la onda y los medidores, 30 veces por segundo, y la
    // curva de cerca 15 (30 con el mouse encima).
    ++cuadros;
    const bool liviano = marea.liviano();
    if (pOnda.isVisible() && (! liviano || cuadros % 2 == 0)) pOnda.repaint();
    if (! lentoSugerido && marea.mar().alPiso()) lentoSugerido = true;   // la placa bajó sola todo lo que podía: se ofrece el modo, arriba
    if (const bool ver = liviano || lentoSugerido; ver != lentoVisto) { lentoVisto = ver; textos(); refrescarShape(); }
    if (cajaCerca.isVisible())
    {
        pMed.repaint();
        if (cuadros % 2 == 0 || pCurva.isMouseOver()) pCurva.repaint();
        const auto huella = v.frase + "|" + v.fraseChica + "|" + juce::String (v.fraseNivel);
        if (huella != fraseAntes) { fraseAntes = huella; cajaCerca.repaint(); }
    }
    {   // SHAPE: los botones que cambian solos (lo que aprende, qué parte suena) y, en la onda, el tramo que va juntando
        const auto& sh = v.sh;
        const int ap = sh.aprendiendo;
        bAprender.setToggleState (ap == 0 || (ap < 0 && ! sh.hayParte[0]), juce::dontSendNotification);   // sin aprender: resaltado, para que se vea por dónde se empieza
        bAprDrop.setToggleState (ap == 1 || (ap < 0 && sh.hay && sh.parte == 1), juce::dontSendNotification);
        bAprBreak.setToggleState (ap == 2 || (ap < 0 && sh.hay && sh.parte == 2), juce::dontSendNotification);
        bAprDrop.setEnabled (ap < 0 || ap == 1);
        bAprBreak.setEnabled (ap < 0 || ap == 2);
        const auto fila = textoAprender (0, marea.hondo()) + textoAprender (1, marea.hondo()) + textoAprender (2, marea.hondo());
        if (fila != huellaFila) { huellaFila = fila; refrescarShape(); }
        if (ap >= 0 && ! sh.calibrando) { if (aprendeDesde < 0.0) aprendeDesde = v.tiempo; }
        else aprendeDesde = -1.0;
        pOnda.aprendeDesde = aprendeDesde;
    }
    if (! pasosPrueba.empty())   // pruebas: aprender solo, a la hora pedida
    {
        const double ahora = (juce::Time::getMillisecondCounterHiRes() - inicio) / 1000.0;
        for (auto& p : pasosPrueba)
        {
            if (p.parte < 0) { if (p.estado == 0 && ahora >= p.t) { proc.buscarTema (p.dura); p.estado = 2; } continue; }   // parte −1: saltar a ese segundo del tema
            if (p.estado == 0 && ahora >= p.t && proc.aprendiendo() < 0) { proc.aprender (p.parte); p.estado = 1; }
            else if (p.estado == 1 && p.dura > 0.0 && ahora >= p.t + p.dura)
            {
                if (proc.aprendiendo() == p.parte && ! proc.calibrando()) proc.aprender (p.parte);   // lo corta
                p.estado = 2;
            }
        }
    }
    if (v.app)
    {
        const auto txt = v.sonando ? v.T ("Pausa", "Pause") : juce::String ("Play");
        if (bPlay.getButtonText() != txt) bPlay.setButtonText (txt);
        bPlay.setEnabled (v.hayTema);
        // guardar el WAV: el botón cuenta cómo va
        const double ahoraMs = juce::Time::getMillisecondCounterHiRes();
        const int we = proc.wavEstado.load();
        const auto pct = juce::String (juce::roundToInt (proc.wavAvance.load() * 100.0f)) + " %";
        const auto txtWav = we == 1 ? v.T ("Guardando ", "Saving ") + pct : (ahoraMs < wavCartelHasta ? v.T ("Guardado", "Saved") : v.T ("Guardar WAV", "Save WAV"));
        if (bGuardarWav.getButtonText() != txtWav) bGuardarWav.setButtonText (txtWav);
        bGuardarWav.setEnabled (v.hayTema && we != 1 && proc.aprendiendo() < 0 && (v.sh.hayParte[0] || v.sh.hayParte[1] || v.sh.hayParte[2] || v.sh.hayBoost()));
        if (we != wavAntes)
        {
            const bool sinCarteles = env ("SKZ_CAPTURA").isNotEmpty();
            if (wavAntes == 1 && we == 2)
            {
                wavCartelHasta = ahoraMs + 2500.0;
                const auto destino = wavDestino;
                if (! sinCarteles)
                    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::InfoIcon, v.T ("Guardar WAV", "Save WAV"),
                                                        v.T ("Listo: quedó guardado con SHAPE en ", "Done: saved with SHAPE at ") + destino.getFullPathName()
                                                            + (proc.wavPico.load() > 0.0f ? v.T ("\n\nOjo: el pico quedó en ", "\n\nCareful: the peak ended at ") + v.num (proc.wavPico.load(), 1, true)
                                                                                                + v.T (" dBFS. Para no recortarlo se guardó en 32 bits flotante: pasalo por un limitador antes de publicarlo.",
                                                                                                       " dBFS. To avoid clipping it was saved as 32-bit float: run it through a limiter before releasing it.")
                                                                                          : juce::String()),
                                                        v.T ("Abrir la carpeta", "Open the folder"), v.T ("Listo", "Done"), this,
                                                        juce::ModalCallbackFunction::create ([destino] (int abrir) { if (abrir == 1) destino.revealToUser(); }));
            }
            else if (wavAntes == 1 && we == 3 && ! sinCarteles)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, v.T ("Guardar WAV", "Save WAV"),
                                                        v.T ("No pude guardar el WAV (¿la carpeta se puede escribir?).", "Could not save the WAV (is the folder writable?)."), {}, this);
            wavAntes = we;
        }
    }
    // el objetivo propio que se está midiendo
    juce::String nuevaNota;
    const int estado = proc.propioEstado.load();
    const bool paraBiblio = proc.propioModo.load() == 2;   // lo que se mide son temas para la biblioteca
    if (estado == 1)
    {
        const float total = (proc.propioCual.load() + proc.propioAvance.load()) / (float) std::max (1, proc.propioTotal.load());
        nuevaNota = (paraBiblio ? v.T ("Cargando tus referencias: ", "Loading your references: ") : v.T ("Midiendo tus temas: ", "Measuring your tracks: "))
                  + juce::String (proc.propioCual.load() + 1) + v.T (" de ", " of ")
                  + juce::String (proc.propioTotal.load()) + U (" \xc2\xb7 ") + juce::String (juce::roundToInt (total * 100.0f)) + " %";
        bPropio.setEnabled (false);
    }
    else
    {
        bPropio.setEnabled (true);
        const unsigned paraZonas = proc.propioZonas.load();   // lo medido era la referencia propia de una o varias zonas
        if (estado == 2 && paraBiblio)   // entraron a la biblioteca: no cambian lo que está puesto
        {
            proc.propioEstado = 0;
            if (cajaBiblio.isVisible()) cajaBiblio.leer();
            if (proc.propioError.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, v.T ("Tus referencias", "Your references"),
                                                        v.T ("Listo, pero estos no los pude leer: ", "Done, but I could not read these: ") + proc.propioError, {}, this);
        }
        else if (estado == 2)
        {
            proc.propioEstado = 0;
            if (paraZonas != 0)
            {
                proc.ponerRefZona (paraZonas, proc.refMedida, nivelPedido);
                nivelPedido = -1;
                leerObjetivo();
            }
            else
            {
                proc.objetivos.recargarPropios();
                idObjetivo = proc.propioId;
                llenarObjetivos();
                elegirObjetivo (proc.propioId);
            }
            if (proc.propioError.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, paraZonas != 0 ? v.T ("Referencia de la zona", "Zone reference") : v.T ("Estilo propio", "Your own style"),
                                                        v.T ("Listo, pero estos no los pude leer: ", "Done, but I could not read these: ") + proc.propioError, {}, this);
        }
        else if (estado == 3)
        {
            proc.propioEstado = 0;
            nivelPedido = -1;
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                    paraBiblio ? v.T ("Tus referencias", "Your references") : paraZonas != 0 ? v.T ("Referencia de la zona", "Zone reference") : v.T ("Estilo propio", "Your own style"),
                                                    v.T ("No pude medir esos temas (¿son de audio y duran más de 2 segundos?).", "I could not measure those tracks (are they audio and longer than 2 seconds?)."), {}, this);
        }
        if (v.obj.muestra) nuevaNota = v.T ("Curva de muestra, hecha a mano (las de verdad salen de temas reales).", "Sample curve, made by hand (the real ones come from real tracks).");
        else if (v.obj.formato < 2) nuevaNota = v.T ("Hecho con la versión anterior: armalo de nuevo para que mida por energía.", "Made with the previous version: build it again so it measures by energy.");
        else nuevaNota = v.T ("Tuyo · ", "Yours · ") + juce::String (v.obj.temas) + v.T (v.obj.temas == 1 ? " tema" : " temas", v.obj.temas == 1 ? " track" : " tracks")
                       + (v.obj.temas < 2 ? v.T (" (con uno solo, la franja es fija)", " (with just one, the band is fixed)") : juce::String());
    }
    juce::String conRefPropia;
    if (estado != 1)   // las zonas que miran a otra referencia
    {
        juce::StringArray conRef;
        for (int i = 0; i < grav::NZ; ++i) if (v.refNombre[(size_t) i].isNotEmpty()) conRef.add (v.nombreZona (i));
        if (conRef.size() > 3) conRefPropia = v.T ("Con referencia propia en ", "With their own reference in ") + juce::String (conRef.size()) + v.T (" zonas.", " zones.");
        else if (! conRef.isEmpty()) conRefPropia = v.T ("Con referencia propia: ", "With their own reference: ") + conRef.joinIntoString (", ") + ".";
        if (conRefPropia.isNotEmpty()) nuevaNota = conRefPropia + " " + nuevaNota;
    }
    nota = nuevaNota;
    rNota.poner (nota);
    // Afuera de «Más» solo se avisa lo que está pasando (se están midiendo temas) o lo que cambia a quién mira una zona.
    v.midiendo = estado == 1 ? nuevaNota : juce::String();
    rAviso.poner (estado == 1 ? nuevaNota : (v.obj.formato < 2 && ! v.obj.muestra ? nuevaNota : (conRefPropia.isNotEmpty() ? conRefPropia : juce::String())));
    if (copiadoHasta > 0.0 && juce::Time::getMillisecondCounterHiRes() > copiadoHasta) { copiadoHasta = 0.0; bCopiar.setButtonText (v.T ("Copiar", "Copy")); }
    if (v.app) rTema.poner (proc.hayTema() ? proc.temaNombre : v.T ("sin tema: mide la entrada", "no track: measuring the input"));
    // la biblioteca: mientras se cargan temas va contando, y cada uno que entra aparece en la lista
    cajaBiblio.ponerMidiendo (estado == 1 ? nuevaNota : juce::String(), paraBiblio);
    if (const int bv = proc.biblioVersion.load(); bv != biblioVista) { biblioVista = bv; if (cajaBiblio.isVisible()) cajaBiblio.leer(); }
    {   // el tono: qué dice (en AVANZADO, corto) y si se ve
        const bool h = marea.hondo();
        const auto dice = textoTono (h);
        if (dice != tonoDice)
        {
            tonoDice = dice;
            bTono.setButtonText (dice);
            mostrar (bTono, h ? datos : sencillo, dice.isNotEmpty());
            ubicar();
            asomar();   // que aparezca en este mismo cuadro
        }
    }
    pruebas();
}

// ───────────── SHAPE en la ventana ─────────────
void Editor::leerShape()
{
    auto& sh = vista.sh;
    const auto& c = proc.cfg();
    sh.cantidad = c.cantidad;
    sh.autoGain = c.autoGain;
    sh.maximo = c.maximo;
    sh.partes = c.partes;
    sh.armonicos = c.armonicos;
    sh.cortina[0] = c.cortina[0];
    sh.cortina[1] = c.cortina[1];
    sh.armZona = c.armZona;
    sh.armMezcla = c.armMezcla;
    sh.zonaDb = c.zonaDb;
    sh.zonaRef = c.zonaRef;
    sh.seteo = c.seteo;
    sh.escucha = proc.motor.escucha.load();
    sh.ranura = proc.ranuraActiva;
    sh.pesoBreak = proc.motor.pesoBreak.load();
    for (int p = 0; p < grav::PARTES; ++p)
    {
        sh.hayParte[p] = proc.aprendido[(size_t) p].a.hay;
        sh.tramo[p][0] = proc.aprendido[(size_t) p].a.t0;
        sh.tramo[p][1] = proc.aprendido[(size_t) p].a.t1;
    }
    // la parte que se muestra: con drop y break, la que suena (si falta una, la que hay)
    sh.parte = ! c.partes ? 0 : (! sh.hayParte[2] ? 1 : (! sh.hayParte[1] ? 2 : (sh.pesoBreak > 0.5f ? 2 : 1)));
    const auto& res = resShape[(size_t) parteDeResultados()];
    sh.hay = res.hay;
    sh.autoGainDb = res.autoGain;
    for (size_t i = 0; i < (size_t) grav::NZ; ++i) sh.mueve[i] = res.shape[i] - res.boost[i];   // lo de la perilla sola; lo del boost va aparte
    sh.boost = res.boost;
    sh.automatico = res.automatico;
    sh.armSube = res.armSube;
    // la nota que muestra cada columna de los graves: el SUB sigue al bombo, al bajo o a los dos
    if (const int huella = (c.notaBombo + 1) + 16 * (c.notaBajo + 1) + 512 * c.subDe + (vista.en ? 4096 : 0); huella != huellaNotas)
    {
        huellaNotas = huella;
        const bool hb = c.notaBombo >= 0, hj = c.notaBajo >= 0;
        const bool conBombo = hb && (c.subDe != 1 || ! hj), conBajo = hj && (c.subDe != 0 || ! hb);
        sh.nota[1] = nombreNota (c.notaBombo);
        sh.nota[2] = nombreNota (c.notaBajo);
        sh.nota[0] = conBombo && conBajo && c.notaBombo != c.notaBajo ? nombreNota (c.notaBombo) + "+" + nombreNota (c.notaBajo)
                                                                     : nombreNota (conBombo ? c.notaBombo : (conBajo ? c.notaBajo : -1));
    }
    sh.aprendiendo = proc.aprendiendo();
    sh.calibrando = proc.calibrando();
    sh.avance = proc.analizador.avanceAprender.load();
    sh.activo = vista.foto.conSalida;
}

juce::String Editor::textoAprender (int parte, bool corto) const
{
    const auto& v = vista;
    if (const int ap = proc.aprendiendo(); ap >= 0 && ap == parte)
    {
        if (proc.calibrando()) return v.T ("Calculando…", "Working…");
        return v.T ("Escuchando ", "Listening ") + juce::String (juce::roundToInt (proc.analizador.avanceAprender.load() * 100.0f)) + " %";
    }
    if (parte == 1) return corto ? v.T ("Aprender drop", "Learn drop") : v.T ("Aprender el drop", "Learn the drop");
    if (parte == 2) return corto ? v.T ("Aprender break", "Learn break") : v.T ("Aprender el break", "Learn the break");
    return proc.aprendido[0].a.hay ? v.T ("Aprender de nuevo", "Learn again") : v.T ("Aprender", "Learn");
}

void Editor::refrescarShape()
{
    const auto& c = proc.cfg();
    const auto& v = vista;
    const int escucha = proc.motor.escucha.load();
    const bool h = marea.hondo();
    leerShape();
    for (auto* p : std::initializer_list<juce::Component*> { &bRedes, &bModo, &bIdioma, &bFix, &bAyuda, &rVersion, &bActualizar }) mostrar (*p, arriba, true);
    mostrar (rDice, sencillo, ! h);
    mostrar (rAviso, sencillo, ! h);
    const auto g = h ? fila : sencillo;
    mostrar (cObjetivo, g, true);
    mostrar (bAprender, g, ! c.partes);
    mostrar (bAprDrop, g, c.partes);
    mostrar (bAprBreak, g, c.partes);
    mostrar (bSalirPartes, g, c.partes);
    mostrar (bLento, arriba, lentoVisto);
    mostrar (bSin, h ? oir : sencillo, true);
    mostrar (bCortina, bajoLuna, ! h && v.sh.cortinaPuesta());
    mostrar (bBiblio, h ? datos : sencillo, true);
    mostrar (bTono, h ? datos : sencillo, tonoDice.isNotEmpty());
    for (auto* p : std::initializer_list<juce::Component*> { &rOir, &bCon, &bDelta, &rAjuste, &bA, &bB }) mostrar (*p, oir, h);
    for (auto* p : std::initializer_list<juce::Component*> { &bAutoGain, &dAlisado, &dMaximo, &bBorrar, &bMas }) mostrar (*p, fila, h);
    for (auto* p : std::initializer_list<juce::Component*> { &bAbrir, &bPlay, &bGuardarWav, &rTema }) mostrar (*p, siempre, vista.app && conTira());
    auto si = [] (juce::TextButton& b, bool x) { b.setToggleState (x, juce::dontSendNotification); };
    si (bCon, escucha == 0);
    si (bSin, escucha == 1);
    si (bDelta, escucha == 2);
    si (bSoloArm, escucha == 3);
    si (bA, proc.ranuraActiva == 0);
    si (bB, proc.ranuraActiva == 1);
    si (bAutoGain, c.autoGain);
    si (bArm, c.armonicos);
    si (bMSep, c.ms);
    si (bPartes, c.partes);
    si (bNormal, ! c.partes);
    si (bFino, c.zonaFina);
    si (bCortina, true);
    for (int i = 0; i < 4; ++i) { si (bTipo[(size_t) i], c.armTipo == i); bTipo[(size_t) i].setEnabled (c.armonicos); }
    bSoloArm.setEnabled (c.armonicos);
    bBorrar.setEnabled (c.hayBoost());
    bOlvidar.setEnabled ((proc.aprendido[0].a.hay || proc.aprendido[1].a.hay || proc.aprendido[2].a.hay) && proc.aprendiendo() < 0);
    if (! dAlisado.barra.isMouseButtonDown()) dAlisado.barra.setValue (c.alisado, juce::dontSendNotification);
    if (! dMaximo.barra.isMouseButtonDown()) dMaximo.barra.setValue (c.maximo, juce::dontSendNotification);
    dMaximo.repaint();
    auto poner = [] (juce::TextButton& b, const juce::String& s) { if (b.getButtonText() != s) b.setButtonText (s); };
    poner (bSin, h ? v.T ("Sin", "Without") : (escucha == 1 ? v.T ("Con SHAPE", "With SHAPE") : v.T ("Sin SHAPE", "Without SHAPE")));
    poner (bCopiarAB, v.T ("Copiar este ajuste a ", "Copy this setting to ") + (proc.ranuraActiva == 0 ? "B" : "A"));
    poner (bAprender, textoAprender (0, h));
    poner (bAprDrop, textoAprender (1, h));
    poner (bAprBreak, textoAprender (2, h));
    poner (bSalirPartes, h ? v.T ("Modo normal", "Normal mode") : v.T ("Volver al modo normal", "Back to normal mode"));
    {   // SENCILLO, con la cortina puesta: se dice abajo de la luna
        auto sinUnidad = [&v] (double f) { return v.hz (f).upToFirstOccurrenceOf (" ", false, false); };
        const bool mismaUnidad = (c.cortina[0] >= 1000.0f) == (c.cortina[1] >= 1000.0f);
        poner (bCortina, v.T ("solo de ", "only from ") + (mismaUnidad ? sinUnidad (c.cortina[0]) : v.hz (c.cortina[0])) + v.T (" a ", " to ") + v.hz (c.cortina[1]) + U ("  \xc3\x97"));
    }
    ubicar();
    asomar();
    cajaMas.repaint();
}

// Mayús + clic en una zona: SHAPE actúa solo ahí. Con la cortina ya puesta, la zona que tocás se suma; si era la única, vuelve a todo.
void Editor::cortinaDeZona (int i)
{
    auto& c = proc.cfg();
    const auto& zz = grav::zonas()[(size_t) i];
    const float de = i == 0 ? 15.0f : (float) zz.de, a = i == grav::NZ - 1 ? 20500.0f : (float) zz.a;   // la primera y la última abren hasta el borde
    const bool puesta = c.cortina[0] > 16.0f || c.cortina[1] < 20000.0f;
    if (! puesta) { c.cortina[0] = de; c.cortina[1] = a; }
    else if (std::abs (c.cortina[0] - de) < 1.0f && std::abs (c.cortina[1] - a) < 1.0f) { c.cortina[0] = 15.0f; c.cortina[1] = 20500.0f; }
    else { c.cortina[0] = std::min (c.cortina[0], de); c.cortina[1] = std::max (c.cortina[1], a); }
    proc.cambioShape();
    refrescarShape();
}

// ───────────── BOOST por zona ─────────────
// Con drop y break, si la parte que se muestra no tiene nada aplicado pero hay un boost a mano sin aprender (va en la del drop), se muestra esa.
int Editor::parteDeResultados() const
{
    const int p = juce::jlimit (0, grav::PARTES - 1, vista.sh.parte);
    return proc.ranura[proc.ranuraActiva].partes && ! resShape[(size_t) p].activo && resShape[1].activo ? 1 : p;
}

juce::String Editor::nombreNota (int cual) const
{
    static const char* es[12] { "DO", "DO#", "RE", "RE#", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "LA#", "SI" };
    static const char* en[12] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (cual < 0 || cual > 11) return {};
    return juce::String (vista.en ? en[cual] : es[cual]);
}

// REF: la zona va sola a la referencia. Al prenderlo queda justo ahí (lo que se arrastre después se suma encima); al apagarlo,
// lo que había puesto solo queda puesto a mano, para que el sonido no pegue un salto.
void Editor::refDeZona (int z, bool prendido)
{
    if (z < 3) salirDelSeteo();
    auto& c = proc.cfg();
    const auto i = (size_t) juce::jlimit (0, grav::NZ - 1, z);
    if (prendido) { c.zonaRef[i] = true; c.zonaDb[i] = 0.0f; }
    else
    {
        resShape = proc.resultados();
        const float estaba = c.zonaDb[i] + resShape[(size_t) parteDeResultados()].automatico[i];
        c.zonaRef[i] = false;
        c.zonaDb[i] = juce::jlimit (-grav::BOOST_MAX, grav::BOOST_MAX, std::round (estaba * 10.0f) / 10.0f);
    }
    proc.cambioShape();
    refrescarShape();
}

// Salir de un seteo sin que el sonido pegue un salto: lo que ponía en SUB, BOMBO y BAJO queda puesto a mano.
void Editor::salirDelSeteo()
{
    auto& c = proc.cfg();
    if (c.seteo <= 0) return;
    resShape = proc.resultados();
    const auto& res = resShape[(size_t) parteDeResultados()];
    for (size_t k = 0; k < 3; ++k)
        c.zonaDb[k] = juce::jlimit (-grav::BOOST_MAX, grav::BOOST_MAX, std::round ((c.zonaDb[k] + res.automatico[k]) * 10.0f) / 10.0f);
    c.seteo = 0;
}

void Editor::menuZona (int z)
{
    const auto& v = vista;
    const auto& c = proc.cfg();
    const bool aprendio = v.sh.hay;
    const auto& zz = grav::zonas()[(size_t) juce::jlimit (0, grav::NZ - 1, z)];
    static const char* letras[12] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    // las doce notas, con las frecuencias que les tocan en el SUB y en la zona del instrumento
    auto notas = [&] (juce::PopupMenu& m, int base, int elegida, int zonaInstr)
    {
        for (int n = 0; n < 12; ++n)
        {
            juce::StringArray hz;
            for (double f : grav::notasEnZona (n, 0)) hz.add (juce::String (juce::roundToInt (f)));
            for (double f : grav::notasEnZona (n, zonaInstr)) hz.add (juce::String (juce::roundToInt (f)));
            m.addItem (base + n, nombreNota (n) + (v.en ? juce::String() : " (" + juce::String (letras[n]) + ")") + U (" \xc2\xb7 ") + hz.joinIntoString (", ") + " Hz"
                       + (grav::notasEnZona (n, zonaInstr).empty() ? v.T (" (solo cae en el SUB: en esta zona el retoque va parejo)", " (only falls in the SUB: in this zone the tweak goes evenly)") : juce::String()),
                       true, elegida == n);
        }
        m.addItem (base + 12, v.T ("Sin afinar: el retoque va parejo a toda la zona", "Not tuned: the tweak goes evenly to the whole zone"), true, elegida < 0);
    };
    auto pista = [&] (juce::PopupMenu& m, int base, int zona)   // la nota que más suena ahí en lo aprendido
    {
        double hz = 0.0;
        const int n = grav::notaQueSuena (proc.aprendido[(size_t) juce::jlimit (0, grav::PARTES - 1, v.sh.parte)].a, zona, &hz);
        if (n >= 0) m.addItem (base + n, v.T ("Lo que más suena ahí en tu tema: ", "Loudest there in your track: ") + nombreNota (n) + " (" + juce::String (juce::roundToInt (hz)) + " Hz)");
    };
    auto notaO = [&] (int n) { return n >= 0 ? nombreNota (n) : v.T ("sin afinar", "not tuned"); };
    juce::PopupMenu m;
    m.setLookAndFeel (&skz::aspectoDeCarteles());
    m.addSectionHeader (v.nombreZona (z) + U (" \xc2\xb7 ") + v.hz (zz.de) + v.T (" a ", " to ") + v.hz (zz.a));
    m.addItem (6, v.T ("Verla de cerca en la curva", "See it close up on the curve"));
    m.addItem (7, v.T ("Que SHAPE actúe solo acá (Mayús + clic)", "Make SHAPE act only here (Shift + click)"), true, v.sh.cortinaPuesta() && v.pesoZona (z) > 0.99f);
    m.addItem (1, v.T ("Sacar el retoque de esta zona", "Remove this zone's tweak"), v.sh.tocada (z));
    m.addItem (2, v.T ("REF: llevar esta zona a la referencia", "REF: take this zone to the reference") + (aprendio ? juce::String() : v.T (" (primero, Aprender)", " (Learn first)")),
               aprendio, c.zonaRef[(size_t) z]);
    {
        // ── la referencia propia de la zona: los platos de un tema, la voz de otro, los graves de un stem ──
        const auto& rz = proc.refZona[(size_t) z];
        const auto grupo = v.nombreGrupo (grav::grupoDeZona (z));
        const bool midiendo = proc.propioEstado == 1;
        m.addSectionHeader (v.T ("LA REFERENCIA DE ESTA ZONA (OTRO TEMA, UN STEM U OTRO ESTILO)", "THIS ZONE'S REFERENCE (ANOTHER TRACK, A STEM OR ANOTHER STYLE)"));
        if (rz.hay)
            m.addItem (599, v.T ("Hoy mira a «", "Now it looks at «") + v.refNombre[(size_t) z] + U ("\xc2\xbb")
                            + (rz.nivel ? v.T (": su forma y su volumen", ": its shape and its level")
                                        : v.T (": solo su forma (el volumen de la zona es el del estilo)", ": only its shape (the zone's level is the style's)")), false, false);
        m.addItem (500, v.T ("Elegir un tema o un stem para ", "Pick a track or a stem for ") + v.nombreZona (z) + U ("\xe2\x80\xa6"), ! midiendo);
        m.addItem (504, v.T ("Elegir un tema o un stem para los ", "Pick a track or a stem for the ") + grupo + U ("\xe2\x80\xa6"), ! midiendo);
        m.addItem (506, v.T ("Elegir de tus referencias (por género, BPM o tono)…", "Pick from your references (by genre, BPM or key)…"));
        refsMenu = grav::Objetivos::referenciasGuardadas();
        if (! refsMenu.empty())
        {
            juce::PopupMenu mg;
            for (size_t k = 0; k < refsMenu.size(); ++k) mg.addItem (600 + (int) k, refsMenu[k].nombre, true, rz.hay && rz.o.nombre == refsMenu[k].nombre);
            m.addSubMenu (v.T ("Una que ya mediste", "One you already measured"), mg);
        }
        {
            juce::PopupMenu mo;
            for (int k = 0; k < proc.objetivos.cantidad(); ++k)
            {
                const auto o = proc.objetivos.copia (k);
                mo.addItem (700 + k, v.en ? nombreEn (o) : o.nombre, o.id != proc.objetivoBase.id, rz.hay && rz.o.id == o.id);
            }
            m.addSubMenu (v.T ("La de otro estilo de la lista", "The one from another style in the list"), mo);
        }
        if (rz.hay)
        {
            m.addItem (503, v.T ("Usar esta misma en todos los ", "Use this same one on all the ") + grupo);
            m.addItem (501, v.T ("Copiar también su volumen (con un stem suelto va apagado: queda solo la forma)", "Also copy its level (off for a lone stem: only the shape stays)"), true, rz.nivel);
            m.addItem (502, v.T ("Sacar la referencia propia de ", "Remove the own reference of ") + v.nombreZona (z));
        }
        if (proc.hayRefZona()) m.addItem (505, v.T ("Sacar las referencias propias de todas las zonas", "Remove the own references of every zone"));
        m.addSeparator();
    }
    if (z == 1)
    {
        m.addSectionHeader (v.T ("¿EN QUÉ NOTA ESTÁ TU BOMBO? (EL RETOQUE VA A ESA NOTA)", "WHICH NOTE IS YOUR KICK IN? (THE TWEAK GOES TO THAT NOTE)"));
        pista (m, 100, 1);
        notas (m, 100, c.notaBombo, 1);
    }
    else if (z == 2)
    {
        m.addSectionHeader (v.T ("¿EN QUÉ NOTA ESTÁ TU BAJO? (EL RETOQUE VA A ESA NOTA)", "WHICH NOTE IS YOUR BASS IN? (THE TWEAK GOES TO THAT NOTE)"));
        pista (m, 200, 2);
        notas (m, 200, c.notaBajo, 2);
    }
    else if (z == 0)
    {
        m.addSectionHeader (v.T ("EL RETOQUE DEL SUB SIGUE A", "THE SUB TWEAK FOLLOWS"));
        auto con = [&] (int n) { return n >= 0 ? " (" + nombreNota (n) + U (" \xc2\xb7 ") + juce::String (juce::roundToInt (grav::notasEnZona (n, 0)[0])) + " Hz)" : v.T (" (sin nota puesta)", " (no note set)"); };
        m.addItem (10, v.T ("El bombo", "The kick") + con (c.notaBombo), true, c.subDe == 0);
        m.addItem (11, v.T ("El bajo", "The bass") + con (c.notaBajo), true, c.subDe == 1);
        m.addItem (12, v.T ("Los dos", "Both"), true, c.subDe == 2);
        juce::PopupMenu mb, mj;
        notas (mb, 100, c.notaBombo, 1);
        notas (mj, 200, c.notaBajo, 2);
        m.addSubMenu (v.T ("Nota del bombo: ", "Kick note: ") + notaO (c.notaBombo), mb);
        m.addSubMenu (v.T ("Nota del bajo: ", "Bass note: ") + notaO (c.notaBajo), mj);
    }
    if (z <= 2)
    {
        m.addSectionHeader (v.T ("SETEOS DE GRAVES (CON LA NOTA DEL BOMBO Y LA DEL BAJO)", "LOW-END PRESETS (WITH THE KICK AND BASS NOTES)"));
        // quién lleva hoy el SUB en lo aprendido (si las dos notas se pueden separar)
        float dif = 0.0f;
        const int lleva = grav::quienLlevaElSub (proc.aprendido[(size_t) juce::jlimit (0, grav::PARTES - 1, v.sh.parte)].a, proc.objetivo, c.notaBombo, c.notaBajo, &dif);
        auto conHz = [&] (int n) { return nombreNota (n) + " (" + juce::String (juce::roundToInt (grav::notasEnZona (n, 0)[0])) + " Hz)"; };
        if (lleva >= 0)
            m.addItem (399, (lleva == 0 ? v.T ("En tu tema el SUB lo lleva el bombo: ", "In your track the SUB is carried by the kick: ")
                                        : v.T ("En tu tema el SUB lo lleva el bajo: ", "In your track the SUB is carried by the bass: "))
                            + conHz (lleva == 0 ? c.notaBombo : c.notaBajo) + v.T (" sobresale ", " stands out ") + v.num (std::abs (dif), 1)
                            + v.T (" dB más que ", " dB more than ") + conHz (lleva == 0 ? c.notaBajo : c.notaBombo), false, false);
        else if (c.notaBombo >= 0 && c.notaBajo >= 0)
            m.addItem (399, v.T ("En tu tema el bombo y el bajo llevan el SUB parecido: elegí cuál querés adelante",
                                 "In your track the kick and the bass carry the SUB about the same: pick which one goes up front"), false, false);
        else if (c.notaBombo < 0 && c.notaBajo < 0)
            m.addItem (399, v.T ("Sin notas puestas, SUB, BOMBO y BAJO van parejos: poné las notas acá arriba",
                                 "No notes set, SUB, KICK and BASS go evenly: set the notes above"), false, false);
        const auto asi = v.T ("  \xe2\x86\x90 como suena tu tema", "  \xe2\x86\x90 how your track sounds");
        m.addItem (301, v.nombreSeteo (1) + v.T (": el SUB va con el bombo; el bombo sube en su nota y el bajo se corre un poco (si no estaba ya abajo)",
                                                ": the SUB goes with the kick; the kick rises on its note and the bass steps back a little (unless it was already low)")
                        + (lleva == 0 ? asi : juce::String()), true, c.seteo == 1);
        m.addItem (302, v.nombreSeteo (2) + v.T (": el SUB va con el bajo; el bajo sube en su nota y el bombo se corre un poco (si no estaba ya abajo)",
                                                ": the SUB goes with the bass; the bass rises on its note and the kick steps back a little (unless it was already low)")
                        + (lleva == 1 ? asi : juce::String()), true, c.seteo == 2);
        m.addItem (303, v.nombreSeteo (3) + v.T (": SUB, BOMBO y BAJO justo en la referencia, cada uno en su nota",
                                                ": SUB, KICK and BASS right on the reference, each in its note")
                        + (aprendio ? juce::String() : v.T (" (sin aprender: +1,5 cada uno)", " (not learned: +1.5 each)")), true, c.seteo == 3);
        m.addItem (304, v.T ("Comparar: BOMBO ADELANTE en A y BAJO ADELANTE en B (lo demás, igual en los dos)",
                             "Compare: KICK UP FRONT on A and BASS UP FRONT on B (the rest, the same on both)"));
        m.addItem (305, v.T ("Sacar el seteo (SUB, BOMBO y BAJO vuelven a 0)", "Remove the preset (SUB, KICK and BASS back to 0)"), c.seteo > 0);
    }
    m.addSeparator();
    m.addItem (3, v.T ("Retoque inteligente: adentro de la zona sube más donde más falta contra el estilo", "Smart tweak: inside the zone it raises more where more is missing against the style"), true, c.zonaFina);
    m.addItem (4, v.T ("REF en las siete zonas", "REF on all seven zones") + (aprendio ? juce::String() : v.T (" (primero, Aprender)", " (Learn first)")), aprendio);
    m.addItem (5, v.T ("Borrar todos los retoques y los REF", "Clear every tweak and REF"), c.hayBoost());
    juce::Component::SafePointer<Editor> yo (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (marea).withMousePosition(), [yo, z] (int r) { if (r != 0 && yo != nullptr) yo->elegirZona (z, r); });
}

void Editor::elegirZona (int z, int r)
{
    if (r >= 500 && r < 900) { elegirRefZona (z, r); return; }   // la referencia propia de la zona
    if (r == 6) { abrirCerca (true, z); return; }
    if (r == 7) { cortinaDeZona (z); return; }
    auto& c = proc.cfg();
    const auto i = (size_t) juce::jlimit (0, grav::NZ - 1, z);
    if (r == 1) { if (z < 3) salirDelSeteo(); c.zonaDb[i] = 0.0f; c.zonaRef[i] = false; }
    else if (r == 2) { refDeZona (z, ! c.zonaRef[i]); return; }
    else if (r == 3) c.zonaFina = ! c.zonaFina;
    else if (r == 4) { if (vista.sh.hay) { c.seteo = 0; c.zonaRef.fill (true); c.zonaDb.fill (0.0f); } }
    else if (r == 5) { c.seteo = 0; c.zonaRef.fill (false); c.zonaDb.fill (0.0f); }
    else if (r >= 10 && r <= 12) { salirDelSeteo(); c.subDe = r - 10; }   // a quién sigue el SUB es parte del seteo
    else if (r >= 100 && r <= 112) c.notaBombo = r == 112 ? -1 : r - 100;
    else if (r >= 200 && r <= 212) c.notaBajo = r == 212 ? -1 : r - 200;
    else if (r >= 301 && r <= 303) grav::ponerSeteo (c, r - 300);
    else if (r == 304)
    {
        // para comparar dos seteos: A y B quedan iguales a este ajuste, cada uno con su seteo, y se escucha el A
        const auto base = c;
        proc.ranura[0] = base;
        proc.ranura[1] = base;
        grav::ponerSeteo (proc.ranura[0], 1);
        grav::ponerSeteo (proc.ranura[1], 2);
        proc.ranuraActiva = 0;
    }
    else if (r == 305) { c.seteo = 0; for (size_t k = 0; k < 3; ++k) { c.zonaDb[k] = 0.0f; c.zonaRef[k] = false; } }
    proc.cambioShape();
    refrescarShape();
}

// Drop y break se prende y se apaga cuando se quiera, desde Más (Normal · Drop y break) o con la salida que aparece al lado de
// los botones de aprender, también en SENCILLO. Lo aprendido no se pierde: al entrar, la corrección única pasa a ser la del drop
// (si el drop no tenía la suya); al salir, si el modo normal no tenía ninguna, se queda con la del drop. Y lo de cada parte queda
// guardado para cuando se vuelva a entrar.
void Editor::ponerPartes (bool si)
{
    auto& cfg = proc.cfg();
    if (cfg.partes != si)
    {
        if (proc.aprendiendo() >= 0) proc.aprender (proc.aprendiendo());   // estaba escuchando una parte: se corta ahí (lo que juntó vale)
        cfg.partes = si;
        if (si && ! proc.aprendido[1].a.hay && proc.aprendido[0].a.hay) proc.aprendido[1] = proc.aprendido[0];
        if (! si && ! proc.aprendido[0].a.hay && proc.aprendido[1].a.hay) proc.aprendido[0] = proc.aprendido[1];
        proc.cambioShape();
    }
    textos();
    refrescarShape();
}

// Bajo rendimiento: lo que el mar ya hace solo cuando la placa no da abasto (bajar la calidad hasta el piso), puesto de entrada y
// sin volver a subir; además la imagen viaja más chica y se dibuja menos veces por segundo. Es de la máquina: se guarda con los
// ajustes de la compu y no viaja adentro del proyecto.
void Editor::ponerLiviano (bool si)
{
    proc.ajustes.setProperty ("liviano", si, nullptr);
    marea.liviano (si);
    lentoVisto = si || lentoSugerido;
    guardar();
    textos();
    refrescarShape();
}

void Editor::elegirMas (int r)
{
    {
        auto* yo = this;
        auto& p = yo->proc;
        auto& cfg = p.cfg();
        if (r == 1) cfg.maximo = 6.0f;
        else if (r == 2) cfg.maximo = 12.0f;
        else if (r >= 11 && r <= 14) cfg.alisado = r == 11 ? 1.0f / 6.0f : (r == 12 ? 1.0f / 3.0f : (r == 13 ? 0.5f : 1.0f));
        else if (r == 21)
        {
            cfg.ms = ! cfg.ms;
            if (cfg.ms) p.ajustes.setProperty ("ms", true, nullptr);   // al separarlos, que también se vean los costados en la curva
        }
        else if (r == 22) { yo->ponerPartes (! cfg.partes); return; }
        else if (r >= 31 && r <= 34) cfg.armTipo = r - 31;
        else if (r == 41) p.ranura[1 - p.ranuraActiva] = cfg;
        else if (r == 42) { for (int i = 0; i < grav::PARTES; ++i) p.olvidar (i); }
        p.cambioShape();
        yo->textos();
    }
}

// La app: el tema entero con SHAPE, a un WAV nuevo (el original no se pisa nunca).
void Editor::guardarWav()
{
    if (! proc.hayTema() || proc.wavEstado == 1) return;
    const auto sugerido = proc.temaArchivo.getSiblingFile (proc.temaArchivo.getFileNameWithoutExtension() + " (SKZ GRAVITY).wav");
    selector = std::make_unique<juce::FileChooser> (vista.T ("Guardar el tema con SHAPE", "Save the track with SHAPE"), sugerido, "*.wav");
    selector->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                           [this] (const juce::FileChooser& fc)
    {
        auto destino = fc.getResult();
        if (destino == juce::File()) return;
        if (! destino.hasFileExtension ("wav")) destino = destino.withFileExtension ("wav");
        if (destino == proc.temaArchivo)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, vista.T ("Guardar WAV", "Save WAV"),
                                                    vista.T ("Elegí otro nombre: el tema original no se pisa.", "Pick another name: the original track is never overwritten."), {}, this);
            return;
        }
        wavDestino = destino;
        proc.guardarWav (destino);
    });
}

// ───────────── la ayuda paso a paso ─────────────
// La ayuda paso a paso: la de lo que se está viendo (SENCILLO o AVANZADO).
void Editor::abrirGuia (int paso)
{
    const auto& v = vista;
    juce::Component::SafePointer<Editor> yo (this);
    auto deMar = [this] (juce::Rectangle<float> r) { return r.toNearestInt() + marea.getPosition(); };
    auto junto = [] (std::initializer_list<juce::Component*> cs) { juce::Rectangle<int> r; for (auto* c : cs) if (c->isVisible()) r = r.isEmpty() ? c->getBounds() : r.getUnion (c->getBounds()); return r.expanded (4); };
    std::vector<grav::Guia::Paso> pasos;
    std::vector<juce::Rectangle<int>> donde;
    auto sumar = [&] (juce::Rectangle<int> r, const char* t, const char* ten, const char* x, const char* xen) { pasos.push_back ({ v.T (t, ten), v.T (x, xen) }); donde.push_back (r); };
    const auto luna = juce::Rectangle<float> (marea.radioLuna() * 2.6f, marea.radioLuna() * 2.4f + 60.0f * marea.v()).withCentre (marea.luna().translated (0.0f, 34.0f * marea.v()));
    if (! marea.hondo())
    {
        sumar (junto ({ &rDice, &cObjetivo, &bBiblio, &bTono }), "Elegí a qué tiene que sonar", "Pick what it has to sound like",
               "Un estilo de la lista, o una referencia tuya: en «Tus referencias» cargás los temas que te gustan y los encontrás por género, BPM o tono. La que elijas se pasa sola al tono de tu tema.",
               "A style from the list, or a reference of yours: in «Your references» you load the tracks you like and find them by genre, BPM or key. The one you pick is moved to your track's key by itself.");
        sumar (vista.app && conTira() ? zonaTira : deMar (marea.frase()), "Dale play", "Press play",
               "SKZ GRAVITY escucha lo que suena. Arriba a la izquierda te dice, con todas las letras, lo que más le falta o le sobra a tu tema.",
               "SKZ GRAVITY listens to what is playing. At the top left it tells you, in plain words, what your track is missing the most or has too much of.");
        sumar (deMar (marea.agua()), "El mar es tu tema", "The sea is your track",
               "La línea dorada es el estilo. Si el agua queda abajo, azul: te falta. Si la pasa, roja: te sobra. De izquierda a derecha, del sub a los platos.",
               "The gold line is the style. Water below it, blue: missing. Water above it, red: too much. From left to right, from sub to cymbals.");
        sumar (junto ({ &bAprender, &bAprDrop }), "Aprender", "Learn",
               "Poné a sonar la parte más fuerte y tocá acá: escucha 20 segundos y calcula cómo acercar tu tema al estilo.",
               "Play the loudest part and click here: it listens for 20 seconds and works out how to bring your track closer to the style.");
        sumar (deMar (luna), "La luna es SHAPE", "The moon is SHAPE",
               "Es cuánto se acerca. Arrastrala para arriba o para abajo: más llena, más cerca del estilo. 40 % es un buen lugar para empezar (doble clic).",
               "It is how close it gets. Drag it up or down: the fuller, the closer to the style. 40 % is a good place to start (double click).");
        sumar (deMar (marea.zona (0).getUnion (marea.zona (6))), "Las siete zonas", "The seven zones",
               "Cada número es cuánto te falta o te sobra. Arrastrá una zona para arriba o para abajo y la retocás vos. Con clic derecho: la nota del bombo y del bajo, seteos de graves y una referencia propia.",
               "Each number is how much is missing or too much. Drag a zone up or down to tweak it yourself. Right click: the kick and bass notes, low-end presets and its own reference.");
        sumar (junto ({ &bSin }), "Compará", "Compare",
               "Con y sin SHAPE suenan al mismo volumen, así no gana el más fuerte.",
               "With and without SHAPE play at the same loudness, so the louder one does not win.");
        sumar (junto ({ &bModo, &bFix, &bAyuda, &bIdioma }), "Y si querés más", "And if you want more",
               "Avanzado se hunde en el agua: las bolas con su imán, la cortina, A y B y todo lo demás. Si algo anda mal, FIX. Con ? volvés a ver esta ayuda.",
               "Advanced dives into the water: the balls with their magnet, the curtain, A and B and everything else. If something is wrong, FIX. ? shows this help again.");
    }
    else
    {
        sumar (deMar (marea.tubos()), "Las bolas y el imán", "The balls and the magnet",
               "Cada bola es una zona y la línea dorada, el estilo. Arrastrá una bola y esa zona sube o baja. Con REF prendido, el imán la lleva sola a la línea.",
               "Each ball is a zone and the gold line is the style. Drag a ball and that zone goes up or down. With REF on, the magnet takes it to the line by itself.");
        sumar (deMar (marea.agua()), "El mar y la cortina", "The sea and the curtain",
               "El hilo punteado es cómo entraba antes de SHAPE. Los dos hilos dorados de los costados son la CORTINA: corrélos para adentro y SHAPE actúa solo en el medio.",
               "The dashed thread is how it came in before SHAPE. The two gold threads on the sides are the CURTAIN: move them inwards and SHAPE only acts between them.");
        sumar (deMar (marea.zonaDe (0).getUnion (marea.zonaDe (6))), "A qué mira cada zona", "What each zone looks at",
               "La del estilo, o una tuya (de tus referencias o un archivo nuevo): los platos de un tema, la voz de otro, los graves de un stem. Ahí mismo están las notas y los seteos de graves.",
               "The style's, or your own (from your references or a new file): the cymbals of one track, the voice of another, the lows of a stem. The notes and the low-end presets are right there.");
        sumar (junto ({ &rOir, &bCon, &bSin, &bDelta, &rAjuste, &bA, &bB }), "Compará", "Compare",
               "Con, sin, o solo lo que SHAPE agrega o saca. A y B guardan dos ajustes para saltar de uno a otro.",
               "With, without, or only what SHAPE adds or removes. A and B keep two settings to jump between.");
        sumar (junto ({ &dAlisado, &dMaximo }), "Qué tan fino y cuánto", "How fine and how much",
               "Alisado dice qué tan fino corrige; Máximo, lo más que puede mover. De fábrica andan bien para casi todo.",
               "Smoothing sets how fine it corrects; Maximum, the most it can move. The factory values work for almost everything.");
        sumar (junto ({ &bMas }), "Más", "More",
               "Los armónicos, la velocidad de la medida, centro y costados, una corrección para el drop y otra para el break (o Normal, una sola), tus estilos, la curva de cerca con los medidores y el modo bajo rendimiento.",
               "Harmonics, measuring speed, mid and sides, one correction for the drop and another for the break (or Normal, just one), your styles, the close-up curve with the meters and low performance mode.");
    }
    abrirMas (false);
    abrirCerca (false);
    abrirBiblio (false);
    guia = std::make_unique<grav::Guia> (std::move (pasos), [donde = std::move (donde)] (int i) { return donde[(size_t) juce::jlimit (0, (int) donde.size() - 1, i)]; }, vista.en, [yo]
    {
        if (yo == nullptr) return;
        yo->guia.reset();
        yo->proc.ajustes.setProperty ("guiaMarea", true, nullptr);
        yo->guardar();
    });
    guia->u = marea.u();
    guia->setLookAndFeel (&aspecto);
    addAndMakeVisible (*guia);
    guia->setBounds (getLocalBounds());
    guia->irA (paso);
    guia->grabKeyboardFocus();
}

// ───────────── pruebas automáticas (sin tocar nada guardado) ─────────────
void Editor::pruebas()
{
    if (capturaHecha) return;
    static const juce::String ruta = env ("SKZ_CAPTURA");
    if (ruta.isEmpty()) return;
    static const double espera = env ("SKZ_ESPERA").isNotEmpty() ? env ("SKZ_ESPERA").getDoubleValue() : 8.0;
    if (juce::Time::getMillisecondCounterHiRes() - inicio < espera * 1000.0) return;
    if (proc.propioEstado == 1) return;   // si está midiendo un objetivo propio, espera a que termine
    // antes de la foto: la referencia propia de esas zonas, de a una. «6=hats.wav*0+1+2=obj:hard*4=voz.wav|forma*5=sacar»
    if (static const juce::String rz = env ("SKZ_REF_ZONA"); rz.isNotEmpty())
    {
        static const auto pedidos = juce::StringArray::fromTokens (rz, "*", "");
        if (proc.propioEstado != 0) return;   // ya midió y la ventana todavía no la puso
        if (refPrueba < pedidos.size())
        {
            auto que = pedidos[refPrueba++].trim();
            unsigned zs = 0;
            for (const auto& cual : juce::StringArray::fromTokens (que.upToFirstOccurrenceOf ("=", false, false), "+", "")) zs |= 1u << juce::jlimit (0, grav::NZ - 1, cual.getIntValue());
            que = que.fromFirstOccurrenceOf ("=", false, false);
            const int nivel = que.endsWith ("|forma") ? 0 : (que.endsWith ("|nivel") ? 1 : -1);
            que = que.upToFirstOccurrenceOf ("|", false, false);
            if (que == "sacar") { proc.sacarRefZona (zs); leerObjetivo(); }
            else if (que.startsWith ("obj:"))
            {
                if (const int k = proc.objetivos.buscar (que.substring (4)); k >= 0) { proc.ponerRefZona (zs, proc.objetivos.copia (k), nivel < 0 ? 1 : nivel); leerObjetivo(); }
            }
            else { nivelPedido = nivel; refDeArchivos (zs, { juce::File (que) }); }
            refHasta = juce::Time::getMillisecondCounterHiRes() + 1500.0;
            return;
        }
        if (juce::Time::getMillisecondCounterHiRes() < refHasta) return;
    }
    if (static const juce::String bc = env ("SKZ_BIBLIO_CARGAR"); bc.isNotEmpty())   // antes de la foto: carga esos temas en la biblioteca («a.wav|b.wav», con el género de SKZ_BIBLIO_GENERO)
    {
        if (biblioPrueba == 0)
        {
            biblioPrueba = 1;
            juce::Array<juce::File> temas;
            for (auto& s : juce::StringArray::fromTokens (bc, "|", "")) temas.add (juce::File (s));
            proc.medirBiblioteca (temas, env ("SKZ_BIBLIO_GENERO"));
            return;
        }
        if (proc.propioEstado != 0) return;
    }
    static const bool fotoYa = env ("SKZ_FOTO_YA") == "1";   // la foto sale a su hora aunque esté aprendiendo (para verlo aprender)
    if (! fotoYa)
    {
        for (const auto& p : pasosPrueba) if (p.estado == 0 || (p.estado == 1 && p.dura > 0.0)) return;   // falta algún «aprender»
        if (proc.aprendiendo() >= 0) return;
    }
    if (static const juce::String st = env ("SKZ_SETEO"); st.isNotEmpty())   // antes de la foto, un seteo de graves: 1, 2, 3, «ab» (comparar) o «ba» (y quedarse en B)
    {
        if (seteoPrueba == 0)
        {
            seteoPrueba = 1;
            elegirZona (1, st == "ab" || st == "ba" ? 304 : 300 + juce::jlimit (1, 3, st.getIntValue()));
            if (st == "ba") { proc.ranuraActiva = 1; proc.cambioShape(); refrescarShape(); }
            seteoHasta = juce::Time::getMillisecondCounterHiRes() + 2500.0;
            return;
        }
        if (juce::Time::getMillisecondCounterHiRes() < seteoHasta) return;
    }
    if (static const juce::String g = env ("SKZ_GESTOS"); g.isNotEmpty())   // antes de la foto, los gestos del mouse y los botones (2 = al final, olvidar)
    {
        if (gestosPrueba == 0) { gestosPrueba = 1; gestosDicen = gestos (g == "2"); gestosHasta = juce::Time::getMillisecondCounterHiRes() + 2500.0; return; }
        if (juce::Time::getMillisecondCounterHiRes() < gestosHasta) return;
    }
    if (static const juce::String fixDe = env ("SKZ_FIX_PRUEBA"); fixDe.isNotEmpty())   // antes de la foto, anota un FIX (y lo manda si hay buzón de prueba)
    {
        if (fixPrueba == 0) { fixPrueba = 1; anotarFix (fixDe, 1, "prueba", createComponentSnapshot (getLocalBounds(), true, 1.0f), env ("SKZ_FIX_MANDAR") != "0"); return; }
        if (fixPrueba == 1) return;
    }
    if (static const juce::String wav = env ("SKZ_GUARDAR_WAV"); wav.isNotEmpty())   // antes de la foto, guarda el tema con SHAPE
    {
        if (wavPrueba == 0) { wavPrueba = 1; proc.guardarWav (juce::File (wav)); return; }
        if (proc.wavEstado == 1) return;
    }
    if (static const juce::String mz = env ("SKZ_MENU_ZONA"); mz.isNotEmpty() && ! menuPrueba)   // antes de la foto: el menú de esas zonas, cada uno con su foto
    {
        // Todo en el mismo momento: si la app no está adelante, JUCE cierra el menú enseguida. La foto sale del menú mismo (no de la pantalla).
        menuPrueba = true;
        for (const auto& cual : juce::StringArray::fromTokens (mz, ",", ""))
        {
            menuZona (cual.getIntValue());
            auto& escritorio = juce::Desktop::getInstance();
            for (int i = 0; i < escritorio.getNumComponents(); ++i)
                if (auto* c = escritorio.getComponent (i); c != nullptr && c != getTopLevelComponent() && c->isVisible() && c->getWidth() > 0)
                {
                    juce::File f (ruta.upToLastOccurrenceOf (".", false, false) + "-menu" + cual.trim() + ".png");
                    f.deleteFile();
                    juce::FileOutputStream salida (f);
                    if (salida.openedOk()) juce::PNGImageFormat().writeImageToStream (c->createComponentSnapshot (c->getLocalBounds(), true, 1.0f), salida);
                }
            juce::PopupMenu::dismissAllActiveMenus();
        }
    }
    // antes de la foto, la biblioteca: «abrir» (o «zona=3»), «orden=2» (la columna; dos veces, al revés), «buscar=texto», «genero=Techno»,
    // «fila=1» (la elige), «usar» (la usa, como el doble clic) y «menu» (la foto del menú de sus datos)
    if (static const juce::String bb = env ("SKZ_BIBLIO"); bb.isNotEmpty() && biblioPrueba < 2)
    {
        biblioPrueba = 2;
        juce::String texto, genero;
        bool filtra = false;
        for (const auto& paso : juce::StringArray::fromTokens (bb, ",", ""))
        {
            const auto que = paso.upToFirstOccurrenceOf ("=", false, false).trim(), con = paso.fromFirstOccurrenceOf ("=", false, false).trim();
            if (que == "abrir") abrirBiblio (true);
            else if (que == "zona") abrirBiblio (true, juce::jlimit (0, grav::NZ - 1, con.getIntValue()));
            else if (que == "orden") cajaBiblio.ordenarPor (con.getIntValue());
            else if (que == "buscar") { texto = con; filtra = true; }
            else if (que == "genero") { genero = con; filtra = true; }
            else if (que == "fila") { if (filtra) { cajaBiblio.filtrar (texto, genero); filtra = false; } cajaBiblio.elegirFila (con.getIntValue()); }
            else if (que == "usar") cajaBiblio.usarElegida();
            else if (que == "pedir") { cajaBiblio.cargar ({ juce::File (con) }); biblioCartel = true; }   // el cartel que pregunta el género
            else if (que == "menu") biblioMenu = true;
        }
        if (filtra) cajaBiblio.filtrar (texto, genero);
        biblioHasta = juce::Time::getMillisecondCounterHiRes() + (env ("SKZ_BIBLIO_ESPERA").isNotEmpty() ? env ("SKZ_BIBLIO_ESPERA").getDoubleValue() * 1000.0 : 900.0);
        return;
    }
    if (juce::Time::getMillisecondCounterHiRes() < biblioHasta) return;
    if (biblioCartel)   // la foto del cartel abierto, y se cancela
    {
        biblioCartel = false;
        if (auto* c = juce::Component::getCurrentlyModalComponent())
        {
            juce::File f (ruta.upToLastOccurrenceOf (".", false, false) + "-cartel.png");
            f.deleteFile();
            juce::FileOutputStream salida (f);
            if (salida.openedOk()) juce::PNGImageFormat().writeImageToStream (c->createComponentSnapshot (c->getLocalBounds(), true, 1.0f), salida);
            c->exitModalState (0);
        }
    }
    if (biblioMenu)   // la foto del menú de los datos de la fila elegida
    {
        biblioMenu = false;
        cajaBiblio.menuPrueba();
        auto& escritorio = juce::Desktop::getInstance();
        for (int i = 0; i < escritorio.getNumComponents(); ++i)
            if (auto* c = escritorio.getComponent (i); c != nullptr && c != getTopLevelComponent() && c->isVisible() && c->getWidth() > 0)
            {
                juce::File f (ruta.upToLastOccurrenceOf (".", false, false) + "-menubiblio.png");
                f.deleteFile();
                juce::FileOutputStream salida (f);
                if (salida.openedOk()) juce::PNGImageFormat().writeImageToStream (c->createComponentSnapshot (c->getLocalBounds(), true, 1.0f), salida);
            }
        juce::PopupMenu::dismissAllActiveMenus();
    }
    if (env ("SKZ_MENU_TONO") == "1" && ! tonoPrueba)   // la foto del menú del tono (como la de los menús de las zonas)
    {
        tonoPrueba = true;
        menuTono();
        auto& escritorio = juce::Desktop::getInstance();
        for (int i = 0; i < escritorio.getNumComponents(); ++i)
            if (auto* c = escritorio.getComponent (i); c != nullptr && c != getTopLevelComponent() && c->isVisible() && c->getWidth() > 0)
            {
                juce::File f (ruta.upToLastOccurrenceOf (".", false, false) + "-menutono.png");
                f.deleteFile();
                juce::FileOutputStream salida (f);
                if (salida.openedOk()) juce::PNGImageFormat().writeImageToStream (c->createComponentSnapshot (c->getLocalBounds(), true, 1.0f), salida);
            }
        juce::PopupMenu::dismissAllActiveMenus();
    }
    if (static const juce::String ver = env ("SKZ_CARTEL"); ver.isNotEmpty() && cartelPrueba < 2)   // pruebas: la foto del cartel de FIX («fix») o de un aviso («aviso»)
    {
        if (++cartelPrueba == 1 && ver == "fix") botonFix();
        else if (cartelPrueba == 1) juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::InfoIcon, "FIX 0001", vista.T ("Quedó guardado con su foto en Documentos › SKZ GRAVITY › fix.", "Saved with its picture in Documents › SKZ GRAVITY › fix."),
                                                 vista.T ("Abrir la carpeta", "Open the folder"), vista.T ("Listo", "Done"), this, juce::ModalCallbackFunction::create ([] (int) {}));
        if (cartelPrueba == 1) return;   // JUCE arma los avisos en la vuelta siguiente
        if (auto* c = juce::Component::getCurrentlyModalComponent())
        {
            juce::File f (ruta.upToLastOccurrenceOf (".", false, false) + "-cartel.png");
            f.deleteFile();
            juce::FileOutputStream salida (f);
            if (salida.openedOk()) juce::PNGImageFormat().writeImageToStream (c->createComponentSnapshot (c->getLocalBounds(), true, 1.0f), salida);
            c->exitModalState (0);
        }
    }
    capturaHecha = true;
    const auto foto = createComponentSnapshot (getLocalBounds(), true, 1.0f);
    juce::File archivo (ruta);
    archivo.deleteFile();
    {
        juce::FileOutputStream salida (archivo);
        if (salida.openedOk()) juce::PNGImageFormat().writeImageToStream (foto, salida);
    }
    const auto volcar = env ("SKZ_VOLCAR");
    if (volcar.isNotEmpty())
    {
        const auto& v = vista;
        auto* o = new juce::DynamicObject();
        auto lista = [] (const grav::Curva& c) { juce::Array<juce::var> a; for (float x : c) a.add (std::round (x * 100.0) / 100.0); return a; };
        o->setProperty ("version", SKZ_VERSION);
        o->setProperty ("objetivo", v.obj.id);
        o->setProperty ("velocidad", proc.analizador.velocidad.load());
        o->setProperty ("hay", v.hay);
        o->setProperty ("calent", v.foto.calent);
        o->setProperty ("cuadros", (juce::int64) v.foto.cuadros);
        o->setProperty ("perdidas", v.foto.perdidas);
        o->setProperty ("cpuHilo", proc.analizador.cpuHilo.load());
        o->setProperty ("lufsCorto", v.foto.lufsCorto);
        o->setProperty ("lufsInt", v.foto.lufsInt);
        o->setProperty ("picoL", v.foto.hold[0]);
        o->setProperty ("picoR", v.foto.hold[1]);
        o->setProperty ("pasoMax", v.foto.pasoMax);
        o->setProperty ("tiempo", v.tiempo);
        o->setProperty ("frase", v.frase);
        juce::Array<juce::var> zs;
        for (int i = 0; i < grav::NZ; ++i)
        {
            auto* z = new juce::DynamicObject();
            z->setProperty ("zona", juce::String (grav::zonas()[(size_t) i].es));
            z->setProperty ("dif", std::round (v.z[(size_t) i].dif * 100.0) / 100.0);
            z->setProperty ("sd", std::round (v.z[(size_t) i].sd * 100.0) / 100.0);
            z->setProperty ("adentro", v.z[(size_t) i].adentro);
            zs.add (juce::var (z));
        }
        o->setProperty ("zonas", zs);
        o->setProperty ("t", lista (v.foto.t));
        o->setProperty ("m", lista (v.foto.m));
        o->setProperty ("s", lista (v.foto.s));
        o->setProperty ("mezcla", lista (v.mezcla));
        o->setProperty ("objetivoT", lista (v.obj.t));
        {   // la referencia propia de cada zona
            juce::Array<juce::var> rs, oz, bz;
            for (int i = 0; i < grav::NZ; ++i)
            {
                oz.add (std::round (v.obj.z[(size_t) i] * 100.0) / 100.0);
                bz.add (std::round (proc.objetivoBase.z[(size_t) i] * 100.0) / 100.0);
                const auto& r = proc.refZona[(size_t) i];
                if (! r.hay) continue;
                auto* q = new juce::DynamicObject();
                q->setProperty ("zona", i);
                q->setProperty ("nombre", r.o.nombre);
                q->setProperty ("nivel", r.nivel);
                q->setProperty ("grupo", r.grupo);
                q->setProperty ("stem", grav::pareceStem (r.o, proc.objetivoBase));
                rs.add (juce::var (q));
            }
            o->setProperty ("objetivoBaseT", lista (proc.objetivoBase.t));
            o->setProperty ("objetivoZ", oz);
            o->setProperty ("objetivoBaseZ", bz);
            o->setProperty ("refZona", rs);
        }
        o->setProperty ("objetivos", proc.objetivos.cantidad());
        {   // el tono y la biblioteca
            auto* t = new juce::DynamicObject();
            const auto mio = proc.tonoTema();
            t->setProperty ("tema", mio.nota);
            t->setProperty ("origen", mio.origen);
            t->setProperty ("puesto", proc.tonoPuesto);
            t->setProperty ("convertir", proc.convertirTono);
            t->setProperty ("estilo", proc.objetivoBase.tono);
            t->setProperty ("estiloFino", proc.objetivoBase.hayFina);
            t->setProperty ("corrido", proc.corridoBase);
            juce::String cr;
            for (int k : proc.corridoRef) cr << k << " ";
            t->setProperty ("corridoZonas", cr.trim());
            t->setProperty ("dice", bTono.getButtonText());
            t->setProperty ("seVe", bTono.isVisible());
            t->setProperty ("donde", bTono.getBounds().toString());
            t->setProperty ("alfa", bTono.getAlpha());
            t->setProperty ("biblioDonde", bBiblio.getBounds().toString());
            t->setProperty ("largo", textoTono (false));
            t->setProperty ("corto", textoTono (true));
            o->setProperty ("tono", juce::var (t));
            auto b = cajaBiblio.estado();
            if (auto* bo = b.getDynamicObject())
            {
                bo->setProperty ("abierta", cajaBiblio.isVisible());
                bo->setProperty ("enDisco", (int) grav::Objetivos::biblioteca().size());
                bo->setProperty ("estiloNombre", proc.objetivoBase.nombre);
                bo->setProperty ("estiloGenero", proc.objetivoBase.genero);
                bo->setProperty ("estiloBpm", proc.objetivoBase.bpm);
            }
            o->setProperty ("biblioteca", b);
        }
        {   // SHAPE
            auto* s = new juce::DynamicObject();
            const auto& sh = v.sh;
            auto zonasDe = [] (const auto& z) { juce::Array<juce::var> a; for (float x : z) a.add (std::round (x * 100.0) / 100.0); return a; };
            s->setProperty ("hay", sh.hay);
            s->setProperty ("activo", sh.activo);
            s->setProperty ("cantidad", sh.cantidad);
            s->setProperty ("autoGain", sh.autoGain);
            s->setProperty ("autoGainDb", sh.autoGainDb);
            s->setProperty ("escucha", sh.escucha);
            s->setProperty ("ranura", sh.ranura);
            s->setProperty ("partes", sh.partes);
            s->setProperty ("parte", sh.parte);
            s->setProperty ("pesoBreak", sh.pesoBreak);
            s->setProperty ("armonicos", sh.armonicos);
            s->setProperty ("cortinaDe", sh.cortina[0]);
            s->setProperty ("cortinaA", sh.cortina[1]);
            s->setProperty ("mueve", zonasDe (sh.mueve));
            s->setProperty ("armSube", zonasDe (sh.armSube));
            s->setProperty ("zonaDb", zonasDe (sh.zonaDb));
            {
                juce::String refs;
                for (bool b : sh.zonaRef) refs << (b ? "1" : "0");
                s->setProperty ("zonaRef", refs);
            }
            s->setProperty ("boost", zonasDe (sh.boost));
            s->setProperty ("automatico", zonasDe (sh.automatico));
            s->setProperty ("notas", sh.nota[0] + "|" + sh.nota[1] + "|" + sh.nota[2]);
            s->setProperty ("seteo", sh.seteo);
            s->setProperty ("seteoA", proc.ranura[0].seteo);
            s->setProperty ("seteoB", proc.ranura[1].seteo);
            {
                float dif = 0.0f;
                s->setProperty ("quienSub", grav::quienLlevaElSub (proc.aprendido[(size_t) sh.parte].a, proc.objetivo, proc.cfg().notaBombo, proc.cfg().notaBajo, &dif));
                s->setProperty ("difSub", dif);
            }
            s->setProperty ("difEntra", zonasDe (v.difEntra));
            s->setProperty ("hayEntra", v.hayEntra);
            s->setProperty ("segundosAprendidos", proc.aprendido[(size_t) sh.parte].a.segundos);
            s->setProperty ("errorAjuste", resShape[(size_t) sh.parte].errorAjuste);
            s->setProperty ("lufsCortoEntra", v.foto.lufsCortoE);
            s->setProperty ("picoEntraL", v.foto.hold[0]);
            s->setProperty ("picoEntraR", v.foto.hold[1]);
            s->setProperty ("picoSaleL", v.foto.hold[2]);
            s->setProperty ("picoSaleR", v.foto.hold[3]);
            s->setProperty ("maxEntra", v.foto.pasoMaxE);
            s->setProperty ("maxSale", v.foto.pasoMax);
            s->setProperty ("fraseChica", v.fraseChica);
            s->setProperty ("wav", proc.wavEstado.load());
            s->setProperty ("fix", fixPruebaDice);
            s->setProperty ("gestos", gestosDicen);
            o->setProperty ("shape", juce::var (s));
        }
        auto* ms = new juce::DynamicObject();
        ms->setProperty ("onda", pOnda.reloj.ms); ms->setProperty ("curva", pCurva.reloj.ms); ms->setProperty ("medidores", pMed.reloj.ms);
        ms->setProperty ("marea", marea.reloj.ms); ms->setProperty ("mareaMar", marea.relojMar.ms); ms->setProperty ("mareaTextos", marea.relojTextos.ms); ms->setProperty ("mareaCuadro", marea.relojCuadro.ms); ms->setProperty ("veces", marea.reloj.veces);
        // la placa: cuál es, cuánto tarda por cuadro, a qué calidad se acomodó y cuántos hizo
        ms->setProperty ("textosVeces", marea.relojTextos.veces); ms->setProperty ("cuadroVeces", marea.relojCuadro.veces);
        ms->setProperty ("placa", marea.mar().placa()); ms->setProperty ("placaEstado", (int) marea.mar().estado());
        ms->setProperty ("placaMs", marea.mar().ms()); ms->setProperty ("nitidez", marea.mar().nitidez()); ms->setProperty ("placaCuadros", marea.mar().cuadros()); ms->setProperty ("liviano", marea.liviano());
        ms->setProperty ("segundos", (juce::Time::getMillisecondCounterHiRes() - inicio) / 1000.0);
        ms->setProperty ("letrasPropias", letrasPropias());
        o->setProperty ("textoFrase", marea.textoFrase());
        o->setProperty ("msPintar", juce::var (ms));
        juce::File (volcar).replaceWithText (juce::JSON::toString (juce::var (o)));
    }
    if (vista.app) juce::JUCEApplicationBase::quit();
}

// Pruebas: los gestos del mouse y los botones, con eventos armados a mano (no pasan por Windows: comprueban lo que hace cada
// panel cuando le llega el gesto). Devuelve cada paso con lo que se esperaba y lo que dio.
juce::var Editor::gestos (bool olvidarAlFinal)
{
    juce::Array<juce::var> pasos;
    int mal = 0;
    auto anotar = [&] (const char* que, double espera, double dio, double tolerancia = 0.006)
    {
        auto* o = new juce::DynamicObject();
        const bool bien = std::abs (espera - dio) <= tolerancia;
        if (! bien) ++mal;
        o->setProperty ("que", U (que)); o->setProperty ("espera", espera); o->setProperty ("dio", dio); o->setProperty ("bien", bien);
        pasos.add (juce::var (o));
    };
    const auto fuente = juce::Desktop::getInstance().getMainMouseSource();
    auto ev = [&fuente] (juce::Component& c, juce::Point<float> p, juce::Point<float> abajo, bool mayus = false, int clics = 1)
    {
        const auto ahora = juce::Time::getCurrentTime();
        const int teclas = juce::ModifierKeys::leftButtonModifier | (mayus ? juce::ModifierKeys::shiftModifier : 0);
        return juce::MouseEvent (fuente, p, juce::ModifierKeys (teclas), juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                                 juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                                 &c, &c, ahora, abajo, ahora, clics, p != abajo);
    };
    auto arrastrar = [&ev] (juce::Component& c, juce::Point<float> de, juce::Point<float> a, bool mayus = false)
    {
        c.mouseDown (ev (c, de, de, mayus));
        for (int i = 1; i <= 6; ++i) c.mouseDrag (ev (c, i == 6 ? a : de + (a - de) * ((float) i / 6.0f), de, mayus));
        c.mouseUp (ev (c, a, de, mayus));
    };
    auto rueda = [&ev] (juce::Component& c, juce::Point<float> p, float dy, bool mayus = false)
    {
        juce::MouseWheelDetails w;
        w.deltaX = 0.0f; w.deltaY = dy; w.isReversed = false; w.isSmooth = false; w.isInertial = false;
        c.mouseWheelMove (ev (c, p, p, mayus), w);
    };
    auto cfg = [this] () -> grav::ConfigShape& { return proc.cfg(); };

    // ── la luna: la perilla de SHAPE ──
    const bool hondoAntes = marea.hondo();
    const bool cercaAntes = cajaCerca.isVisible(), masAntes = cajaMas.isVisible();
    const int zonaAntes = vista.zonaElegida;
    abrirCerca (false);
    abrirMas (false);
    marea.hundir (false, true);
    cfg().cantidad = 0.4f;
    leerShape();
    const auto centro = marea.luna();
    arrastrar (marea, centro, centro.translated (0.0f, -69.0f));
    anotar ("luna: arrastrar 69 px hacia arriba desde 40 %", 0.70, cfg().cantidad);
    arrastrar (marea, centro, centro.translated (0.0f, 77.0f), true);
    anotar ("luna: con Mayús, 77 px hacia abajo (fino)", 0.60, cfg().cantidad);
    rueda (marea, centro, 1.0f);
    anotar ("luna: un paso de rueda hacia arriba", 0.65, cfg().cantidad);
    rueda (marea, centro, -1.0f, true);
    anotar ("luna: con Mayús, un paso de rueda hacia abajo", 0.64, cfg().cantidad);
    marea.mouseDoubleClick (ev (marea, centro, centro, false, 2));
    anotar ("luna: doble clic vuelve al 40 %", 0.40, cfg().cantidad);
    const auto afuera = centro.translated (marea.radioLuna() + 140.0f * marea.u(), 0.0f);
    arrastrar (marea, afuera, afuera.translated (0.0f, -80.0f));
    rueda (marea, afuera, 1.0f);
    anotar ("luna: arrastrar o girar la rueda fuera de la luna no la mueve", 0.40, cfg().cantidad);

    // ── las manijas de la cortina, en la curva de cerca ──
    cfg().cortina[0] = 15.0f; cfg().cortina[1] = 20500.0f;
    abrirCerca (true);
    const float ancho = (float) pCurva.getWidth(), ym = pCurva.getHeight() * 0.5f;
    auto xDe = [this, ancho] (double f) { return (float) (std::log (f / pCurva.zoom[0]) / std::log (pCurva.zoom[1] / pCurva.zoom[0]) * ancho); };
    leerShape();
    arrastrar (pCurva, { xDe (15.0), ym }, { xDe (110.0) + 3.0f, ym });
    anotar ("cortina: la manija de los graves, soltada a 3 px de 110 Hz, se pega a 110", 110.0, cfg().cortina[0], 0.01);
    leerShape();
    arrastrar (pCurva, { xDe (20500.0), ym }, { xDe (4000.0), ym });
    anotar ("cortina: la manija de los agudos hasta 4 kHz (lejos de un borde: no se pega)", 4000.0, cfg().cortina[1], 40.0);
    leerShape();
    arrastrar (pCurva, { xDe (cfg().cortina[1]), ym }, { xDe (100.0), ym });
    anotar ("cortina: la de los agudos no cruza a la otra (queda a un tercio de octava: 138,6 Hz)", 138.6, cfg().cortina[1], 0.1);
    leerShape();
    pCurva.mouseDoubleClick (ev (pCurva, { xDe (110.0), ym }, { xDe (110.0), ym }, false, 2));
    anotar ("cortina: doble clic en la manija de los graves la abre (15 Hz)", 15.0, cfg().cortina[0], 0.01);
    leerShape();
    pCurva.mouseDoubleClick (ev (pCurva, { xDe (cfg().cortina[1]), ym }, { xDe (cfg().cortina[1]), ym }, false, 2));
    anotar ("cortina: doble clic en la de los agudos la abre (20,5 kHz)", 20500.0, cfg().cortina[1], 0.01);
    abrirCerca (false);

    // ── las siete zonas ──
    auto centroDe = [&] (int i) { return marea.zona (i).getCentre(); };
    auto clicZona = [&] (int i, bool mayus)
    {
        leerShape();
        marea.mouseDown (ev (marea, centroDe (i), centroDe (i), mayus));
        marea.mouseUp (ev (marea, centroDe (i), centroDe (i), mayus));
    };
    clicZona (4, true);
    anotar ("zonas: Mayús + clic en VOZ deja la cortina en VOZ (desde 600)", 600.0, cfg().cortina[0], 0.01);
    anotar ("zonas: … (hasta 2.500)", 2500.0, cfg().cortina[1], 0.01);
    clicZona (5, true);
    anotar ("zonas: Mayús + clic en PRESENCIA la suma (hasta 6.000)", 6000.0, cfg().cortina[1], 0.01);
    anotar ("zonas: … (sigue desde 600)", 600.0, cfg().cortina[0], 0.01);
    asomar();
    anotar ("SENCILLO: con la cortina puesta se ve «solo de … a …»", 1.0, bCortina.isVisible() ? 1.0 : 0.0);
    if (bCortina.onClick) bCortina.onClick();
    anotar ("cortina: un clic en «solo de … a … ×» la saca", 20500.0 - 15.0, cfg().cortina[1] - cfg().cortina[0], 0.01);
    anotar ("… y deja de verse", 0.0, bCortina.isVisible() ? 1.0 : 0.0);
    clicZona (6, true);
    anotar ("zonas: Mayús + clic en PLATOS (desde 6.000 hasta el borde)", 6000.0 + 20500.0, cfg().cortina[0] + cfg().cortina[1], 0.01);
    clicZona (6, true);
    anotar ("zonas: Mayús + clic otra vez en la misma la saca", 20500.0 - 15.0, cfg().cortina[1] - cfg().cortina[0], 0.01);
    elegirZona (2, 6);
    anotar ("menú de la zona › verla de cerca: abre la curva con el zoom en BAJO", 1.0 + 2.0, (cajaCerca.isVisible() ? 1.0 : 0.0) + vista.zonaElegida);
    if (bCerrarCerca.onClick) bCerrarCerca.onClick();
    anotar ("… y la × la cierra", -1.0, (cajaCerca.isVisible() ? 1.0 : 0.0) + vista.zonaElegida);
    if (bSin.onClick) bSin.onClick();
    anotar ("SENCILLO: «Sin SHAPE» lo saca", 1.0, proc.motor.escucha.load());
    if (bSin.onClick) bSin.onClick();
    anotar ("SENCILLO: otro clic lo vuelve a poner", 0.0, proc.motor.escucha.load());

    // ── el BOOST por zona: arrastrar la zona, REF y las notas ──
    {
        const auto guardado = cfg();
        cfg().zonaDb.fill (0.0f);
        cfg().zonaRef.fill (false);
        for (const bool hondo : { false, true })   // en las dos vistas: las zonas de SENCILLO y las bolas de AVANZADO
        {
            marea.hundir (hondo, true);
            cfg().zonaDb.fill (0.0f);
            leerShape();
            const float px = marea.pixelesPorDb();
            arrastrar (marea, centroDe (2), centroDe (2).translated (0.0f, -3.0f * px));
            anotar (hondo ? "bolas: subir la de BAJO lo que miden 3 dB" : "zonas: arrastrar BAJO hacia arriba lo que miden 3 dB", 3.0, cfg().zonaDb[2], 0.11);
            leerShape();
            arrastrar (marea, centroDe (2), centroDe (2).translated (0.0f, 4.0f * px), true);
            anotar ("… con Mayús, 4 dB hacia abajo bajan 1 (fino)", 2.0, cfg().zonaDb[2], 0.11);
            leerShape();
            arrastrar (marea, centroDe (2), centroDe (2).translated (0.0f, -40.0f * px));
            anotar ("… no pasa de +12 dB", 12.0, cfg().zonaDb[2], 0.001);
            leerShape();
            const auto p2 = centroDe (2);
            marea.mouseDown (ev (marea, p2, p2));
            marea.mouseUp (ev (marea, p2, p2));
            marea.mouseDown (ev (marea, p2, p2, false, 2));
            marea.mouseDoubleClick (ev (marea, p2, p2, false, 2));
            marea.mouseUp (ev (marea, p2, p2, false, 2));
            anotar ("… doble clic lo vuelve a 0", 0.0, cfg().zonaDb[2], 0.001);
            leerShape();
            arrastrar (marea, centroDe (3), centroDe (3).translated (0.0f, 2.0f));
            anotar ("… moverse 2 px no es arrastrar", 0.0, cfg().zonaDb[3], 0.001);
        }
        // ── AVANZADO: los dos hilos de la cortina, en el mar ──
        {
            const float W = (float) marea.getWidth();
            auto mangoA = [&] (int c, float x) { leerShape(); const auto p = marea.mango (c).getCentre(); arrastrar (marea, p, { x, p.y }); };
            mangoA (0, 2.0f * W / 7.0f + 3.0f);
            anotar ("cortina en el mar: el hilo de los graves, soltado a 3 px del borde de BAJO, se pega (110)", 110.0, cfg().cortina[0], 0.01);
            mangoA (1, marea.xDe (4000.0) * W);
            anotar ("cortina en el mar: el de los agudos hasta 4 kHz", 4000.0, cfg().cortina[1], 40.0);
            mangoA (1, 0.1f * W);
            anotar ("cortina en el mar: no cruza al otro (un tercio de octava)", 138.6, cfg().cortina[1], 0.1);
            for (int c = 1; c >= 0; --c)
            {
                leerShape();
                const auto p = c == 1 ? marea.mango (1).getCentre() : marea.mango (0).getCentre().translated (-6.0f, 0.0f);
                marea.mouseDoubleClick (ev (marea, p, p, false, 2));
            }
            anotar ("cortina en el mar: doble clic en cada hilo la abre del todo", 20500.0 - 15.0, cfg().cortina[1] - cfg().cortina[0], 0.01);
        }
        const float pxDb = marea.pixelesPorDb();
        leerShape();
        if (vista.sh.hay)   // el REF necesita haber aprendido
        {
            auto clicEn = [&] (juce::Rectangle<float> r)
            {
                leerShape();
                marea.mouseDown (ev (marea, r.getCentre(), r.getCentre()));
                marea.mouseUp (ev (marea, r.getCentre(), r.getCentre()));
            };
            cfg().zonaDb[6] = 2.0f;
            clicEn (marea.zonaRef (6));
            anotar ("REF: clic en el REF de PLATOS lo prende y saca lo que había a mano", 1.0, (cfg().zonaRef[6] ? 1.0 : 0.0) + cfg().zonaDb[6]);
            const float puso = proc.resultados()[(size_t) parteDeResultados()].automatico[6];
            clicEn (marea.zonaRef (6));
            anotar ("REF: otro clic lo apaga y deja a mano lo que había puesto solo (no pega un salto)", std::round (puso * 10.0) / 10.0, cfg().zonaDb[6] + (cfg().zonaRef[6] ? 100.0 : 0.0), 0.051);
            elegirZona (4, 4);
            int prendidos = 0;
            for (bool b : cfg().zonaRef) prendidos += b ? 1 : 0;
            anotar ("menú de la zona › REF en las siete", 7.0, prendidos);
            if (bBorrar.onClick) bBorrar.onClick();
            prendidos = 0;
            for (bool b : cfg().zonaRef) prendidos += b ? 1 : 0;
            anotar ("botón «Borrar retoques»: saca todos los retoques y los REF", 0.0, prendidos + (cfg().hayBoost() ? 100.0 : 0.0));
        }
        elegirZona (1, 105);
        anotar ("menú del BOMBO › el bombo está en FA", 5.0, cfg().notaBombo);
        elegirZona (2, 207);
        elegirZona (0, 12);
        leerShape();
        anotar ("menú del BAJO › el bajo está en SOL; menú del SUB › sigue a los dos", 27.0, cfg().notaBajo + 10.0 * cfg().subDe);
        anotar ("la nota del SUB dice las dos", 1.0, vista.sh.nota[0] == nombreNota (5) + "+" + nombreNota (7) ? 1.0 : 0.0);
        elegirZona (1, 112);
        elegirZona (2, 212);
        elegirZona (0, 10);
        anotar ("menú › sin afinar de nuevo", -2.0, cfg().notaBombo + cfg().notaBajo);
        elegirZona (3, 3);
        anotar ("menú › boost inteligente: se apaga", 0.0, cfg().zonaFina ? 1.0 : 0.0);
        elegirZona (3, 3);
        anotar ("menú › … y se prende", 1.0, cfg().zonaFina ? 1.0 : 0.0);
        // ── los seteos de graves (menú de SUB, BOMBO o BAJO) ──
        {
            const int activa = proc.ranuraActiva;
            const auto otra = proc.ranura[1 - activa];
            auto releer = [&] { resShape = proc.resultados(); leerShape(); };   // lo que calculó el plan, sin esperar al reloj
            auto pedido = [&] (int i) { return vista.sh.pedido (i); };
            elegirZona (1, 105);   // bombo en FA
            elegirZona (2, 207);   // bajo en SOL
            elegirZona (1, 301);
            releer();
            anotar ("seteo BOMBO ADELANTE: el SUB va con el bombo, el bombo sube y el bajo se corre", 1.0,
                    cfg().seteo == 1 && cfg().subDe == 0 && pedido (1) >= 0.0f && pedido (0) >= 0.0f && pedido (2) <= 0.01f && pedido (1) > pedido (2) + 0.5f ? 1.0 : 0.0);
            anotar ("… y las columnas dicen SETEO (no hay nada a mano)", 0.0, std::abs (cfg().zonaDb[0]) + std::abs (cfg().zonaDb[1]) + std::abs (cfg().zonaDb[2]) + (vista.sh.porSeteo (1) ? 0.0 : 100.0), 0.001);
            elegirZona (2, 302);
            releer();
            anotar ("seteo BAJO ADELANTE: el SUB va con el bajo, el bajo sube y el bombo se corre", 1.0,
                    cfg().seteo == 2 && cfg().subDe == 1 && pedido (2) >= 0.0f && pedido (0) >= 0.0f && pedido (1) <= 0.01f && pedido (2) > pedido (1) + 0.5f ? 1.0 : 0.0);
            elegirZona (0, 303);
            releer();
            anotar ("seteo CADA UNO EN SU NOTA: el SUB sigue a los dos y dice las dos notas", 1.0,
                    cfg().seteo == 3 && cfg().subDe == 2 && vista.sh.nota[0] == nombreNota (5) + "+" + nombreNota (7) ? 1.0 : 0.0);
            // arrastrar una zona de los graves suma encima del seteo (no lo saca)
            const float antes1 = pedido (1);
            arrastrar (marea, centroDe (1), centroDe (1).translated (0.0f, -2.0f * pxDb));
            releer();
            anotar ("arrastrar el BOMBO 2 dB suma encima del seteo, que sigue puesto", 2.0 + 3.0,
                    cfg().zonaDb[1] + cfg().seteo, 0.11);
            anotar ("… y lo que pide el BOMBO sube 2 dB", antes1 + 2.0, pedido (1), 0.15);
            // cambiar la nota no lo saca; cambiar a quién sigue el SUB, sí (y lo que ponía queda a mano: sin salto)
            elegirZona (1, 101);
            anotar ("cambiar la nota del bombo deja el seteo", 3.0, cfg().seteo);
            releer();
            const float sub0 = pedido (0), bombo0 = pedido (1);
            elegirZona (0, 10);
            releer();
            anotar ("cambiar a quién sigue el SUB saca el seteo …", 0.0, cfg().seteo);
            anotar ("… y lo que ponía queda a mano: SUB igual que antes", std::round (sub0 * 10.0) / 10.0, cfg().zonaDb[0], 0.051);
            anotar ("… BOMBO igual que antes", std::round (bombo0 * 10.0) / 10.0, cfg().zonaDb[1], 0.051);
            elegirZona (1, 301);
            elegirZona (1, 305);
            anotar ("sacar el seteo: SUB, BOMBO y BAJO en 0", 0.0, cfg().seteo + std::abs (cfg().zonaDb[0]) + std::abs (cfg().zonaDb[1]) + std::abs (cfg().zonaDb[2]), 0.001);
            elegirZona (2, 304);
            anotar ("comparar: BOMBO ADELANTE en A, BAJO ADELANTE en B, y queda en A", 1.0 + 20.0 + 0.0,
                    proc.ranura[0].seteo + 10.0 * proc.ranura[1].seteo + 100.0 * proc.ranuraActiva);
            anotar ("… lo demás igual en los dos (la perilla)", proc.ranura[0].cantidad, proc.ranura[1].cantidad, 0.0001);
            proc.ranura[1 - activa] = otra;
            proc.ranuraActiva = activa;
        }
        cfg() = guardado;
        leerShape();
    }

    // ── los armónicos por zona, en Más ──
    marea.hundir (true, true);
    if (bMas.onClick) bMas.onClick();
    anotar ("botón «Más»: abre la caja", 1.0, cajaMas.isVisible() ? 1.0 : 0.0);
    {
        const bool armAntes = cfg().armonicos;
        if (! armAntes && bArm.onClick) bArm.onClick();
        auto estrella = [&] (int i)
        {
            const auto p = cajaMas.estrella (i).getCentre();
            leerShape();
            cajaMas.mouseDown (ev (cajaMas, p, p));
            cajaMas.mouseUp (ev (cajaMas, p, p));
        };
        const bool antes = cfg().armZona[6];
        estrella (6);
        anotar ("armónicos: clic en el punto de PLATOS lo cambia", antes ? 0.0 : 1.0, cfg().armZona[6] ? 1.0 : 0.0);
        estrella (6);
        anotar ("armónicos: otro clic lo vuelve", antes ? 1.0 : 0.0, cfg().armZona[6] ? 1.0 : 0.0);
        const auto barra = cajaMas.barra (6);
        leerShape();
        arrastrar (cajaMas, { barra.getRight(), barra.getCentreY() }, { barra.getX() + barra.getWidth() * 0.25f, barra.getCentreY() });
        anotar ("armónicos: arrastrar la mezcla de PLATOS al 25 %", 0.25, cfg().armMezcla[6], 0.012);
        leerShape();
        arrastrar (cajaMas, { barra.getX() + barra.getWidth() * 0.25f, barra.getCentreY() }, { barra.getRight() + 30.0f, barra.getCentreY() });
        anotar ("armónicos: … y de vuelta al 100 % (pasándose del borde)", 1.0, cfg().armMezcla[6], 0.001);
        if (bSoloArm.onClick) bSoloArm.onClick();
        anotar ("botón «Escuchar solo esto»", 3.0, proc.motor.escucha.load());
        if (bArm.onClick) bArm.onClick();
        anotar ("botón de los armónicos: se apagan (y deja de escucharse solo eso)", 0.0, (cfg().armonicos ? 10.0 : 0.0) + proc.motor.escucha.load());
        if (armAntes && bArm.onClick) bArm.onClick();
        anotar ("… y quedan como estaban", armAntes ? 1.0 : 0.0, cfg().armonicos ? 1.0 : 0.0);
    }
    if (bCerrarMas.onClick) bCerrarMas.onClick();
    anotar ("la × de «Más» la cierra", 0.0, cajaMas.isVisible() ? 1.0 : 0.0);

    // ── la fila de abajo: alisado y máximo ──
    {
        const auto antes = cfg();
        dAlisado.barra.setValue (1.0 / 3.0, juce::sendNotificationSync);
        anotar ("deslizador Alisado a un tercio de octava", 1.0 / 3.0, cfg().alisado, 0.001);
        dMaximo.barra.setValue (9.0, juce::sendNotificationSync);
        anotar ("deslizador Máximo a ±9 dB", 9.0, cfg().maximo, 0.001);
        cfg().alisado = antes.alisado;
        cfg().maximo = antes.maximo;
    }

    // ── los botones de comparar, A/B y AUTO GAIN ──
    if (bSin.onClick) bSin.onClick();
    anotar ("botón Sin", 1.0, proc.motor.escucha.load());
    if (bSin.onClick) bSin.onClick();
    anotar ("botón Sin, otra vez: sigue sin SHAPE (para volver está Con)", 1.0, proc.motor.escucha.load());
    if (bDelta.onClick) bDelta.onClick();
    anotar ("botón Solo el cambio", 2.0, proc.motor.escucha.load());
    {   // volver a lo simple escuchando solo el cambio: vuelve a Con, porque ahí no se ve
        const bool avanzadoAntes = vista.avanzado;
        vista.avanzado = true;
        proc.ajustes.setProperty ("avanzado", true, nullptr);
        if (bModo.onClick) bModo.onClick();
        anotar ("«Volver a lo simple» escuchando solo el cambio: vuelve a Con", 0.0, proc.motor.escucha.load() + (vista.avanzado ? 10.0 : 0.0));
        proc.ajustes.setProperty ("avanzado", avanzadoAntes, nullptr);
        textos();
        marea.hundir (true, true);
    }
    if (bDelta.onClick) bDelta.onClick();
    if (bCon.onClick) bCon.onClick();
    anotar ("botón Con", 0.0, proc.motor.escucha.load());
    if (bAutoGain.onClick) bAutoGain.onClick();
    anotar ("botón AUTO GAIN: se apaga", 0.0, cfg().autoGain ? 1.0 : 0.0);
    if (bAutoGain.onClick) bAutoGain.onClick();
    anotar ("botón AUTO GAIN: se prende", 1.0, cfg().autoGain ? 1.0 : 0.0);
    const bool armA = cfg().armonicos;
    if (bB.onClick) bB.onClick();
    anotar ("botón B: pasa al ajuste B", 1.0, proc.ranuraActiva);
    leerShape();
    arrastrar (marea, marea.luna(), marea.luna().translated (0.0f, -69.0f));
    const float enB = cfg().cantidad;
    if (bA.onClick) bA.onClick();
    anotar ("botón A: vuelve al A, que sigue al 40 %", 0.40, cfg().cantidad);
    if (bB.onClick) bB.onClick();
    anotar ("botón B: el B guardó lo suyo", enB, cfg().cantidad);
    if (bA.onClick) bA.onClick();
    elegirMas (41);
    if (bB.onClick) bB.onClick();
    anotar ("Más › copiar este ajuste a B: el B queda igual al A", 0.40 + (armA ? 1.0 : 0.0), cfg().cantidad + (cfg().armonicos ? 1.0 : 0.0));
    if (bA.onClick) bA.onClick();
    anotar ("… y se vuelve al A", 0.0, proc.ranuraActiva);

    // ── lo demás de Más ──
    const bool costadosAntes = (bool) proc.ajustes.getProperty ("ms", false);
    elegirMas (21);
    anotar ("Más › centro y costados por separado", 1.0, cfg().ms ? 1.0 : 0.0);
    elegirMas (21);
    anotar ("Más › … y juntos de nuevo", 0.0, cfg().ms ? 1.0 : 0.0);
    proc.ajustes.setProperty ("ms", costadosAntes, nullptr);
    const bool habia = proc.aprendido[0].a.hay;
    elegirMas (22);
    anotar ("Más › drop y break: lo aprendido pasa a ser lo del drop", (habia ? 1.0 : 0.0) + 10.0, (proc.aprendido[1].a.hay ? 1.0 : 0.0) + (cfg().partes ? 10.0 : 0.0));
    asomar();
    anotar ("… y se ven los dos botones de aprender en lugar de uno", 2.0, (bAprender.isVisible() ? 10.0 : 0.0) + (bAprDrop.isVisible() ? 1.0 : 0.0) + (bAprBreak.isVisible() ? 1.0 : 0.0));
    elegirMas (22);
    anotar ("Más › … y una sola corrección de nuevo", 0.0, cfg().partes ? 1.0 : 0.0);
    // las dos opciones de Más (Normal · Drop y break) y la salida que aparece al lado de los de aprender
    if (bPartes.onClick) bPartes.onClick();
    if (bPartes.onClick) bPartes.onClick();
    anotar ("Más › «Drop y break» entra (tocarlo de nuevo no lo saca) y queda prendido él, no «Normal»", 110.0,
            (cfg().partes ? 100.0 : 0.0) + (bPartes.getToggleState() ? 10.0 : 0.0) + (bNormal.getToggleState() ? 1.0 : 0.0));
    asomar();
    anotar ("… y al lado de los de aprender aparece la salida al modo normal", 1.0, bSalirPartes.isVisible() && ! bSalirPartes.getBounds().isEmpty() ? 1.0 : 0.0);
    if (bSalirPartes.onClick) bSalirPartes.onClick();
    asomar();
    anotar ("La salida vuelve al modo normal: un solo botón de aprender, y la salida se va", 10.0,
            (cfg().partes ? 100.0 : 0.0) + (bAprender.isVisible() ? 10.0 : 0.0) + (bSalirPartes.isVisible() ? 1.0 : 0.0) + (bAprDrop.isVisible() ? 1.0 : 0.0));
    if (bPartes.onClick) bPartes.onClick();
    if (bNormal.onClick) bNormal.onClick();
    anotar ("Más › «Normal» también sale, y queda prendido «Normal»", 1.0,
            (cfg().partes ? 100.0 : 0.0) + (bPartes.getToggleState() ? 10.0 : 0.0) + (bNormal.getToggleState() ? 1.0 : 0.0));
    {   // bajo rendimiento: se prende y se apaga; después queda como estaba
        const bool estaba = marea.liviano();
        auto como = [this] { return (marea.liviano() ? 100.0 : 0.0) + ((bool) proc.ajustes.getProperty ("liviano") ? 10.0 : 0.0) + (bLiviano.getToggleState() ? 1.0 : 0.0); };
        ponerLiviano (true);
        asomar();
        anotar ("Más › bajo rendimiento: se prende, y arriba queda dicho que está puesto", 1111.0, como() + (bLento.isVisible() ? 1000.0 : 0.0));
        ponerLiviano (false);
        anotar ("Más › … y se apaga", 0.0, como());
        ponerLiviano (estaba);
    }
    if (bTipo[2].onClick) bTipo[2].onClick();
    anotar ("Más › armónicos filosos (impares)", 2.0, cfg().armTipo);
    if (bTipo[0].onClick) bTipo[0].onClick();
    anotar ("Más › armónicos: el de cada zona", 0.0, cfg().armTipo);
    if (bFino.onClick) bFino.onClick();
    const bool fino1 = cfg().zonaFina;
    if (bFino.onClick) bFino.onClick();
    anotar ("Más › retoque inteligente: cambia y vuelve", 1.0, fino1 != cfg().zonaFina ? 1.0 : 0.0);
    {   // nada de lo que se ve se pisa con otra cosa ni se sale de la ventana
        int pisados = 0;
        for (const bool hondo : { false, true })
        {
            marea.hundir (hondo, true);
            asomar();
            std::vector<juce::Rectangle<int>> rs;
            for (const auto& p : piezas) if (p.va && p.c->isVisible() && p.grupo != siempre) rs.push_back (p.c->getBounds());
            for (size_t i = 0; i < rs.size(); ++i)
            {
                if (! marea.getLocalBounds().contains (rs[i])) ++pisados;
                for (size_t k = i + 1; k < rs.size(); ++k) if (rs[i].reduced (2).intersects (rs[k].reduced (2))) ++pisados;
            }
        }
        anotar ("los controles no se pisan ni se salen de la ventana (en las dos vistas)", 0.0, pisados);
        // lo mismo con drop y break y bajo rendimiento puestos: entran la salida al modo normal y el aviso de arriba
        const bool livianoAntes = marea.liviano();
        ponerPartes (true);
        ponerLiviano (true);
        int pisados2 = 0, salidas = 0;
        for (const bool hondo : { false, true })
        {
            marea.hundir (hondo, true);
            refrescarShape();
            std::vector<juce::Rectangle<int>> rs;
            for (const auto& p : piezas) if (p.va && p.c->isVisible() && p.grupo != siempre) rs.push_back (p.c->getBounds());
            for (size_t i = 0; i < rs.size(); ++i)
            {
                if (! marea.getLocalBounds().contains (rs[i])) ++pisados2;
                for (size_t k = i + 1; k < rs.size(); ++k) if (rs[i].reduced (2).intersects (rs[k].reduced (2))) ++pisados2;
            }
            if (bSalirPartes.isVisible() && bSalirPartes.getWidth() > 20) ++salidas;
            if (bLento.isVisible() && bLento.getWidth() > 20) ++salidas;
        }
        anotar ("… ni con drop y break y bajo rendimiento puestos (la salida y el aviso están a la vista en las dos vistas)", 400.0, pisados2 + 100.0 * salidas);
        // el bajo rendimiento es de la compu: el proyecto no lo guarda, y uno que lo trajera no lo prende
        const auto proyecto = proc.estadoComoTexto();
        anotar ("el proyecto no guarda el bajo rendimiento (con el modo puesto)", 0.0, proyecto.isEmpty() ? -1.0 : (proyecto.contains ("liviano") ? 1.0 : 0.0));
        ponerLiviano (false);
        ponerPartes (false);
        const auto conModo = proyecto.replaceFirstOccurrenceOf ("<Ajustes ", "<Ajustes liviano=\"1\" ");
        proc.cargarEstadoDeTexto (conModo);
        anotar ("… y un proyecto que lo trajera prendido no lo prende (pero sí trae su drop y break)", 1010.0,
                (conModo.contains ("liviano=\"1\"") ? 1000.0 : 0.0) + ((bool) proc.ajustes.getProperty ("liviano") ? 100.0 : 0.0) + (cfg().partes ? 10.0 : 0.0) + (marea.liviano() ? 1.0 : 0.0));
        ponerPartes (false);
        ponerLiviano (livianoAntes);
    }
    if (olvidarAlFinal)
    {
        elegirMas (42);
        anotar ("Más › olvidar lo aprendido", 0.0, (proc.aprendido[0].a.hay ? 1.0 : 0.0) + (proc.aprendido[1].a.hay ? 1.0 : 0.0) + (proc.aprendido[2].a.hay ? 1.0 : 0.0));
    }
    marea.hundir (hondoAntes, true);
    if (cercaAntes) abrirCerca (true, zonaAntes);
    if (masAntes) abrirMas (true);
    shapePendiente = false;
    proc.cambioShape();
    refrescarShape();
    auto* o = new juce::DynamicObject();
    o->setProperty ("mal", mal);
    o->setProperty ("total", pasos.size());
    o->setProperty ("pasos", pasos);
    return juce::var (o);
}

// ───────────── FIX y Actualizar (los mismos de SKZ COSMOS) ─────────────
void Editor::botonFix()
{
    const auto captura = createComponentSnapshot (getLocalBounds(), true, 1.0f);   // antes del cartel, para que salga lo que estaba viendo
    const bool buzon = skz::soporte::hayBuzon();
    auto* w = new juce::AlertWindow (vista.T ("FIX · contale a BE SKILLZ qué pasó", "FIX · tell BE SKILLZ what happened"),
                                     buzon ? vista.T ("Escribí qué estabas haciendo y qué salió mal, o qué te gustaría que tenga. Con Mandar le llega a BE SKILLZ lo que escribas, "
                                                      "la versión, tu sistema y una foto de esta ventana; nada más, y solo cuando tocás el botón.",
                                                      "Write what you were doing and what went wrong, or what you would like it to have. Send delivers to BE SKILLZ what you write, "
                                                      "the version, your system and a picture of this window; nothing else, and only when you press the button.")
                                           : vista.T ("Escribí qué estabas haciendo y qué salió mal, o qué te gustaría que tenga. Se guarda con una foto de esta ventana.",
                                                      "Write what you were doing and what went wrong, or what you would like it to have. It is saved with a picture of this window."),
                                     juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&skz::aspectoDeCarteles());
    auto caja = std::make_shared<juce::TextEditor>();
    caja->setLookAndFeel (&skz::aspectoDeCarteles());
    caja->setFont (skz::letra (skz::sans, 15.0f));
    caja->setMultiLine (true, true);
    caja->setReturnKeyStartsNewLine (true);
    caja->setSize (460, 130);
    w->addCustomComponent (caja.get());
    w->addComboBox ("gravedad", { vista.T ("Me frena: no puedo seguir", "It blocks me"), vista.T ("Molesta, pero sigo", "Annoying, but I can go on"), vista.T ("Es una idea", "It is an idea") },
                    vista.T ("¿Qué tan grave es?", "How bad is it?"));
    if (auto* cg = w->getComboBoxComponent ("gravedad")) cg->setSelectedItemIndex (1, juce::dontSendNotification);
    w->addTextEditor ("quien", {}, vista.T ("Tu nombre o un contacto (si querés que te contesten)", "Your name or a contact (if you want an answer)"));
    if (buzon)
    {
        w->addButton (vista.T ("Mandar", "Send"), 1);
        w->addButton (vista.T ("Solo guardar", "Only save"), 2);
    }
    else
        w->addButton (vista.T ("Guardar el FIX", "Save the FIX"), 2);
    w->addButton (vista.T ("Cancelar", "Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Editor> yo (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([yo, w, caja, captura] (int r)
    {
        if (r == 0 || yo == nullptr) return;
        const int cual = w->getComboBoxComponent ("gravedad") != nullptr ? w->getComboBoxComponent ("gravedad")->getSelectedItemIndex() : 1;
        yo->anotarFix (caja->getText(), cual, w->getTextEditorContents ("quien"), captura, r == 1);
    }), true);
}

// Guarda el FIX (siempre) y, si la persona tocó MANDAR, lo manda al buzón en un hilo aparte y cuenta cómo le fue.
void Editor::anotarFix (const juce::String& escrito, int gravedad, const juce::String& quien, const juce::Image& captura, bool mandar)
{
    const auto textoFix = escrito.trim();
    if (textoFix.isEmpty()) return;
    static const char* const gravedades[] { "frena", "molesto", "idea" };
    const juce::String detalle = "SKZ GRAVITY " + juce::String (SKZ_VERSION) + (proc.esApp() ? juce::String (" (app)") : juce::String (" (plugin en ") + juce::PluginHostType().getHostDescription() + ")")
                               + "\n" + juce::SystemStats::getOperatingSystemName() + U (" \xc2\xb7 ") + juce::SystemStats::getCpuModel()
                               + "\nventana " + juce::String (getWidth()) + " x " + juce::String (getHeight())
                               + "\nobjetivo " + vista.obj.id + (proc.hayRefZona() ? juce::String (" (con referencia propia en alguna zona)") : juce::String())
                               + U (" \xc2\xb7 ") + "muestras por segundo: " + juce::String (juce::roundToInt (proc.getSampleRate()))
                               + "\nSHAPE " + (vista.sh.hay ? juce::String (juce::roundToInt (vista.sh.cantidad * 100.0f)) + " %" : juce::String ("sin aprender"))
                               + (vista.sh.armonicos ? U (" \xc2\xb7 arm\xc3\xb3nicos") : juce::String()) + (vista.sh.partes ? U (" \xc2\xb7 drop y break") : juce::String())
                               + (vista.sh.cortinaPuesta() ? U (" \xc2\xb7 cortina") : juce::String());
    mandar = mandar && skz::soporte::hayBuzon();
    const auto id = skz::soporte::guardarFix (textoFix, gravedades[juce::jlimit (0, 2, gravedad)], quien, vista.avanzado ? "La marea, avanzado" : "La marea", detalle, captura, SKZ_VERSION, proc.esApp() ? "app" : "plugin", mandar);
    const bool callado = fixPrueba != 0;   // en las pruebas no se abren carteles
    if (id.isEmpty())
    {
        fixPruebaDice = "no se guardó";
        if (fixPrueba == 1) fixPrueba = 2;
        if (! callado) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "FIX", vista.T ("No pude guardarlo en Documentos › SKZ GRAVITY › fix.", "Could not save it to Documents › SKZ GRAVITY › fix."), {}, this);
        return;
    }
    if (! mandar)
    {
        fixPruebaDice = "guardado " + id;
        if (fixPrueba == 1) fixPrueba = 2;
        if (! callado)
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::InfoIcon, juce::String ("FIX ") + id,
                                                vista.T ("Quedó guardado con su foto en Documentos › SKZ GRAVITY › fix. Mandale esa carpeta a BE SKILLZ.",
                                                         "It was saved with its picture in Documents › SKZ GRAVITY › fix. Send that folder to BE SKILLZ."),
                                                vista.T ("Abrir la carpeta", "Open the folder"), vista.T ("Listo", "Done"), this,
                                                juce::ModalCallbackFunction::create ([] (int abrir) { if (abrir == 1) skz::soporte::carpetaFix().revealToUser(); }));
        return;
    }
    mandarFix (id);
}

void Editor::mandarFix (const juce::String& id)
{
    bFix.setEnabled (false);
    juce::Component::SafePointer<Editor> yo (this);
    std::thread ([yo, id]
    {
        const auto r = skz::soporte::mandarPendientes();
        juce::MessageManager::callAsync ([yo, id, r]
        {
            if (yo == nullptr) return;
            yo->bFix.setEnabled (true);
            const bool callado = yo->fixPrueba != 0;
            yo->fixPruebaDice = id + " llegaron " + juce::String (r.llegaron) + " quedan " + juce::String (r.quedan) + " estado " + juce::String (r.estado);
            if (yo->fixPrueba == 1) yo->fixPrueba = 2;
            if (callado) return;
            const bool en = yo->vista.en;
            if (r.quedan == 0)
            {
                juce::String dice = en ? "BE SKILLZ got it." : U ("Le llegó a BE SKILLZ.");
                if (r.llegaron > 1)
                    dice = en ? "BE SKILLZ got it, together with " + juce::String (r.llegaron - 1) + " that had not been sent before."
                              : U ("Le llegó a BE SKILLZ, junto con ") + juce::String (r.llegaron - 1) + U (" que habían quedado sin mandar.");
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, juce::String ("FIX ") + id, dice + (en ? " Thanks." : " Gracias."), {}, yo.getComponent());
                return;
            }
            const juce::String porque = r.estado == 0 ? (en ? juce::String ("there is no connection or the mailbox does not answer") : U ("no hay conexión o el buzón no contesta"))
                                                      : (en ? juce::String ("the mailbox answered ") : U ("el buzón contestó ")) + juce::String (r.estado);
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, juce::String ("FIX ") + id,
                                                en ? "Could not send it: " + porque + U (". It was saved with its picture in Documents › SKZ GRAVITY › fix and will travel with the next FIX you send.")
                                                   : U ("No pude mandarlo: ") + porque + U (". Quedó guardado con su foto en Documentos › SKZ GRAVITY › fix y viaja con el próximo FIX que mandes."),
                                                yo->vista.T ("Probar de nuevo", "Try again"), yo->vista.T ("Listo", "Done"), yo.getComponent(),
                                                juce::ModalCallbackFunction::create ([yo, id] (int otra) { if (otra == 1 && yo != nullptr) yo->mandarFix (id); }));
        });
    }).detach();
}

void Editor::botonActualizar()
{
    if (buscandoActualizacion) return;
    buscandoActualizacion = true;
    bActualizar.setButtonText (vista.T ("Buscando…", "Checking…"));
    ubicar();
    juce::Component::SafePointer<Editor> yo (this);
    std::thread ([yo]
    {
        const auto n = skz::soporte::buscar (SKZ_VERSION);
        juce::MessageManager::callAsync ([yo, n] { if (yo != nullptr) yo->mostrarActualizacion (n); });
    }).detach();
}

void Editor::mostrarActualizacion (const skz::soporte::Novedad& n)
{
    buscandoActualizacion = false;
    bActualizar.setButtonText (vista.T ("Actualizar", "Update"));
    ubicar();
    const auto titulo = vista.T ("Actualizar SKZ GRAVITY", "Update SKZ GRAVITY");
    juce::String aviso;
    if (! n.conexion) aviso = n.estado == 404 ? vista.T ("Todavía no hay ninguna versión publicada para actualizar desde acá. Tenés la ", "No version has been published for updating from here yet. You have ") + SKZ_VERSION + "."
                                              : vista.T ("No pude llegar al sitio de las actualizaciones. Revisá internet y probá de nuevo.", "Could not reach the update site. Check your connection and try again.");
    else if (! n.firmada) aviso = vista.T ("Encontré una actualización, pero NO está firmada por BE SKILLZ: no se instala.", "An update was found, but it is NOT signed by BE SKILLZ: it will not be installed.");
    else if (! n.hay) aviso = vista.T ("Ya tenés la última versión (", "You already have the latest version (") + SKZ_VERSION + ").";
    else if (n.archivo.isEmpty())   // hay versión nueva, pero todavía sin instalador para este sistema (pasa en Mac: se compila aparte)
        aviso = vista.T ("Hay una versión nueva (", "There is a new version (") + n.version
              + vista.T ("), pero su instalador para este sistema todavía no está publicado. Probá de nuevo en unos días.", "), but its installer for this system is not published yet. Try again in a few days.");
    if (aviso.isNotEmpty())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, titulo, aviso, {}, this);
        return;
    }
    juce::String txt = vista.T ("Hay una versión nueva: ", "There is a new version: ") + n.version + vista.T (" (tenés la ", " (you have ") + SKZ_VERSION + ").";
    for (int i = 0; i < juce::jmin (8, n.notas.size()); ++i) txt << "\n" << U ("· ") << n.notas[i];
    juce::Component::SafePointer<Editor> yo (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, titulo, txt, vista.T ("Bajar e instalar", "Download and install"), vista.T ("Después", "Later"), this,
                                        juce::ModalCallbackFunction::create ([yo, n] (int r) { if (r == 1 && yo != nullptr) yo->instalarActualizacion (n); }));
}

void Editor::instalarActualizacion (const skz::soporte::Novedad& n)
{
    bActualizar.setButtonText (vista.T ("Bajando…", "Downloading…"));
    ubicar();
    buscandoActualizacion = true;
    juce::Component::SafePointer<Editor> yo (this);
    std::thread ([yo, n]
    {
        juce::String error;
        const auto instalador = skz::soporte::bajarInstalador (n, error);
        juce::MessageManager::callAsync ([yo, instalador, error]
        {
            if (yo == nullptr) return;
            yo->buscandoActualizacion = false;
            yo->bActualizar.setButtonText (yo->vista.T ("Actualizar", "Update"));
            yo->ubicar();
            const auto titulo = yo->vista.T ("Actualizar SKZ GRAVITY", "Update SKZ GRAVITY");
            if (! instalador.existsAsFile())
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, titulo,
                                                        error == "huella" ? yo->vista.T ("Lo que bajé no es lo que firmó BE SKILLZ: no se instala.", "The download does not match what BE SKILLZ signed: it will not be installed.")
                                                                          : yo->vista.T ("No pude bajar el instalador. Probá de nuevo en un rato.", "Could not download the installer. Try again later."), {}, yo.getComponent());
                return;
            }
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::InfoIcon, titulo,
                                                yo->proc.esApp() ? yo->vista.T ("El instalador ya está bajado y comprobado. Al abrirlo, cerrá SKZ GRAVITY para que pueda cambiar los archivos.",
                                                                                "The installer is downloaded and verified. When it opens, close SKZ GRAVITY so it can replace the files.")
                                                                 : yo->vista.T ("El instalador ya está bajado y comprobado. Guardá tu proyecto y cerrá el DAW antes de seguir: con el DAW abierto no puede cambiar el plugin.",
                                                                                "The installer is downloaded and verified. Save your project and close the DAW before going on: it cannot replace the plugin while the DAW is open."),
                                                yo->vista.T ("Abrir el instalador", "Open the installer"), yo->vista.T ("Después", "Later"), yo.getComponent(),
                                                juce::ModalCallbackFunction::create ([instalador] (int r) { if (r == 1) instalador.startAsProcess(); }));
        });
    }).detach();
}
