#pragma once
#include "Letras.h"
#include "Mar.h"
#include "Paneles.h"

// «La marea»: la cara de SKZ GRAVITY elegida el 16/12/2026. El tema es el mar: la línea dorada es el estilo, el agua que
// falta se ve azul y la que sobra, roja. La luna es la perilla de SHAPE (cuánta luz tiene es cuánto se acerca). En AVANZADO la
// ventana se hunde y cada zona es una bola de acero adentro de su tubo, con el imán que la lleva a la línea.
// Acá están la imagen (la dibuja la placa de video, ver Mar.h), los textos, las animaciones y todo lo que se agarra con el mouse.
// Los botones los pone la ventana (Editor), que pregunta acá cuánto se ven (alfa…) mientras algo entra o se va.
namespace grav
{
class Marea final : public juce::Component, public juce::TooltipClient
{
public:
    Marea (Vista&, const Onda&);
    ~Marea() override;

    // lo que pasa al tocar
    std::function<void (float)> alShape;              // la luna: cuánto (0 a 1)
    std::function<void (int, float)> alBoost;         // se movió una zona: el BOOST que le toca (dB)
    std::function<void (int, bool)> alRef;            // el REF de una zona
    std::function<void (int)> alMenu, alSolo;         // el menú de la zona · Mayús + clic: SHAPE actúa solo ahí
    std::function<void (float, float)> alCortina;     // los dos hilos dorados
    std::function<void()> alCuadro, alCambiar;        // en cada cuadro · cuando cambia lo que hay en pantalla (simple ↔ avanzado)

    void leer();                                      // la vista ya está calculada (30 veces por segundo)
    void entrar (bool completa);                      // al abrir la ventana: la entrada entera o la corta
    void hundir (bool si, bool ya = false);           // SENCILLO ↔ AVANZADO
    void saltar();                                    // termina ya lo que esté entrando
    bool hondo() const { return enHondo; }            // lo que se está mostrando (cambia a mitad de la animación)
    bool quieta() const;                              // no hay nada entrando ni saliendo
    bool fraseEntra() const { return ! enHondo && ahora - fraseDesde < 1.2; }

    float u() const { return escU; }                  // la escala de los tamaños: 1 = 1180 × 700
    float v() const { return escV; }                  // la de las alturas
    float alfaDerecha() const { return aDer.en (ahora); }   // la columna de la derecha (estilo, Aprender, Sin SHAPE)
    float alfaArriba() const { return aDer0.en (ahora); }   // los botones de arriba
    float alfaPanel (int i) const { return aPanel[(size_t) juce::jlimit (0, 7, i)].en (ahora); }   // los de AVANZADO, uno detrás de otro
    float alfaSolo() const { return aEtiq.en (ahora); }

    // dónde está cada cosa (para los gestos, la ayuda y las pruebas)
    juce::Point<float> luna() const { return lunaC; }
    float radioLuna() const { return lunaR; }
    juce::Rectangle<float> zona (int i) const;        // la columna entera que se agarra
    juce::Rectangle<float> zonaRef (int i) const;     // AVANZADO: el REF
    juce::Rectangle<float> zonaDe (int i) const;      // AVANZADO: a quién mira esa zona (abre su menú)
    juce::Rectangle<float> mango (int cual) const;    // AVANZADO: los hilos de la cortina
    juce::Rectangle<float> frase() const, agua() const, tubos() const;
    int zonaEn (float px) const { return juce::jlimit (0, NZ - 1, (int) std::floor (px / std::max (1.0f, (float) getWidth()) * NZ)); }
    float pixelesPorDb() const;
    static float xDe (double f);                      // dónde cae una frecuencia, de 0 a 1 (cada zona ocupa lo mismo)
    static double fEn (float x);

    const Mar& mar() const { return dibujante; }
    void liviano (bool si) { dibujante.liviano (si); }   // bajo rendimiento: menos detalle y menos cuadros por segundo
    bool liviano() const { return dibujante.liviano(); }
    Cronometro reloj, relojMar, relojTextos, relojCuadro;   // para medir: todo, la imagen del mar, los textos y las cuentas de cada cuadro
    juce::String textoFrase() const { return f1 + " " + f2 + " " + f3; }

    // Arriba del mar, una capa transparente con los textos y los botones de la ventana. Se guarda hecha y solo se rehace lo que
    // cambió: el mar se mueve 60 veces por segundo, las letras no (medido: escribirlas en cada cuadro era la mitad del gasto).
    struct Capa final : public juce::Component
    {
        explicit Capa (Marea& m) : mar (m) { setInterceptsMouseClicks (false, true); setBufferedToImage (true); }
        void paint (juce::Graphics& g) override { mar.pintarCapa (g); }
        Marea& mar;
    };
    Capa capa { *this };

