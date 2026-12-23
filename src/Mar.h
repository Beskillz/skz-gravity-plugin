#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <mutex>
#include <vector>

// El mar de SKZ GRAVITY («La marea»): lo dibuja la placa de video en un hilo propio, con su propio contexto de OpenGL y sin
// ventana (nunca toca la del DAW), y entrega cada cuadro ya terminado como una imagen. Encima de esa imagen, la ventana pinta los
// textos y los controles de siempre. Si no hay placa (escritorio remoto, máquina virtual), queda el dibujo simple.
namespace grav
{
// Todo lo que necesita un cuadro. Los nombres son los del dibujo (recursos/mar/escena.glsl).
struct CuadroMar
{
    static constexpr int NU = 256;
    float T = 0.0f;
    float E[7] {};                                   // la energía de cada zona ahora (0 a 1): el pulso del tema
    float M[2] {};                                   // el mouse, de −1 a 1
    float shape = 0.0f, bal = 0.0f, golpe = 0.0f, peso = 1.0f, apr = -1.0f, foco = -1.0f, intro = 1.0f, nivel = 0.0f;
    float hor = 0.0f, alto = 1.15f, radio = 0.1f, bravo = 0.0f, lejos = 6.0f, luna[2] {};
    float av = 0.0f, esc = 1180.0f, linB = 0.0f, dbB = 10.0f, tub = 0.0f, bola = 0.0f, tb[4] {}, cor[2] { 0.0f, 1.0f };
    float yb[7] {}, bu[7] {}, spl[7] {}, df[7] {}, sz[7] {};
    float vela = 0.0f;                               // 0: normal · 1: todo negro (para entrar de a poco)
    std::array<float, NU * 4> dato {};               // por columna: diferencia, diferencia antes de SHAPE, lo que suena ahora, franja
};

class Mar final : private juce::Thread
{
public:
    enum Estado { abriendo, andando, sinPlaca };
    Mar();
    ~Mar() override;

    void pedir (const CuadroMar&, int ancho, int alto);   // deja un pedido (si el anterior no se dibujó, lo reemplaza)
    bool retirar (juce::Image& destino);                  // copia el último cuadro terminado; false si no hay uno nuevo
    Estado estado() const { return (Estado) est.load(); }
    float ms() const { return msCuadro.load(); }          // lo que tarda la placa por cuadro
    float nitidez() const { return escala.load(); }       // la calidad se acomoda sola, de 0,42 a 1
    int cuadros() const { return nCuadros.load(); }
    juce::String placa() const { std::lock_guard<std::mutex> l (llave); return nombrePlaca; }

    static constexpr int MAX_PUNTOS = 2000000;            // el cuadro nunca pasa de 2 millones de puntos
    static constexpr float NITIDEZ_MINIMA = 0.42f;        // hasta ahí baja sola cuando la placa no llega
    static constexpr float NITIDEZ_LIVIANA = 0.60f;       // en bajo rendimiento: con la imagen al 62 % da el mismo detalle que ese piso (0,42 de 0,86)
    static juce::Point<int> tamano (float ancho, float alto, float escalaPantalla, bool liviano = false);
    // Bajo rendimiento (lo elige la persona): el detalle va derecho al piso al que baja solo cuando la placa no da abasto, y se queda ahí.
    void liviano (bool si) { modoLiviano = si; }
    bool liviano() const { return modoLiviano.load(); }
    bool alPiso() const { return estado() == andando && ! modoLiviano.load() && nCuadros.load() > 40 && escala.load() <= NITIDEZ_MINIMA + 0.01f; }   // bajó sola todo lo que podía
    static bool menosMovimiento();                        // la persona pidió menos animaciones en su sistema

private:
    void run() override;
    mutable std::mutex llave;
    CuadroMar pedido;
    int pedidoW = 0, pedidoH = 0;
    bool hayPedido = false;
    juce::String nombrePlaca;

    struct Lienzo { std::vector<juce::uint8> d; int w = 0, h = 0; };
    std::mutex llaveLienzo;
    Lienzo listo, leyendo;
    bool hayListo = false;

    std::atomic<int> est { abriendo }, nCuadros { 0 };
    std::atomic<float> msCuadro { 0.0f }, escala { 0.95f };
    std::atomic<bool> modoLiviano { false };
    JUCE_DECLARE_NON_COPYABLE (Mar)
};

// El mismo mar, dibujado por el procesador: noche, luna, curva y bolas, sin olas. Para cuando no hay placa de video.
void pintarMarSimple (juce::Graphics&, juce::Rectangle<float>, const CuadroMar&);
}
