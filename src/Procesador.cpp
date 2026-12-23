#include "Procesador.h"
#include "Editor.h"
#include <map>

Procesador::Procesador()
    : AudioProcessor (BusesProperties()
                          .withInput ("Entrada", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Salida", juce::AudioChannelSet::stereo(), true))
{
    formatos.registerBasicFormats();
    mudo = juce::SystemStats::getEnvironmentVariable ("SKZ_MUDO", {}) == "1";
    sinGuardar = juce::SystemStats::getEnvironmentVariable ("SKZ_CAPTURA", {}).isNotEmpty();
    if (esApp()) hiloLectura.startThread();   // solo la app reproduce temas
    ajustes.setProperty ("objetivo", "peak", nullptr);
    ajustes.setProperty ("avanzado", false, nullptr);
    ajustes.setProperty ("velocidad", 0, nullptr);
    ajustes.setProperty ("idioma", "es", nullptr);
    ajustes.setProperty ("ms", false, nullptr);
    ajustes.setProperty ("liviano", false, nullptr);   // bajo rendimiento: es de la máquina, no viaja en el proyecto
    cargarGlobal();
    // para probar sin tocar nada guardado (las variables solo cambian esta vez)
    auto env = [] (const char* n) { return juce::SystemStats::getEnvironmentVariable (n, {}); };
    if (env ("SKZ_OBJETIVO").isNotEmpty()) ajustes.setProperty ("objetivo", env ("SKZ_OBJETIVO"), nullptr);
    if (env ("SKZ_AVANZADO").isNotEmpty()) ajustes.setProperty ("avanzado", env ("SKZ_AVANZADO") == "1", nullptr);
    if (env ("SKZ_IDIOMA").isNotEmpty()) ajustes.setProperty ("idioma", env ("SKZ_IDIOMA"), nullptr);
    if (env ("SKZ_MS").isNotEmpty()) ajustes.setProperty ("ms", env ("SKZ_MS") == "1", nullptr);
    if (env ("SKZ_LIVIANO").isNotEmpty()) ajustes.setProperty ("liviano", env ("SKZ_LIVIANO") == "1", nullptr);
    if (env ("SKZ_TIRA").isNotEmpty()) ajustes.setProperty ("tira", env ("SKZ_TIRA") == "1", nullptr);
    if (env ("SKZ_VELOCIDAD").isNotEmpty()) ajustes.setProperty ("velocidad", env ("SKZ_VELOCIDAD") == "tema" ? 2 : (env ("SKZ_VELOCIDAD") == "rapida" ? 1 : 0), nullptr);
    analizador.velocidad = juce::jlimit (0, 2, (int) ajustes.getProperty ("velocidad"));
    if (env ("SKZ_TONO").isNotEmpty()) tonoPuesto = juce::jlimit (-1, 11, env ("SKZ_TONO").getIntValue());
    if (env ("SKZ_CONVERTIR").isNotEmpty()) convertirTono = env ("SKZ_CONVERTIR") != "0";
    if (const auto ultimo = ajustes.getProperty ("objetivo").toString(); ! elegirObjetivo (ultimo))
    {
        // lo último que se usó puede ser una referencia de la biblioteca: no está en la lista hasta que se usa
        bool esta = false;
        if (ultimo.startsWith ("ref-"))
            for (const auto& o : grav::Objetivos::biblioteca())
                if (o.id == ultimo) { objetivos.agregarDeBiblioteca (o); esta = elegirObjetivo (ultimo); break; }
        if (! esta) elegirObjetivo (objetivos.copia (0).id);
    }
    ranura[1].cantidad = 0.7f;   // B arranca distinta de A, como en el boceto
    copiaR.assign ((size_t) grav::Motor::MAXBLOQUE, 0.0f);
}

bool Procesador::elegirObjetivo (const juce::String& id)
{
    const int i = objetivos.buscar (id);
    if (i < 0) return false;
    objetivoBase = objetivos.copia (i);
    ajustes.setProperty ("objetivo", objetivoBase.id, nullptr);
    recomponer();   // con otro objetivo, SHAPE corrige otra cosa (las zonas con referencia propia la conservan)
    return true;
}

// ───────────── la referencia propia de cada zona ─────────────
void Procesador::recomponer()
{
    armarObjetivo (true);
    recalcular();
}

// ───────────── el tono ─────────────
Procesador::TonoTema Procesador::tonoTema() const
{
    TonoTema t;
    const auto& c = ranura[ranuraActiva];
    // lo aprendido: el drop si se aprende por partes; si no, lo que haya
    const grav::Aprendido* ap = nullptr;
    for (int p : { c.partes ? 1 : 0, 0, 1, 2 })
        if (ap == nullptr && aprendido[(size_t) p].a.hay) ap = &aprendido[(size_t) p].a;
    grav::Curva total {};
    if (ap != nullptr) for (int b = 0; b < grav::NB; ++b) total[(size_t) b] = grav::sumaDb (ap->m[(size_t) b], ap->s[(size_t) b]);
    if (tonoPuesto >= 0) { t.nota = tonoPuesto; t.origen = 1; }
    else if (c.notaBajo >= 0) { t.nota = c.notaBajo; t.origen = 2; }
    else if (ap != nullptr)
    {
        const auto medido = grav::tonoDe (total);
        if (medido.nota >= 0) { t.nota = medido.nota; t.banda = medido.banda; t.origen = 3; }
    }
    if (t.nota < 0 && c.notaBombo >= 0) { t.nota = c.notaBombo; t.origen = 4; }
    if (t.nota >= 0 && t.banda < 0 && ap != nullptr) t.banda = grav::bandaDeNota (total, t.nota);
    return t;
}

// «objetivo» es el estilo elegido con el pedazo de cada zona que tiene referencia propia; antes de juntarlos, cada uno se pasa
// al tono del tema (si se saben los dos tonos y no está apagado).
bool Procesador::armarObjetivo (bool siempre)
{
    const auto mio = tonoTema();
    auto corre = [&] (const grav::Objetivo& o)
    {
        if (! convertirTono || mio.nota < 0 || o.tono < 0 || o.muestra) return 0;
        return grav::semitonosAlTono (o.tono, mio.nota, grav::bandaDeNota (o.fina(), o.tono), mio.banda);
    };
    const int cb = corre (objetivoBase);
    std::array<int, grav::NZ> cr {};
    for (int i = 0; i < 5; ++i) if (refZona[(size_t) i].hay) cr[(size_t) i] = corre (refZona[(size_t) i].o);   // de SUB a VOZ: más arriba ya no hay notas que correr
    if (! siempre && cb == corridoBase && cr == corridoRef) return false;
    corridoBase = cb;
    corridoRef = cr;
    auto refs = refZona;
    for (int i = 0; i < grav::NZ; ++i) if (refs[(size_t) i].hay) refs[(size_t) i].o = grav::enTono (refs[(size_t) i].o, cr[(size_t) i]);
    objetivo = grav::componer (grav::enTono (objetivoBase, cb), refs);
    return true;
}

void Procesador::ponerTonoTema (int nota)
{
    tonoPuesto = juce::jlimit (-1, 11, nota);
    recomponer();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void Procesador::ponerConvertir (bool si)
{
    convertirTono = si;
    recomponer();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void Procesador::ponerTonoDe (const juce::String& id, int nota)
{
    auto poner = [nota] (grav::Objetivo& o)
    {
        o.tonoAMano = nota >= 0;
        if (nota >= 0) { o.tono = juce::jlimit (0, 11, nota); o.tonoClaro = 0.0f; }
        else o.medirTono();
    };
    grav::Objetivo cambiado;
    bool alguno = false;
    if (objetivoBase.id == id) { poner (objetivoBase); cambiado = objetivoBase; alguno = true; }
    for (auto& r : refZona) if (r.hay && r.o.id == id) { poner (r.o); cambiado = r.o; alguno = true; }
    if (! alguno) return;
    if (! sinGuardar || juce::SystemStats::getEnvironmentVariable ("SKZ_GRAVITY_CARPETA", {}).isNotEmpty()) objetivos.guardarTono (cambiado);
    recomponer();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void Procesador::ponerRefZona (unsigned zonas, const grav::Objetivo& referencia, int nivel)
{
    const bool conNivel = nivel < 0 ? ! grav::pareceStem (referencia, objetivoBase) : nivel != 0;
    int grupo = 1;
    for (const auto& r : refZona) if (r.hay) grupo = std::max (grupo, r.grupo + 1);
    for (int i = 0; i < grav::NZ; ++i)
        if ((zonas & (1u << i)) != 0)
        {
            auto& r = refZona[(size_t) i];
            r.hay = true;
            r.o = referencia;
            r.nivel = conNivel;
            r.grupo = grupo;
        }
    recomponer();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void Procesador::sacarRefZona (unsigned zonas)
{
    for (int i = 0; i < grav::NZ; ++i)
        if ((zonas & (1u << i)) != 0) refZona[(size_t) i] = {};
    recomponer();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void Procesador::nivelRefZona (int zona, bool nivel)
{
    const auto& de = refZona[(size_t) juce::jlimit (0, grav::NZ - 1, zona)];
    if (! de.hay) return;
    const int grupo = de.grupo;
    for (auto& r : refZona) if (r.hay && r.grupo == grupo) r.nivel = nivel;
    recomponer();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

juce::File Procesador::archivoObjetivoEnUso() { return grav::carpetaDatos().getChildFile ("objetivo-en-uso.json"); }

void Procesador::anunciarObjetivo()
{
    if (sinGuardar && juce::SystemStats::getEnvironmentVariable ("SKZ_GRAVITY_CARPETA", {}).isEmpty()) return;
    auto sinFina = objetivo;
    sinFina.hayFina = false;   // para SKZ COSMOS alcanza con las curvas de siempre
    auto v = juce::JSON::parse (grav::Objetivos::aTexto (sinFina));
    auto* d = v.getDynamicObject();
    if (d == nullptr) return;
    auto* u = new juce::DynamicObject();
    u->setProperty ("programa", "SKZ GRAVITY");
    u->setProperty ("version", SKZ_VERSION);
    u->setProperty ("cuando", juce::Time::getCurrentTime().toISO8601 (true));
    u->setProperty ("grupo", objetivo.grupo);
    u->setProperty ("muestra", objetivo.muestra);
    juce::Array<juce::var> hz;
    for (int b = 0; b < grav::NB; ++b) hz.add (std::round (grav::fc (b) * 100.0) / 100.0);
    u->setProperty ("frecuencias", hz);   // el centro de cada banda de t, m, s y sd (1/12 de octava)
    juce::Array<juce::var> zs;
    for (const auto& z : grav::zonas())
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("nombre", juce::String (z.es));
        o->setProperty ("en", juce::String (z.en));
        o->setProperty ("de", z.de);
        o->setProperty ("a", z.a);
        zs.add (juce::var (o));
    }
    u->setProperty ("zonas", zs);         // en el mismo orden que z y zsd
    juce::Array<juce::var> rs;            // las zonas que miran a otra referencia (las curvas de arriba ya las traen puestas)
    for (int i = 0; i < grav::NZ; ++i)
        if (const auto& r = refZona[(size_t) i]; r.hay)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("zona", juce::String (grav::zonas()[(size_t) i].es));
            o->setProperty ("referencia", r.o.nombre);
            o->setProperty ("conVolumen", r.nivel);
            rs.add (juce::var (o));
        }
    u->setProperty ("referenciasPorZona", rs);
    u->setProperty ("semitonosCorrido", corridoBase);   // el estilo pasado al tono del tema (0: tal cual)
    if (objetivo.hayAlinea)               // con referencias propias, la mezcla se alinea con la curva del objetivo elegido (no con la compuesta)
    {
        juce::Array<juce::var> al;
        for (float x : objetivo.tAlinea) al.add (std::round ((double) x * 100.0) / 100.0);
        u->setProperty ("alinearCon", al);
    }
    d->setProperty ("enUso", juce::var (u));
    const auto archivo = archivoObjetivoEnUso();
    if (archivo.getParentDirectory().createDirectory().wasOk()) archivo.replaceWithText (juce::JSON::toString (v, true));
}

// ───────────── SHAPE ─────────────
void Procesador::recalcular()
{
    // si cambió el tono del tema (se aprendió, se puso la nota del bajo, se pasó de A a B), el objetivo se pasa de nuevo
    if (armarObjetivo (false)) ++objetivoVersion;
    std::lock_guard<std::mutex> l (llaveShape);
    grav::PlanShape plan;
    grav::calcularPlan (aprendido, objetivo, cfg(), getSampleRate() > 0.0 ? getSampleRate() : 48000.0, plan, resultado);
    motor.ponerPlan (plan);
    analizador.planNuevo();
    ++shapeVersion;
}

void Procesador::cambioShape()
{
    recalcular();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void Procesador::aprender (int parte)
{
    if (etapaAprender == 1) { analizador.cortarAprender(); return; }   // ya estaba aprendiendo: se corta (si juntó lo suficiente, vale)
    if (etapaAprender != 0) return;
    parteAprendiendo = juce::jlimit (0, grav::PARTES - 1, parte);
    etapaAprender = 1;
    motor.empezarAprender();
    analizador.aprender (parteAprendiendo);
    startTimerHz (15);
    ++shapeVersion;
}

void Procesador::olvidar (int parte)
{
    if (etapaAprender != 0) return;
    aprendido[(size_t) juce::jlimit (0, grav::PARTES - 1, parte)] = grav::ParteAprendida();
    cambioShape();
}

void Procesador::pulsoAprender()
{
    if (etapaAprender == 1)
    {
        int parte = -1;
        grav::Aprendido a;
        if (! analizador.tomarAprendido (parte, a)) return;
        motor.pararAprender();
        if (parte < 0) { etapaAprender = 0; parteAprendiendo = -1; stopTimer(); ++shapeVersion; return; }   // no alcanzó: queda como estaba
        aprendidoNuevo = a;
        etapaAprender = 2;
    }
    else if (etapaAprender == 2)
    {
        if (! motor.aprenderQuieto()) return;
        auto l = std::make_shared<std::vector<float>>(), r = std::make_shared<std::vector<float>>();
        motor.retirar (*l, *r, perfilNuevo, hayPerfilNuevo);
        calibrado = false;
        etapaAprender = 3;
        if (hiloCalibrar.joinable()) hiloCalibrar.join();
        const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
        hiloCalibrar = std::thread ([this, l, r, sr] { grav::calibrarArmonicos (*l, *r, sr, calibNueva); calibrado = true; });
    }
    else if (etapaAprender == 3)
    {
        if (! calibrado.load()) return;
        hiloCalibrar.join();
        auto& p = aprendido[(size_t) parteAprendiendo];
        p.a = aprendidoNuevo;
        p.perfil = perfilNuevo;
        p.hayPerfil = hayPerfilNuevo;
        p.arm = calibNueva;
        etapaAprender = 0;
        parteAprendiendo = -1;
        stopTimer();
        cambioShape();
    }
}

Procesador::~Procesador()
{
    stopTimer();
    cortarOnda = true;
    cortarPropio = true;
    if (hiloOnda.joinable()) hiloOnda.join();
    if (hiloPropio.joinable()) hiloPropio.join();
    if (hiloCalibrar.joinable()) hiloCalibrar.join();
    if (hiloWav.joinable()) hiloWav.join();
    transporte.setSource (nullptr);
    hiloLectura.stopThread (2000);
}

// Los ajustes de la última vez (objetivo, idioma, Simple o Avanzado…) se guardan en la carpeta del usuario: así un SKZ GRAVITY
// nuevo, en cualquier proyecto, arranca como lo dejaste. Si el proyecto trae los suyos, mandan esos.
juce::File Procesador::archivoGlobal()
{
    const auto prueba = juce::SystemStats::getEnvironmentVariable ("SKZ_GRAVITY_CARPETA", {});
    if (prueba.isNotEmpty()) return juce::File (prueba).getChildFile ("ajustes.xml");
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("SKZ GRAVITY").getChildFile ("ajustes.xml");
}

void Procesador::cargarGlobal()
{
    if (auto xml = juce::parseXML (archivoGlobal()))
    {
        const auto v = juce::ValueTree::fromXml (*xml);
        if (v.hasType ("Ajustes"))
            for (int i = 0; i < v.getNumProperties(); ++i)
                ajustes.setProperty (v.getPropertyName (i), v.getProperty (v.getPropertyName (i)), nullptr);
    }
}

void Procesador::guardarGlobal()
{
    if (sinGuardar) return;
    const auto archivo = archivoGlobal();
    archivo.getParentDirectory().createDirectory();
    if (auto xml = ajustes.createXml()) xml->writeTo (archivo);
}

void Procesador::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    analizador.preparar (sampleRate);
    motor.preparar (sampleRate);
    recalcular();   // las campanas dependen de las muestras por segundo
    transporte.prepareToPlay (samplesPerBlock, sampleRate);
}

void Procesador::releaseResources() { transporte.releaseResources(); }

// La entrada y la salida van iguales (mono o estéreo).
bool Procesador::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto entrada = l.getMainInputChannelSet();
    if (entrada != l.getMainOutputChannelSet()) return false;
    return entrada == juce::AudioChannelSet::mono() || entrada == juce::AudioChannelSet::stereo();
}

void Procesador::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals sinDenormales;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    double tiempo = 0.0;
    bool sonando = false;
    if (esApp() && lector != nullptr)
    {
        // en la app, si hay un tema cargado, suena el tema en vez de la entrada
        tiempo = transporte.getCurrentPosition();
        sonando = transporte.isPlaying();
        buffer.clear();
        transporte.getNextAudioBlock (juce::AudioSourceChannelInfo (&buffer, 0, n));
    }
    else if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            sonando = pos->getIsPlaying();
            if (auto s = pos->getTimeInSeconds()) tiempo = *s;
            else if (auto m = pos->getTimeInSamples(); m.hasValue() && getSampleRate() > 0) tiempo = (double) *m / getSampleRate();
            else sonando = false;
        }
    }
    if (buffer.getNumChannels() == 0) return;
    const bool estereo = buffer.getNumChannels() > 1;
    float* l = buffer.getWritePointer (0);
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    for (int i = 0; i < n; i += grav::Motor::MAXBLOQUE)
    {
        const int k = std::min (grav::Motor::MAXBLOQUE, n - i);
        float* r = estereo ? buffer.getWritePointer (1) + i : copiaR.data();
        if (! estereo) std::memcpy (r, l + i, sizeof (float) * (size_t) k);
        // SHAPE. Si no cambió nada, el audio quedó sin tocar y se mide una sola vez; si cambió, se mide lo que entró y lo que sale.
        const bool cambio = motor.procesar (l + i, r, k);
        const double t = tiempo + (sonando ? i / sr : 0.0);
        if (cambio) analizador.empujar (motor.secoL(), motor.secoR(), l + i, r, k, t, sonando);
        else analizador.empujar (l + i, r, nullptr, nullptr, k, t, sonando);
    }
    if (mudo && esApp()) buffer.clear();
}

// Apagado desde el DAW: el audio pasa tal cual (no hay latencia que compensar) y se sigue midiendo.
void Procesador::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);
    motor.reiniciar();   // al volver a prenderlo arranca limpio
    if (buffer.getNumChannels() == 0) return;
    const float* l = buffer.getReadPointer (0);
    const float* r = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : l;
    for (int i = 0; i < n; i += 16384) analizador.empujar (l + i, r + i, nullptr, nullptr, std::min (16384, n - i), 0.0, false);
}

