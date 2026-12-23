#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Shape.h"

// SHAPE: lo que suena. Corre en el hilo del audio y solo aplica el plan (Shape.h); no depende de ningún otro hilo, así que al
// exportar (aunque sea más rápido que el tiempo real, o con otro tamaño de bloque) suena igual que al escuchar.
//   · Ecualizador de fase mínima con 60 campanas (centro y costados): sin latencia. Las ganancias se mueven de a 32 muestras
//     contadas sobre el audio, sin escalones.
//   · AUTO GAIN quieto, modos de escucha con cambio suave, y armónicos por zona a 4× (lo que se deforma se sube de muestras).
//   · Cuando no hay nada que hacer, no toca el audio: sale la entrada tal cual, bit a bit.
namespace grav
{
inline float tanhRapida (float x)
{
    if (x > 4.97f) return 1.0f;
    if (x < -4.97f) return -1.0f;
    const float x2 = x * x;
    return x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2))) / (135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f)));
}

// Un generador de armónicos: toma la zona de abajo, la deforma (a 4× para que no aparezcan frecuencias falsas), le resta lo que
// es «lo mismo que entró» y se queda con lo que cae en la zona de destino. Lo que devuelve es SOLO lo nuevo.
class Generador
{
public:
    static constexpr int MAXN = 32;
    void preparar (double sr, int g);
    void limpiar();
    int canales() const { return nCanales; }
    juce::dsp::AudioBlock<float> subir (const float* const* in, int n, float norm);          // filtra la fuente, la normaliza y la sube a 4×
    static void deformar (juce::dsp::AudioBlock<float>&, int tipo, float fuerza, float c);   // sobre el bloque subido
    void bajar (juce::dsp::AudioBlock<float>&, int n);                                       // baja y filtra el destino
    const float* salida (int canal) const { return tmp.getReadPointer (canal); }

private:
    int nCanales = 1;
    Biquad fuenteHP[2], fuenteLP[2][2], destHP[2][2], destLP[2][2];
    std::unique_ptr<juce::dsp::Oversampling<float>> sobre;
    juce::AudioBuffer<float> tmp;
};

// Reconoce si suena el drop o el break comparando lo que entra con la huella que midió al aprender cada uno.
class Detector
{
public:
    void preparar (double sr);
    void limpiar();
    void alimentar (const float* l, const float* r, int n, const PlanParte* drop, const PlanParte* brk);
    int elegido = 0;                       // 0 drop · 1 break
    // aprender la huella
    void empezarHuella() { acum.fill (0.0); nAcum = 0; juntando = true; }
    void pararHuella() { juntando = false; }
    bool huella (std::array<float, NP>& perfil) const;
    double segundosHop() const { return hop / sr; }

private:
    void cuadro (const PlanParte* drop, const PlanParte* brk);
    double sr = 48000.0;
    int N = 4096, hop = 2048, orden = 12, pos = 0, desde = 0;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> ventana, anillo, datos;
    struct BandaP { int k0, k1; };
    std::array<BandaP, NP> bandas {};
    std::array<double, NP> viva {}, rapida {}, acum {};
    bool hayViva = false, juntando = false;
    int nAcum = 0, candidato = 0;
    double maxTot = 0.0, tiempoCandidato = 0.0;
};

class Motor
{
public:
    static constexpr int TROZO = 32;       // cada cuántas muestras se mueven las ganancias
    static constexpr int MAXBLOQUE = 4096;

    void preparar (double sr);             // fuera del audio
    void reiniciar() { pedidoLimpiar = true; }
    void ponerPlan (const PlanShape&);          // desde la ventana (o al abrir un proyecto)
    std::atomic<int> escucha { 0 };        // 0 con SHAPE · 1 sin · 2 solo lo que cambia · 3 solo lo que agregan los armónicos
    std::atomic<float> pesoBreak { 0.0f }; // para mostrar: 0 suena la corrección del drop, 1 la del break

    // Hilo del audio. n ≤ MAXBLOQUE. Devuelve true si cambió el audio (entonces secoL y secoR tienen lo que había entrado).
    bool procesar (float* l, float* r, int n);
    const float* secoL() const { return seco[0].data(); }
    const float* secoR() const { return seco[1].data(); }

    // Aprender: mientras el analizador junta la curva, acá se graban los últimos segundos (para calibrar los armónicos) y la
    // huella del tramo (para reconocer drop y break). Todo se pide desde fuera del audio.
    void empezarAprender();
    void pararAprender();
    bool aprenderQuieto() const;
    void retirar (std::vector<float>& l, std::vector<float>& r, std::array<float, NP>& perfil, bool& hayPerfil);
    static constexpr double SEG_GRABAR = 6.0;

private:
    void tomarPlan();
    void limpiar();
    void ajustar (bool deUna);

    double sr = 48000.0;
    PlanShape plan, pendiente;
    juce::SpinLock llavePlan;
    std::atomic<bool> hayPendiente { false }, pedidoLimpiar { false };
    bool fresco = true, hayAlgo = false, planNuevo = false;
    int desde = 0;
    float kG = 0.01f, kW = 0.002f, kWr = 0.005f;
    double kE = 0.003;

    // Una campana. Cuando su ganancia se mueve, los coeficientes no saltan: van en línea recta, muestra por muestra, hasta
    // los nuevos («hasta», de a «paso») durante un trozo. Así mover la perilla no deja ni un zumbido.
    struct Campana
    {
        double cosw = 1.0, alfa = 0.0;
        bool vale = false, identidad = true, rampa = false;
        float g = 0.0f;
        Biquad f;
        std::array<double, 5> hasta {}, paso {};
    };
    std::array<Campana, NC> campanas[2];   // centro y costados
    float w = 0.0f, agDb = 0.0f, agLin = 1.0f;
    double pesos[3] { 1.0, 0.0, 0.0 };     // cuánto de lo procesado, de lo seco y de los armónicos sale (según la escucha)

    std::array<Generador, NG> generadores;
    std::array<float, NG> armGan {}, armNorm {}, armC {};
    std::array<bool, NG> armActivo {};
    bool hayArm = false;

    Detector detector;
    std::array<std::vector<float>, 2> seco;
    double tm[TROZO] {}, ts[TROZO] {};
    float wetL[TROZO] {}, wetR[TROZO] {}, monoF[TROZO] {}, armL[TROZO] {}, armR[TROZO] {};

    // la grabación para calibrar
    std::vector<float> grabL, grabR;
    int grabPos = 0, grabLlenas = 0;
    std::atomic<bool> pedidoGrabar { false }, pedidoParar { false }, grabando { false };
    std::atomic<double> horaParar { 0.0 };
};

// Mide cómo responden los generadores con el tramo grabado (tarda medio segundo: se llama desde un hilo aparte).
void calibrarArmonicos (const std::vector<float>& l, const std::vector<float>& r, double sr, std::array<CalibArm, NG>&);
} // namespace grav
