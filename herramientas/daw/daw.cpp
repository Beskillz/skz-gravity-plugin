// SKZ GRAVITY · DAW de prueba.
// Carga el VST3 ARMADO (desde la carpeta de armado: no instala nada) como lo carga un DAW, con el host de VST3 de JUCE, y comprueba
// que suena igual que el motor de la consola: los proyectos y lo que tiene que salir los deja la consola (sección 14, «daw-*»).
// También: lo que el DAW ve (nombre, fabricante, latencia, parámetros), recién puesto = idéntico, bloques al azar, el proyecto
// guardado por el DAW, el bypass del DAW, dos pistas a la vez, otras frecuencias, el gasto y la ventana adentro del DAW (foto,
// números y los gestos del mouse, con las mismas variables de probar.ps1: no toca nada guardado).
// Uso: skzg-daw <SKZ GRAVITY.vst3> <carpeta de la consola> [carpeta de salida]
//      skzg-daw <plugin.vst3> --cargar [ventana]   (solo carga, abre y cierra la ventana y lo saca: para ver si se cuelga al cerrar)
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <functional>
#include <thread>

namespace
{
juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

void ponerEntorno (const char* nombre, const juce::String& valor)
{
   #if JUCE_WINDOWS
    _putenv_s (nombre, valor.toRawUTF8());
   #else
    setenv (nombre, valor.toRawUTF8(), 1);
   #endif
}

struct Crudo
{
    double sr = 48000.0;
    std::vector<float> l, r;
    int n() const { return (int) l.size(); }
};

bool leerCrudo (const juce::File& f, Crudo& a)
{
    juce::FileInputStream in (f);
    if (! in.openedOk()) return false;
    char marca[4] {};
    if (in.read (marca, 4) != 4 || std::memcmp (marca, "SKZ1", 4) != 0) return false;
    const int n = in.readInt();
    a.sr = in.readDouble();
    if (n <= 0) return false;
    a.l.resize ((size_t) n);
    a.r.resize ((size_t) n);
    const int bytes = n * (int) sizeof (float);
    return in.read (a.l.data(), bytes) == bytes && in.read (a.r.data(), bytes) == bytes;
}

struct Cabezal final : juce::AudioPlayHead
{
    double sr = 48000.0;
    std::atomic<juce::int64> muestras { 0 };
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (true);
        p.setTimeInSamples (muestras.load());
        p.setTimeInSeconds ((double) muestras.load() / sr);
        return p;
    }
};

int fallas = 0;
void linea (bool bien, const juce::String& texto)
{
    if (! bien) ++fallas;
    std::printf ("%s %s\n", bien ? "  ok " : "  MAL", texto.toRawUTF8());
    std::fflush (stdout);
}
void titulo (const char* t) { std::printf ("\n%s\n", t); std::fflush (stdout); }

juce::String comoDiferencia (double d) { return d == 0.0 ? U ("0 (bit a bit)") : juce::String (20.0 * std::log10 (d), 1) + " dBFS"; }

double mayorDiferencia (const Crudo& a, const Crudo& b, int de = 0)
{
    const int n = std::min (a.n(), b.n());
    double m = 0.0;
    for (int i = de; i < n; ++i)
        m = std::max ({ m, std::abs ((double) a.l[(size_t) i] - b.l[(size_t) i]), std::abs ((double) a.r[(size_t) i] - b.r[(size_t) i]) });
    return m;
}

bool finito (const Crudo& a, double& pico)
{
    pico = 0.0;
    for (int i = 0; i < a.n(); ++i)
    {
        const double x = a.l[(size_t) i], y = a.r[(size_t) i];
        if (! std::isfinite (x) || ! std::isfinite (y)) return false;
        pico = std::max ({ pico, std::abs (x), std::abs (y) });
    }
    return true;
}

std::function<int()> fijo (int k) { return [k] { return k; }; }