bool Procesador::abrirTema (const juce::File& archivo)
{
    std::unique_ptr<juce::AudioFormatReader> r (formatos.createReaderFor (archivo));
    if (r == nullptr) return false;
    const double srTema = r->sampleRate;
    auto nuevo = std::make_unique<juce::AudioFormatReaderSource> (r.release(), true);
    transporte.stop();
    transporte.setSource (nuevo.get(), 32768, &hiloLectura, srTema, 2);
    lector = std::move (nuevo);
    temaNombre = archivo.getFileNameWithoutExtension();
    temaArchivo = archivo;
    analizador.reiniciar();
    // la forma de onda del tema entero, en un hilo aparte
    cortarOnda = true;
    if (hiloOnda.joinable()) hiloOnda.join();
    cortarOnda = false;
    analizador.onda.limpiar();
    ondaAvance = 0.0f;
    hiloOnda = std::thread ([this, archivo]
    {
        if (std::unique_ptr<juce::AudioFormatReader> r2 { formatos.createReaderFor (archivo) })
            grav::Analizador::ondaDeTema (*r2, analizador.onda, cortarOnda, ondaAvance);
        ondaAvance = 1.0f;
    });
    transporte.setPosition (0.0);
    transporte.start();
    return true;
}

// La app: el tema entero pasado por SHAPE, a un WAV nuevo. Usa un motor aparte (el que suena no se toca) y el mismo plan,
// rehecho para las muestras por segundo del archivo. Si el resultado pasa de 0 dBFS no se recorta: se guarda en 32 bits flotante.
void Procesador::guardarWav (const juce::File& destino)
{
    if (wavEstado == 1 || ! temaArchivo.existsAsFile()) return;
    if (hiloWav.joinable()) hiloWav.join();
    std::shared_ptr<juce::AudioFormatReader> lectorWav (formatos.createReaderFor (temaArchivo));
    if (lectorWav == nullptr) { wavEstado = 3; return; }
    auto plan = std::make_shared<grav::PlanShape>();
    {
        std::array<grav::ResultadoParte, grav::PARTES> nada;
        grav::calcularPlan (aprendido, objetivo, cfg(), lectorWav->sampleRate, *plan, nada);
    }
    wavEstado = 1;
    wavAvance = 0.0f;
    hiloWav = std::thread ([this, destino, plan, lectorWav]
    {
        juce::ScopedNoDenormals sinDenormales;
        const int paso = 4096;
        const juce::int64 total = lectorWav->lengthInSamples;
        juce::AudioBuffer<float> buf (2, paso);
        float pico = 0.0f;
        for (int vuelta = 0; vuelta < 2; ++vuelta)   // la primera mide el pico; la segunda escribe
        {
            grav::Motor m;
            m.preparar (lectorWav->sampleRate);
            m.ponerPlan (*plan);
            std::unique_ptr<juce::AudioFormatWriter> w;
            if (vuelta == 1)
            {
                wavPico = 20.0f * std::log10 (pico + 1.0e-9f);
                destino.deleteFile();
                std::unique_ptr<juce::OutputStream> salida = destino.createOutputStream();
                juce::WavAudioFormat wav;
                if (salida != nullptr)
                    w = wav.createWriterFor (salida, juce::AudioFormatWriterOptions().withSampleRate (lectorWav->sampleRate).withNumChannels (2)
                                                         .withBitsPerSample (pico > 1.0f ? 32 : 24)
                                                         .withSampleFormat (pico > 1.0f ? juce::AudioFormatWriterOptions::SampleFormat::floatingPoint
                                                                                        : juce::AudioFormatWriterOptions::SampleFormat::integral));
                if (w == nullptr) { wavEstado = 3; return; }
            }
            for (juce::int64 p = 0; p < total; p += paso)
            {
                const int n = (int) std::min<juce::int64> (paso, total - p);
                buf.clear();
                lectorWav->read (&buf, 0, n, p, true, true);
                m.procesar (buf.getWritePointer (0), buf.getWritePointer (1), n);
                if (vuelta == 0) pico = std::max (pico, buf.getMagnitude (0, n));
                else w->writeFromAudioSampleBuffer (buf, 0, n);
                wavAvance = (float) (0.5 * vuelta + 0.5 * (double) p / (double) std::max<juce::int64> (1, total));
            }
        }
        wavAvance = 1.0f;
        wavEstado = 2;
    });
}

