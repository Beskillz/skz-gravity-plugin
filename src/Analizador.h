#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include "Bandas.h"

// El analizador de SKZ GRAVITY: corre en su propio hilo, nunca en el del audio.
// El hilo del audio solo copia las muestras a una cola (y la hora del DAW de cada bloque); acá se hacen la FFT, las curvas
// (centro, costados y total, en 125 bandas), los picos reales, los LUFS y la forma de onda pegada al cursor.
// Desde que SHAPE procesa, mide lo que ENTRA y lo que SALE; lo que procesa nunca depende de este hilo (solo «aprender», que se
// hace escuchando en tiempo real).
namespace grav
{
// La forma de onda: una columna cada 10 ms, ubicada por la hora del DAW (o del tema, en la app). Se escribe desde el hilo del
// analizador y se lee desde el de la ventana: por eso cada columna es un entero atómico (graves, medios y agudos, un byte cada uno).
class Onda
{
public:
    static constexpr double PASO = 0.01;
    static constexpr int MAX = 360000;          // una hora
    Onda() : col (new std::atomic<juce::uint32>[MAX]) { limpiar(); }
    void limpiar() { for (int i = 0; i < MAX; ++i) col[i].store (0, std::memory_order_relaxed); hasta = 0; version++; }
    void poner (int i, float lo, float mi, float hi)
    {
        if (i < 0 || i >= MAX) return;
        auto q = [] (float a) { return (juce::uint32) juce::jlimit (0, 255, (int) std::lround (255.0 * std::sqrt (juce::jlimit (0.0f, 1.0f, a)))); };
        col[i].store (0x01000000u | (q (lo) << 16) | (q (mi) << 8) | q (hi), std::memory_order_relaxed);
        if (i + 1 > hasta.load()) hasta = i + 1;
    }
    bool leer (int i, float& lo, float& mi, float& hi) const
    {
        if (i < 0 || i >= MAX) return false;
        const auto v = col[i].load (std::memory_order_relaxed);
        if ((v & 0x01000000u) == 0) return false;
        auto d = [] (juce::uint32 b) { const float x = (float) b / 255.0f; return x * x; };
        lo = d ((v >> 16) & 0xff); mi = d ((v >> 8) & 0xff); hi = d (v & 0xff);
        return true;
    }
    std::atomic<int> hasta { 0 };
    std::atomic<int> version { 0 };
private:
    std::unique_ptr<std::atomic<juce::uint32>[]> col;
};

// Lo que SHAPE aprende de un tramo: la curva del centro y de los costados de lo que ENTRA (dB, sin alinear) y de dónde a dónde.
struct Aprendido
{
    bool hay = false;
    Curva m {}, s {};
    double t0 = -1.0, t1 = -1.0;                 // la hora del DAW del tramo (−1 si no se sabe)
    float segundos = 0.0f;
};

class Analizador final : private juce::Thread
{
public:
    static constexpr double SEG_APRENDER = 20.0, SEG_MINIMO = 4.0;

    Analizador();
    ~Analizador() override;

    void preparar (double sr);   // fuera del audio (prepareToPlay): para el hilo, se arma de nuevo y lo vuelve a arrancar
    // Desde el hilo del audio: no reserva memoria ni espera a nadie. l y r: lo que entra; sl y sr_: lo que sale (nullptr si
    // SHAPE no cambia nada: entonces la salida es la entrada y no se mide dos veces).
    void empujar (const float* l, const float* r, const float* sl, const float* sr_, int n, double tiempo, bool sonando);
    void reiniciar() { pedidoReiniciar = true; }
    void reiniciarMax() { pedidoMax = true; }
    void planNuevo() { pedidoSalidaNueva = true; }   // cambió lo que hace SHAPE: la curva de lo que sale se arma de nuevo, sin esperar al promedio
    bool alDia() const { return fifo.getNumReady() < 64; }   // para las pruebas: ya midió todo lo que se le pasó

    std::atomic<int> velocidad { 0 };            // 0 lenta (3 s), 1 rápida (0,35 s), 2 el tema entero (solo lo fuerte)
    std::atomic<bool> ventanaAbierta { false };  // con la ventana cerrada la curva se mide 8 veces más espaciada

    // SHAPE aprende de un tramo: junta lo fuerte de lo que ENTRA durante SEG_APRENDER segundos (se puede cortar desde SEG_MINIMO).
    void aprender (int parte) { pedidoAprender = parte; }
    void cortarAprender() { pedidoCortar = true; }
    std::atomic<int> aprendiendo { -1 };         // qué parte está aprendiendo (−1: nada)
    std::atomic<float> avanceAprender { 0.0f };  // de 0 a 1
    bool tomarAprendido (int& parte, Aprendido&);   // true una sola vez, cuando terminó (parte −1: no alcanzó)

    struct Foto
    {
        bool hay = false;                        // ya hay curva para mostrar
        bool sonido = false;                     // ahora suena algo
        bool conSalida = false;                  // SHAPE está cambiando el sonido: las curvas de salida son otras que las de entrada
        float calent = 0.0f;                     // segundos de sonido desde que arrancó (las curvas se muestran desde 1,2 s)
        Curva t {}, m {}, s {};                  // lo que ENTRA, en dB sin alinear: total, centro y costados
        Curva ts {}, ms {}, ss {};               // lo que SALE (igual a lo que entra si conSalida es falso)
        float pico[4] { -120.0f, -120.0f, -120.0f, -120.0f }, hold[4] { -120.0f, -120.0f, -120.0f, -120.0f };   // pico real (dBTP): entra L y R, sale L y R
        float lufsCortoE = -std::numeric_limits<float>::infinity();   // corto plazo de lo que entra
        float lufsCorto = -std::numeric_limits<float>::infinity(), lufsInt = -std::numeric_limits<float>::infinity();   // de lo que sale
        float lufsFuerte = -std::numeric_limits<float>::infinity();   // la parte fuerte de lo que sale (95 % del corto plazo)
        float pasoMax = -120.0f, pasoMaxE = -120.0f;   // el pico real más alto desde que se reinició: de lo que sale y de lo que entra
        juce::int64 cuadros = 0;                 // cuántos cuadros lleva (para ver que está andando)
        juce::int64 ffts = 0;                    // cuántas FFT hizo (en silencio o con la ventana cerrada, casi ninguna)
        int perdidas = 0;                        // muestras que no entraron en la cola (si el hilo se atrasa)
    };
    Foto foto() const { std::lock_guard<std::mutex> l (llaveFoto); return publicada; }

