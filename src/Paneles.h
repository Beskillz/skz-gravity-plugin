#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "Analizador.h"
#include "Objetivos.h"
#include "Shape.h"
#include "PintarUtil.h"

// Lo que se calcula una vez por cuadro para toda la ventana (Vista) y los tres paneles de dibujo fino: la forma de onda pegada al
// cursor, la curva de cerca (con las dos manijas de la cortina) y los medidores. Lo demás es el mar (Marea.h).
namespace grav
{
namespace c
{
    const juce::Colour fondo { 0xdb0d0e12 }, linea { 0x1ac9d1d8 }, linea2 { 0x38c9d1d8 }, texto { 0xffeef1f4 },
        falta { 0xff5aa9ff }, sobra { 0xffff2a40 }, faltaTxt { 0xff9fd0ff }, sobraTxt { 0xffff7a88 },
        lo { 0xffff3b3b }, mi { 0xff35e06a }, hi { 0xff3b8bff };
}

// Para medir: cuánto tarda en dibujarse cada panel (promedio en milisegundos). Cuesta casi nada y queda siempre.
struct Cronometro
{
    double ms = 0.0;
    int veces = 0;
    struct Tramo
    {
        Cronometro& c;
        double t0 = juce::Time::getMillisecondCounterHiRes();
        explicit Tramo (Cronometro& cc) : c (cc) {}
        ~Tramo() { const double d = juce::Time::getMillisecondCounterHiRes() - t0; c.ms += (d - c.ms) * (c.veces < 20 ? 1.0 / (c.veces + 1) : 0.05); ++c.veces; }
    };
};

// El estado de la vista, calculado una vez por cuadro y leído por todos los paneles.
struct Vista
{
    bool en = false;   // inglés
    juce::String T (const char* es, const char* en_) const { return juce::String::fromUTF8 (en ? en_ : es); }
    juce::String num (float v, int dec = 1, bool signo = false) const;
    juce::String hz (double f) const;
    juce::String nombreZona (int i) const { return juce::String::fromUTF8 (en ? zonas()[(size_t) i].en : zonas()[(size_t) i].es); }
    juce::String nombreSeteo (int s) const   // los seteos de graves
    {
        static const char* es[4] { "", "BOMBO ADELANTE", "BAJO ADELANTE", "CADA UNO EN SU NOTA" };
        static const char* ing[4] { "", "KICK UP FRONT", "BASS UP FRONT", "EACH IN ITS NOTE" };
        return s >= 1 && s <= 3 ? T (es[s], ing[s]) : juce::String();
    }

    Objetivo obj;
    std::array<juce::String, NZ> refNombre;   // la referencia propia de cada zona (vacío: mira al objetivo, como las demás)
    std::array<bool, NZ> refNivel {};         // de esa referencia toma también el volumen (si no, solo la forma)
    juce::String nombreGrupo (int g) const    // las zonas de a grupos, para ponerles la misma referencia
    {
        static const char* es[3] { "GRAVES (SUB + BOMBO + BAJO)", "MEDIOS (CUERPO + VOZ)", "AGUDOS (PRESENCIA + PLATOS)" };
        static const char* ing[3] { "LOWS (SUB + KICK + BASS)", "MIDS (BODY + VOICE)", "HIGHS (PRESENCE + CYMBALS)" };
        return T (es[juce::jlimit (0, 2, g)], ing[juce::jlimit (0, 2, g)]);
    }
    Analizador::Foto foto;
    bool hay = false;
    Curva mezcla {}, mezM {}, mezS {};   // lo que SALE, alisado por energía a 1/3 de octava (como el objetivo) y alineado a él
    Curva fina {};                       // lo mismo sin alisar: el detalle
    float off = 0.0f;                    // cuánto se subió la mezcla para alinearla
    bool habia = false;                  // para la histéresis: en el cuadro anterior ya había curva
    int peorAntes = -1;                  // la zona que nombraba la frase
    struct ZonaV { float dif = 0.0f, sd = 1.5f; bool adentro = true; };
    std::array<ZonaV, NZ> z {};
    juce::String frase, fraseChica;
    int fraseNivel = 2;                  // −1 falta, 1 sobra, 0 todo adentro, 2 aviso
    bool chicaAviso = false;             // la frase chica avisa algo malo (va en rojo)
    // SHAPE subió el pico real por encima de 0 (y lo que entraba no pasaba, o pasaba menos)
    bool activoConPico() const { return sh.activo && foto.pasoMax > 0.0f && foto.pasoMax > foto.pasoMaxE + 0.1f; }
    float rango[2] { -30.0f, 12.0f };
    bool ms = false, avanzado = false, app = false, hayTema = false;
    int zonaElegida = -1;
    juce::String midiendo;               // se están midiendo temas para un estilo o una referencia: cómo va
    double tiempo = 0.0, duracion = 0.0;
    bool sonando = false;
    float ondaAvance = 1.0f;