void Procesador::alternarTema()
{
    if (lector == nullptr) return;
    if (transporte.isPlaying()) transporte.stop();
    else
    {
        if (transporte.getCurrentPosition() >= transporte.getLengthInSeconds() - 0.05) transporte.setPosition (0.0);
        transporte.start();
    }
}

void Procesador::buscarTema (double segundos)
{
    if (lector != nullptr) transporte.setPosition (juce::jlimit (0.0, transporte.getLengthInSeconds(), segundos));
}

void Procesador::medirPropio (const juce::Array<juce::File>& temas, const juce::String& nombre, unsigned zonas)
{
    if (propioEstado == 1 || temas.isEmpty()) return;
    cortarPropio = true;
    if (hiloPropio.joinable()) hiloPropio.join();
    cortarPropio = false;
    propioTotal = temas.size();
    propioCual = 0;
    propioAvance = 0.0f;
    propioZonas = zonas;
    propioModo = zonas != 0 ? 1 : 0;
    propioEstado = 1;
    hiloPropio = std::thread ([this, temas, nombre, zonas]
    {
        std::vector<grav::MedidaTema> medidas;
        juce::StringArray fallaron;
        for (int i = 0; i < temas.size(); ++i)
        {
            propioCual = i;
            propioAvance = 0.0f;
            grav::MedidaTema m;
            std::unique_ptr<juce::AudioFormatReader> r (formatos.createReaderFor (temas[i]));
            if (r != nullptr && grav::Objetivos::medirTema (*r, m, cortarPropio, propioAvance)) medidas.push_back (m);
            else fallaron.add (temas[i].getFileName());
            if (cortarPropio) return;
        }
        if (medidas.empty())
        {
            propioError = "ninguno";
            propioEstado = 3;
            return;
        }
        propioError = fallaron.joinIntoString (", ");
        if (zonas != 0)   // la referencia propia de una o varias zonas: la pone la ventana; queda guardada para usarla otra vez
        {
            refMedida = grav::Objetivos::referenciaDeTemas (nombre, medidas);
            if (! sinGuardar || juce::SystemStats::getEnvironmentVariable ("SKZ_GRAVITY_CARPETA", {}).isNotEmpty()) grav::Objetivos::guardarReferencia (refMedida);
            propioEstado = 2;
            return;
        }
        propioId = objetivos.agregarDeTemas (nombre, medidas);
        propioEstado = propioId.isNotEmpty() ? 2 : 3;
    });
}

