// SKZ GRAVITY · el programa de pruebas (consola).
// Pasa audio por el MISMO procesador del plugin (sin ventana ni placa de sonido), como lo haría un DAW, y saca números:
//   intacto sin aprender · aprender · respuesta de SHAPE contra lo pedido · SIN / apagado / cantidad 0 = idéntico · sin clics ·
//   AUTO GAIN · mismo resultado con otros tamaños de bloque · guardar y abrir el proyecto · drop y break · armónicos · gasto.
// No toca nada guardado: todo lo que escribe va a la carpeta de salida.
// Uso: skzg-prueba <tema.wav> <carpeta de salida> [objetivo] [desde hasta]
//   «desde hasta» (segundos): dónde está el drop. Las pruebas se hacen con ese tramo; si antes hay 4 s o más (una intro), se
//   usa además como break de verdad.
#include "../../src/Procesador.h"
#include "../../src/Soporte.h"
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace
{
using grav::NB;
using grav::NZ;
const double PI = juce::MathConstants<double>::pi;

juce::String U (const char* s) { return juce::String::fromUTF8 (s); }
double aDb (double x) { return x > 0.0 ? 20.0 * std::log10 (x) : -400.0; }

void ponerEntorno (const char* nombre, const juce::String& valor)
{
   #if JUCE_WINDOWS
    _putenv_s (nombre, valor.toRawUTF8());
   #else
    setenv (nombre, valor.toRawUTF8(), 1);
   #endif
}

// El DAW de mentira: le dice al plugin que está sonando y en qué muestra va.
struct Cabezal final : juce::AudioPlayHead
{
    double sr = 48000.0;
    juce::int64 muestras = 0;
    bool sonando = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (sonando);
        p.setTimeInSamples (muestras);
        p.setTimeInSeconds ((double) muestras / sr);
        return p;
    }
};

struct Audio
{
    double sr = 48000.0;
    std::vector<float> l, r;
    int n() const { return (int) l.size(); }
    void largo (int k) { l.assign ((size_t) k, 0.0f); r.assign ((size_t) k, 0.0f); }
};

bool leer (const juce::File& f, Audio& a)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr) return false;
    const int n = (int) rd->lengthInSamples;
    juce::AudioBuffer<float> b (2, n);
    rd->read (&b, 0, n, 0, true, true);
    a.sr = rd->sampleRate;
    const int cr = rd->numChannels > 1 ? 1 : 0;
    a.l.assign (b.getReadPointer (0), b.getReadPointer (0) + n);
    a.r.assign (b.getReadPointer (cr), b.getReadPointer (cr) + n);
    return n > 0;
}

bool escribir (const juce::File& f, const Audio& a)
{
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> salida = f.createOutputStream();
    if (salida == nullptr) return false;
    juce::WavAudioFormat wav;
    auto w = wav.createWriterFor (salida, juce::AudioFormatWriterOptions().withSampleRate (a.sr).withNumChannels (2).withBitsPerSample (32)
                                              .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
    if (w == nullptr) return false;
    const float* canales[2] { a.l.data(), a.r.data() };
    return w->writeFromFloatArrays (canales, 2, a.n());
}

// Audio crudo para el DAW de prueba (herramientas\daw): «SKZ1», muestras, frecuencia; después L entero y R entero, en float.
bool escribirCrudo (const juce::File& f, const Audio& a)
{
    f.deleteFile();
    juce::FileOutputStream o (f);
    if (! o.openedOk()) return false;
    o.write ("SKZ1", 4);
    o.writeInt (a.n());
    o.writeDouble (a.sr);
    o.write (a.l.data(), (size_t) a.n() * sizeof (float));
    o.write (a.r.data(), (size_t) a.n() * sizeof (float));
    return ! o.getStatus().failed();
}

double mayorDiferencia (const Audio& a, const Audio& b, int de = 0, int hasta = -1)
{
    const int n = std::min (a.n(), b.n());
    if (hasta < 0 || hasta > n) hasta = n;
    double m = 0.0;
    for (int i = de; i < hasta; ++i)
        m = std::max ({ m, std::abs ((double) a.l[(size_t) i] - b.l[(size_t) i]), std::abs ((double) a.r[(size_t) i] - b.r[(size_t) i]) });
    return m;
}
juce::String comoDiferencia (double d) { return d == 0.0 ? juce::String ("0 (bit a bit)") : juce::String (aDb (d), 1) + " dBFS"; }

double pico (const Audio& a)
{
    double m = 0.0;
    for (int i = 0; i < a.n(); ++i) m = std::max ({ m, (double) std::abs (a.l[(size_t) i]), (double) std::abs (a.r[(size_t) i]) });
    return m;
}

// El volumen con la ponderación K (como los LUFS, sin la compuerta): sirve para comparar entrada y salida del mismo tramo.
double volumenK (const Audio& a)
{
    double suma = 0.0;
    for (int c = 0; c < 2; ++c)
    {
        grav::Biquad pre, rlb;
        pre.poner (grav::kPre (a.sr));
        rlb.poner (grav::kRlb (a.sr));
        const auto& x = c == 0 ? a.l : a.r;
        double s = 0.0;
        for (float v : x) { const double y = rlb (pre (v)); s += y * y; }
        suma += s / std::max (1, a.n());
    }
    return -0.691 + 10.0 * std::log10 (suma + 1.0e-30);
}

// La segunda diferencia más grande entre muestras: un clic (un salto) la dispara; un sonido suave la deja chica.
double segundaDiferencia (const std::vector<float>& x, int de, int hasta)
{
    double m = 0.0;
    for (int i = std::max (2, de); i < std::min ((int) x.size(), hasta); ++i)
        m = std::max (m, std::abs ((double) x[(size_t) i] - 2.0 * x[(size_t) i - 1] + x[(size_t) i - 2]));
    return m;
}

// La respuesta (dB) en el centro de cada banda, sacada de una respuesta al impulso de amplitud «amp».
grav::Curva respuestaDe (const std::vector<double>& h, double sr, double amp)
{
    grav::Curva out {};
    for (int b = 0; b < NB; ++b)
    {
        if (grav::fc (b) >= 0.499 * sr) continue;
        const double w = 2.0 * PI * grav::fc (b) / sr, cw = std::cos (w), sw = std::sin (w);
        double re = 0.0, im = 0.0, c = 1.0, s = 0.0;
        for (double v : h)
        {
            re += v * c;
            im -= v * s;
            const double c2 = c * cw - s * sw;
            s = s * cw + c * sw;
            c = c2;
        }
        out[(size_t) b] = (float) (10.0 * std::log10 ((re * re + im * im) / (amp * amp) + 1.0e-30));
    }
    return out;
}

Audio filtrar (const Audio& a, const std::vector<std::array<double, 5>>& etapas, double ganancia = 1.0)
{
    Audio o = a;
    for (int c = 0; c < 2; ++c)
    {
        auto& x = c == 0 ? o.l : o.r;
        for (const auto& e : etapas)
        {
            grav::Biquad f;
            f.poner (e);
            for (auto& v : x) v = (float) f (v);
        }
        for (auto& v : x) v = (float) (v * ganancia);
    }
    return o;
}
std::array<double, 5> campana (double sr, double f, double q, double gDb)
{
    const double w = 2.0 * PI * f / sr;
    return grav::coefCampana (std::cos (w), std::sin (w) / (2.0 * q), gDb);
}

Audio recortar (const Audio& a, double de, double hasta)
{
    Audio o;
    o.sr = a.sr;
    const int i0 = juce::jlimit (0, a.n(), (int) std::lround (de * a.sr)), i1 = juce::jlimit (i0, a.n(), (int) std::lround (hasta * a.sr));
    o.l.assign (a.l.begin() + i0, a.l.begin() + i1);
    o.r.assign (a.r.begin() + i0, a.r.begin() + i1);
    return o;
}

template <typename V> juce::var lista (const V& v)
{
    juce::Array<juce::var> a;
    for (auto x : v) a.add (juce::roundToInt ((double) x * 1000.0) / 1000.0);
    return a;
}

// Un procesador con su DAW de mentira.
struct Banco
{
    Procesador p;
    Cabezal cab;
    double sr;
    juce::AudioBuffer<float> buf;
    juce::MidiBuffer midi;

    explicit Banco (double sr_) : sr (sr_)
    {
        cab.sr = sr;
        p.setPlayHead (&cab);
        preparar();
    }
    void preparar (int bloque = 512)
    {
        p.setPlayConfigDetails (2, 2, sr, bloque);
        p.prepareToPlay (sr, bloque);
        cab.muestras = 0;
    }
    // Pasa «n» muestras de «a» desde «de» (si se termina, da la vuelta). Devuelve los segundos que tardó el plugin.
    double pasar (const Audio& a, juce::int64 de, int n, Audio* sale, const std::function<int()>& tam,
                  bool alRitmo = false, const std::function<void (int)>& entre = {}, bool apagado = false)
    {
        if (sale != nullptr) { sale->sr = sr; sale->largo (n); }
        juce::int64 ticks = 0;
        for (int i = 0; i < n;)
        {
            const int k = juce::jlimit (1, n - i, tam());
            buf.setSize (2, k, false, false, true);
            float* bl = buf.getWritePointer (0);
            float* br = buf.getWritePointer (1);
            for (int j = 0; j < k; ++j) { const auto q = (size_t) ((de + i + j) % a.n()); bl[j] = a.l[q]; br[j] = a.r[q]; }
            cab.muestras = de + i;
            const auto t0 = juce::Time::getHighResolutionTicks();
            if (apagado) p.processBlockBypassed (buf, midi); else p.processBlock (buf, midi);
            ticks += juce::Time::getHighResolutionTicks() - t0;
            if (sale != nullptr) { std::copy (bl, bl + k, sale->l.begin() + i); std::copy (br, br + k, sale->r.begin() + i); }
            i += k;
            if (alRitmo) while (! p.analizador.alDia()) juce::Thread::sleep (1);
            if (entre) entre (i);
        }
        return juce::Time::highResolutionTicksToSeconds (ticks);
    }
    Audio entero (const Audio& a, int bloque = 512)
    {
        Audio o;
        preparar (bloque);
        pasar (a, 0, a.n(), &o, [bloque] { return bloque; });
        return o;
    }
    // Aprende un tramo (como apretar APRENDER y dejar sonar). Devuelve los segundos de audio que le llevó; 0 si no pudo.
    double aprender (const Audio& a, int parte, juce::int64 de = 0)
    {
        preparar();
        p.aprender (parte);
        juce::int64 pos = de;
        const int paso = 512;
        while (p.aprendiendo() >= 0 && pos - de < (juce::int64) (sr * 120.0))
        {
            pasar (a, pos, paso, nullptr, [paso] { return paso; }, true);
            pos += paso;
            p.pulsoAprender();
            if (p.calibrando()) juce::Thread::sleep (2);
        }
        return p.aprendido[(size_t) juce::jlimit (0, grav::PARTES - 1, parte)].a.hay ? (double) (pos - de) / sr : 0.0;
    }
};

std::function<int()> fijo (int k) { return [k] { return k; }; }

int fallas = 0;
void linea (bool bien, const juce::String& texto)
{
    if (! bien) ++fallas;
    std::printf ("%s %s\n", bien ? "  ok " : "  MAL", texto.toRawUTF8());
    std::fflush (stdout);
}
void titulo (const char* t) { std::printf ("\n%s\n", t); std::fflush (stdout); }
juce::String num (double v, int dec = 2) { return juce::String (v, dec); }

// Los armónicos solos: ¿aparecen frecuencias falsas (que no son múltiplos de la nota)? Una nota pura en lo más alto de la zona de
// donde saca cada generador (el peor caso), con cada forma de deformar.
juce::var probarFalsos (double sr)
{
    juce::Array<juce::var> filas;
    const int orden = 16, N = 1 << orden, rodaje = 16384;
    juce::dsp::FFT fft (orden);
    std::vector<float> datos ((size_t) N * 2), y ((size_t) (N + rodaje));
    const grav::PlanShape fabrica;
    static const char* tipos[3] { "pares", "impares", "mezcla" };
    double peor = -400.0;
    for (int g = 0; g < grav::NG; ++g)
        for (int tipo = 0; tipo < 3; ++tipo)
        {
            const auto ba = grav::bandaArm (g);
            const double f = std::min (ba.fuenteA, 0.45 * sr) * 0.95, amp = 0.25;
            grav::Generador gen;
            gen.preparar (sr, g);
            const float norm = (float) (1.0 / (3.0 * amp / std::sqrt (2.0)));
            float x[grav::Generador::MAXN];
            for (int i = 0; i < N + rodaje; i += grav::Generador::MAXN)
            {
                for (int j = 0; j < grav::Generador::MAXN; ++j) x[j] = (float) (amp * std::sin (2.0 * PI * f * (i + j) / sr));
                const float* in[2] { x, x };
                auto bloque = gen.subir (in, grav::Generador::MAXN, norm);
                grav::Generador::deformar (bloque, tipo, fabrica.armFuerza[(size_t) g], 0.0f);
                gen.bajar (bloque, grav::Generador::MAXN);
                std::copy (gen.salida (0), gen.salida (0) + grav::Generador::MAXN, y.begin() + i);
            }
            for (int i = 0; i < N; ++i)
            {
                const double t = 2.0 * PI * i / N;
                const double v = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2.0 * t) - 0.01168 * std::cos (3.0 * t);
                datos[(size_t) i] = (float) (y[(size_t) (i + rodaje)] * v);
            }
            std::fill (datos.begin() + N, datos.end(), 0.0f);
            fft.performFrequencyOnlyForwardTransform (datos.data());
            std::vector<char> esArmonico ((size_t) N / 2, 0);
            for (int k = 1; k * f < sr / 2.0 + f; ++k)
            {
                const int bin = (int) std::lround (k * f * N / sr);
                for (int q = bin - 10; q <= bin + 10; ++q) if (q >= 0 && q < N / 2) esArmonico[(size_t) q] = 1;
            }
            double verdadero = 0.0, falso = 0.0, fFalso = 0.0;
            for (int q = 12; q < N / 2; ++q)
            {
                const double m = datos[(size_t) q];
                if (esArmonico[(size_t) q]) verdadero = std::max (verdadero, m);
                else if (m > falso) { falso = m; fFalso = q * sr / N; }
            }
            const double rel = aDb (falso / std::max (1.0e-30, verdadero));
            peor = std::max (peor, rel);
            auto* o = new juce::DynamicObject();
            o->setProperty ("zona", grav::zonas()[(size_t) ba.zona].es);
            o->setProperty ("tipo", tipos[tipo]);
            o->setProperty ("nota", juce::roundToInt (f));
            o->setProperty ("falsoDb", juce::roundToInt (rel * 10.0) / 10.0);
            o->setProperty ("falsoHz", juce::roundToInt (fFalso));
            filas.add (juce::var (o));
        }
    auto* r = new juce::DynamicObject();
    r->setProperty ("peorDb", peor);
    r->setProperty ("filas", filas);
    linea (peor < -80.0, U ("frecuencias falsas (nota pura, 18 casos): la más fuerte queda ") + num (peor, 1) + U (" dB debajo del armónico más fuerte"));
    return juce::var (r);
}
} // namespace