    Onda onda;
    std::atomic<double> tiempoAhora { 0.0 };     // la hora del DAW (o del tema) al final del último bloque
    std::atomic<bool> sonandoAhora { false };
    std::atomic<float> cpuHilo { 0.0f };         // cuánto del tiempo real usa este hilo (0 a 1), para medir

    // La forma de onda de un tema entero (la app, al abrirlo): tarda, desde un hilo aparte.
    static bool ondaDeTema (juce::AudioFormatReader&, Onda&, const std::atomic<bool>& cortar, std::atomic<float>& avance);

private:
    void run() override;
    void armar (double sr);
    void procesar (const float* l, const float* r, const float* sl, const float* sr_, int n);
    void cuadro();
    void bandasDe (const std::vector<float>& izq, const std::vector<float>& der);   // deja bM y bS
    void publicar();
    void terminarAprender (bool vale);
    double horaActual() const { return actual.sonando ? actual.t + (double) (leidas - actual.inicio) / sr : -1.0; }

    // la cola entre el audio y este hilo
    static constexpr int COLA = 1 << 17;
    juce::AbstractFifo fifo { COLA };
    std::vector<float> colaL, colaR, colaSL, colaSR;
    struct Marca { juce::int64 inicio; double t; bool sonando, conSalida; };
    juce::AbstractFifo fifoMarcas { 2048 };
    std::vector<Marca> marcas;
    std::deque<Marca> pendientes;
    juce::int64 empujadas = 0, leidas = 0;
    Marca actual { 0, 0.0, false, false };
    std::atomic<int> perdidas { 0 };
    std::atomic<bool> pedidoReiniciar { false }, pedidoMax { false }, pedidoCortar { false };
    std::atomic<int> pedidoAprender { -1 };

    double sr = 48000.0;
    int N = 16384, hop = 2048, nbins = 8192, orden = 14;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> ventana, anilloL, anilloR, anilloSL, anilloSR;
    std::vector<juce::dsp::Complex<float>> entradaC, salidaC;
    int pos = 0, desdeCuadro = 0, muestrasCalladas = 0;
    std::array<PasoBanda, NB> pasos {};
    std::vector<double> potM, potS;
    std::array<double, NB> bM {}, bS {};

    // lo que se acumula
    std::array<double, NB> accM {}, accS {}, accMS {}, accSS {};
    double maxTot = 0.0, calent = 0.0, silencio = 0.0, desdeEntrada = 0.0, salidaDesde = -10.0;
    std::array<double, NB> sumEM {}, sumES {}, sumSM {}, sumSS {};   // lo que entró y lo que salió desde que cambió SHAPE
    juce::int64 nTema = 0, nCuadros = 0, nFft = 0;
    std::atomic<bool> pedidoSalidaNueva { false };
    bool hayCurva = false, hayCurvaS = false, conSonido = false, fuerte = false, turnoSalida = false;
    int velAntes = -1;

    // aprender
    std::array<double, NB> aprM {}, aprS {};
    int aprN = 0;
    double aprSeg = 0.0, aprT0 = -1.0;
    std::mutex llaveAprendido;
    Aprendido aprendidoListo;
    std::atomic<int> parteLista { -2 };          // −2: nada para retirar

    // picos reales (4 veces más muestras, con un filtro de 48 coeficientes) y LUFS: [0] y [1] lo que entra, [2] y [3] lo que sale
    std::array<std::array<float, 12>, 4> fir {};
    float hist[4][12] {};
    int ih = 0;
    float picoBloque[4] {}, picoVer[4] { -120.0f, -120.0f, -120.0f, -120.0f }, holdVer[4] { -120.0f, -120.0f, -120.0f, -120.0f }, pasoMax[2] { -120.0f, -120.0f };
    double holdT[4] {};
    Biquad kp[4], kr[4];
    int sub = 4800, enSub = 0;
    double acumK[2] {};
    std::array<double, 30> ultimos[2] {};
    int iUlt = 0, nUlt = 0;
    std::vector<double> bloques400;
    double ultimos4[4] {};
    int n4 = 0;
    std::array<int, 800> histCorto {};           // el corto plazo de lo que sale, de −70 a +10 LUFS cada 0,1
    int nHistCorto = 0;
    float lufsCorto[2] { -std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity() };
    float lufsInt = -std::numeric_limits<float>::infinity(), lufsFuerte = -std::numeric_limits<float>::infinity();
    double desdeIntegrado = 0.0;

    // la forma de onda
    Biquad ondaLo[2], ondaMi[2], ondaHi[2];
    int colActual = -1;
    float colLo = 0, colMi = 0, colHi = 0;

    mutable std::mutex llaveFoto;
    Foto publicada;
    double reloj = 0.0;

    JUCE_DECLARE_NON_COPYABLE (Analizador)
};
} // namespace grav