    // SHAPE: la ventana lo llena en cada cuadro con lo que eligió el usuario y lo que calculó el plan.
    struct ShapeV
    {
        bool hay = false;                    // ya aprendió (la parte que se muestra)
        bool activo = false;                 // ahora mismo SHAPE está cambiando lo que sale
        float cantidad = 0.4f, autoGainDb = 0.0f, maximo = 6.0f;
        bool autoGain = true, partes = false, armonicos = false;
        int escucha = 0, ranura = 0;
        int parte = 0;                       // la que se muestra: 0 la única · 1 el drop · 2 el break
        float pesoBreak = 0.0f;
        int aprendiendo = -1;                // qué parte está aprendiendo (−1: ninguna)
        bool calibrando = false;
        float avance = 0.0f;
        bool hayParte[PARTES] { false, false, false };
        double tramo[PARTES][2] { { -1.0, -1.0 }, { -1.0, -1.0 }, { -1.0, -1.0 } };   // de qué hora a qué hora aprendió cada parte
        float cortina[2] { 15.0f, 20500.0f };
        bool cortinaPuesta() const { return cortina[0] > 16.0f || cortina[1] < 20000.0f; }
        Zonas mueve {}, armSube {};          // por zona: cuánto mueve la perilla de SHAPE y cuánto suman los armónicos (dB)
        std::array<bool, NZ> armZona {};
        std::array<float, NZ> armMezcla {};
        // BOOST por zona
        std::array<float, NZ> zonaDb {};     // lo puesto a mano (dB)
        std::array<bool, NZ> zonaRef {};     // REF prendido: la zona va sola a la referencia
        Zonas boost {}, automatico {};       // lo que el boost mueve de verdad, y lo que el REF puso solo (dB)
        std::array<juce::String, 3> nota;    // SUB, BOMBO, BAJO: la nota a la que va afinado su boost (vacío: sin afinar)
        int seteo = 0;                       // el seteo de graves puesto (0: ninguno): manda en SUB, BOMBO y BAJO
        bool porSeteo (int i) const { return seteo > 0 && i < 3; }
        bool tocada (int i) const { return porSeteo (i) || zonaRef[(size_t) i] || std::abs (zonaDb[(size_t) i]) > 0.005f; }
        float pedido (int i) const { return zonaDb[(size_t) i] + (porSeteo (i) || zonaRef[(size_t) i] ? automatico[(size_t) i] : 0.0f); }   // lo que se le pide al boost de esa zona
        bool hayBoost() const { for (int i = 0; i < NZ; ++i) if (tocada (i)) return true; return false; }
    } sh;
    bool hayEntra = false;                   // SHAPE cambia el sonido: además de lo que sale se muestra cómo entraba
    Curva entra {};                          // lo que ENTRA, alisado y alineado igual que la mezcla
    std::array<float, NZ> difEntra {};       // cada zona de lo que entra contra el objetivo
    // cuánto de una zona queda adentro de la cortina (0 a 1)
    float pesoZona (int i) const
    {
        const auto& zz = zonas()[(size_t) i];
        const double de = std::max ((double) sh.cortina[0], zz.de), a = std::min ((double) sh.cortina[1], zz.a);
        return a <= de ? 0.0f : (float) (std::log (a / de) / std::log (zz.a / zz.de));
    }

    void calcular();
};

// ── la forma de onda, pegada al cursor ──
class PanelOnda final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PanelOnda (Vista& v, const Onda& o) : vista (v), onda (o) {}
    void paint (juce::Graphics&) override;
    Cronometro reloj;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::function<void (double)> alBuscar;   // la app: ir a ese momento del tema
    double segundos = 12.0;
    double aprendeDesde = -1.0;              // mientras SHAPE aprende: la hora en que empezó (para marcar el tramo que va juntando)
private:
    Vista& vista;
    const Onda& onda;
    juce::Image lienzo;   // las columnas de la onda: se llenan punto por punto y se estampan de una vez
};

// ── la curva contra el objetivo (finita, arriba) ──
class PanelCurva final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PanelCurva (Vista& v) : vista (v) {}
    void paint (juce::Graphics&) override;
    Cronometro reloj;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { raton = { -1.0f, -1.0f }; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { manija = -1; }
    void mostrarZona (int i);   // −1 = todo el ancho
    double zoom[2] { 15.0, 20500.0 };
    float zy = 1.0f;            // zoom vertical
    std::function<void (float, float)> alCortina;   // se movió una manija de la cortina: de qué frecuencia a cuál actúa SHAPE
private:
    Vista& vista;
    juce::Point<float> raton { -1.0f, -1.0f };
    int manija = -1;            // la manija de la cortina que se está arrastrando (0 la de los graves, 1 la de los agudos)
    float xManija (int cual) const;                 // dónde se dibuja y se agarra cada manija (aunque el zoom la deje afuera)
    int manijaEn (float px) const;
    double x (double f) const { return std::log (f / zoom[0]) / std::log (zoom[1] / zoom[0]) * getWidth(); }
    double fDeX (double px) const { return zoom[0] * std::pow (zoom[1] / zoom[0], px / std::max (1, getWidth())); }
};

// ── medidores L/R en dBFS (pico real) y los LUFS ──
class PanelMedidores final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PanelMedidores (Vista& v) : vista (v) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (alReiniciarMax) alReiniciarMax(); }
    std::function<void()> alReiniciarMax;   // un clic borra el MÁX.
    Cronometro reloj;
private:
    Vista& vista;
};
} // namespace grav