// ───────────── la biblioteca ─────────────
void Procesador::medirBiblioteca (const juce::Array<juce::File>& temas, const juce::String& genero)
{
    if (propioEstado == 1 || temas.isEmpty()) return;
    cortarPropio = true;
    if (hiloPropio.joinable()) hiloPropio.join();
    cortarPropio = false;
    propioTotal = temas.size();
    propioCual = 0;
    propioAvance = 0.0f;
    propioZonas = 0;
    propioModo = 2;
    biblioNuevas = 0;
    propioEstado = 1;
    const bool guarda = ! sinGuardar || juce::SystemStats::getEnvironmentVariable ("SKZ_GRAVITY_CARPETA", {}).isNotEmpty();
    hiloPropio = std::thread ([this, temas, genero, guarda]
    {
        juce::StringArray fallaron;
        int entraron = 0;
        for (int i = 0; i < temas.size() && ! cortarPropio; ++i)
        {
            propioCual = i;
            propioAvance = 0.0f;
            grav::MedidaTema m;
            std::unique_ptr<juce::AudioFormatReader> r (formatos.createReaderFor (temas[i]));
            if (r != nullptr && grav::Objetivos::medirTema (*r, m, cortarPropio, propioAvance))
            {
                auto o = grav::Objetivos::referenciaDeTemas (temas[i].getFileNameWithoutExtension().substring (0, 60), { m });
                o.genero = genero.substring (0, 40).trim();
                if (guarda && grav::Objetivos::guardarReferencia (o)) { ++entraron; ++biblioVersion; }
                else fallaron.add (temas[i].getFileName());
            }
            else if (! cortarPropio) fallaron.add (temas[i].getFileName());
        }
        biblioNuevas = entraron;
        propioError = fallaron.joinIntoString (", ");
        propioEstado = entraron > 0 || cortarPropio ? 2 : 3;
    });
}