// Pasa el audio por el plugin en bloques (como el DAW). «segundos» devuelve lo que tardó el plugin.
Crudo pasar (juce::AudioPluginInstance& p, const Crudo& a, int maxBloque, const std::function<int()>& tam, double* segundos = nullptr,
             const std::atomic<bool>* cortar = nullptr, bool alRitmo = false, bool vueltas = false)
{
    Cabezal cab;
    cab.sr = a.sr;
    p.setPlayHead (&cab);
    Crudo o;
    o.sr = a.sr;
    o.l.assign ((size_t) a.n(), 0.0f);
    o.r.assign ((size_t) a.n(), 0.0f);
    juce::AudioBuffer<float> buf (2, maxBloque);
    juce::MidiBuffer midi;
    juce::int64 ticks = 0;
    for (juce::int64 pos = 0;;)
    {
        const int i = (int) (pos % a.n());
        if (! vueltas && pos >= a.n()) break;
        if (cortar != nullptr && cortar->load()) break;
        const int k = juce::jlimit (1, std::min (maxBloque, a.n() - i), tam());
        buf.setSize (2, k, false, false, true);
        std::copy (a.l.begin() + i, a.l.begin() + i + k, buf.getWritePointer (0));
        std::copy (a.r.begin() + i, a.r.begin() + i + k, buf.getWritePointer (1));
        cab.muestras = pos;
        const auto t0 = juce::Time::getHighResolutionTicks();
        p.processBlock (buf, midi);
        ticks += juce::Time::getHighResolutionTicks() - t0;
        midi.clear();
        std::copy (buf.getReadPointer (0), buf.getReadPointer (0) + k, o.l.begin() + i);
        std::copy (buf.getReadPointer (1), buf.getReadPointer (1) + k, o.r.begin() + i);
        pos += k;
        if (alRitmo) juce::Thread::sleep (juce::jmax (1, (int) (1000.0 * k / a.sr)));
    }
    p.setPlayHead (nullptr);
    if (segundos != nullptr) *segundos = juce::Time::highResolutionTicksToSeconds (ticks);
    return o;
}

// El proyecto guardado por la consola, envuelto como lo guarda un DAW que usa VST3 (el estado del componente, en base64).
void ponerEstado (juce::AudioPluginInstance& p, const juce::MemoryBlock& estado)
{
    juce::XmlElement x ("VST3PluginState");
    x.createNewChildElement ("IComponent")->addTextElement (estado.toBase64Encoding());
    juce::MemoryBlock m;
    juce::AudioProcessor::copyXmlToBinary (x, m);
    p.setStateInformation (m.getData(), (int) m.getSize());
}

struct Caso
{
    juce::String nombre;
    juce::MemoryBlock estado;
    Crudo sale;
};
}