int main (int argc, char** argv)
{
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (juce::String::fromUTF8 (argv[i]));
    if (args.size() < 2) { std::printf ("uso: skzg-prueba <tema.wav> <carpeta de salida> [objetivo] [desde hasta]\n"); return 2; }
    const auto aca = juce::File::getCurrentWorkingDirectory();
    const juce::File carpeta = aca.getChildFile (args[1]);
    carpeta.createDirectory();
    ponerEntorno ("SKZ_GRAVITY_CARPETA", carpeta.getChildFile ("ajustes").getFullPathName());
    ponerEntorno ("SKZ_CAPTURA", "1");
    juce::ScopedJuceInitialiser_GUI juceVivo;

    Audio completo;
    if (! leer (aca.getChildFile (args[0]), completo)) { std::printf ("no pude leer el tema\n"); return 2; }
    const double sr = completo.sr;
    const double dropDe = args.size() > 4 ? args[3].getDoubleValue() : 0.0, dropA = args.size() > 4 ? args[4].getDoubleValue() : completo.n() / sr;
    const Audio tema = recortar (completo, dropDe, dropA);
    if (tema.n() < (int) (sr * 8.0)) { std::printf ("el tramo es muy corto\n"); return 2; }
    const juce::String idObjetivo = args.size() > 2 ? args[2] : juce::String ("peak");
    auto* raiz = new juce::DynamicObject();
    juce::var raizVar (raiz);
    raiz->setProperty ("tema", args[0]);
    raiz->setProperty ("sr", sr);
    raiz->setProperty ("segundos", tema.n() / sr);
    raiz->setProperty ("dropDe", dropDe);
    raiz->setProperty ("dropA", dropA);
    std::printf ("SKZ GRAVITY %s · pruebas · %s · %.0f Hz · drop de %.1f a %.1f s (de %.1f) · objetivo %s\n", SKZ_VERSION,
                 juce::File (args[0]).getFileName().toRawUTF8(), sr, dropDe, dropA, completo.n() / sr, idObjetivo.toRawUTF8());

    // ───── 1. Sin aprender nada: el audio sale tal cual ─────
    titulo ("1. Recién puesto (sin aprender)");
    {
        Banco b (sr);
        b.p.elegirObjetivo (idObjetivo);
        const Audio o = b.entero (tema);
        const double d = mayorDiferencia (tema, o);
        linea (d == 0.0, U ("sale idéntico a lo que entra: diferencia ") + comoDiferencia (d));
        linea (b.p.getLatencySamples() == 0, "latencia avisada al DAW: " + juce::String (b.p.getLatencySamples()) + " muestras");
        raiz->setProperty ("intacto", d);
    }

    // ───── 2. Aprender ─────
    titulo ("2. Aprender el tramo");
    Banco b (sr);
    b.p.elegirObjetivo (idObjetivo);
    {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const double seg = b.aprender (tema, 0);
        const auto f = b.p.analizador.foto();
        linea (seg > 0.0, U ("aprendió con ") + num (seg, 1) + " s de audio (" + num ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 1)
                              + U (" s de reloj); muestras perdidas en la cola: ") + juce::String (f.perdidas));
        if (seg <= 0.0) { std::printf ("sin aprender no se puede seguir\n"); return 1; }
        auto* o = new juce::DynamicObject();
        o->setProperty ("segundos", seg);
        o->setProperty ("m", lista (b.p.aprendido[0].a.m));
        o->setProperty ("s", lista (b.p.aprendido[0].a.s));
        o->setProperty ("t0", b.p.aprendido[0].a.t0);
        o->setProperty ("t1", b.p.aprendido[0].a.t1);
        o->setProperty ("hayPerfil", b.p.aprendido[0].hayPerfil);
        raiz->setProperty ("aprendido", juce::var (o));
        raiz->setProperty ("objetivoT", lista (b.p.objetivo.t));
        raiz->setProperty ("objetivoZ", lista (b.p.objetivo.z));
        raiz->setProperty ("objetivoZsd", lista (b.p.objetivo.zsd));
    }
    auto poner = [&b] (const std::function<void (grav::ConfigShape&)>& f) { f (b.p.cfg()); b.p.cambioShape(); };

    // ───── 3. La respuesta de SHAPE: lo que hace el motor contra lo que se le pidió ─────
    titulo ("3. Respuesta en frecuencia de SHAPE (un impulso por el plugin)");
    {
        juce::Array<juce::var> filas;
        const int N = 1 << 17, donde = 1000;
        struct Caso { const char* nombre; float cantidad, alisado, maximo; bool ms; };
        const Caso casos[] { { "40 % · 1/2 oct", 0.4f, 0.5f, 6.0f, false }, { "100 % · 1/2 oct", 1.0f, 0.5f, 6.0f, false },
                             { "100 % · 1/6 oct (lo más fino)", 1.0f, 1.0f / 6.0f, 6.0f, false }, { "100 % · 1 oct", 1.0f, 1.0f, 6.0f, false },
                             { "100 % · centro y costados", 1.0f, 0.5f, 6.0f, true }, { "100 % · hasta 12 dB · 1/6 oct · centro y costados", 1.0f, 1.0f / 6.0f, 12.0f, true } };
        int numero = 0;
        for (const auto& c : casos)
        {
            poner ([&c] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.cantidad = c.cantidad; k.alisado = c.alisado; k.maximo = c.maximo; k.ms = c.ms; k.autoGain = false; });
            const auto res = b.p.resultados()[0];
            double errMotor = 0.0, errAjuste = 0.0, sumaAjuste = 0.0, mayorPedido = 0.0;
            int cuenta = 0, corrida = 0;
            for (int lado = 0; lado < 2; ++lado)
            {
                Audio imp, o;
                imp.sr = sr;
                imp.largo (N);
                imp.l[(size_t) donde] = 0.5f;
                imp.r[(size_t) donde] = lado == 0 ? 0.5f : -0.5f;
                b.preparar();
                b.pasar (imp, 0, N, &o, fijo (512));
                std::vector<double> h ((size_t) N);
                int iMax = 0;
                for (int i = 0; i < N; ++i)
                {
                    h[(size_t) i] = 0.5 * (lado == 0 ? (double) o.l[(size_t) i] + o.r[(size_t) i] : (double) o.l[(size_t) i] - o.r[(size_t) i]);
                    if (std::abs (h[(size_t) i]) > std::abs (h[(size_t) iMax])) iMax = i;
                }
                corrida = std::max (corrida, std::abs (iMax - donde));
                const auto medida = respuestaDe (h, sr, 0.5);
                const auto& pedida = lado == 0 ? res.pedM : res.pedS;
                const auto& calculada = lado == 0 ? res.respM : res.respS;
                for (int k = 0; k < NB; ++k)
                {
                    if (grav::fc (k) < 20.0 || grav::fc (k) > 18000.0) continue;
                    errMotor = std::max (errMotor, (double) std::abs (medida[(size_t) k] - calculada[(size_t) k]));
                    const double e = std::abs (medida[(size_t) k] - pedida[(size_t) k]);
                    errAjuste = std::max (errAjuste, e);
                    sumaAjuste += e * e;
                    mayorPedido = std::max (mayorPedido, (double) std::abs (pedida[(size_t) k]));
                    ++cuenta;
                }
                if (lado == 0 && numero == 1)
                {
                    raiz->setProperty ("pedido100", lista (pedida));
                    raiz->setProperty ("medido100", lista (medida));
                }
                if (lado == 0 && numero == 2)
                {
                    raiz->setProperty ("pedidoFino", lista (pedida));
                    raiz->setProperty ("medidoFino", lista (medida));
                }
            }
            const double rms = std::sqrt (sumaAjuste / std::max (1, cuenta));
            linea (errMotor < 0.05 && errAjuste < 1.0 && corrida == 0,
                   U (c.nombre) + U (": pide hasta ") + num (mayorPedido, 1) + U (" dB · medido contra pedido: peor ") + num (errAjuste, 2) + U (" dB, medio ") + num (rms, 2)
                       + U (" dB · motor contra la cuenta: ") + num (errMotor, 3) + U (" dB · el golpe se corre ") + juce::String (corrida) + " muestras");
            auto* o = new juce::DynamicObject();
            o->setProperty ("caso", U (c.nombre));
            o->setProperty ("pedidoMax", mayorPedido);
            o->setProperty ("errorPeor", errAjuste);
            o->setProperty ("errorMedio", rms);
            o->setProperty ("errorMotor", errMotor);
            o->setProperty ("corrida", corrida);
            filas.add (juce::var (o));
            ++numero;
        }
        raiz->setProperty ("respuesta", filas);
    }

    // ───── 4. SIN, apagado y cantidad 0: idéntico a no tener el plugin ─────
    titulo ("4. SIN / apagado / perilla en 0 = no tener el plugin");
    {
        poner ([] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.cantidad = 1.0f; k.ms = true; });
        Audio con = b.entero (tema);
        linea (mayorDiferencia (tema, con) > 1.0e-3, U ("con SHAPE al 100 % sí cambia: diferencia ") + num (aDb (mayorDiferencia (tema, con)), 1) + " dBFS");
        b.p.motor.escucha = 1;
        Audio sin = b.entero (tema);
        double d = mayorDiferencia (tema, sin);
        linea (d == 0.0, U ("escuchando SIN desde el arranque: ") + comoDiferencia (d));
        raiz->setProperty ("sin", d);
        // pasar de CON a SIN con el tema sonando: después de un cuarto de segundo tiene que ser idéntico
        b.p.motor.escucha = 0;
        b.preparar();
        Audio mitad;
        const int cambio = (int) (sr * 5.0);
        b.pasar (tema, 0, tema.n(), &mitad, fijo (512), false, [&] (int i) { if (i >= cambio) b.p.motor.escucha = 1; });
        d = mayorDiferencia (tema, mitad, cambio + (int) (sr * 0.25));
        linea (d == 0.0, U ("de CON a SIN a los 5 s: desde 0,25 s después, ") + comoDiferencia (d));
        raiz->setProperty ("sinEnMarcha", d);
        b.p.motor.escucha = 0;
        // apagado desde el DAW
        b.preparar();
        Audio apagado;
        b.pasar (tema, 0, tema.n(), &apagado, fijo (512), false, {}, true);
        d = mayorDiferencia (tema, apagado);
        linea (d == 0.0, U ("apagado desde el DAW (bypass): ") + comoDiferencia (d));
        raiz->setProperty ("apagado", d);
        // la perilla en 0
        poner ([] (grav::ConfigShape& k) { k.cantidad = 0.0f; });
        Audio cero = b.entero (tema);
        d = mayorDiferencia (tema, cero);
        linea (d == 0.0, U ("perilla de SHAPE en 0: ") + comoDiferencia (d));
        raiz->setProperty ("cero", d);
        // SOLO EL CAMBIO = con − sin
        poner ([] (grav::ConfigShape& k) { k.cantidad = 1.0f; k.autoGain = false; });
        con = b.entero (tema);
        b.p.motor.escucha = 2;
        Audio delta = b.entero (tema);
        b.p.motor.escucha = 0;
        Audio resta = con;
        for (int i = 0; i < resta.n(); ++i) { resta.l[(size_t) i] -= tema.l[(size_t) i]; resta.r[(size_t) i] -= tema.r[(size_t) i]; }
        d = mayorDiferencia (resta, delta);
        linea (d < 1.0e-5, U ("SOLO EL CAMBIO es «con» menos «sin»: diferencia ") + num (aDb (d), 1) + " dBFS");
        raiz->setProperty ("soloCambio", d);
    }

    // ───── 5. Sin clics al mover cosas ─────
    titulo ("5. Sin clics (dos notas graves puras; un clic dispara la segunda diferencia)");
    {
        Audio notas;
        notas.sr = sr;
        notas.largo ((int) (sr * 12.0));
        for (int i = 0; i < notas.n(); ++i)
            notas.l[(size_t) i] = notas.r[(size_t) i] = (float) (0.25 * std::sin (2.0 * PI * 55.0 * i / sr) + 0.25 * std::sin (2.0 * PI * 220.0 * i / sr));
        poner ([] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.cantidad = 0.0f; k.ms = true; });
        b.preparar();
        Audio o;
        struct Paso { double seg; const char* que; std::function<void()> hacer; };
        const std::vector<Paso> pasos {
            { 1.0, "perilla de 0 a 100 %", [&] { poner ([] (grav::ConfigShape& k) { k.cantidad = 1.0f; }); } },
            { 2.5, "perilla de 100 a 30 %", [&] { poner ([] (grav::ConfigShape& k) { k.cantidad = 0.3f; }); } },
            { 4.0, "de CON a SIN", [&] { b.p.motor.escucha = 1; } },
            { 5.0, "de SIN a CON", [&] { b.p.motor.escucha = 0; } },
            { 6.0, "a SOLO EL CAMBIO", [&] { b.p.motor.escucha = 2; } },
            { 7.0, "de vuelta a CON", [&] { b.p.motor.escucha = 0; } },
            { 8.0, "de A a B", [&] { b.p.ranuraActiva = 1; b.p.cambioShape(); } },
            { 9.5, "tope de 6 a 12 dB y 1/6 de octava", [&] { poner ([] (grav::ConfigShape& k) { k.maximo = 12.0f; k.alisado = 1.0f / 6.0f; }); } },
            { 10.5, "perilla a 0", [&] { poner ([] (grav::ConfigShape& k) { k.cantidad = 0.0f; }); } } };
        size_t proximo = 0;
        b.pasar (notas, 0, notas.n(), &o, fijo (256), false, [&] (int i)
        {
            while (proximo < pasos.size() && i >= (int) (pasos[proximo].seg * sr)) pasos[proximo++].hacer();
        });
        b.p.ranuraActiva = 0;
        const double quieto = segundaDiferencia (notas.l, 100, notas.n());
        juce::Array<juce::var> filas;
        for (const auto& p : pasos)
        {
            const int de = (int) (p.seg * sr) - 256, hasta = de + (int) (sr * 0.9);
            const double v = std::max (segundaDiferencia (o.l, de, hasta), segundaDiferencia (o.r, de, hasta)) / quieto;
            linea (v < 2.5, U (p.que) + ": " + num (v, 2) + U (" veces lo de las notas quietas"));
            auto* f = new juce::DynamicObject();
            f->setProperty ("que", U (p.que));
            f->setProperty ("veces", v);
            filas.add (juce::var (f));
        }
        raiz->setProperty ("clics", filas);
        escribir (carpeta.getChildFile ("clics.wav"), o);
    }

    // ───── 6. AUTO GAIN ─────
    titulo ("6. AUTO GAIN (los LUFS de verdad los mide aparte ffmpeg sobre los WAV)");
    {
        escribir (carpeta.getChildFile ("entrada.wav"), tema);
        juce::Array<juce::var> filas;
        struct Caso { const char* archivo; float cantidad; bool ms; float maximo; };
        const Caso casos[] { { "shape-040", 0.4f, false, 6.0f }, { "shape-100", 1.0f, false, 6.0f }, { "shape-100-ms", 1.0f, true, 6.0f }, { "shape-100-ms-12", 1.0f, true, 12.0f } };
        const double antes = volumenK (tema);
        for (const auto& c : casos)
        {
            poner ([&c] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.cantidad = c.cantidad; k.ms = c.ms; k.maximo = c.maximo; });
            const auto res = b.p.resultados()[0];
            const Audio o = b.entero (tema);
            escribir (carpeta.getChildFile (juce::String (c.archivo) + ".wav"), o);
            const double despues = volumenK (o);
            poner ([] (grav::ConfigShape& k) { k.autoGain = false; });
            const double sinAuto = volumenK (b.entero (tema));
            linea (std::abs (despues - antes) < 0.1, juce::String (c.archivo) + ": AUTO GAIN " + num (res.autoGain, 2) + U (" dB · volumen (K) de la salida contra la entrada: ") + num (despues - antes, 3)
                       + U (" dB (sin AUTO GAIN se iba ") + num (sinAuto - antes, 2) + U (" dB) · pico ") + num (aDb (pico (o)), 2) + " dBFS");
            auto* f = new juce::DynamicObject();
            f->setProperty ("archivo", c.archivo);
            f->setProperty ("autoGain", res.autoGain);
            f->setProperty ("difK", despues - antes);
            f->setProperty ("difKSinAuto", sinAuto - antes);
            f->setProperty ("shape", lista (res.shape));
            f->setProperty ("errorAjuste", res.errorAjuste);
            filas.add (juce::var (f));
        }
        raiz->setProperty ("autoGain", filas);
    }

    // ───── 7. Con otros tamaños de bloque sale lo mismo ─────
    titulo ("7. Exportar = escuchar (mismo resultado con otros tamaños de bloque)");
    Audio referencia;
    {
        poner ([] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.cantidad = 0.7f; k.ms = true; });
        referencia = b.entero (tema, 512);
        juce::Array<juce::var> filas;
        for (int tam : { 64, 1024, 4096, 0 })
        {
            Audio o;
            b.preparar (tam > 0 ? tam : 2048);
            juce::Random azar (20261206);
            b.pasar (tema, 0, tema.n(), &o, tam > 0 ? fijo (tam) : std::function<int()> ([&azar] { return 1 + azar.nextInt (2047); }));
            const double d = mayorDiferencia (referencia, o);
            const juce::String nombre = tam > 0 ? "bloques de " + juce::String (tam) : U ("bloques al azar de 1 a 2047 (como FL Studio)");
            linea (d < 1.0e-6, nombre + U (" contra 512: ") + comoDiferencia (d));
            auto* f = new juce::DynamicObject();
            f->setProperty ("bloque", tam);
            f->setProperty ("diferencia", d);
            filas.add (juce::var (f));
        }
        raiz->setProperty ("bloques", filas);
    }

    // ───── 8. Guardar el proyecto y abrirlo de nuevo ─────
    titulo ("8. Guardar el proyecto y abrirlo: suena igual");
    {
        juce::MemoryBlock estado;
        b.p.getStateInformation (estado);
        Banco otro (sr);
        otro.p.setStateInformation (estado.getData(), (int) estado.getSize());
        const Audio o = otro.entero (tema, 512);
        const double d = mayorDiferencia (referencia, o);
        linea (d == 0.0, U ("otro plugin con el proyecto guardado (") + juce::String ((int) estado.getSize()) + " bytes): " + comoDiferencia (d));
        raiz->setProperty ("estado", d);
        raiz->setProperty ("estadoBytes", (int) estado.getSize());
        linea (otro.p.objetivo.id == b.p.objetivo.id, U ("el objetivo viaja en el proyecto: ") + otro.p.objetivo.nombre);
    }

    // ───── 9. Drop y break ─────
    titulo ("9. Drop y break (el break está fabricado: el mismo tema sin graves y 3 dB más bajo)");
    {
        const Audio brk = filtrar (tema, { grav::rbj (false, sr, 200.0, 0.5412), grav::rbj (false, sr, 200.0, 1.3066) }, 0.7);
        Banco d (sr);
        d.p.elegirObjetivo (idObjetivo);
        d.p.cfg().partes = true;
        d.p.cfg().cantidad = 1.0f;
        const double s1 = d.aprender (tema, 1), s2 = d.aprender (brk, 2);
        linea (s1 > 0.0 && s2 > 0.0 && d.p.aprendido[1].hayPerfil && d.p.aprendido[2].hayPerfil,
               U ("aprendió el drop (") + num (s1, 1) + " s) y el break (" + num (s2, 1) + " s), con sus huellas");
        d.p.cambioShape();
        const auto res = d.p.resultados();
        // drop 8 s, break 8 s, drop 8 s, break 8 s
        const int tramo = (int) (sr * 8.0);
        Audio mezcla;
        mezcla.sr = sr;
        mezcla.largo (tramo * 4);
        for (int i = 0; i < mezcla.n(); ++i)
        {
            const bool esBreak = (i / tramo) % 2 == 1;
            const auto q = (size_t) (i % tema.n());
            mezcla.l[(size_t) i] = esBreak ? brk.l[q] : tema.l[q];
            mezcla.r[(size_t) i] = esBreak ? brk.r[q] : tema.r[q];
        }
        d.preparar();
        Audio o;
        std::vector<float> peso;
        d.pasar (mezcla, 0, mezcla.n(), &o, fijo (256), false, [&] (int) { peso.push_back (d.p.motor.pesoBreak.load()); });
        juce::Array<juce::var> demoras;
        double peorDemora = 0.0, malas = 0.0;
        for (int t = 0; t < 4; ++t)
        {
            const bool esBreak = t % 2 == 1;
            const int i0 = t * tramo / 256, i1 = (t + 1) * tramo / 256;
            int cruce = -1;
            for (int i = i0; i < i1 && cruce < 0; ++i) if ((peso[(size_t) i] > 0.5f) == esBreak) cruce = i;
            const double demora = cruce < 0 ? 99.0 : (cruce - i0) * 256.0 / sr;
            if (t > 0) { peorDemora = std::max (peorDemora, demora); demoras.add (demora); }
            for (int i = std::max (cruce, i0); i < i1 && cruce >= 0; ++i) if ((peso[(size_t) i] > 0.5f) != esBreak) malas += 256.0 / sr;
        }
        linea (peorDemora < 3.0 && malas == 0.0, U ("reconoce el cambio en ") + num (peorDemora, 2) + U (" s como mucho; después de reconocerlo, tiempo en la parte equivocada: ") + num (malas, 2) + " s");
        // y la misma mezcla con otros bloques da lo mismo (el que reconoce también cuenta sobre el audio)
        Audio o2;
        d.preparar (1024);
        d.pasar (mezcla, 0, mezcla.n(), &o2, fijo (1024));
        const double dif = mayorDiferencia (o, o2);
        linea (dif < 1.0e-6, U ("la misma mezcla con bloques de 1024 en vez de 256: ") + comoDiferencia (dif));
        escribir (carpeta.getChildFile ("partes-entrada.wav"), mezcla);
        escribir (carpeta.getChildFile ("partes-salida.wav"), o);
        auto* f = new juce::DynamicObject();
        f->setProperty ("demoras", demoras);
        f->setProperty ("equivocado", malas);
        f->setProperty ("otroBloque", dif);
        f->setProperty ("autoGainDrop", res[1].autoGain);
        f->setProperty ("autoGainBreak", res[2].autoGain);
        f->setProperty ("shapeDrop", lista (res[1].shape));
        f->setProperty ("shapeBreak", lista (res[2].shape));
        juce::Array<juce::var> pesos;
        for (size_t i = 0; i < peso.size(); i += 16) pesos.add (juce::roundToInt (peso[i] * 100.0f) / 100.0);
        f->setProperty ("peso", pesos);
        raiz->setProperty ("partes", juce::var (f));
    }
    if (dropDe >= 4.0)
    {
        // Con el tema de verdad: la intro (más floja, casi sin bajo) aprendida como break, y el tema entero de corrido.
        const Audio intro = recortar (completo, 0.0, dropDe);
        Banco e (sr);
        e.p.elegirObjetivo (idObjetivo);
        e.p.cfg().partes = true;
        e.p.cfg().cantidad = 1.0f;
        const double a1 = e.aprender (tema, 1), a2 = e.aprender (intro, 2);
        e.p.cambioShape();
        const auto res = e.p.resultados();
        e.preparar();
        Audio o;
        std::vector<float> peso;
        e.pasar (completo, 0, completo.n(), &o, fijo (256), false, [&] (int) { peso.push_back (e.p.motor.pesoBreak.load()); });
        auto cruce = [&peso] (int desdeBloque, bool aBreak)
        {
            for (int i = std::max (0, desdeBloque); i < (int) peso.size(); ++i) if ((peso[(size_t) i] > 0.5f) == aBreak) return i;
            return -1;
        };
        const int bloqueDrop = (int) (dropDe * sr / 256.0), bloqueFin = std::min ((int) peso.size(), (int) (dropA * sr / 256.0));
        const int c1 = cruce (0, true), c2 = cruce (bloqueDrop, false);
        double malas = 0.0;
        for (int i = std::max (0, c1); i < bloqueDrop && c1 >= 0; ++i) if (peso[(size_t) i] <= 0.5f) malas += 256.0 / sr;
        for (int i = std::max (0, c2); i < bloqueFin && c2 >= 0; ++i) if (peso[(size_t) i] > 0.5f) malas += 256.0 / sr;
        const double t1 = c1 < 0 ? 99.0 : c1 * 256.0 / sr, t2 = c2 < 0 ? 99.0 : (c2 - bloqueDrop) * 256.0 / sr;
        linea (a1 > 0.0 && a2 > 0.0 && t1 < 3.0 && t2 < 3.0 && malas == 0.0,
               U ("con el tema de verdad (la intro aprendida como break): reconoce la intro a los ") + num (t1, 2) + U (" s y el drop ") + num (t2, 2)
                   + U (" s después de que entra; tiempo en la parte equivocada: ") + num (malas, 2) + " s");
        juce::String sube;
        for (int z = 0; z < NZ; ++z) sube << grav::zonas()[(size_t) z].es << " " << (res[2].shape[(size_t) z] >= 0.0f ? "+" : "") << num (res[2].shape[(size_t) z], 1) << "  ";
        linea (true, U ("lo que SHAPE mueve en la intro: ") + sube.trim() + U (" (AUTO GAIN ") + num (res[2].autoGain, 2) + " dB; en el drop " + num (res[1].autoGain, 2) + " dB)");
        escribir (carpeta.getChildFile ("real-entrada.wav"), completo);
        escribir (carpeta.getChildFile ("real-salida.wav"), o);
        auto* f = new juce::DynamicObject();
        f->setProperty ("reconoceIntro", t1);
        f->setProperty ("reconoceDrop", t2);
        f->setProperty ("equivocado", malas);
        f->setProperty ("shapeDrop", lista (res[1].shape));
        f->setProperty ("shapeBreak", lista (res[2].shape));
        f->setProperty ("autoGainDrop", res[1].autoGain);
        f->setProperty ("autoGainBreak", res[2].autoGain);
        juce::Array<juce::var> pesos;
        for (size_t i = 0; i < peso.size(); i += 16) pesos.add (juce::roundToInt (peso[i] * 100.0f) / 100.0);
        f->setProperty ("peso", pesos);
        raiz->setProperty ("partesReal", juce::var (f));
    }

    // ───── 10. Armónicos ─────
    titulo ("10. Armónicos");
    raiz->setProperty ("falsos", probarFalsos (sr));
    struct Material { const char* nombre; const char* archivo; Audio audio; };
    std::vector<Material> materiales;
    materiales.push_back ({ "sin bombo (hueco de 14 dB en 80 Hz)", "sinbombo", filtrar (tema, { campana (sr, 80.0, 1.3, -14.0) }) });
    materiales.push_back ({ "apagado (sin nada arriba de 3,5 kHz)", "apagado", filtrar (tema, { grav::rbj (true, sr, 3500.0, 0.5412), grav::rbj (true, sr, 3500.0, 1.3066) }) });
    materiales.push_back ({ "sin cuerpo (hueco de 14 dB en 380 Hz)", "sincuerpo", filtrar (tema, { campana (sr, 380.0, 0.9, -14.0) }) });
    juce::Array<juce::var> filasArm;
    std::unique_ptr<Banco> conArmonicos;
    int cualConArmonicos = 0;
    for (size_t im = 0; im < materiales.size(); ++im)
    {
        auto& m = materiales[im];
        auto banco = std::make_unique<Banco> (sr);
        banco->p.elegirObjetivo (idObjetivo);
        const double seg = banco->aprender (m.audio, 0);
        auto ponerM = [&banco] (const std::function<void (grav::ConfigShape&)>& f) { f (banco->p.cfg()); banco->p.cambioShape(); };
        ponerM ([] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.cantidad = 1.0f; k.armonicos = false; });
        const Audio soloEq = banco->entero (m.audio);
        ponerM ([] (grav::ConfigShape& k) { k.armonicos = true; });
        const auto res = banco->p.resultados()[0];
        const Audio conArm = banco->entero (m.audio);
        banco->p.motor.escucha = 3;
        const Audio soloArm = banco->entero (m.audio);
        banco->p.motor.escucha = 0;
        escribir (carpeta.getChildFile (juce::String ("arm-") + m.archivo + "-entrada.wav"), m.audio);
        escribir (carpeta.getChildFile (juce::String ("arm-") + m.archivo + "-eq.wav"), soloEq);
        escribir (carpeta.getChildFile (juce::String ("arm-") + m.archivo + "-con.wav"), conArm);
        escribir (carpeta.getChildFile (juce::String ("arm-") + m.archivo + "-solo.wav"), soloArm);
        juce::String cuales;
        float mayorSube = 0.0f;
        for (int z = 0; z < NZ; ++z)
            if (res.armSube[(size_t) z] > 0.0f) { cuales << grav::zonas()[(size_t) z].es << " +" << num (res.armSube[(size_t) z], 1) << " dB  "; mayorSube = std::max (mayorSube, res.armSube[(size_t) z]); }
        const double difK = volumenK (conArm) - volumenK (m.audio);
        linea (seg > 0.0 && res.armSube[3] <= 2.0f && mayorSube <= 3.0f && std::abs (difK) < 0.1,
               U (m.nombre) + U (": agrega en ") + (cuales.isEmpty() ? U ("ninguna zona") : cuales.trim()) + U (" · volumen (K) contra la entrada: ") + num (difK, 3)
                   + U (" dB · latencia ") + juce::String (banco->p.getLatencySamples()));
        auto* f = new juce::DynamicObject();
        f->setProperty ("material", m.archivo);
        f->setProperty ("armSube", lista (res.armSube));
        f->setProperty ("shape", lista (res.shape));
        f->setProperty ("autoGain", res.autoGain);
        f->setProperty ("difK", difK);
        filasArm.add (juce::var (f));
        if (conArmonicos == nullptr && mayorSube > 0.0f) { conArmonicos = std::move (banco); cualConArmonicos = (int) im; }
    }
    raiz->setProperty ("armonicos", filasArm);

    // ───── 11. Gasto ─────
    titulo ("11. Gasto del hilo del audio (porcentaje de un núcleo; menos es mejor)");
    {
        juce::Array<juce::var> filas;
        auto medir = [&] (const char* nombre, Banco& banco, const Audio& a)
        {
            auto* f = new juce::DynamicObject();
            f->setProperty ("caso", U (nombre));
            juce::String texto = U (nombre) + ":";
            for (int tam : { 64, 512 })
            {
                double mejor = 1.0e9;
                for (int vez = 0; vez < 3; ++vez)
                {
                    banco.preparar (tam);
                    mejor = std::min (mejor, banco.pasar (a, 0, a.n(), nullptr, fijo (tam)));
                }
                const double pct = 100.0 * mejor / (a.n() / sr);
                f->setProperty ("bloque" + juce::String (tam), pct);
                texto << " bloques de " << tam << ": " << num (pct, 2) << " %  ";
            }
            linea (true, texto);
            filas.add (juce::var (f));
        };
        Banco nada (sr);
        medir ("sin aprender (solo mide, como la 0.1.0)", nada, tema);
        poner ([] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.cantidad = 1.0f; });
        medir ("SHAPE", b, tema);
        poner ([] (grav::ConfigShape& k) { k.ms = true; });
        medir ("SHAPE con centro y costados", b, tema);
        b.p.motor.escucha = 1;
        medir ("SHAPE escuchando SIN (queda listo para comparar)", b, tema);
        b.p.motor.escucha = 0;
        if (conArmonicos != nullptr) medir ("SHAPE + armónicos", *conArmonicos, materiales[(size_t) cualConArmonicos].audio);
        raiz->setProperty ("gasto", filas);
    }

    // ───── 12. BOOST por zona ─────
    titulo ("12. BOOST por zona (un impulso por el plugin, puesto sobre lo aprendido: lo que mide es lo que el plugin hace de verdad)");
    {
        juce::Array<juce::var> filas;
        const auto& ap = b.p.aprendido[0].a;
        const auto& objetivo = b.p.objetivo;
        // la respuesta de verdad del plugin (centro y costados), con un impulso
        auto respuestaReal = [&] (Banco& banco, grav::Curva& rm, grav::Curva& rs)
        {
            const int N = 1 << 17, donde = 1000;
            for (int lado = 0; lado < 2; ++lado)
            {
                Audio imp, o;
                imp.sr = sr;
                imp.largo (N);
                imp.l[(size_t) donde] = 0.5f;
                imp.r[(size_t) donde] = lado == 0 ? 0.5f : -0.5f;
                banco.preparar();
                banco.pasar (imp, 0, N, &o, fijo (512));
                std::vector<double> h ((size_t) N);
                for (int i = 0; i < N; ++i)
                    h[(size_t) i] = 0.5 * (lado == 0 ? (double) o.l[(size_t) i] + o.r[(size_t) i] : (double) o.l[(size_t) i] - o.r[(size_t) i]);
                (lado == 0 ? rm : rs) = respuestaDe (h, sr, 0.5);
            }
        };
        struct Medida { grav::Curva rm {}, rs {}, total {}; grav::Zonas z {}, dif {}; };
        auto medir = [&] () -> Medida
        {
            Medida m;
            respuestaReal (b, m.rm, m.rs);
            for (int k = 0; k < NB; ++k) m.total[(size_t) k] = grav::sumaDb (ap.m[(size_t) k] + m.rm[(size_t) k], ap.s[(size_t) k] + m.rs[(size_t) k]);
            m.z = grav::energiaZonas (m.total);
            // la misma cuenta que hace la ventana para dibujar cada columna contra la referencia
            const float off = grav::desplazamiento (objetivo.t, grav::alisarPot (m.total, 1.0 / 3.0));
            for (int z = 0; z < NZ; ++z) m.dif[(size_t) z] = m.z[(size_t) z] + off - objetivo.z[(size_t) z];
            return m;
        };
        auto nombre = [] (int z) { return juce::String (grav::zonas()[(size_t) z].es); };
        auto conSigno = [] (double v, int dec = 2) { return (v >= 0.0 ? "+" : "") + num (v, dec); };
        auto anotar = [&filas] (const juce::String& caso, double espera, double dio, double vecinos)
        {
            auto* f = new juce::DynamicObject();
            f->setProperty ("caso", caso);
            f->setProperty ("espera", espera);
            f->setProperty ("dio", dio);
            f->setProperty ("vecinos", vecinos);
            filas.add (juce::var (f));
        };
        auto limpio = [] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.autoGain = false; };

        // ── a mano: lo que se pone es lo que la zona se mueve ──
        poner (limpio);
        const Medida base = medir();
        for (int z = 0; z < NZ; ++z)
        {
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.zonaDb[(size_t) z] = 3.0f; });
            const Medida m = medir();
            double vecina = 0.0;
            int cual = -1;
            for (int q = 0; q < NZ; ++q)
                if (q != z && std::abs (m.z[(size_t) q] - base.z[(size_t) q]) > std::abs (vecina)) { vecina = m.z[(size_t) q] - base.z[(size_t) q]; cual = q; }
            const double dio = m.z[(size_t) z] - base.z[(size_t) z];
            linea (std::abs (dio - 3.0) < 0.1 && std::abs (vecina) < 0.8,
                   nombre (z) + U (" +3 dB (con la perilla al 40 %): la zona sube ") + conSigno (dio) + U (" dB · la vecina que más se mueve: ")
                       + (cual >= 0 ? nombre (cual) + " " + conSigno (vecina) : juce::String ("ninguna")) + " dB");
            anotar (nombre (z) + " +3", 3.0, dio, vecina);
        }
        {
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.zonaDb[4] = -4.0f; });
            const Medida m = medir();
            const double dio = m.z[4] - base.z[4];
            linea (std::abs (dio + 4.0) < 0.1, U ("VOZ −4 dB: la zona baja ") + conSigno (dio) + " dB");
            anotar ("VOZ -4", -4.0, dio, 0.0);
        }
        {
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.zonaDb[0] = 6.0f; k.zonaDb[1] = 6.0f; });
            const Medida m = medir();
            const double d0 = m.z[0] - base.z[0], d1 = m.z[1] - base.z[1];
            // con el mismo boost en dos zonas vecinas, en el límite no queda ni pozo ni loma
            const int borde = juce::roundToInt (grav::indice (60.0));
            double lo = 1e9, hi = -1e9;
            for (int k = borde - 4; k <= borde + 4; ++k) { const double v = m.rm[(size_t) k] - base.rm[(size_t) k]; lo = std::min (lo, v); hi = std::max (hi, v); }
            linea (std::abs (d0 - 6.0) < 0.1 && std::abs (d1 - 6.0) < 0.1,
                   U ("SUB y BOMBO +6 dB a la vez: suben ") + conSigno (d0) + " y " + conSigno (d1) + U (" dB · en el límite (60 Hz) lo que agrega va de ") + conSigno (lo, 1) + " a " + conSigno (hi, 1) + " dB");
            anotar ("SUB y BOMBO +6", 6.0, 0.5 * (d0 + d1), hi - lo);
        }
        {
            // boost inteligente contra boost parejo: la misma energía, repartida distinto adentro de la zona
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.zonaDb[5] = 4.0f; k.zonaFina = true; });
            const auto pedFino = b.p.resultados()[0].pedBoost;
            const Medida fino = medir();
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.zonaDb[5] = 4.0f; k.zonaFina = false; });
            const auto pedParejo = b.p.resultados()[0].pedBoost;
            const Medida parejo = medir();
            float fLo = 1e9f, fHi = -1e9f, pLo = 1e9f, pHi = -1e9f;
            for (int k = 0; k < NB; ++k)
            {
                if (grav::fc (k) < 2900.0 || grav::fc (k) > 5200.0) continue;   // el corazón de PRESENCIA, lejos de los bordes
                fLo = std::min (fLo, pedFino[(size_t) k]); fHi = std::max (fHi, pedFino[(size_t) k]);
                pLo = std::min (pLo, pedParejo[(size_t) k]); pHi = std::max (pHi, pedParejo[(size_t) k]);
            }
            const double dF = fino.z[5] - base.z[5], dP = parejo.z[5] - base.z[5];
            linea (std::abs (dF - 4.0) < 0.1 && std::abs (dP - 4.0) < 0.1 && pHi - pLo < 0.05f && fLo > 0.0f,
                   U ("PRESENCIA +4 dB · inteligente: sube ") + conSigno (dF) + U (" dB, adentro pide de ") + conSigno (fLo, 1) + " a " + conSigno (fHi, 1)
                       + U (" dB (más donde más falta) · parejo: sube ") + conSigno (dP) + U (" dB, adentro pide de ") + conSigno (pLo, 1) + " a " + conSigno (pHi, 1) + " dB");
            anotar ("PRESENCIA +4 inteligente", 4.0, dF, fHi - fLo);
            anotar ("PRESENCIA +4 parejo", 4.0, dP, pHi - pLo);
        }

        // ── REF: la zona queda en la referencia ──
        {
            juce::String antes, despues;
            for (int z = 0; z < NZ; ++z) antes << nombre (z) << " " << conSigno (base.dif[(size_t) z], 1) << "  ";
            linea (true, U ("las columnas sin boost (perilla al 40 %): ") + antes);
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.zonaRef.fill (true); });
            const auto res = b.p.resultados()[0];
            const Medida m = medir();
            double peor = 0.0;
            bool tope = false;
            for (int z = 0; z < NZ; ++z)
            {
                despues << nombre (z) << " " << conSigno (m.dif[(size_t) z], 2) << "  ";
                if (std::abs (res.automatico[(size_t) z]) >= grav::BOOST_MAX - 0.01f) { tope = true; continue; }
                peor = std::max (peor, (double) std::abs (m.dif[(size_t) z]));
            }
            linea (peor < 0.15, U ("REF en las siete: ") + despues + U ("· la peor queda a ") + num (peor, 2) + U (" dB de la referencia") + (tope ? U (" (alguna llegó al tope de 12 dB)") : juce::String()));
            anotar ("REF en las siete", 0.0, peor, 0.0);
            juce::String puso;
            for (int z = 0; z < NZ; ++z) puso << nombre (z) << " " << conSigno (res.automatico[(size_t) z], 1) << "  ";
            linea (true, U ("… lo que puso solo en cada una: ") + puso);
            raiz->setProperty ("refPedido", lista (res.pedM));
            raiz->setProperty ("refMedido", lista (m.rm));
            raiz->setProperty ("refAutomatico", lista (res.automatico));
        }
        {
            // la zona que más lejos está, sola
            int lejos = 0;
            for (int z = 1; z < NZ; ++z) if (std::abs (base.dif[(size_t) z]) > std::abs (base.dif[(size_t) lejos])) lejos = z;
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.zonaRef[(size_t) lejos] = true; });
            const Medida m = medir();
            linea (std::abs (m.dif[(size_t) lejos]) < 0.15, U ("REF solo en ") + nombre (lejos) + U (" (estaba en ") + conSigno (base.dif[(size_t) lejos], 1) + U ("): queda en ") + conSigno (m.dif[(size_t) lejos]) + " dB");
            anotar ("REF solo en " + nombre (lejos), 0.0, m.dif[(size_t) lejos], 0.0);
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.zonaRef[(size_t) lejos] = true; k.zonaDb[(size_t) lejos] = 1.5f; });
            const Medida m2 = medir();
            linea (std::abs (m2.dif[(size_t) lejos] - 1.5) < 0.15, U ("REF en ") + nombre (lejos) + U (" con +1,5 dB a mano encima: queda en ") + conSigno (m2.dif[(size_t) lejos]) + " dB");
            anotar ("REF + 1,5 en " + nombre (lejos), 1.5, m2.dif[(size_t) lejos], 0.0);
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.cantidad = 1.0f; k.ms = true; k.maximo = 12.0f; k.zonaRef.fill (true); });
            const auto res = b.p.resultados()[0];
            const Medida m3 = medir();
            double peor = 0.0;
            for (int z = 0; z < NZ; ++z)
                if (std::abs (res.automatico[(size_t) z]) < grav::BOOST_MAX - 0.01f) peor = std::max (peor, (double) std::abs (m3.dif[(size_t) z]));
            linea (peor < 0.15, U ("REF en las siete con la perilla al 100 %, hasta 12 dB y centro y costados: la peor queda a ") + num (peor, 2) + " dB");
            anotar ("REF en las siete, 100 % M/S", 0.0, peor, 0.0);
        }

        // ── afinado: el boost va a la nota ──
        {
            auto picoEntre = [&] (const Medida& m, double de, double a, double& db)
            {
                int mejor = -1;
                db = -1e9;
                for (int k = 0; k < NB; ++k)
                {
                    if (grav::fc (k) < de || grav::fc (k) >= a) continue;
                    const double v = m.rm[(size_t) k] - base.rm[(size_t) k];
                    if (v > db) { db = v; mejor = k; }
                }
                return mejor;
            };
            // el bombo en FA: 43,7 Hz en el SUB y 87,3 Hz en el BOMBO
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.notaBombo = 5; k.zonaDb[0] = 3.0f; k.zonaDb[1] = 4.0f; });
            const Medida m = medir();
            double p0 = 0.0, p1 = 0.0;
            const int b0 = picoEntre (m, 30.0, 60.0, p0), b1 = picoEntre (m, 60.0, 110.0, p1);
            const double d0 = m.z[0] - base.z[0], d1 = m.z[1] - base.z[1];
            const double lejos = m.rm[(size_t) (b1 + 6)] - base.rm[(size_t) (b1 + 6)];   // media octava más arriba
            const bool topeFa = d1 < 3.85 && p1 > 8.5;   // en FA (que no es su nota) la campana afinada llega a su tope de 9 dB
            linea (std::abs (d0 - 3.0) < 0.15 && (std::abs (d1 - 4.0) < 0.15 || (topeFa && d1 > 2.0)) && std::abs (b0 - juce::roundToInt (grav::indice (43.65))) <= 1
                       && std::abs (b1 - juce::roundToInt (grav::indice (87.31))) <= 1 && lejos < 0.45 * p1,
                   U ("bombo en FA · SUB +3 y BOMBO +4: suben ") + conSigno (d0) + " y " + conSigno (d1) + U (" dB · el pico cae en ") + num (grav::fc (b0), 1) + " Hz (" + conSigno (p0, 1) + " dB) y en "
                       + num (grav::fc (b1), 1) + " Hz (" + conSigno (p1, 1) + U (" dB") + (topeFa ? U (": el tope de la campana afinada") : juce::String()) + U (") · media octava más arriba agrega ") + conSigno (lejos, 1) + " dB");
            anotar ("afinado FA: SUB +3", 3.0, d0, grav::fc (b0));
            anotar ("afinado FA: BOMBO +4", 4.0, d1, grav::fc (b1));
            raiz->setProperty ("afinadoPedido", lista (b.p.resultados()[0].pedBoost));
            // el SUB siguiendo al bajo, en SOL (49 Hz), y el BAJO en SOL (196 Hz)
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.notaBombo = 5; k.notaBajo = 7; k.subDe = 1; k.zonaDb[0] = 3.0f; k.zonaDb[2] = 3.0f; });
            const Medida m2 = medir();
            double q0 = 0.0, q2 = 0.0;
            const int c0 = picoEntre (m2, 30.0, 60.0, q0), c2 = picoEntre (m2, 110.0, 250.0, q2);
            linea (std::abs (m2.z[0] - base.z[0] - 3.0) < 0.15 && std::abs (m2.z[2] - base.z[2] - 3.0) < 0.15
                       && std::abs (c0 - juce::roundToInt (grav::indice (49.0))) <= 1 && std::abs (c2 - juce::roundToInt (grav::indice (196.0))) <= 1,
                   U ("bajo en SOL, el SUB sigue al bajo · SUB +3 y BAJO +3: suben ") + conSigno (m2.z[0] - base.z[0]) + " y " + conSigno (m2.z[2] - base.z[2])
                       + U (" dB · picos en ") + num (grav::fc (c0), 1) + " y " + num (grav::fc (c2), 1) + " Hz");
            anotar ("afinado SOL: SUB +3", 3.0, m2.z[0] - base.z[0], grav::fc (c0));
            anotar ("afinado SOL: BAJO +3", 3.0, m2.z[2] - base.z[2], grav::fc (c2));
            // una nota que no cae adentro del BOMBO (LA: 55 y 110 Hz): ahí el boost queda parejo
            grav::ConfigShape k;
            k.notaBombo = 9;
            int cuantas = 0;
            for (int nota = 0; nota < 12; ++nota) cuantas += grav::notasEnZona (nota, 0).size() == 1 ? 1 : 0;
            linea (grav::afinacionDeZona (k, 1).empty() && grav::afinacionDeZona (k, 0).size() == 1 && cuantas == 12,
                   U ("el SUB tiene las doce notas una vez cada una; LA y LA# no caen adentro del BOMBO (60 a 110 Hz): ahí el boost queda parejo"));
            double hz = 0.0;
            const int suena = grav::notaQueSuena (ap, 1, &hz);
            static const char* notas[12] { "DO", "DO#", "RE", "RE#", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "LA#", "SI" };
            linea (true, U ("la nota que más suena en el BOMBO de este tema: ") + (suena >= 0 ? juce::String (notas[suena]) + " (" + num (hz, 1) + " Hz)" : U ("ninguna sobresale")));
            if (suena >= 0)   // afinado en la nota que de verdad suena hace falta empujar mucho menos que en una que no
            {
                poner ([&] (grav::ConfigShape& c) { limpio (c); c.notaBombo = suena; c.zonaDb[1] = 4.0f; });
                const Medida m3 = medir();
                double p3 = 0.0;
                const int b3 = picoEntre (m3, 60.0, 110.0, p3);
                linea (std::abs (m3.z[1] - base.z[1] - 4.0) < 0.15, U ("bombo en ") + notas[suena] + U (" (la que suena) · BOMBO +4: sube ") + conSigno (m3.z[1] - base.z[1]) + U (" dB con un pico de ")
                           + conSigno (p3, 1) + " dB en " + num (grav::fc (b3), 1) + U (" Hz (en FA, que no es su nota, hicieron falta ") + conSigno (p1, 1) + " dB)");
                anotar (juce::String ("afinado ") + notas[suena] + ": BOMBO +4", 4.0, m3.z[1] - base.z[1], p3);
            }
        }

        // ── sin haber aprendido ──
        {
            Banco nuevo (sr);
            nuevo.p.elegirObjetivo (idObjetivo);
            nuevo.p.cfg().autoGain = false;
            nuevo.p.cfg().zonaRef[4] = true;   // el REF necesita haber aprendido: solo, no hace nada
            nuevo.p.cambioShape();
            const double d = mayorDiferencia (tema, nuevo.entero (tema));
            nuevo.p.cfg().zonaDb[4] = 3.0f;
            nuevo.p.cambioShape();
            grav::Curva rm {}, rs {};
            respuestaReal (nuevo, rm, rs);
            const auto res = nuevo.p.resultados()[0];
            const double enVoz = rm[(size_t) juce::roundToInt (grav::indice (1200.0))], enBajo = rm[(size_t) juce::roundToInt (grav::indice (150.0))];
            linea (d == 0.0 && ! res.hay && res.activo && std::abs (enVoz - 3.0) < 0.3 && std::abs (enBajo) < 0.1,
                   U ("sin aprender · solo REF: ") + comoDiferencia (d) + U (" · VOZ +3 dB a mano: en 1,2 kHz ") + conSigno (enVoz) + U (" dB y en 150 Hz ") + conSigno (enBajo) + " dB");
            anotar ("sin aprender: VOZ +3", 3.0, enVoz, enBajo);
        }

        // ── todo en cero = no tener el plugin; y el proyecto ──
        {
            poner ([&] (grav::ConfigShape& k) { limpio (k); k.cantidad = 0.0f; k.zonaDb[1] = 5.0f; });
            const double con = mayorDiferencia (tema, b.entero (tema));
            poner ([&] (grav::ConfigShape& k) { k.zonaDb[1] = 0.0f; });
            const double sin = mayorDiferencia (tema, b.entero (tema));
            linea (con > 1.0e-3 && sin == 0.0, U ("perilla en 0 con BOMBO +5: cambia (") + num (aDb (con), 1) + U (" dBFS) · con el boost de vuelta en 0: ") + comoDiferencia (sin));
            raiz->setProperty ("boostCero", sin);
            poner ([&] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.zonaDb[0] = 2.5f; k.zonaDb[5] = -1.5f; k.zonaRef[3] = true; k.notaBombo = 5; k.notaBajo = 7; k.subDe = 2; k.zonaFina = false; });
            const Audio uno = b.entero (tema);
            juce::MemoryBlock estado;
            b.p.getStateInformation (estado);
            Banco otro (sr);
            otro.p.setStateInformation (estado.getData(), (int) estado.getSize());
            const auto& k1 = b.p.cfg();
            const auto& k2 = otro.p.cfg();
            const bool igual = k1.zonaDb == k2.zonaDb && k1.zonaRef == k2.zonaRef && k1.notaBombo == k2.notaBombo && k1.notaBajo == k2.notaBajo && k1.subDe == k2.subDe && k1.zonaFina == k2.zonaFina;
            const double d = mayorDiferencia (uno, otro.entero (tema));
            linea (igual && d == 0.0, U ("el boost, el REF y las notas viajan en el proyecto: ") + juce::String (igual ? "iguales" : "DISTINTOS") + U (" · suena ") + comoDiferencia (d));
            raiz->setProperty ("boostEstado", d);
            // el AUTO GAIN también compensa lo que sube el boost
            poner ([&] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.zonaDb[4] = 4.0f; });
            const double conAuto = volumenK (b.entero (tema)) - volumenK (tema);
            poner ([&] (grav::ConfigShape& k) { k.autoGain = false; });
            const double sinAuto = volumenK (b.entero (tema)) - volumenK (tema);
            linea (std::abs (conAuto) < 0.15, U ("VOZ +4 dB con AUTO GAIN: el volumen (K) queda a ") + num (conAuto, 3) + U (" dB de la entrada (sin AUTO GAIN se iba ") + num (sinAuto, 2) + " dB)");
            raiz->setProperty ("boostAutoGain", conAuto);
        }

        // ── sin clics al arrastrar ──
        {
            Audio notas;
            notas.sr = sr;
            notas.largo ((int) (sr * 10.8));
            for (int i = 0; i < notas.n(); ++i)
                notas.l[(size_t) i] = notas.r[(size_t) i] = (float) (0.2 * std::sin (2.0 * PI * 55.0 * i / sr) + 0.2 * std::sin (2.0 * PI * 220.0 * i / sr));
            poner ([&] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.cantidad = 0.0f; });
            b.preparar();
            Audio o;
            struct Paso { double seg; const char* que; std::function<void()> hacer; };
            const std::vector<Paso> pasos {
                { 1.0, "SUB de 0 a +6 dB", [&] { poner ([] (grav::ConfigShape& k) { k.zonaDb[0] = 6.0f; }); } },
                { 2.5, "SUB de +6 a −6 dB", [&] { poner ([] (grav::ConfigShape& k) { k.zonaDb[0] = -6.0f; }); } },
                { 4.0, "REF en BAJO", [&] { poner ([] (grav::ConfigShape& k) { k.zonaRef[2] = true; }); } },
                { 5.5, "afinar el bombo en LA", [&] { poner ([] (grav::ConfigShape& k) { k.notaBombo = 9; }); } },
                { 6.8, "seteo BOMBO ADELANTE", [&] { poner ([] (grav::ConfigShape& k) { k.zonaDb.fill (0.0f); k.zonaRef.fill (false); k.notaBombo = 1; k.notaBajo = 7; grav::ponerSeteo (k, 1); }); } },
                { 8.1, "de BOMBO ADELANTE a BAJO ADELANTE", [&] { poner ([] (grav::ConfigShape& k) { grav::ponerSeteo (k, 2); }); } },
                { 9.4, "todo a 0", [&] { poner ([] (grav::ConfigShape& k) { k.zonaDb.fill (0.0f); k.zonaRef.fill (false); k.seteo = 0; k.notaBombo = k.notaBajo = -1; }); } } };
            size_t proximo = 0;
            b.pasar (notas, 0, notas.n(), &o, fijo (256), false, [&] (int i)
            {
                while (proximo < pasos.size() && i >= (int) (pasos[proximo].seg * sr)) pasos[proximo++].hacer();
            });
            const double quieto = segundaDiferencia (notas.l, 100, notas.n());
            for (const auto& p : pasos)
            {
                const int de = (int) (p.seg * sr) - 256, hasta = de + (int) (sr * 0.9);
                const double v = std::max (segundaDiferencia (o.l, de, hasta), segundaDiferencia (o.r, de, hasta)) / quieto;
                linea (v < 2.5, U ("sin clics · ") + U (p.que) + ": " + num (v, 2) + U (" veces lo de las notas quietas"));
                anotar (juce::String ("clics: ") + U (p.que), 1.0, v, 0.0);
            }
            escribir (carpeta.getChildFile ("clics-boost.wav"), o);
        }

        // ── lo que tarda la cuenta (no es el hilo del audio: es lo que espera la ventana al arrastrar) ──
        {
            auto tarda = [&] (const std::function<void (grav::ConfigShape&)>& f)
            {
                f (b.p.cfg());
                double mejor = 1.0e9;
                for (int vez = 0; vez < 12; ++vez)
                {
                    const double t0 = juce::Time::getMillisecondCounterHiRes();
                    b.p.cambioShape();
                    mejor = std::min (mejor, juce::Time::getMillisecondCounterHiRes() - t0);
                }
                return mejor;
            };
            const double t0 = tarda ([] (grav::ConfigShape& k) { k = grav::ConfigShape(); });
            const double t1 = tarda ([] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.zonaDb[1] = 3.0f; });
            const double t2 = tarda ([] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.ms = true; k.zonaRef.fill (true); k.notaBombo = 5; k.notaBajo = 7; });
            linea (t2 < 33.0, U ("rehacer la cuenta: sin boost ") + num (t0, 2) + U (" ms · con una zona ") + num (t1, 2) + U (" ms · REF en las siete, afinado y centro y costados ") + num (t2, 2) + U (" ms (un cuadro son 33)"));
            auto* f = new juce::DynamicObject();
            f->setProperty ("sinBoost", t0);
            f->setProperty ("unaZona", t1);
            f->setProperty ("todo", t2);
            raiz->setProperty ("boostMs", juce::var (f));
        }
        // ───── 13. Seteos de graves ─────
        titulo ("13. Seteos de graves (el bombo de este tema suena en DO#; el bajo se pone en SOL)");
        {
            auto picoEntre = [&] (const Medida& m, const Medida& m0, double de, double a, double& db, bool pozo = false)
            {
                int mejor = -1;
                db = pozo ? 1e9 : -1e9;
                for (int k = 0; k < NB; ++k)
                {
                    if (grav::fc (k) < de || grav::fc (k) >= a) continue;
                    const double v = m.rm[(size_t) k] - m0.rm[(size_t) k];
                    if (pozo ? v < db : v > db) { db = v; mejor = k; }
                }
                return mejor;
            };
            auto enBanda = [] (int k, double hz) { return std::abs (k - juce::roundToInt (grav::indice (hz))) <= 1; };
            const int bombo = 1, bajo = 7;                                  // DO# y SOL
            const double subBombo = grav::hzDeNota (25), subBajo = grav::hzDeNota (31), notaBombo = grav::hzDeNota (37), notaBajo = grav::hzDeNota (55);   // 34,6 · 49,0 · 69,3 · 196,0 Hz
            static const char* nombres[4] { "", "BOMBO ADELANTE", "BAJO ADELANTE", "CADA UNO EN SU NOTA" };
            for (int st = 1; st <= grav::SETEOS; ++st)
            {
                poner ([&] (grav::ConfigShape& k) { limpio (k); k.notaBombo = bombo; k.notaBajo = bajo; grav::ponerSeteo (k, st); });
                const auto res = b.p.resultados()[0];
                const Medida m = medir();
                double peor = 0.0;   // lo que dice que pone en cada zona contra lo que se movió de verdad
                for (int z = 0; z < 3; ++z) peor = std::max (peor, std::abs ((m.z[(size_t) z] - base.z[(size_t) z]) - (double) res.automatico[(size_t) z]));
                double p0 = 0.0, pz = 0.0;
                const int k0 = picoEntre (m, base, 30.0, 60.0, p0);
                bool bien = peor < 0.12;
                juce::String dice;
                if (st == 1)
                {
                    const int kp = picoEntre (m, base, 110.0, 250.0, pz, true);
                    bien = bien && res.automatico[0] >= -0.01f && res.automatico[1] >= -0.01f && res.automatico[2] <= 0.01f
                                && (res.automatico[0] < 0.3f || enBanda (k0, subBombo)) && (res.automatico[2] > -0.3f || enBanda (kp, notaBajo));
                    dice << U (" · el SUB sube en ") << num (grav::fc (k0), 1) << U (" Hz (la del bombo, ") << conSigno (p0, 1) << " dB) y "
                         << (res.automatico[2] > -0.3f ? U ("el BAJO queda como está (ya estaba ") + conSigno (base.dif[2], 1) + U (" contra la referencia)")
                                                       : U ("el BAJO se corre en ") + num (grav::fc (kp), 1) + U (" Hz (la del bajo, ") + conSigno (pz, 1) + " dB)");
                }
                else if (st == 2)
                {
                    const int kp = picoEntre (m, base, 60.0, 110.0, pz, true);
                    bien = bien && res.automatico[0] >= -0.01f && res.automatico[2] >= -0.01f && res.automatico[1] <= 0.01f
                                && (res.automatico[0] < 0.3f || enBanda (k0, subBajo)) && (res.automatico[1] > -0.3f || enBanda (kp, notaBombo));
                    dice << U (" · el SUB sube en ") << num (grav::fc (k0), 1) << U (" Hz (la del bajo, ") << conSigno (p0, 1) << " dB) y "
                         << (res.automatico[1] > -0.3f ? U ("el BOMBO queda como está (ya estaba ") + conSigno (base.dif[1], 1) + U (" contra la referencia)")
                                                       : U ("el BOMBO se corre en ") + num (grav::fc (kp), 1) + U (" Hz (la del bombo, ") + conSigno (pz, 1) + " dB)");
                }
                else
                {
                    // justo en la referencia, y el SUB con las dos notas
                    double lejos = 0.0;
                    for (int z = 0; z < 3; ++z) lejos = std::max (lejos, (double) std::abs (m.dif[(size_t) z]));
                    const double enB = m.rm[(size_t) juce::roundToInt (grav::indice (subBombo))] - base.rm[(size_t) juce::roundToInt (grav::indice (subBombo))];
                    const double enJ = m.rm[(size_t) juce::roundToInt (grav::indice (subBajo))] - base.rm[(size_t) juce::roundToInt (grav::indice (subBajo))];
                    bien = bien && lejos < 0.15 && (std::abs (res.automatico[0]) < 0.3f || (std::abs (enB) > 0.3 && std::abs (enJ) > 0.3));
                    dice << U (" · las tres quedan a ") << num (lejos, 2) << U (" dB de la referencia · en el SUB mueve ") << conSigno (enB, 1) << U (" dB en 34,6 Hz y ") << conSigno (enJ, 1) << U (" dB en 49 Hz");
                }
                linea (bien, juce::String (nombres[st]) + U (": SUB ") + conSigno (res.automatico[0], 1) + U (" · BOMBO ") + conSigno (res.automatico[1], 1) + U (" · BAJO ") + conSigno (res.automatico[2], 1)
                                 + U (" dB (columnas: ") + conSigno (m.dif[0], 1) + " " + conSigno (m.dif[1], 1) + " " + conSigno (m.dif[2], 1) + ")" + dice
                                 + U (" · anunciado contra medido: ") + num (peor, 2) + " dB");
                anotar (juce::String ("seteo ") + nombres[st] + ": SUB", res.automatico[0], m.z[0] - base.z[0], m.dif[0]);
                anotar (juce::String ("seteo ") + nombres[st] + ": BOMBO", res.automatico[1], m.z[1] - base.z[1], m.dif[1]);
                anotar (juce::String ("seteo ") + nombres[st] + ": BAJO", res.automatico[2], m.z[2] - base.z[2], m.dif[2]);
            }
            {
                // sigue a la perilla: con BOMBO ADELANTE, el BOMBO queda 1,5 dB arriba de la referencia (o donde estaba, si ya estaba
                // más arriba), con la perilla al 40 % y al 100 %
                juce::String txt;
                bool bien = true;
                for (float perilla : { 0.4f, 1.0f })
                {
                    poner ([&] (grav::ConfigShape& k) { limpio (k); k.cantidad = perilla; });
                    const Medida sin = medir();
                    poner ([&] (grav::ConfigShape& k) { limpio (k); k.cantidad = perilla; k.notaBombo = bombo; k.notaBajo = bajo; grav::ponerSeteo (k, 1); });
                    const Medida con = medir();
                    const double espera = std::max (1.5, (double) sin.dif[1]);
                    bien = bien && std::abs (con.dif[1] - espera) < 0.2;
                    txt << U (" · perilla al ") << juce::roundToInt (perilla * 100.0f) << U (" %: BOMBO de ") << conSigno (sin.dif[1], 1) << U (" a ") << conSigno (con.dif[1], 2) << U (" (espera ") << conSigno (espera, 1) << ")";
                    anotar (U ("BOMBO ADELANTE, perilla al ") + juce::String (juce::roundToInt (perilla * 100.0f)) + " %", espera, con.dif[1], sin.dif[1]);
                }
                linea (bien, U ("el seteo sigue a la perilla") + txt);
            }
            {
                // lo que se arrastra se suma encima del seteo
                poner ([&] (grav::ConfigShape& k) { limpio (k); k.notaBombo = bombo; k.notaBajo = bajo; grav::ponerSeteo (k, 1); k.zonaDb[1] = 1.0f; });
                const auto res = b.p.resultados()[0];
                const Medida m = medir();
                const double dio = m.z[1] - base.z[1];
                linea (std::abs (dio - (res.automatico[1] + 1.0)) < 0.12, U ("BOMBO ADELANTE con +1 dB arrastrado en el BOMBO: se mueve ") + conSigno (dio) + U (" dB (el seteo pone ") + conSigno (res.automatico[1]) + U (", más el 1 de encima)"));
                anotar ("BOMBO ADELANTE + 1 arrastrado", res.automatico[1] + 1.0, dio, 0.0);
            }
            {
                // quién lleva el SUB en este tema
                float dif = 0.0f, dif2 = 0.0f;
                const int lleva = grav::quienLlevaElSub (ap, objetivo, bombo, bajo, &dif);
                const int pegadas = grav::quienLlevaElSub (ap, objetivo, 0, 1, &dif2);   // DO y DO#: 2 Hz de distancia, no se separan
                const int igual = grav::quienLlevaElSub (ap, objetivo, bombo, bombo);
                float crudo = 0.0f;   // a lo crudo (sin el objetivo), para ver cuánto pesa la caída natural de los graves
                {
                    const auto kb = (size_t) std::lround (grav::indice (subBombo)), kj = (size_t) std::lround (grav::indice (subBajo));
                    crudo = grav::sumaDb (ap.m[kb], ap.s[kb]) - grav::sumaDb (ap.m[kj], ap.s[kj]);
                }
                linea (pegadas == -1 && igual == -1,
                       U ("quién lleva el SUB en este tema (DO# 34,6 Hz contra SOL 49 Hz): ") + (lleva == 0 ? juce::String ("el bombo") : (lleva == 1 ? juce::String ("el bajo") : U ("no se distingue")))
                           + " (" + conSigno (dif, 1) + U (" dB contra el objetivo; a lo crudo ") + conSigno (crudo, 1) + U (" dB) · con DO y DO# (2 Hz de distancia) o con la misma nota: no se distingue"));
                raiz->setProperty ("quienSub", lleva);
                raiz->setProperty ("difSub", dif);
            }
            {
                // sin haber aprendido: dB fijos
                Banco nuevo (sr);
                nuevo.p.elegirObjetivo (idObjetivo);
                nuevo.p.cfg().autoGain = false;
                nuevo.p.cfg().notaBombo = bombo;
                nuevo.p.cfg().notaBajo = bajo;
                grav::ponerSeteo (nuevo.p.cfg(), 1);
                nuevo.p.cambioShape();
                const auto res = nuevo.p.resultados()[0];
                grav::Curva rm {}, rs {};
                respuestaReal (nuevo, rm, rs);
                const double enSub = rm[(size_t) juce::roundToInt (grav::indice (subBombo))], enBombo = rm[(size_t) juce::roundToInt (grav::indice (notaBombo))],
                             enBajo = rm[(size_t) juce::roundToInt (grav::indice (notaBajo))];
                linea (! res.hay && res.activo && std::abs (res.automatico[0] - 2.0f) < 0.01f && std::abs (res.automatico[1] - 2.5f) < 0.01f && std::abs (res.automatico[2] + 1.0f) < 0.01f
                           && enSub > 0.5 && enBombo > 0.5 && enBajo < -0.3 && enBajo > -9.5,
                       U ("sin aprender · BOMBO ADELANTE con dB fijos: SUB +2 · BOMBO +2,5 · BAJO −1; en 34,6 Hz ") + conSigno (enSub, 1) + U (" dB, en 69,3 Hz ")
                           + conSigno (enBombo, 1) + U (" dB y en 196 Hz ") + conSigno (enBajo, 1) + " dB");
                anotar ("sin aprender: BOMBO ADELANTE", 2.5, enBombo, enBajo);
            }
            {
                // viaja en el proyecto
                poner ([&] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.notaBombo = bombo; k.notaBajo = bajo; grav::ponerSeteo (k, 2); k.zonaDb[2] = -0.5f; });
                const Audio uno = b.entero (tema);
                juce::MemoryBlock estado;
                b.p.getStateInformation (estado);
                Banco otro (sr);
                otro.p.setStateInformation (estado.getData(), (int) estado.getSize());
                const bool igual = otro.p.cfg().seteo == 2 && otro.p.cfg().subDe == 1 && otro.p.cfg().zonaDb == b.p.cfg().zonaDb;
                const double d = mayorDiferencia (uno, otro.entero (tema));
                linea (igual && d == 0.0, U ("el seteo viaja en el proyecto: ") + juce::String (igual ? "igual" : "DISTINTO") + U (" · suena ") + comoDiferencia (d));
                raiz->setProperty ("seteoEstado", d);
            }
        }

        poner ([] (grav::ConfigShape& k) { k = grav::ConfigShape(); });
        raiz->setProperty ("boost", filas);
    }

    // ───── 14. Los casos del DAW de prueba ─────
    // El proyecto guardado y lo que tiene que salir, para que herramientas\daw cargue el VST3 armado (como lo carga un DAW) y
    // compruebe que suena igual que este motor.
    titulo ("14. Casos para el DAW de prueba (herramientas\\daw)");
    {
        auto poner2 = [&b] (const std::function<void (grav::ConfigShape&)>& f) { f (b.p.cfg()); b.p.cambioShape(); };
        bool bien = escribirCrudo (carpeta.getChildFile ("daw-entrada.f32"), tema);
        struct Caso { const char* nombre; const char* que; std::function<void (grav::ConfigShape&)> poner; };
        const std::vector<Caso> casos {
            { "shape-40", "SHAPE al 40 % (como viene)", [] (grav::ConfigShape& k) { k = grav::ConfigShape(); } },
            { "todo", "SHAPE al 70 %, centro y costados, armónicos y BAJO ADELANTE con +1,5 en VOZ",
              [] (grav::ConfigShape& k) { k = grav::ConfigShape(); k.cantidad = 0.7f; k.ms = true; k.armonicos = true; k.notaBombo = 1; k.notaBajo = 7;
                                          grav::ponerSeteo (k, 2); k.zonaDb[4] = 1.5f; } } };
        for (const auto& c : casos)
        {
            poner2 (c.poner);
            const Audio o = b.entero (tema, 512);
            juce::MemoryBlock estado;
            b.p.getStateInformation (estado);
            bien = carpeta.getChildFile (juce::String ("daw-") + c.nombre + ".estado").replaceWithData (estado.getData(), estado.getSize()) && bien;
            bien = escribirCrudo (carpeta.getChildFile (juce::String ("daw-") + c.nombre + ".f32"), o) && bien;
            linea (bien && mayorDiferencia (tema, o) > 1.0e-4, U ("caso «") + c.nombre + U ("»: ") + U (c.que) + " (" + juce::String ((int) estado.getSize()) + " bytes)");
        }
        poner2 ([] (grav::ConfigShape& k) { k = grav::ConfigShape(); });
    }

    // ───── 15. FIX: la foto pesada se achica antes de mandarla ─────
    titulo ("15. FIX: la foto pesada se achica para el buzón (la guardada en la PC queda igual)");
    // en un hilo, como en el plugin (manda desde un hilo aparte)
    std::thread ([&]
    {
        const auto dir = carpeta.getChildFile ("fix-fotos");
        dir.createDirectory();
        auto guardarPng = [] (const juce::Image& img, const juce::File& f)
        {
            f.deleteFile();
            juce::FileOutputStream o (f);
            return o.openedOk() && juce::PNGImageFormat().writeImageToStream (img, o);
        };
        auto kb = [] (juce::int64 bytes) { return juce::String (juce::roundToInt ((double) bytes / 1024.0)) + " KB"; };
        // lo peor para un PNG: ruido, en una ventana grande (1600 × 1000)
        juce::Random azar (8);
        juce::Image grande (juce::Image::RGB, 1600, 1000, false, juce::SoftwareImageType());
        {
            juce::Image::BitmapData d (grande, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < d.height; ++y)
                for (int x = 0; x < d.width; ++x) d.setPixelColour (x, y, juce::Colour ((juce::uint32) azar.nextInt() | 0xff000000u));
        }
        const auto fg = dir.getChildFile ("grande.png");
        guardarPng (grande, fg);
        const auto pesoAntes = fg.getSize();
        juce::MemoryBlock m;
        const bool va = skz::soporte::fotoParaMandar (fg, m);
        const auto img = juce::ImageFileFormat::loadFrom (m.getData(), m.getSize());
        const bool esPng = m.getSize() > 8 && std::memcmp (m.getData(), "\x89PNG", 4) == 0;
        linea (va && esPng && m.getSize() <= skz::soporte::FOTO_LIVIANA && img.isValid() && fg.getSize() == pesoAntes,
               U ("foto de ") + kb (pesoAntes) + U (" (1600 × 1000, antes no viajaba): viaja ") + kb ((juce::int64) m.getSize()) + U (" en PNG, de ")
                   + juce::String (img.getWidth()) + U (" × ") + juce::String (img.getHeight()) + U (" · la guardada sigue igual"));
        // la de siempre (una ventana, liviana): viaja tal cual, byte por byte
        juce::Image chica (juce::Image::RGB, 1180, 700, true, juce::SoftwareImageType());
        {
            juce::Graphics g (chica);
            g.fillAll (juce::Colour (0xff0d0e12));
            for (int i = 0; i < 40; ++i)
            {
                g.setColour (juce::Colour::fromHSV (azar.nextFloat(), 0.7f, 0.9f, 1.0f));
                g.fillRect (azar.nextInt (1100), azar.nextInt (650), 20 + azar.nextInt (200), 4 + azar.nextInt (60));
            }
        }
        const auto fc = dir.getChildFile ("chica.png");
        guardarPng (chica, fc);
        juce::MemoryBlock enDisco, viaja;
        fc.loadFileAsData (enDisco);
        const bool vaChica = skz::soporte::fotoParaMandar (fc, viaja);
        linea (vaChica && viaja == enDisco, U ("foto de ") + kb (fc.getSize()) + U (" (1180 × 700): viaja tal cual"));
    }).join();

    // ───── 16. El objetivo en uso, a mano para SKZ COSMOS ─────
    titulo ("16. El objetivo en uso queda a mano para SKZ COSMOS (objetivo-en-uso.json)");
    {
        const auto f = Procesador::archivoObjetivoEnUso();
        f.deleteFile();
        juce::MemoryBlock estado;
        b.p.getStateInformation (estado);
        Banco otro (sr);
        const bool alCrear = f.existsAsFile();
        otro.p.setStateInformation (estado.getData(), (int) estado.getSize());
        grav::Objetivo leido;
        const auto texto = f.loadFileAsString();
        const bool lee = f.existsAsFile() && grav::Objetivos::deTexto (texto, leido);
        float peor = 0.0f;
        for (int i = 0; i < grav::NB; ++i) peor = std::max (peor, std::abs (leido.t[(size_t) i] - b.p.objetivo.t[(size_t) i]));
        const auto v = juce::JSON::parse (texto);
        const int hz = v["enUso"]["frecuencias"].size(), zs = v["enUso"]["zonas"].size();
        linea (! alCrear, U ("crear el plugin (como cuando el DAW busca plugins) no escribe nada"));
        linea (lee && leido.id == b.p.objetivo.id && peor < 0.011f && hz == grav::NB && zs == grav::NZ,
               U ("al abrir el proyecto queda «") + leido.nombre + U ("» (la curva a ") + juce::String (peor, 3) + U (" dB), con las frecuencias de las ")
                   + juce::String (hz) + U (" bandas y las ") + juce::String (zs) + U (" zonas: ") + f.getFullPathName());
        raiz->setProperty ("objetivoEnUso", f.getFullPathName());
    }

    // ───── 17. La referencia propia de cada zona ─────
    titulo ("17. La referencia propia de cada zona (los platos de un tema, los graves de un stem)");
    {
        Banco r (sr);
        r.p.elegirObjetivo (idObjetivo);
        const grav::Objetivo base = r.p.objetivoBase;
        const double borde = std::pow (2.0, 2.5 / 12.0);   // a dos bandas y media del límite ya no hay cruce entre zonas
        auto peorT = [] (const grav::Objetivo& a, const grav::Objetivo& o, double de, double hasta)
        {
            float peor = 0.0f;
            for (int i = 0; i < NB; ++i)
                if (grav::fc (i) >= de && grav::fc (i) < hasta) peor = std::max (peor, std::abs (a.t[(size_t) i] - o.t[(size_t) i]));
            return peor;
        };
        auto energia = [] (const grav::Curva& c, unsigned zonas)
        {
            double s = 0.0;
            for (int i = 0; i < NB; ++i)
                if (const int z = grav::zonaDeBanda()[(size_t) i]; z >= 0 && (zonas & (1u << z)) != 0) s += std::pow (10.0, c[(size_t) i] / 10.0);
            return 10.0 * std::log10 (s + 1.0e-30);
        };
        auto rangoZ = [] (const grav::Objetivo& ref, const grav::Objetivo& o)   // lo que mira pareceStem
        {
            float lo = 1.0e9f, hi = -1.0e9f;
            for (int z = 0; z < NZ; ++z) { const float d = ref.z[(size_t) z] - o.z[(size_t) z]; lo = std::min (lo, d); hi = std::max (hi, d); }
            return hi - lo;
        };
        linea (! r.p.hayRefZona() && peorT (r.p.objetivo, base, 0.0, 1.0e9) == 0.0f, U ("sin referencias propias, el objetivo que se usa es el elegido, tal cual"));

        // a) un tema entero, 7 dB más fuerte y con los platos 4 dB arriba: PLATOS copia su forma y su volumen
        grav::Objetivo temaB = base;
        temaB.id = "prueba-tema-b";
        temaB.nombre = "Tema B";
        for (int i = 0; i < NB; ++i)
        {
            const float mas = 7.0f + (grav::fc (i) >= 6000.0 ? 4.0f : 0.0f);
            temaB.t[(size_t) i] += mas;
            temaB.m[(size_t) i] += mas;
            temaB.s[(size_t) i] += mas;
        }
        for (int z = 0; z < NZ; ++z) temaB.z[(size_t) z] = base.z[(size_t) z] + 7.0f + (z == 6 ? 4.0f : 0.0f);
        r.p.ponerRefZona (1u << 6, temaB);
        {
            const auto& o = r.p.objetivo;
            float otras = 0.0f, adentro = 0.0f;
            for (int z = 0; z < 6; ++z) otras = std::max (otras, std::abs (o.z[(size_t) z] - base.z[(size_t) z]));
            for (int i = 0; i < NB; ++i)
                if (grav::fc (i) >= 6000.0 * borde && grav::fc (i) < 16000.0 / borde) adentro = std::max (adentro, std::abs (o.t[(size_t) i] - base.t[(size_t) i] - 4.0f));
            const float sube = o.z[6] - base.z[6], afuera = peorT (o, base, 0.0, 6000.0 / borde);
            linea (! grav::pareceStem (temaB, base) && r.p.refZona[6].nivel && std::abs (sube - 4.0f) < 0.05f && otras == 0.0f && adentro < 0.02f && afuera == 0.0f,
                   U ("un tema entero (7 dB más fuerte, platos 4 dB arriba) como referencia de PLATOS: la zona sube ") + num (sube, 2) + U (" dB (pedido 4,00), la curva adentro a ")
                       + num (adentro, 3) + U (" dB; las otras seis zonas se mueven ") + num (otras, 3) + U (" y la curva debajo de 5,2 kHz ") + num (afuera, 3) + " dB");
        }

        // b) un stem de platos (nada debajo de 5 kHz, con forma propia): solo la forma; el volumen de la zona queda el del objetivo
        grav::Objetivo platos;
        platos.id = "prueba-stem-platos";
        platos.nombre = "Stem de platos";
        for (int i = 0; i < NB; ++i)
        {
            const double f = grav::fc (i), q = std::log2 (f / 12000.0) / 0.5;
            const float v = f >= 5000.0 ? (float) (-20.0 + 6.0 * std::exp (-0.5 * q * q)) : -150.0f;
            platos.t[(size_t) i] = platos.m[(size_t) i] = v;
            platos.s[(size_t) i] = -250.0f;   // mono
            platos.sd[(size_t) i] = 1.5f;
        }
        platos.zonasDeLaCurva();
        r.p.sacarRefZona (0x7fu);
        r.p.ponerRefZona (1u << 6, platos);
        {
            const auto& o = r.p.objetivo;
            float lo = 1.0e9f, hi = -1.0e9f, reparto = 0.0f;
            for (int i = 0; i < NB; ++i)
            {
                if (grav::fc (i) < 6000.0 * borde || grav::fc (i) >= 16000.0 / borde) continue;
                const float d = o.t[(size_t) i] - platos.t[(size_t) i], dt = o.t[(size_t) i] - base.t[(size_t) i];
                lo = std::min (lo, d);
                hi = std::max (hi, d);
                reparto = std::max ({ reparto, std::abs (o.m[(size_t) i] - base.m[(size_t) i] - dt), std::abs (o.s[(size_t) i] - base.s[(size_t) i] - dt) });
            }
            const double eDif = energia (o.t, 1u << 6) - energia (base.t, 1u << 6);
            const float zDif = std::abs (o.z[6] - base.z[6]), afuera = peorT (o, base, 0.0, 6000.0 / borde);
            linea (grav::pareceStem (platos, base) && ! r.p.refZona[6].nivel && hi - lo < 0.02f && std::abs (eDif) < 0.1 && zDif < 0.001f && reparto < 0.01f && afuera == 0.0f,
                   U ("un stem de platos (lo reconoce solo: sus zonas difieren ") + num (rangoZ (platos, base), 0) + U (" dB contra el objetivo): adentro de PLATOS la curva es la del stem a ")
                       + num (hi - lo, 3) + U (" dB; la energía de la zona cambia ") + num (eDif, 2) + U (" dB y la de la columna ") + num (zDif, 4)
                       + U (" (queda la del objetivo); el reparto centro/costados cambia ") + num (reparto, 3) + " dB");
        }

        // c) un stem de graves para SUB + BOMBO + BAJO juntos: el balance entre los tres es el del stem; la energía de los tres, la del objetivo
        grav::Objetivo graves = base;
        graves.id = "prueba-stem-graves";
        graves.nombre = "Stem de graves";
        for (int i = 0; i < NB; ++i)
        {
            const double f = grav::fc (i);
            const float v = f < 300.0 ? base.t[(size_t) i] - 30.0f + (f < 60.0 ? 5.0f : (f < 110.0 ? 0.0f : -3.0f)) : -150.0f;
            graves.t[(size_t) i] = graves.m[(size_t) i] = v;
            graves.s[(size_t) i] = -250.0f;
        }
        for (int z = 0; z < NZ; ++z) graves.z[(size_t) z] = z < 3 ? base.z[(size_t) z] - 30.0f + (z == 0 ? 5.0f : (z == 1 ? 0.0f : -3.0f)) : -150.0f;
        r.p.sacarRefZona (0x7fu);
        r.p.ponerRefZona (0x07u, graves);
        {
            const auto& o = r.p.objetivo;
            auto suma3 = [] (const grav::Zonas& z) { return 10.0 * std::log10 (std::pow (10.0, z[0] / 10.0) + std::pow (10.0, z[1] / 10.0) + std::pow (10.0, z[2] / 10.0)); };
            const float subBombo = (o.z[0] - o.z[1]) - (base.z[0] - base.z[1]), bajoBombo = (o.z[2] - o.z[1]) - (base.z[2] - base.z[1]);
            const double juntos = suma3 (o.z) - suma3 (base.z), eDif = energia (o.t, 0x07u) - energia (base.t, 0x07u);
            float otras = 0.0f;
            for (int z = 3; z < NZ; ++z) otras = std::max (otras, std::abs (o.z[(size_t) z] - base.z[(size_t) z]));
            const bool mismoGrupo = r.p.refZona[0].grupo == r.p.refZona[1].grupo && r.p.refZona[1].grupo == r.p.refZona[2].grupo;
            linea (grav::pareceStem (graves, base) && ! r.p.refZona[0].nivel && mismoGrupo && std::abs (subBombo - 5.0f) < 0.05f && std::abs (bajoBombo + 3.0f) < 0.05f
                       && std::abs (juntos) < 0.01 && std::abs (eDif) < 0.1 && otras == 0.0f && peorT (o, base, 250.0 * borde, 1.0e9) == 0.0f,
                   U ("un stem de graves para SUB + BOMBO + BAJO juntos: contra el bombo, el SUB queda ") + num (subBombo, 2) + U (" dB (el stem: +5,00) y el BAJO ") + num (bajoBombo, 2)
                       + U (" (el stem: −3,00); la energía de los tres juntos cambia ") + num (juntos, 3) + U (" dB en las columnas y ") + num (eDif, 2) + U (" en la curva; las otras zonas, ") + num (otras, 3));
            // «copiar también su volumen» a mano se aplica a las tres juntas
            r.p.nivelRefZona (1, true);
            const bool lasTres = r.p.refZona[0].nivel && r.p.refZona[1].nivel && r.p.refZona[2].nivel;
            float tope = 0.0f;
            for (int i = 0; i < NB; ++i) tope = std::max (tope, std::abs (r.p.objetivo.t[(size_t) i] - base.t[(size_t) i]));
            r.p.nivelRefZona (1, false);
            linea (lasTres && tope <= grav::REF_NIVEL_MAX + 0.001f && ! r.p.refZona[2].nivel && std::abs (energia (r.p.objetivo.t, 0x07u) - energia (base.t, 0x07u)) < 0.1,
                   U ("pedirle el volumen a un stem (no tiene sentido) nunca corre el objetivo más de ") + num (tope, 1) + U (" dB (tope ") + num (grav::REF_NIVEL_MAX, 0)
                       + U ("); el cambio vale para las tres zonas puestas juntas y se puede volver"));
        }

        // d) SHAPE la sigue: con REF en PLATOS, la columna queda en la referencia que tenga la zona (con la cuenta de la ventana)
        {
            Banco q (sr);
            q.p.elegirObjetivo (idObjetivo);
            const double seg = q.aprender (tema, 0);
            q.p.cfg().zonaRef[6] = true;
            q.p.cambioShape();
            const auto& ap = q.p.aprendido[0].a;
            // dónde queda cada columna contra la referencia, y cuánto se subió la mezcla para alinearla con el objetivo elegido
            auto columnas = [&] (const grav::ResultadoParte& res, float& off)
            {
                grav::Curva tot {};
                for (int k = 0; k < NB; ++k) tot[(size_t) k] = grav::sumaDb (ap.m[(size_t) k] + res.respM[(size_t) k], ap.s[(size_t) k] + res.respS[(size_t) k]);
                const auto z = grav::energiaZonas (tot);
                off = grav::desplazamiento (q.p.objetivo.paraAlinear(), grav::alisarPot (tot, 1.0 / 3.0));
                grav::Zonas dif {};
                for (int k = 0; k < NZ; ++k) dif[(size_t) k] = z[(size_t) k] + off - q.p.objetivo.z[(size_t) k];
                return dif;
            };
            float offA = 0.0f, offD = 0.0f;
            const auto antes = q.p.resultados()[0];
            const auto difA = columnas (antes, offA);
            q.p.ponerRefZona (1u << 6, temaB);
            const auto despues = q.p.resultados()[0];
            const auto difD = columnas (despues, offD);
            // la perilla de SHAPE ya la acerca a la referencia nueva; el REF pone lo que falta
            const float todo = despues.shape[6] - antes.shape[6], delRef = despues.boost[6] - antes.boost[6];
            float vecinas = 0.0f;
            for (int z = 0; z < 5; ++z) vecinas = std::max (vecinas, std::abs (despues.shape[(size_t) z] - antes.shape[(size_t) z]));
            linea (seg > 0.0 && std::abs (difA[6]) < 0.3f && std::abs (difD[6]) < 0.3f && std::abs (todo - 4.0f) < 0.8f && delRef > 0.5f && vecinas < 0.3f,
                   U ("SHAPE la sigue: con REF en PLATOS la columna queda a ") + num (difA[6], 2) + U (" dB de la referencia; al cambiarla por una con los platos 4 dB más arriba, queda a ")
                       + num (difD[6], 2) + U (" de la nueva: el ecualizador sube la zona ") + num (todo, 2) + U (" dB más (") + num (todo - delRef, 2) + U (" la perilla y ") + num (delRef, 2)
                       + U (" el REF; la alineación de la mezcla se corre ") + num (offD - offA, 2) + U (" dB por los platos más altos); de SUB a VOZ se mueve ") + num (vecinas, 2) + " dB");
        }

        // e) el proyecto: abrirlo deja el mismo objetivo y las mismas referencias; uno sin referencias las saca
        {
            r.p.sacarRefZona (0x7fu);
            r.p.ponerRefZona (0x07u, graves);
            r.p.ponerRefZona (1u << 6, temaB);
            juce::MemoryBlock estado;
            r.p.getStateInformation (estado);
            Banco otro (sr);
            otro.p.setStateInformation (estado.getData(), (int) estado.getSize());
            const auto& a = r.p.objetivo;
            const auto& o = otro.p.objetivo;
            float peor = 0.0f;
            for (int i = 0; i < NB; ++i)
                peor = std::max ({ peor, std::abs (a.t[(size_t) i] - o.t[(size_t) i]), std::abs (a.m[(size_t) i] - o.m[(size_t) i]), std::abs (a.s[(size_t) i] - o.s[(size_t) i]), std::abs (a.sd[(size_t) i] - o.sd[(size_t) i]) });
            for (int z = 0; z < NZ; ++z) peor = std::max ({ peor, std::abs (a.z[(size_t) z] - o.z[(size_t) z]), std::abs (a.zsd[(size_t) z] - o.zsd[(size_t) z]) });
            bool mismas = true;
            for (int z = 0; z < NZ; ++z)
            {
                const auto& x = r.p.refZona[(size_t) z];
                const auto& y = otro.p.refZona[(size_t) z];
                mismas = mismas && x.hay == y.hay && (! x.hay || (x.nivel == y.nivel && x.grupo == y.grupo && x.o.nombre == y.o.nombre));
            }
            Banco limpio (sr);
            limpio.p.elegirObjetivo (idObjetivo);
            juce::MemoryBlock sinNada;
            limpio.p.getStateInformation (sinNada);
            otro.p.setStateInformation (sinNada.getData(), (int) sinNada.getSize());
            linea (peor == 0.0f && mismas && otro.p.objetivo.id == base.id && ! otro.p.hayRefZona() && peorT (otro.p.objetivo, base, 0.0, 1.0e9) == 0.0f,
                   U ("el proyecto guarda las referencias propias (") + juce::String ((int) estado.getSize() / 1024) + U (" KB con dos): al abrirlo el objetivo es el mismo (diferencia ")
                       + num (peor, 6) + U (" dB) y las zonas miran a lo mismo; un proyecto sin referencias las saca"));
        }

        // f) con audio de verdad: el tema entero y un stem de platos fabricado (el mismo tema con un pasa altos empinado en 5 kHz)
        {
            auto medirArchivo = [] (const juce::File& f, grav::MedidaTema& m)
            {
                juce::AudioFormatManager fm;
                fm.registerBasicFormats();
                std::unique_ptr<juce::AudioFormatReader> lector (fm.createReaderFor (f));
                std::atomic<bool> cortar { false };
                std::atomic<float> avance { 0.0f };
                return lector != nullptr && grav::Objetivos::medirTema (*lector, m, cortar, avance);
            };
            grav::MedidaTema mt, ms;
            const bool leeTema = medirArchivo (aca.getChildFile (args[0]), mt);
            const auto pasaAltos = grav::rbj (false, sr, 5000.0, 0.707);
            const auto fStem = carpeta.getChildFile ("stem-platos-fabricado.wav");
            const bool leeStem = escribir (fStem, filtrar (completo, { pasaAltos, pasaAltos, pasaAltos, pasaAltos })) && medirArchivo (fStem, ms);
            const auto refTema = grav::Objetivos::referenciaDeTemas ("Tema entero", { mt });
            const auto refStem = grav::Objetivos::referenciaDeTemas ("Stem de platos fabricado", { ms });
            linea (leeTema && leeStem && ! grav::pareceStem (refTema, base) && grav::pareceStem (refStem, base),
                   U ("medidos de verdad: el tema entero no es un stem (sus zonas difieren ") + num (rangoZ (refTema, base), 1) + U (" dB contra el objetivo; el corte está en ")
                       + num (grav::STEM_DB, 0) + U (") y el stem de platos fabricado sí (") + num (rangoZ (refStem, base), 0) + " dB)");
            const bool guardo = grav::Objetivos::guardarReferencia (refStem);
            bool esta = false;
            float dif = 1.0e9f;
            for (const auto& g : grav::Objetivos::referenciasGuardadas())
                if (g.nombre == refStem.nombre) { esta = true; dif = peorT (g, refStem, 0.0, 1.0e9); }
            r.p.sacarRefZona (0x7fu);
            r.p.ponerRefZona (1u << 6, refStem);
            const auto& o = r.p.objetivo;
            const double eDif = energia (o.t, 1u << 6) - energia (base.t, 1u << 6);
            float corre = 0.0f;
            for (int i = 0; i < NB; ++i) corre = std::max (corre, std::abs (o.t[(size_t) i] - base.t[(size_t) i]));
            linea (guardo && esta && dif == 0.0f && ! r.p.refZona[6].nivel && std::abs (eDif) < 0.15 && corre <= grav::REF_FORMA_MAX + 0.001f && peorT (o, base, 0.0, 6000.0 / borde) == 0.0f,
                   U ("la referencia medida queda guardada (") + grav::carpetaReferencias().getFileName() + U (") y vuelve igual (") + num (dif, 6) + U (" dB); puesta en PLATOS, la energía de la zona cambia ")
                       + num (eDif, 2) + U (" dB y la curva se aparta del objetivo ") + num (corre, 1) + U (" dB como mucho (tope ") + num (grav::REF_FORMA_MAX, 0) + ")");
            raiz->setProperty ("refZonaStem", lista (o.t));
        }
    }

    // ───── 18. El tono: la referencia se pasa al tono del tema ─────
    titulo ("18. El tono: la referencia se pasa al tono del tema");
    {
        static const char* NOTAS[12] { "DO", "DO#", "RE", "RE#", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "LA#", "SI" };
        auto nota = [] (int n) { return n < 0 ? juce::String ("?") : juce::String (NOTAS[n % 12]); };
        auto mod12 = [] (int n) { return ((n % 12) + 12) % 12; };
        const auto base = b.p.objetivos.copia (b.p.objetivos.buscar (idObjetivo));

        // a) las cuentas, sobre una curva fabricada: un piso inclinado con la nota LA (55, 110, 165 y 220 Hz) asomando 12 dB
        grav::Curva piso {}, fab {};
        for (int i = 0; i < NB; ++i) piso[(size_t) i] = (float) (-20.0 - 3.0 * std::log2 (grav::fc (i) / 100.0));
        fab = piso;
        for (int i : { 22, 34, 41, 46 }) fab[(size_t) i] += 12.0f;
        {
            const auto c3 = grav::correrNotas (fab, 3);
            auto potencia = [] (const grav::Curva& c, double de, double a)
            {
                double e = 0.0;
                for (int i = 0; i < NB; ++i) if (grav::fc (i) >= de && grav::fc (i) < a) e += std::pow (10.0, c[(size_t) i] / 10.0);
                return 10.0 * std::log10 (e + 1e-30);
            };
            float agudos = 0.0f, igual = 0.0f, vuelta = 0.0f;
            const auto ida = grav::correrNotas (grav::correrNotas (fab, 3), -3), cero = grav::correrNotas (fab, 0);
            for (int i = 0; i < NB; ++i)
            {
                if (grav::fc (i) >= 6000.0) agudos = std::max (agudos, std::abs (c3[(size_t) i] - fab[(size_t) i]));
                igual = std::max (igual, std::abs (cero[(size_t) i] - fab[(size_t) i]));
                vuelta = std::max (vuelta, std::abs (ida[(size_t) i] - fab[(size_t) i]));
            }
            const float nueva = c3[25] - piso[25], vieja = c3[22] - piso[22];
            const double eDif = potencia (c3, 27.0, 400.0) - potencia (fab, 27.0, 400.0);
            linea (std::abs (nueva - 12.0f) < 1.5f && std::abs (vieja) < 1.0f && std::abs (eDif) < 0.3 && agudos < 0.001f && igual == 0.0f && vuelta < 1.0f,
                   U ("correr las notas 3 semitonos: la de 55 Hz pasa a 65 (asoma ") + num (nueva, 1) + U (" dB; donde estaba queda a ") + num (vieja, 2) + U (" del piso); la energía de los graves cambia ")
                       + num (eDif, 2) + U (" dB; de 6 kHz para arriba no se toca (") + num (agudos, 4) + U ("); con 0 semitonos queda idéntica; ida y vuelta, a ") + num (vuelta, 2) + " dB");
            int bien = 0;
            for (int k = -6; k <= 6; ++k) if (grav::tonoDe (grav::correrNotas (fab, k)).nota == mod12 (9 + k)) ++bien;
            const auto tf = grav::tonoDe (fab);
            auto deMuestra = base;
            deMuestra.medirTono();
            linea (tf.nota == 9 && tf.banda == 22 && bien == 13 && base.muestra && deMuestra.tono == -1 && grav::tonoDe (piso).nota == -1,
                   U ("la nota de los graves: en la fabricada encuentra ") + nota (tf.nota) + U (" (banda ") + juce::String (tf.banda) + U (", ") + num (grav::fc (tf.banda), 0) + U (" Hz; claridad ") + num (tf.claridad, 1)
                       + U (" dB); corrida de −6 a +6 la sigue ") + juce::String (bien) + U (" de 13 veces; una curva de muestra o un piso liso no tienen nota"));
            // el camino: el más corto; con dos caminos casi iguales, el que deja la nota más cerca de la del tema
            const bool caminos = grav::semitonosAlTono (0, 4) == 4 && grav::semitonosAlTono (4, 0) == -4 && grav::semitonosAlTono (0, 5) == 5 && grav::semitonosAlTono (0, 7) == -5
                                 && grav::semitonosAlTono (0, 7, 25, 32) == 7 && grav::semitonosAlTono (0, 7, 25, 20) == -5 && grav::semitonosAlTono (0, 6) == -6 && grav::semitonosAlTono (0, 6, 25, 31) == 6
                                 && grav::semitonosAlTono (-1, 5) == 0 && grav::semitonosAlTono (5, -1) == 0 && grav::semitonosAlTono (3, 3) == 0;
            bool tope = true;
            for (int de = 0; de < 12; ++de) for (int a = 0; a < 12; ++a) for (int bd : { -1, 16, 22, 30 }) for (int ba : { -1, 16, 22, 30 })
            {
                const int k = grav::semitonosAlTono (de, a, bd, ba);
                tope = tope && std::abs (k) <= grav::TONO_MAX && mod12 (de + k) == a;
            }
            linea (caminos && tope, U ("el camino entre dos tonos: el más corto (DO → MI sube 4; DO → SOL baja 5, o sube 7 si así la nota queda al lado de la del tema); siempre llega y nunca corre más de ")
                                        + juce::String (grav::TONO_MAX) + " semitonos");
        }

        // b) con audio de verdad: el mismo tema en 13 tonos (subirle o bajarle la velocidad, como a un disco)
        auto medirArchivo = [] (const juce::File& f, grav::MedidaTema& m)
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> lector (fm.createReaderFor (f));
            std::atomic<bool> cortar { false };
            std::atomic<float> avance { 0.0f };
            return lector != nullptr && grav::Objetivos::medirTema (*lector, m, cortar, avance);
        };
        auto transportar = [] (const Audio& a, int semitonos)
        {
            if (semitonos == 0) return a;
            const double paso = std::pow (2.0, semitonos / 12.0);
            Audio o;
            o.sr = a.sr;
            const int n = (int) std::floor ((a.n() - 32) / paso);
            o.largo (n);
            juce::LagrangeInterpolator il, ir;
            il.process (paso, a.l.data(), o.l.data(), n);
            ir.process (paso, a.r.data(), o.r.data(), n);
            return o;
        };
        std::array<grav::MedidaTema, 13> medidas;
        std::array<grav::Objetivo, 13> refs;
        std::array<Audio, 13> audios;
        bool leyo = true;
        const auto fTono = carpeta.getChildFile ("tono-de-prueba.wav");
        for (int k = -6; k <= 6; ++k)
        {
            const size_t j = (size_t) (k + 6);
            audios[j] = transportar (completo, k);
            leyo = escribir (fTono, audios[j]) && medirArchivo (fTono, medidas[j]) && leyo;
            refs[j] = grav::Objetivos::referenciaDeTemas ("Tema " + juce::String (k), { medidas[j] });
            refs[j].id = "ref-tono-" + juce::String (k + 6);
        }
        fTono.deleteFile();
        const int t0 = refs[6].tono;
        int aciertos = 0;
        juce::String lasNotas;
        float claroMin = 1.0e9f;
        for (int k = -6; k <= 6; ++k)
        {
            const auto& r = refs[(size_t) (k + 6)];
            if (t0 >= 0 && r.tono == mod12 (t0 + k)) ++aciertos;
            claroMin = std::min (claroMin, r.tonoClaro);
            lasNotas << (k > -6 ? " " : "") << nota (r.tono);
        }
        linea (leyo && t0 >= 0 && aciertos >= 11 && refs[6].hayFina,
               U ("el tema medido en 13 tonos (de 6 semitonos abajo a 6 arriba): le encuentra ") + nota (t0) + U (" y lo sigue ") + juce::String (aciertos) + U (" de 13 veces (") + lasNotas
                   + U ("); la claridad más baja, ") + num (claroMin, 1) + " dB");
        auto rmsGraves = [] (const grav::Curva& x, const grav::Curva& y)
        {
            double s = 0.0; int n = 0;
            for (int i = 0; i < NB; ++i) if (grav::fc (i) >= 27.0 && grav::fc (i) <= 250.0) { const double d = x[(size_t) i] - y[(size_t) i]; s += d * d; ++n; }
            return std::sqrt (s / std::max (1, n));
        };
        auto zonasGraves = [] (const grav::Objetivo& x, const grav::Objetivo& y) { return std::max ({ std::abs (x.z[0] - y.z[0]), std::abs (x.z[1] - y.z[1]), std::abs (x.z[2] - y.z[2]) }); };

        // c) la referencia en otro tono, pasada al del tema, se parece a la que ya estaba en ese tono
        {
            juce::String filas;
            double sinSuma = 0.0, conSuma = 0.0, zSin = 0.0, zCon = 0.0;
            int mejora = 0, casos = 0;
            for (int k : { -5, -4, -2, 3, 4, 5 })
            {
                const auto& r = refs[(size_t) (k + 6)];
                const auto pasada = grav::enTono (r, -k);
                const double sin = rmsGraves (r.t, refs[6].t), con = rmsGraves (pasada.t, refs[6].t);
                sinSuma += sin; conSuma += con; zSin += zonasGraves (r, refs[6]); zCon += zonasGraves (pasada, refs[6]);
                ++casos;
                if (con < sin) ++mejora;
                filas << (filas.isEmpty() ? "" : "; ") << (k > 0 ? "+" : "") << k << ": " << num (sin, 2) << U (" → ") << num (con, 2);
            }
            linea (mejora == casos && conSuma < 0.7 * sinSuma && zCon < zSin,
                   U ("la referencia en otro tono contra la misma en el tono del tema, en los graves (dB de diferencia, sin pasar → pasada): ") + filas + U (". En promedio ") + num (sinSuma / casos, 2) + U (" → ")
                       + num (conSuma / casos, 2) + U (" dB; las columnas de SUB, BOMBO y BAJO, de ") + num (zSin / casos, 2) + U (" a ") + num (zCon / casos, 2) + " dB");
            // sin lo fino (medida con una versión anterior): se pasa desde la curva alisada
            auto vieja = refs[10];   // 4 semitonos arriba
            vieja.hayFina = false;
            vieja.medirTono();
            const bool noAdivina = vieja.tono == -1 && grav::enTono (vieja, -4).corrido == 0;
            vieja.tono = refs[10].tono;   // el usuario dice en qué tono está
            vieja.tonoAMano = true;
            const auto pasada = grav::enTono (vieja, -4);
            const double sin = rmsGraves (vieja.t, refs[6].t), con = rmsGraves (pasada.t, refs[6].t);
            linea (noAdivina && con < sin && pasada.corrido == -4,
                   U ("una referencia medida con una versión anterior (sin las notas enteras): su tono no se adivina y queda tal cual; cuando el usuario dice el tono se pasa, desde la curva alisada: ")
                       + num (sin, 2) + U (" → ") + num (con, 2) + " dB");
            // el archivo: lo fino y la nota van y vuelven; una curva de muestra no los lleva
            grav::Objetivo vuelta;
            const auto texto = grav::Objetivos::aTexto (refs[10]);
            const bool lee = grav::Objetivos::deTexto (texto, vuelta);
            float difFina = 0.0f;
            for (int i = 0; i < NB; ++i) difFina = std::max ({ difFina, std::abs (vuelta.mf[(size_t) i] - refs[10].mf[(size_t) i]), std::abs (vuelta.sf[(size_t) i] - refs[10].sf[(size_t) i]) });
            const auto deMuestra = grav::Objetivos::aTexto (base);
            linea (lee && vuelta.hayFina && vuelta.tono == refs[10].tono && difFina < 0.01f && ! deMuestra.contains ("\"mf\"") && ! deMuestra.contains ("\"tono\""),
                   U ("el archivo de la referencia guarda las notas enteras y el tono (") + juce::String (texto.length() / 1024) + U (" KB; vuelve a ") + num (difFina, 4) + U (" dB); una curva de muestra no los lleva"));
        }

        // d) un estilo con dos temas en tonos distintos: se juntan en el tono del primero
        {
            const auto dos = grav::Objetivos::referenciaDeTemas ("Dos tonos", { medidas[6], medidas[11] });
            grav::Curva antes {};
            for (int i = 0; i < NB; ++i) antes[(size_t) i] = 0.5f * (refs[6].t[(size_t) i] + refs[11].t[(size_t) i]);   // lo que salía antes: el promedio tal cual
            const double sin = rmsGraves (antes, refs[6].t), con = rmsGraves (dos.t, refs[6].t);
            const auto uno = grav::Objetivos::referenciaDeTemas ("Uno", { medidas[6] });
            float igual = 0.0f;
            for (int i = 0; i < NB; ++i) igual = std::max (igual, std::abs (uno.t[(size_t) i] - refs[6].t[(size_t) i]));
            linea (dos.tono == t0 && con < sin && igual == 0.0f,
                   U ("un estilo hecho con el tema y el mismo 5 semitonos arriba queda en ") + nota (dos.tono) + U (": sus graves se apartan ") + num (con, 2) + U (" dB de los del tema solo (promediando sin juntar los tonos, ")
                       + num (sin, 2) + ")");
        }

        // e) en el plugin: el tema aprendido, con la referencia 4 semitonos arriba
        {
            Banco q (sr);
            q.p.objetivos.agregarDeProyecto (refs[10]);
            q.p.objetivos.agregarDeProyecto (refs[6]);
            const bool elegida = q.p.elegirObjetivo (refs[10].id);
            float sinAprender = 0.0f;
            for (int i = 0; i < NB; ++i) sinAprender = std::max (sinAprender, std::abs (q.p.objetivo.t[(size_t) i] - refs[10].t[(size_t) i]));
            const bool noSabe = q.p.tonoTema().nota < 0 && q.p.corridoBase == 0 && sinAprender == 0.0f && q.p.convertirTono;
            const double seg = q.aprender (tema, 0);
            const auto mio = q.p.tonoTema();
            auto pedido = [&q] ()
            {
                const auto res = q.p.resultados()[0];
                double s = 0.0, peor = 0.0; int n = 0;
                for (int i = 0; i < NB; ++i)
                    if (grav::fc (i) >= 27.0 && grav::fc (i) <= 250.0) { const double d = res.pedM[(size_t) i] - res.pedBoost[(size_t) i]; s += d * d; peor = std::max (peor, std::abs (d)); ++n; }
                return std::pair<double, double> (std::sqrt (s / std::max (1, n)), peor);
            };
            const int corrido = q.p.corridoBase;
            const auto con = pedido();
            const double cerca = rmsGraves (q.p.objetivo.t, refs[6].t);
            q.p.ponerConvertir (false);
            const auto sin = pedido();
            const double lejos = rmsGraves (q.p.objetivo.t, refs[6].t);
            const bool apagado = q.p.corridoBase == 0;
            q.p.ponerConvertir (true);
            q.p.elegirObjetivo (refs[6].id);
            const auto propia = pedido();
            q.p.elegirObjetivo (refs[10].id);
            linea (elegida && noSabe && seg > 0.0 && mio.nota == t0 && mio.origen == 3 && corrido == -4 && apagado && cerca < lejos && con.first < sin.first,
                   U ("sin aprender no sabe el tono del tema y no pasa nada; al aprender le encuentra ") + nota (mio.nota) + U (" y baja la referencia ") + juce::String (-corrido) + U (" semitonos (")
                       + nota (refs[10].tono) + U (" → ") + nota (mio.nota) + U ("): el objetivo queda a ") + num (cerca, 2) + U (" dB del que ya estaba en ese tono (sin pasar, ") + num (lejos, 2) + ")");
            linea (con.first < sin.first && con.second <= sin.second + 0.5,
                   U ("lo que SHAPE le pide a los graves del tema (RMS y máximo, dB): con la referencia tal cual ") + num (sin.first, 2) + " y " + num (sin.second, 1) + U ("; pasada a su tono ") + num (con.first, 2) + " y "
                       + num (con.second, 1) + U ("; con la referencia que ya estaba en su tono ") + num (propia.first, 2) + " y " + num (propia.second, 1));
            raiz->setProperty ("tonoObjetivoSin", lista (refs[10].t));
            raiz->setProperty ("tonoObjetivoCon", lista (q.p.objetivo.t));
            raiz->setProperty ("tonoObjetivoPropio", lista (refs[6].t));

            // el tono a mano: el del tema, la nota del bajo y el de la referencia
            q.p.ponerTonoTema (mod12 (t0 + 2));
            const bool aMano = q.p.corridoBase == -2 && q.p.tonoTema().origen == 1;
            q.p.ponerTonoTema (-1);
            q.p.cfg().notaBajo = mod12 (t0 + 1);
            q.p.cambioShape();
            const bool delBajo = q.p.corridoBase == -3 && q.p.tonoTema().origen == 2;
            q.p.cfg().notaBajo = -1;
            q.p.cambioShape();
            const bool volvio = q.p.corridoBase == -4;
            q.p.ponerTonoDe (refs[10].id, mod12 (t0 + 5));
            const bool refAMano = q.p.corridoBase == -5 && q.p.objetivoBase.tonoAMano;
            q.p.ponerTonoDe (refs[10].id, -1);
            const bool refSola = q.p.corridoBase == -4 && ! q.p.objetivoBase.tonoAMano && q.p.objetivoBase.tono == refs[10].tono;
            linea (aMano && delBajo && volvio && refAMano && refSola,
                   U ("el tono se puede poner a mano: el del tema (corre 2), la nota del bajo si está puesta (corre 3) y el de la referencia (corre 5); al soltarlos vuelve a lo que encontró solo (4)"));

            // la referencia propia de una zona también se pasa (de SUB a VOZ); en PLATOS no hay notas que correr
            q.p.elegirObjetivo (idObjetivo);
            q.p.ponerRefZona (0x07u, refs[10]);
            q.p.ponerRefZona (1u << 6, refs[10]);
            const bool zonas = q.p.corridoBase == 0 && q.p.corridoRef[0] == -4 && q.p.corridoRef[1] == -4 && q.p.corridoRef[2] == -4 && q.p.corridoRef[6] == 0;
            const float zSub = q.p.objetivo.z[0], zBombo = q.p.objetivo.z[1];
            q.p.ponerConvertir (false);
            const float zSubSin = q.p.objetivo.z[0], zBomboSin = q.p.objetivo.z[1];
            q.p.ponerConvertir (true);
            linea (zonas && (std::abs (zSub - zSubSin) > 0.05f || std::abs (zBombo - zBomboSin) > 0.05f),
                   U ("la referencia propia de una zona también se pasa (SUB, BOMBO y BAJO: 4 semitonos; PLATOS: nada): la columna del SUB queda ") + num (zSub - zSubSin, 2) + U (" dB y la del BOMBO ")
                       + num (zBombo - zBomboSin, 2) + U (" contra sin pasar"));
            q.p.sacarRefZona (0x7fu);
            q.p.elegirObjetivo (refs[10].id);

            // el proyecto: guarda el tono elegido y si se pasa; uno guardado con una versión anterior no pasa nada
            q.p.ponerTonoTema (mod12 (t0 + 2));
            juce::MemoryBlock estado;
            q.p.getStateInformation (estado);
            Banco otro (sr);
            otro.p.setStateInformation (estado.getData(), (int) estado.getSize());
            float dif = 0.0f;
            for (int i = 0; i < NB; ++i) dif = std::max (dif, std::abs (otro.p.objetivo.t[(size_t) i] - q.p.objetivo.t[(size_t) i]));
            const bool vuelve = otro.p.tonoPuesto == mod12 (t0 + 2) && otro.p.convertirTono && otro.p.corridoBase == -2 && dif == 0.0f && otro.p.objetivoBase.hayFina;
            q.p.ponerTonoTema (-1);
            q.p.getStateInformation (estado);
            bool viejoBien = false;
            float difViejo = 1.0e9f;
            if (auto xml = juce::AudioProcessor::getXmlFromBinary (estado.getData(), (int) estado.getSize()))
            {
                if (auto* hijo = xml->getChildByName ("Tono")) xml->removeChildElement (hijo, true);
                juce::MemoryBlock viejo;
                juce::AudioProcessor::copyXmlToBinary (*xml, viejo);
                Banco deAntes (sr);
                deAntes.p.setStateInformation (viejo.getData(), (int) viejo.getSize());
                difViejo = 0.0f;
                for (int i = 0; i < NB; ++i) difViejo = std::max (difViejo, std::abs (deAntes.p.objetivo.t[(size_t) i] - refs[10].t[(size_t) i]));
                viejoBien = ! deAntes.p.convertirTono && deAntes.p.corridoBase == 0 && deAntes.p.aprendido[0].a.hay;
            }
            linea (vuelve && viejoBien && difViejo == 0.0f,
                   U ("el proyecto guarda el tono elegido y vuelve con el mismo objetivo (diferencia ") + num (dif, 6) + U (" dB; ") + juce::String ((int) estado.getSize() / 1024)
                       + U (" KB); uno guardado con una versión anterior abre sin pasar nada de tono: suena como sonaba (") + num (difViejo, 6) + " dB)");
        }
    }

    // ───── 19. La biblioteca de referencias: el tempo y los datos de cada una ─────
    titulo ("19. La biblioteca de referencias");
    {
        // a) el tempo, con temas fabricados: bombo en cada negra, platillo en cada contratiempo y redoblante en el 2 y el 4
        auto fabricar = [sr] (double bpm, double segundos, bool conBombo)
        {
            Audio a;
            a.sr = sr;
            a.largo ((int) (sr * segundos));
            juce::Random azar (1234);
            const double negra = sr * 60.0 / bpm;
            for (int golpe = 0; (double) golpe * negra * 0.5 < (double) a.n(); ++golpe)
            {
                const int de = (int) std::round ((double) golpe * negra * 0.5);
                const bool enNegra = golpe % 2 == 0, redo = enNegra && (golpe / 2) % 2 == 1;
                const int largo = (int) (sr * 0.18);
                for (int i = 0; i < largo && de + i < a.n(); ++i)
                {
                    const double t = (double) i / sr;
                    float v = 0.0f;
                    if (enNegra && conBombo) v += (float) (0.7 * std::exp (-t * 22.0) * std::sin (2.0 * juce::MathConstants<double>::pi * (48.0 * t + 14.0 * (1.0 - std::exp (-t * 40.0)))));
                    if (! enNegra) v += (float) (0.12 * std::exp (-t * 90.0) * (azar.nextDouble() * 2.0 - 1.0));
                    if (redo) v += (float) (0.25 * std::exp (-t * 30.0) * (azar.nextDouble() * 2.0 - 1.0));
                    a.l[(size_t) (de + i)] += v;
                    a.r[(size_t) (de + i)] += v;
                }
            }
            return a;
        };
        auto medirArchivo = [] (const juce::File& f, grav::MedidaTema& m)
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> lector (fm.createReaderFor (f));
            std::atomic<bool> cortar { false };
            std::atomic<float> avance { 0.0f };
            return lector != nullptr && grav::Objetivos::medirTema (*lector, m, cortar, avance);
        };
        const auto fTempo = carpeta.getChildFile ("tempo-de-prueba.wav");
        juce::String filas;
        int bien = 0, casos = 0;
        float peor = 0.0f;
        for (double bpm : { 90.0, 100.0, 118.0, 122.0, 124.0, 126.0, 128.0, 130.0, 133.0, 140.0, 150.0, 174.0, 127.5 })
        {
            grav::MedidaTema m;
            const bool lee = escribir (fTempo, fabricar (bpm, 40.0, true)) && medirArchivo (fTempo, m);
            ++casos;
            if (lee && std::abs (m.bpm - (float) bpm) <= 0.15f) ++bien;
            peor = std::max (peor, std::abs (m.bpm - (float) bpm));
            filas << (filas.isEmpty() ? "" : " ") << num (m.bpm, std::abs (m.bpm - std::round (m.bpm)) > 0.01f ? 1 : 0);
        }
        grav::MedidaTema sinPulso, delTema;
        Audio ruido;
        ruido.sr = sr;
        ruido.largo ((int) (sr * 20.0));
        {
            juce::Random azar (77);
            double lento = 0.0;
            for (int i = 0; i < ruido.n(); ++i) { lento += 0.0005 * ((azar.nextDouble() * 2.0 - 1.0) - lento); ruido.l[(size_t) i] = ruido.r[(size_t) i] = (float) (lento * 40.0); }
        }
        const bool leeRuido = escribir (fTempo, ruido) && medirArchivo (fTempo, sinPulso);
        fTempo.deleteFile();
        const bool leeTema = medirArchivo (aca.getChildFile (args[0]), delTema);
        linea (bien == casos && leeRuido && sinPulso.bpm == 0.0f && leeTema,
               U ("el tempo de 13 temas fabricados (90 100 118 122 124 126 128 130 133 140 150 174 127,5): ") + filas + U (" · el peor se aparta ") + num (peor, 2) + U (" BPM; un ruido sin pulso queda sin tempo (")
                   + num (sinPulso.bpm, 1) + U ("); al tema de la prueba le encuentra ") + num (delTema.bpm, 1) + " BPM");
        raiz->setProperty ("bpmDelTema", delTema.bpm);

        // b) cargar temas: cada uno queda como una referencia, con su género; se ven todos juntos con sus datos
        for (const auto& v : grav::Objetivos::biblioteca()) if (juce::File (v.archivo).isAChildOf (carpeta)) juce::File (v.archivo).deleteFile();   // la carpeta de la prueba, de cero
        const auto fA = carpeta.getChildFile ("Biblio techno 128.wav"), fB = carpeta.getChildFile ("Biblio house 124.wav"), fC = carpeta.getChildFile ("Biblio no es audio.wav");
        escribir (fA, fabricar (128.0, 24.0, true));
        escribir (fB, fabricar (124.0, 24.0, true));
        fC.replaceWithText ("esto no es un tema");
        Banco q (sr);
        auto esperar = [&q] { for (int i = 0; i < 3000 && q.p.propioEstado.load() == 1; ++i) juce::Thread::sleep (10); const int e = q.p.propioEstado.load(); q.p.propioEstado = 0; return e; };
        q.p.medirBiblioteca ({ fA, fC }, "Techno");
        const int e1 = esperar();
        const auto fallo1 = q.p.propioError;
        q.p.medirBiblioteca ({ fB }, "House");
        const int e2 = esperar();
        auto todas = grav::Objetivos::biblioteca();
        const grav::Objetivo* tA = nullptr;
        const grav::Objetivo* tB = nullptr;
        for (const auto& v : todas) { if (v.nombre == "Biblio techno 128") tA = &v; if (v.nombre == "Biblio house 124") tB = &v; }
        const bool datos = tA != nullptr && tB != nullptr && tA->genero == "Techno" && tB->genero == "House" && tA->bpm == 128.0f && tB->bpm == 124.0f && tA->tono >= 0 && tA->hayFina
                           && tA->fecha > 0 && std::abs (tA->segundos - 24.0) < 1.0 && ! tA->esEstilo && tA->archivo.isNotEmpty();
        linea (e1 == 2 && e2 == 2 && todas.size() == 2 && datos && fallo1.contains ("no es audio") && q.p.biblioVersion.load() == 2,
               U ("cargar tres archivos en dos tandas deja dos referencias (el que no es audio se avisa: ") + fallo1 + U ("): ")
                   + (tA != nullptr ? tA->nombre + U (" · ") + tA->genero + U (" · ") + num (tA->bpm, 0) + U (" BPM · tono ") + juce::String (tA->tono) + U (" · ") + num (tA->segundos, 0) + " s" : juce::String ("?")));

        // c) corregir los datos a mano, medirla de nuevo y borrarla
        bool corrige = false, conserva = false, borra = false, usa = false, enZona = false, vuelve = false, seEntera = false;
        if (tA != nullptr && tB != nullptr)
        {
            auto a = *tA;
            const auto b2 = *tB;   // copias: la lista se vuelve a leer más abajo
            const int tonoMedido = a.tono;
            a.genero = "Peak time";
            a.bpm = 64.0f;
            a.bpmAMano = true;
            a.tono = (a.tono + 7) % 12;
            a.tonoAMano = true;
            const int tonoPuesto = a.tono;
            corrige = grav::Objetivos::guardarDatos (a);
            q.p.medirBiblioteca ({ fA }, "");   // el mismo tema otra vez, sin decir el género
            esperar();
            todas = grav::Objetivos::biblioteca();
            for (const auto& v : todas)
                if (v.nombre == "Biblio techno 128") conserva = v.genero == "Peak time" && v.bpm == 64.0f && v.bpmAMano && v.tono == tonoPuesto && v.tonoAMano && todas.size() == 2;
            // usarla para todo el tema y para una zona
            q.p.usarDeBiblioteca (b2);
            usa = q.p.objetivoBase.id == b2.id && q.p.objetivo.nombre == b2.nombre && q.p.objetivos.buscar (b2.id) >= 0;
            q.p.elegirObjetivo (idObjetivo);
            q.p.ponerRefZona (1u << 2, b2, -1);
            enZona = q.p.refZona[2].hay && q.p.refZona[2].o.id == b2.id;
            q.p.sacarRefZona (0x7fu);
            // «el que encontró solo»: el BPM y el tono vuelven a los medidos (el medido queda guardado aunque se ponga otro a mano)
            for (const auto& v : todas)
                if (v.nombre == "Biblio techno 128")
                {
                    const bool guardaElMedido = v.bpmMedido == 128.0f;
                    auto c = v;
                    c.bpmAMano = false;
                    c.tonoAMano = false;
                    grav::Objetivos::guardarDatos (c);
                    for (const auto& w : grav::Objetivos::biblioteca())
                        if (w.nombre == v.nombre) vuelve = guardaElMedido && w.bpm == 128.0f && ! w.bpmAMano && ! w.tonoAMano && w.tono == tonoMedido && w.genero == "Peak time";
                }
            // corregirle el tono a una que está puesta: el plugin se entera y la pasa de nuevo
            {
                q.p.usarDeBiblioteca (b2);
                auto c = b2;
                c.tono = (b2.tono + 5) % 12;
                c.tonoAMano = true;
                c.genero = "Deep";
                const bool guardo = grav::Objetivos::guardarDatos (c);
                q.p.datosDeBiblioteca (c);
                seEntera = guardo && q.p.objetivoBase.tono == c.tono && q.p.objetivoBase.tonoAMano && q.p.objetivoBase.genero == "Deep"
                           && q.p.objetivos.copia (q.p.objetivos.buscar (b2.id)).tono == c.tono;
                q.p.elegirObjetivo (idObjetivo);
            }
            // borrarla: solo su archivo de la biblioteca
            borra = grav::Objetivos::borrarDeBiblioteca (b2) && grav::Objetivos::biblioteca().size() == 1 && fB.existsAsFile();
            auto ajena = b2;
            ajena.archivo = fB.getFullPathName();   // un archivo que no es de la biblioteca no se borra
            borra = borra && ! grav::Objetivos::borrarDeBiblioteca (ajena) && fB.existsAsFile();
        }
        linea (corrige && conserva && usa && enZona && borra && vuelve && seEntera,
               U ("el género, el BPM y el tono se corrigen a mano y quedan guardados (medir el mismo tema otra vez no los pisa) y se puede volver a los que encontró solo; ")
                   + U ("una referencia de la biblioteca se usa para todo el tema o para una zona, y si se le corrige el tono estando puesta, el plugin se entera; ")
                   + U ("borrarla saca solo su archivo de la biblioteca (el tema del usuario no se toca)"));
        for (const auto& f : { fA, fB, fC }) f.deleteFile();
        for (const auto& v : grav::Objetivos::biblioteca()) if (juce::File (v.archivo).isAChildOf (carpeta)) juce::File (v.archivo).deleteFile();
    }

    carpeta.getChildFile ("prueba.json").replaceWithText (juce::JSON::toString (raizVar));
    std::printf ("\n%s\n", fallas == 0 ? "TODO BIEN" : (juce::String (fallas) + " cosas MAL").toRawUTF8());
    return fallas == 0 ? 0 : 1;
}