    void paint (juce::Graphics&) override;
    void resized() override;
    juce::String getTooltip() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { foco = -1; mirar(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool hitTest (int, int) override { return true; }

private:
    // un valor que va de un lado a otro en un tiempo, con su curva
    enum Paso { parejo, seno, cubica, frena, frenaSuave };
    struct Pista
    {
        double t0 = 0.0;
        float dura = 0.0f, de = 0.0f, a = 0.0f;
        Paso paso = parejo;
        void fijo (float x) { de = a = x; dura = 0.0f; }
        void ir (double ya, float hasta, float cuanto, float espera = 0.0f, Paso p = parejo) { de = en (ya); a = hasta; t0 = ya + espera; dura = cuanto; paso = p; }
        void entre (double ya, float desde, float hasta, float cuanto, float espera, Paso p) { de = desde; a = hasta; t0 = ya + espera; dura = cuanto; paso = p; }
        float en (double t) const;
        bool lista (double t) const { return dura <= 0.0f || t >= t0 + dura; }
    };
    enum Agarre { nada, laLuna, laZona, elMango };
    static constexpr float BOLA = 34.4f;   // el radio de la bola, en las medidas del dibujo (1180 de ancho)

    void cuadro();                       // una vez por dibujo de la pantalla
    void ubicar();
    bool entrando() const { return cambiaEn < 0.0 && bolasEn < 0.0 && (ahora - tituloDesde < 4.3 || ! intro.lista (ahora) || ! aDer0.lista (ahora) || ! shapeDib.lista (ahora)); }
    std::array<float, NZ> leidas() const;
    void fisica (float dt);
    void energias (float dt);
    void textos();
    void pintarCapa (juce::Graphics&);
    void mirar();                        // qué textos cambiaron: solo esos pedazos de la capa se rehacen
    void pintarTextos (juce::Graphics&);
    void pintarHondo (juce::Graphics&);
    void ponerShape (float);
    int mangoEn (juce::Point<float>) const;
    bool enLuna (juce::Point<float>) const;
    juce::String nota (int zona) const;
    juce::Colour colorZona (int) const;
    float xMango (int cual) const;

    Vista& vista;
    const Onda& onda;
    Mar dibujante;
    CuadroMar q;
    juce::Image imagen;
    juce::VBlankAttachment pulso;
    bool quieto = false;                 // la persona pidió menos movimiento en su sistema

    double ahora = 0.0, antes = 0.0, ultimo = 0.0, movida = 0.0, despierta = 0.0, ultimoPulso = 0.0, cadaPulso = 1.0 / 60.0;
    float T = 0.0f, raton[2] {};
    float escU = 1.0f, escV = 1.0f, lunaR = 80.0f;
    juce::Point<float> lunaC;
    bool enHondo = false, abierto = false;
    double cambiaEn = -1.0;              // cuándo pasar de un juego de controles al otro
    double bolasEn = -1.0;               // al subir: cuándo se van las bolas
    double tituloDesde = -100.0;

    Pista intro, lunaS, llena, bravo, hor, vela, av, tub, suelta, shapeDib, titulo, tituloY, aFrase, aFraseX, aDer, aDer0, aEtiq;
    std::array<Pista, 8> aPanel;

    // lo medido (meta) y lo que se muestra, que lo sigue
    std::array<float, CuadroMar::NU * 4> metaDato {};
    std::array<std::array<float, CuadroMar::NU>, NZ> ventana {};   // cuánto pesa cada zona en cada columna
    std::array<float, NZ> metaDif {}, dif {}, empuje {}, agarre {};
    std::array<double, NZ> agarreHasta {};
    std::array<float, NZ> yb {}, vb {}, bu {}, spl {}, ener {};
    std::array<bool, NZ> adentro {};
    std::array<float, NZ> cifras {};     // lo que dice cada número
    std::array<juce::Colour, NZ> tonos {};   // y de qué color
    int vueltas = 0;
    std::array<juce::int64, 4 + NZ> huellas {};   // frase · SHAPE · LUFS · cortina · cada zona
    float bal = 0.0f, nivel = 0.0f, rapidas[3] {}, lentas[3] { -60.0f, -60.0f, -60.0f }, picos[3] { -40.0f, -40.0f, -40.0f };

    juce::String f1, f2, f3, pie, claveFrase;
    int colorFrase = 0;                  // −1 falta · 1 sobra · 0 ni una ni otra
    bool pieAviso = false;
    double fraseDesde = -10.0;

    int foco = -1, tomado = -1;
    Agarre agarrado = nada;
    bool arrastro = false;
    float alEmpezar = 0.0f, difAlEmpezar = 0.0f, escalaAlEmpezar = 1.0f;

    JUCE_DECLARE_NON_COPYABLE (Marea)
};
} // namespace grav