int correr (int argc, char** argv)
{
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (juce::String::fromUTF8 (argv[i]));
    if (args.size() < 2) { std::printf ("uso: skzg-daw <SKZ GRAVITY.vst3> <carpeta de la consola> [carpeta de salida]\n       skzg-daw <plugin.vst3> --cargar [ventana]\n"); return 2; }
    const auto aca = juce::File::getCurrentWorkingDirectory();
    if (args[1] == "--cargar")   // solo cargar, pasar un segundo de silencio y sacar (para comparar el cierre con otros plugins)
    {
        // Que SKZ GRAVITY y SKZ COSMOS no guarden nada: sin esto, COSMOS reescribía sus ajustes de la PC al cerrar la ventana
        // (08/12/2026). SKZ_CAPTURA los pone en modo prueba; SKZ_ESPERA larga para que no saquen la foto. Los plugins de otras
        // marcas no hacen caso a estas variables: pueden escribir sus propios cachés.
        const auto temporal = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("skzg-daw-cargar");
        temporal.createDirectory();
        ponerEntorno ("SKZ_CAPTURA", temporal.getChildFile ("no-usar.png").getFullPathName());
        ponerEntorno ("SKZ_ESPERA", "600");
        ponerEntorno ("SKZ_FIX_CARPETA", temporal.getChildFile ("fix").getFullPathName());
        if (juce::SystemStats::getEnvironmentVariable ("SKZ_GRAVITY_CARPETA", {}).isEmpty())
            ponerEntorno ("SKZ_GRAVITY_CARPETA", temporal.getChildFile ("ajustes").getFullPathName());
        juce::VST3PluginFormat f;
        juce::OwnedArray<juce::PluginDescription> t;
        f.findAllTypesForFile (t, aca.getChildFile (args[0]).getFullPathName());
        if (t.isEmpty()) { std::printf ("no lo encuentro\n"); return 1; }
        juce::String error;
        auto p = f.createInstanceFromDescription (*t[0], 48000.0, 512, error);
        if (p == nullptr) { std::printf ("no carga: %s\n", error.toRawUTF8()); return 1; }
        p->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        for (int i = 0; i < 94; ++i) { b.clear(); p->processBlock (b, m); }
        if (args.size() > 2 && args[2] == "ventana")
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorAndMakeActive());
            juce::DocumentWindow w ("prueba", juce::Colours::black, 0);
            w.setUsingNativeTitleBar (true);
            if (ed != nullptr) w.setContentNonOwned (ed.get(), true);
            w.setTopLeftPosition (60, 60);
            w.setVisible (true);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);
            w.clearContentComponent();
        }
        p->releaseResources();
        p.reset();
        std::printf ("  ... %s cargado y sacado\n", t[0]->name.toRawUTF8());
        std::fflush (stdout);
        return 0;
    }
    const juce::File vst3 = aca.getChildFile (args[0]), consola = aca.getChildFile (args[1]);
    const juce::File salida = args.size() > 2 ? aca.getChildFile (args[2]) : consola.getChildFile ("daw");
    salida.createDirectory();
    // nada de lo que haga el plugin queda guardado en la PC (las mismas variables que usa probar.ps1)
    ponerEntorno ("SKZ_GRAVITY_CARPETA", salida.getChildFile ("ajustes").getFullPathName());
    ponerEntorno ("SKZ_FIX_CARPETA", salida.getChildFile ("fix").getFullPathName());
    ponerEntorno ("SKZ_CAPTURA", salida.getChildFile ("ventana.png").getFullPathName());
    ponerEntorno ("SKZ_VOLCAR", salida.getChildFile ("ventana.json").getFullPathName());
    ponerEntorno ("SKZ_ESPERA", "8");
    ponerEntorno ("SKZ_GESTOS", "1");
    salida.getChildFile ("ventana.png").deleteFile();
    salida.getChildFile ("ventana.json").deleteFile();

    Crudo entrada;
    if (! leerCrudo (consola.getChildFile ("daw-entrada.f32"), entrada)) { std::printf ("falta daw-entrada.f32 (correr antes la consola)\n"); return 2; }
    std::vector<Caso> casos;
    for (const char* n : { "shape-40", "todo" })
    {
        Caso c;
        c.nombre = n;
        if (! consola.getChildFile (juce::String ("daw-") + n + ".estado").loadFileAsData (c.estado)
            || ! leerCrudo (consola.getChildFile (juce::String ("daw-") + n + ".f32"), c.sale)) { std::printf ("falta el caso %s\n", n); return 2; }
        casos.push_back (std::move (c));
    }
    const double sr = entrada.sr;
    std::printf ("SKZ GRAVITY · DAW de prueba · %s · %.1f s a %.0f Hz\n", vst3.getFullPathName().toRawUTF8(), entrada.n() / sr, sr);

    juce::VST3PluginFormat formato;
    juce::OwnedArray<juce::PluginDescription> tipos;
    formato.findAllTypesForFile (tipos, vst3.getFullPathName());
    if (tipos.isEmpty()) { std::printf ("el DAW no encuentra el plugin en %s\n", vst3.getFullPathName().toRawUTF8()); return 1; }
    const auto desc = *tipos[0];
    auto crear = [&] (double frecuencia, int bloque) -> std::unique_ptr<juce::AudioPluginInstance>
    {
        juce::String error;
        auto p = formato.createInstanceFromDescription (desc, frecuencia, bloque, error);
        if (p == nullptr) { linea (false, "no se pudo cargar: " + error); return nullptr; }
        juce::AudioProcessor::BusesLayout estereo;
        estereo.inputBuses.add (juce::AudioChannelSet::stereo());
        estereo.outputBuses.add (juce::AudioChannelSet::stereo());
        p->setBusesLayout (estereo);
        return p;
    };
    auto preparar = [] (juce::AudioPluginInstance& p, double frecuencia, int bloque)
    {
        p.prepareToPlay (frecuencia, bloque);
    };

    // ───── 1. Lo que ve el DAW ─────
    titulo ("1. Lo que ve el DAW al buscar plugins");
    {
        linea (tipos.size() == 1, juce::String (tipos.size()) + U (" plugin en el archivo: «") + desc.name + U ("» de «") + desc.manufacturerName + U ("», versión ")
                                      + desc.version + U (", categoría «") + desc.category + U ("»"));
        linea (desc.name == "SKZ GRAVITY" && desc.manufacturerName == "SKZ MACHINES", U ("nombre y fabricante como tienen que figurar en el DAW"));
        auto p = crear (sr, 512);
        if (p == nullptr) return 1;
        linea (! desc.isInstrument && p->getMainBusNumInputChannels() == 2 && p->getMainBusNumOutputChannels() == 2,
               U ("efecto estéreo, no instrumento (entra ") + juce::String (p->getMainBusNumInputChannels()) + ", sale " + juce::String (p->getMainBusNumOutputChannels()) + ")");
        preparar (*p, sr, 512);
        juce::StringArray nombres;
        for (auto* q : p->getParameters()) nombres.add (q->getName (40));
        linea (p->getLatencySamples() == 0, U ("latencia que le avisa al DAW: ") + juce::String (p->getLatencySamples()) + " muestras");
        linea (p->getTailLengthSeconds() == 0.0, U ("cola después de parar: ") + juce::String (p->getTailLengthSeconds()) + " s");
        linea (p->getBypassParameter() != nullptr, U ("parámetros que ve el DAW: ") + juce::String (nombres.size()) + " (" + nombres.joinIntoString (", ")
                                                     + U (") · el bypass del DAW existe"));
        p->releaseResources();
    }

    // ───── 2. Recién puesto ─────
    titulo ("2. Recién puesto en una pista: sale lo mismo que entra");
    {
        auto p = crear (sr, 512);
        preparar (*p, sr, 512);
        const Crudo o = pasar (*p, entrada, 512, fijo (512));
        const double d = mayorDiferencia (entrada, o);
        linea (d == 0.0, U ("bloques de 512: ") + comoDiferencia (d));
        juce::Random azar (20261208);
        preparar (*p, sr, 2048);
        const Crudo o2 = pasar (*p, entrada, 2048, [&azar] { return 1 + azar.nextInt (2047); });
        const double d2 = mayorDiferencia (entrada, o2);
        linea (d2 == 0.0, U ("bloques al azar de 1 a 2047 (como FL Studio): ") + comoDiferencia (d2));
    }

    // ───── 3. Con el proyecto de la consola ─────
    titulo ("3. Con el proyecto guardado por la consola: el VST3 suena igual que el motor");
    for (const auto& c : casos)
    {
        auto p = crear (sr, 512);
        ponerEstado (*p, c.estado);
        preparar (*p, sr, 512);
        const Crudo o = pasar (*p, entrada, 512, fijo (512));
        const double d = mayorDiferencia (c.sale, o);
        linea (d < 1.0e-6, U ("«") + c.nombre + U ("», bloques de 512: ") + comoDiferencia (d) + U (" contra el motor (cambia ")
                                + comoDiferencia (mayorDiferencia (entrada, o)) + U (" contra lo que entra)"));
        juce::Random azar (7);
        preparar (*p, sr, 2048);
        const Crudo o2 = pasar (*p, entrada, 2048, [&azar] { return 1 + azar.nextInt (2047); });
        const double d2 = mayorDiferencia (c.sale, o2);
        linea (d2 < 1.0e-6, U ("«") + c.nombre + U ("», bloques al azar: ") + comoDiferencia (d2));
    }
    {
        // el orden al revés (primero prepara, después abre el proyecto), como hacen algunos DAW
        auto p = crear (sr, 512);
        preparar (*p, sr, 512);
        ponerEstado (*p, casos[1].estado);
        const Crudo o = pasar (*p, entrada, 512, fijo (512));
        const double d = mayorDiferencia (casos[1].sale, o), dDespues = mayorDiferencia (casos[1].sale, o, (int) (sr * 0.1));
        linea (dDespues < 1.0e-6, U ("primero preparado y después el proyecto: ") + comoDiferencia (d) + U (" en el arranque, ")
                                      + comoDiferencia (dDespues) + U (" desde los 0,1 s"));
    }

    // ───── 4. El DAW guarda el proyecto ─────
    titulo ("4. El DAW guarda el proyecto y lo abre en otra pista: suena igual");
    {
        auto a = crear (sr, 512);
        ponerEstado (*a, casos[1].estado);
        preparar (*a, sr, 512);
        juce::MemoryBlock delDaw;
        a->getStateInformation (delDaw);
        auto b = crear (sr, 512);
        b->setStateInformation (delDaw.getData(), (int) delDaw.getSize());
        preparar (*b, sr, 512);
        const Crudo o = pasar (*b, entrada, 512, fijo (512));
        const double d = mayorDiferencia (casos[1].sale, o);
        linea (d < 1.0e-6, U ("proyecto del DAW (") + juce::String ((int) delDaw.getSize()) + " bytes) en otra pista: " + comoDiferencia (d));
    }

    // ───── 5. Bypass del DAW ─────
    titulo ("5. El bypass del DAW: sale lo mismo que entra");
    {
        auto p = crear (sr, 512);
        ponerEstado (*p, casos[1].estado);
        preparar (*p, sr, 512);
        auto* bp = p->getBypassParameter();
        if (bp != nullptr) bp->setValueNotifyingHost (1.0f);
        const Crudo o = pasar (*p, entrada, 512, fijo (512));
        const double d = mayorDiferencia (entrada, o);
        linea (bp != nullptr && d == 0.0, U ("con el bypass del DAW prendido: ") + comoDiferencia (d));
        if (bp != nullptr) bp->setValueNotifyingHost (0.0f);
        const Crudo o2 = pasar (*p, entrada, 512, fijo (512));
        double picoSale = 0.0;
        const bool bien = finito (o2, picoSale);
        const double cambia = mayorDiferencia (entrada, o2, (int) (sr * 0.5)), contraMotor = mayorDiferencia (casos[1].sale, o2, (int) (sr * 0.5));
        linea (bien && cambia > 1.0e-3 && contraMotor < 1.0e-6, U ("al apagarlo vuelve a procesar: contra el motor ") + comoDiferencia (contraMotor) + U (" desde los 0,5 s"));
    }

    // ───── 6. Dos pistas a la vez ─────
    titulo ("6. Dos pistas a la vez (cada una con su ajuste, en dos hilos)");
    {
        auto a = crear (sr, 512), b = crear (sr, 512);
        ponerEstado (*a, casos[0].estado);
        ponerEstado (*b, casos[1].estado);
        preparar (*a, sr, 512);
        preparar (*b, sr, 512);
        Crudo oa, ob;
        std::thread ta ([&] { oa = pasar (*a, entrada, 512, fijo (512)); });
        std::thread tb ([&] { ob = pasar (*b, entrada, 512, fijo (512)); });
        ta.join();
        tb.join();
        const double da = mayorDiferencia (casos[0].sale, oa), db = mayorDiferencia (casos[1].sale, ob);
        linea (da < 1.0e-6 && db < 1.0e-6, U ("«") + casos[0].nombre + "»: " + comoDiferencia (da) + U (" · «") + casos[1].nombre + "»: " + comoDiferencia (db));
    }

    // ───── 7. Otras frecuencias ─────
    titulo ("7. Otras frecuencias de muestreo (el mismo proyecto)");
    {
        double picoEntra = 0.0;
        finito (entrada, picoEntra);
        for (double f : { 44100.0, 96000.0 })
        {
            auto p = crear (f, 512);
            ponerEstado (*p, casos[1].estado);
            preparar (*p, f, 512);
            Crudo e = entrada;
            e.sr = f;
            const Crudo o = pasar (*p, e, 512, fijo (512));
            double picoSale = 0.0;
            const bool bien = finito (o, picoSale);
            const double cambia = mayorDiferencia (e, o);
            linea (bien && cambia > 1.0e-3 && picoSale < picoEntra * 4.0, juce::String (f / 1000.0, 1) + U (" kHz: procesa (cambia ") + comoDiferencia (cambia)
                                                                              + U ("), sin valores rotos, pico ") + comoDiferencia (picoSale));
        }
    }

    // ───── 8. Gasto ─────
    titulo ("8. Gasto del hilo del audio (el VST3, con el proyecto más pesado)");
    {
        auto p = crear (sr, 512);
        ponerEstado (*p, casos[1].estado);
        preparar (*p, sr, 512);
        double seg = 0.0;
        pasar (*p, entrada, 512, fijo (512), &seg);
        const double pct = 100.0 * seg / (entrada.n() / sr);
        linea (pct < 5.0, juce::String (pct, 2) + U (" % de un núcleo (centro y costados, armónicos 4× y BAJO ADELANTE)"));
    }

    // ───── 9. La ventana adentro del DAW ─────
    titulo ("9. La ventana adentro del DAW (foto, números y gestos del mouse, sonando)");
    {
        auto p = crear (sr, 512);
        ponerEstado (*p, casos[0].estado);
        preparar (*p, sr, 512);
        std::atomic<bool> cortar { false };
        std::thread sonando ([&] { pasar (*p, entrada, 512, fijo (512), nullptr, &cortar, true, true); });
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorAndMakeActive());
            linea (ed != nullptr, ed != nullptr ? U ("la ventana abre: ") + juce::String (ed->getWidth()) + U (" × ") + juce::String (ed->getHeight()) : U ("la ventana no abre"));
            if (ed != nullptr)
            {
                juce::DocumentWindow w ("SKZ GRAVITY · DAW de prueba", juce::Colours::black, 0);
                w.setUsingNativeTitleBar (true);
                w.setContentNonOwned (ed.get(), true);
                w.setTopLeftPosition (60, 60);
                w.setVisible (true);
                const auto foto = salida.getChildFile ("ventana.png"), datos = salida.getChildFile ("ventana.json");
                while (! (foto.existsAsFile() && datos.existsAsFile()) && juce::Time::getMillisecondCounterHiRes() - t0 < 60000.0)
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
                juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
                linea (foto.existsAsFile(), U ("la ventana sacó su foto: ") + foto.getFullPathName());
                if (auto v = juce::JSON::parse (datos); v.isObject())
                {
                    const auto sh = v.getProperty ("shape", {});
                    const auto g = sh.getProperty ("gestos", {});
                    const int total = g.getProperty ("total", 0), mal = g.getProperty ("mal", -1);
                    linea ((bool) v.getProperty ("hay", false), U ("mide adentro del DAW: «") + v.getProperty ("frase", "").toString() + U ("»"));
                    linea ((bool) sh.getProperty ("hay", false), U ("SHAPE viene aprendido del proyecto (") + juce::String ((double) sh.getProperty ("segundosAprendidos", 0.0), 1) + " s)");
                    linea (total > 0 && mal == 0, U ("gestos del mouse y botones adentro del DAW: ") + juce::String (total - juce::jmax (0, mal)) + " de " + juce::String (total) + " bien");
                }
                else linea (false, U ("la ventana no dejó sus números"));
                w.clearContentComponent();
            }
        }
        // abrir y cerrar la ventana varias veces, sonando (como quien la mira y la cierra)
        int abrio = 0;
        for (int i = 0; i < 5; ++i)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorAndMakeActive());
            if (ed == nullptr) continue;
            juce::DocumentWindow w ("SKZ GRAVITY", juce::Colours::black, 0);
            w.setUsingNativeTitleBar (true);
            w.setContentNonOwned (ed.get(), true);
            w.setTopLeftPosition (60, 60);
            w.setVisible (true);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
            w.clearContentComponent();
            ++abrio;
        }
        linea (abrio == 5, U ("abrir y cerrar la ventana 5 veces sonando: ") + juce::String (abrio) + U (" de 5, sin caerse"));
        std::printf ("  ... cortando el audio\n"); std::fflush (stdout);
        cortar = true;
        sonando.join();
        std::printf ("  ... audio cortado, saco el plugin\n"); std::fflush (stdout);
        p.reset();
        std::printf ("  ... plugin sacado\n"); std::fflush (stdout);
    }

    std::printf ("\n%s\n", fallas == 0 ? "TODO BIEN" : (juce::String (fallas) + " cosas MAL").toRawUTF8());
    std::fflush (stdout);
    return fallas == 0 ? 0 : 1;
}

int main (int argc, char** argv)
{
    int r = 2;
    {
        juce::ScopedJuceInitialiser_GUI juceVivo;
        r = correr (argc, argv);
        // como un DAW de verdad: los mensajes siguen corriendo un rato después de sacar el plugin, antes de cerrar
        if (juce::SystemStats::getEnvironmentVariable ("SKZ_DAW_ESPERA_CIERRE", "1") == "1")
            juce::MessageManager::getInstance()->runDispatchLoopUntil (1000);
        std::printf ("  ... cerrando JUCE\n");
        std::fflush (stdout);
    }
    std::printf ("  ... JUCE cerrado\n");
    std::fflush (stdout);
    return r;
}