void Procesador::datosDeBiblioteca (const grav::Objetivo& o)
{
    auto poner = [&o] (grav::Objetivo& q)
    {
        q.nombre = o.nombre; q.genero = o.genero;
        q.bpm = o.bpm; q.bpmAMano = o.bpmAMano; q.bpmMedido = o.bpmMedido;
        q.tono = o.tono; q.tonoClaro = o.tonoClaro; q.tonoAMano = o.tonoAMano;
    };
    bool alguno = false;
    if (objetivoBase.id == o.id) { poner (objetivoBase); alguno = true; }
    for (auto& r : refZona) if (r.hay && r.o.id == o.id) { poner (r.o); alguno = true; }
    if (objetivos.buscar (o.id) >= 0) objetivos.agregarDeBiblioteca (o);   // en la lista, con los datos de ahora
    if (! alguno) return;
    recomponer();   // si cambió el tono, se pasa de nuevo
    ++objetivoVersion;
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void Procesador::usarDeBiblioteca (const grav::Objetivo& o)
{
    objetivos.agregarDeBiblioteca (o);
    if (! elegirObjetivo (o.id)) return;
    ++objetivoVersion;
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void Procesador::getStateInformation (juce::MemoryBlock& destino)
{
    auto estado = ajustes.createCopy();
    estado.removeProperty ("liviano", nullptr);   // el bajo rendimiento es de cada compu: el proyecto no lo lleva
    juce::ValueTree obj ("Objetivo");
    obj.setProperty ("json", grav::Objetivos::aTexto (objetivoBase), nullptr);
    obj.setProperty ("grupo", objetivoBase.grupo, nullptr);
    estado.appendChild (obj, nullptr);
    if (hayRefZona())   // la referencia propia de cada zona: cada curva una sola vez, y qué zonas la usan
    {
        juce::ValueTree rz ("RefsZona");
        juce::StringArray puestas;
        for (int i = 0; i < grav::NZ; ++i)
        {
            const auto& r = refZona[(size_t) i];
            if (! r.hay) continue;
            if (! puestas.contains (r.o.id))
            {
                puestas.add (r.o.id);
                juce::ValueTree ref ("Ref");
                ref.setProperty ("id", r.o.id, nullptr);
                ref.setProperty ("json", grav::Objetivos::aTexto (r.o), nullptr);
                rz.appendChild (ref, nullptr);
            }
            juce::ValueTree z ("Zona");
            z.setProperty ("z", i, nullptr);
            z.setProperty ("ref", r.o.id, nullptr);
            z.setProperty ("nivel", r.nivel, nullptr);
            z.setProperty ("grupo", r.grupo, nullptr);
            rz.appendChild (z, nullptr);
        }
        estado.appendChild (rz, nullptr);
    }
    juce::ValueTree tono ("Tono");
    tono.setProperty ("tema", tonoPuesto, nullptr);
    tono.setProperty ("convertir", convertirTono, nullptr);
    estado.appendChild (tono, nullptr);
    juce::ValueTree shape ("Shape");
    shape.setProperty ("ranura", ranuraActiva, nullptr);
    for (auto& c : ranura) shape.appendChild (grav::aArbol (c), nullptr);
    for (auto& p : aprendido) shape.appendChild (grav::aArbol (p), nullptr);
    estado.appendChild (shape, nullptr);
    if (auto xml = estado.createXml()) copyXmlToBinary (*xml, destino);
}

juce::String Procesador::estadoComoTexto()
{
    juce::MemoryBlock mb;
    getStateInformation (mb);
    if (auto xml = getXmlFromBinary (mb.getData(), (int) mb.getSize())) return xml->toString();
    return {};
}

void Procesador::cargarEstadoDeTexto (const juce::String& texto)
{
    if (auto xml = juce::parseXML (texto))
    {
        juce::MemoryBlock mb;
        copyXmlToBinary (*xml, mb);
        setStateInformation (mb.getData(), (int) mb.getSize());
    }
}

void Procesador::setStateInformation (const void* datos, int tam)
{
    if (auto xml = getXmlFromBinary (datos, tam))
    {
        auto v = juce::ValueTree::fromXml (*xml);
        if (v.hasType ("Ajustes"))
            for (int i = 0; i < v.getNumProperties(); ++i)
                if (v.getPropertyName (i) != juce::Identifier ("liviano"))   // el bajo rendimiento es de esta compu, no del proyecto
                    ajustes.setProperty (v.getPropertyName (i), v.getProperty (v.getPropertyName (i)), nullptr);
        analizador.velocidad = juce::jlimit (0, 2, (int) ajustes.getProperty ("velocidad"));
        // la referencia propia de cada zona (un proyecto que no trae ninguna las saca)
        refZona = {};
        if (const auto rz = v.getChildWithName ("RefsZona"); rz.isValid())
        {
            std::map<juce::String, grav::Objetivo> curvas;
            for (const auto& h : rz)
                if (grav::Objetivo o; h.hasType ("Ref") && grav::Objetivos::deTexto (h.getProperty ("json").toString(), o))
                {
                    o.id = h.getProperty ("id").toString();
                    o.grupo = "referencia";
                    curvas[o.id] = o;
                }
            for (const auto& h : rz)
            {
                if (! h.hasType ("Zona")) continue;
                const int z = (int) h.getProperty ("z", -1);
                const auto cual = curvas.find (h.getProperty ("ref").toString());
                if (z < 0 || z >= grav::NZ || cual == curvas.end()) continue;
                auto& r = refZona[(size_t) z];
                r.hay = true;
                r.o = cual->second;
                r.nivel = (bool) h.getProperty ("nivel", true);
                r.grupo = (int) h.getProperty ("grupo", 0);
            }
        }
        // el objetivo guardado en el proyecto manda; si en esta PC no está, queda en la lista como «de este proyecto»
        grav::Objetivo guardado;
        const auto obj = v.getChildWithName ("Objetivo");
        if (obj.isValid() && grav::Objetivos::deTexto (obj.getProperty ("json").toString(), guardado) && guardado.id.isNotEmpty())
        {
            const int i = objetivos.buscar (guardado.id);
            if (i >= 0) { const auto enLista = objetivos.copia (i); guardado.grupo = enLista.grupo; guardado.muestra = enLista.muestra; }
            else { guardado.grupo = "proyecto"; objetivos.agregarDeProyecto (guardado); }
            if (guardado.muestra) { guardado.tono = -1; guardado.hayFina = false; }   // una curva de muestra no tiene notas
            objetivoBase = guardado;
            ajustes.setProperty ("objetivo", objetivoBase.id, nullptr);
        }
        else elegirObjetivo (ajustes.getProperty ("objetivo").toString());   // un proyecto de la 0.1.0: solo traía el nombre
        // el tono: un proyecto guardado antes de que existiera no pasa nada de tono (suena como sonaba)
        const auto tono = v.getChildWithName ("Tono");
        tonoPuesto = juce::jlimit (-1, 11, (int) tono.getProperty ("tema", -1));
        convertirTono = tono.isValid() && (bool) tono.getProperty ("convertir", true);
        if (const auto shape = v.getChildWithName ("Shape"); shape.isValid() && etapaAprender == 0)
        {
            ranuraActiva = juce::jlimit (0, 1, (int) shape.getProperty ("ranura", 0));
            int nr = 0, np = 0;
            for (const auto& hijo : shape)
            {
                if (hijo.hasType ("Ranura") && nr < 2) grav::deArbol (hijo, ranura[nr++]);
                else if (hijo.hasType ("Parte") && np < grav::PARTES) grav::deArbol (hijo, aprendido[(size_t) np++]);
            }
        }
        armarObjetivo (true);   // con lo aprendido ya leído: de ahí puede salir el tono del tema
        recalcular();
        ++objetivoVersion;
        anunciarObjetivo();
    }
}

juce::AudioProcessorEditor* Procesador::createEditor() { return new Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Procesador(); }
