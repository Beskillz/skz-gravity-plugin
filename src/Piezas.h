#pragma once
#include "Letras.h"
#include "Paneles.h"

// Las piezas chicas de la ventana de SKZ GRAVITY: un texto suelto, un deslizador con su nombre, la caja de «Más» (lo que no entra
// en el agua) y la de «la curva de cerca» (la curva fina y los medidores de siempre).
namespace grav
{
// Un texto que no se toca.
class Rotulo final : public juce::Component
{
public:
    Rotulo (float c, juce::Colour col, juce::Justification j = juce::Justification::centredLeft) : cuerpo (c), color (col), lado (j) { setInterceptsMouseClicks (false, false); }
    void poner (const juce::String& t) { if (t != s) { s = t; repaint(); } }
    const juce::String& dice() const { return s; }
    float anchoTexto() const { return std::ceil (skz::ancho (skz::letra (skz::sans, cuerpo * u), s)) + 2.0f; }
    float u = 1.0f, cuerpo;
    juce::Colour color;
    int renglones = 1;
    void paint (juce::Graphics& g) override
    {
        if (s.isEmpty()) return;
        const auto f = skz::letra (skz::sans, cuerpo * u);
        if (renglones > 1)
        {
            g.setFont (f);
            g.setColour (color);
            g.drawFittedText (s, getLocalBounds(), juce::Justification::topLeft, renglones, 1.0f);
            return;
        }
        const float y = (float) getHeight() * 0.5f + cuerpo * u * 0.345f, x = lado.testFlags (juce::Justification::right) ? (float) getWidth() : 0.0f;
        skz::escribir (g, s, x, y, f, color, lado.getOnlyHorizontalFlags());
    }
private:
    juce::Justification lado;
    juce::String s;
};

// Un deslizador con su nombre a la izquierda y lo que vale a la derecha.
class Deslizador final : public juce::Component
{
public:
    Deslizador()
    {
        barra.setSliderStyle (juce::Slider::LinearHorizontal);
        barra.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        skz::ponerTipo (barra, "agua");
        addAndMakeVisible (barra);
        barra.onValueChange = [this] { repaint(); if (alMover) alMover ((float) barra.getValue()); };
    }
    juce::Slider barra;
    juce::String antes;
    std::function<juce::String (float)> despues;   // lo que se lee al lado (vacío: nada)
    std::function<void (float)> alMover;
    float u = 1.0f, largo = 96.0f;
    float anchoTotal() const { return a() + 6.0f * u + largo * u + (despues ? 8.0f * u + 46.0f * u : 0.0f); }
    void resized() override   // si le dan menos lugar, se acorta la barra (no los textos)
    {
        const float w = juce::jlimit (30.0f * u, largo * u, largo * u - (anchoTotal() - (float) getWidth()));
        barra.setBounds (juce::Rectangle<float> (a() + 6.0f * u, 0.0f, w, (float) getHeight()).toNearestInt());
    }
    void paint (juce::Graphics& g) override
    {
        const auto f = skz::letra (skz::sans, 14.0f * u);
        const float y = (float) getHeight() * 0.5f + 14.0f * u * 0.345f;
        skz::escribir (g, antes, 0.0f, y, f, skz::tinta::nombre);
        if (despues) skz::escribir (g, despues ((float) barra.getValue()), (float) barra.getRight() + 8.0f * u, y, f, skz::tinta::nombre);
    }
private:
    float a() const { return skz::ancho (skz::letra (skz::sans, 14.0f * u), antes); }
};

// El fondo de las dos cajas: vidrio oscuro, para que el mar se adivine atrás.
inline void pintarCaja (juce::Graphics& g, juce::Rectangle<float> r, float radio)
{
    g.setColour (juce::Colour (0xf8080d15));
    g.fillRoundedRectangle (r, radio);
    g.setColour (juce::Colour (0x2e9fc4ff));
    g.drawRoundedRectangle (r.reduced (0.5f), radio, 1.0f);
}

// «Más»: los títulos de cada parte y los armónicos zona por zona. Los botones los pone la ventana.
class CajaMas final : public juce::Component
{
public:
    explicit CajaMas (Vista& v) : vista (v) {}
    float u = 1.0f;
    std::vector<std::pair<juce::String, float>> titulos;             // qué dice y a qué altura (línea de base)
    std::array<juce::Rectangle<float>, NZ> filas {};                 // la de cada zona (el SUB no lleva armónicos)
    std::function<void (int, bool)> alArmonicos;                     // prender o apagar los de una zona
    std::function<void (int, float)> alMezcla;                       // cuánto se mezclan (0 a 1)
    juce::Rectangle<float> estrella (int k) const { return filas[(size_t) k].withWidth (84.0f * u); }
    juce::Rectangle<float> barra (int k) const { const auto f = filas[(size_t) k]; return { f.getX() + 88.0f * u, f.getCentreY() - 3.0f * u, std::max (12.0f, f.getWidth() - 94.0f * u), 6.0f * u }; }

    void paint (juce::Graphics& g) override
    {
        using namespace skz;
        pintarCaja (g, getLocalBounds().toFloat(), 10.0f * u);
        escribir (g, vista.T ("Más", "More"), 22.0f * u, 38.0f * u, letra (serif, 27.0f * u), tinta::blanca);
        for (const auto& [s, y] : titulos) escribir (g, s, 22.0f * u, y, letra (sans, 13.0f * u), tinta::refe);
        const auto& sh = vista.sh;
        const auto f = letra (sans, 13.0f * u);
        for (int k = 1; k < NZ; ++k)
        {
            const auto i = (size_t) k;
            const bool si = sh.armZona[i];
            const float a = sh.armonicos ? 1.0f : 0.4f, cy = filas[i].getCentreY();
            const auto e = juce::Rectangle<float> (10.0f * u, 10.0f * u).withCentre ({ filas[i].getX() + 6.0f * u, cy });
            g.setColour ((si ? tinta::oro : tinta::refe).withAlpha (a));
            if (si) g.fillEllipse (e); else g.drawEllipse (e.reduced (0.6f), 1.2f);
            const auto nom = vista.nombreZona (k).substring (0, 1) + vista.nombreZona (k).substring (1).toLowerCase();
            escribir (g, nom, filas[i].getX() + 17.0f * u, cy + 4.5f * u, f, (si ? tinta::nombre : tinta::refe).withAlpha (a));
            const auto b = barra (k);
            g.setColour (juce::Colour (0xff3a3d42).withMultipliedAlpha (a));
            g.fillRoundedRectangle (b, 3.0f * u);
            g.setColour (tinta::oro.withAlpha (a * (si ? 1.0f : 0.35f)));
            const float x = b.getX() + b.getWidth() * juce::jlimit (0.0f, 1.0f, sh.armMezcla[i]);
            g.fillRoundedRectangle (b.withRight (std::max (x, b.getX() + 6.0f * u)), 3.0f * u);
            g.fillEllipse (juce::Rectangle<float> (12.0f * u, 12.0f * u).withCentre ({ x, b.getCentreY() }));
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        tomada = -1;
        for (int k = 1; k < NZ; ++k)
        {
            if (estrella (k).contains (e.position)) { if (alArmonicos) alArmonicos (k, ! vista.sh.armZona[(size_t) k]); repaint(); return; }
            if (barra (k).expanded (6.0f * u, 8.0f * u).contains (e.position)) { tomada = k; mouseDrag (e); return; }
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (tomada < 0) return;
        const auto b = barra (tomada);
        const float v = juce::jlimit (0.0f, 1.0f, (e.position.x - b.getX()) / std::max (1.0f, b.getWidth()));
        vista.sh.armMezcla[(size_t) tomada] = v;
        if (alMezcla) alMezcla (tomada, v);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { tomada = -1; }
private:
    Vista& vista;
    int tomada = -1;
};

// «La curva de cerca»: la curva fina con zoom y los medidores de entrada y salida, con la explicación larga arriba.
class CajaCerca final : public juce::Component
{
public:
    explicit CajaCerca (Vista& v) : vista (v) {}
    float u = 1.0f;
    void paint (juce::Graphics& g) override
    {
        using namespace skz;
        pintarCaja (g, getLocalBounds().toFloat(), 10.0f * u);
        const auto c = vista.fraseNivel < 0 ? tinta::azul : (vista.fraseNivel == 1 ? tinta::rojo : tinta::blanca);
        const int x = juce::roundToInt (20.0f * u), w = getWidth() - x - juce::roundToInt (60.0f * u);
        g.setColour (c);
        g.setFont (letra (sans, 19.0f * u));
        g.drawText (vista.frase, x, juce::roundToInt (12.0f * u), w, juce::roundToInt (26.0f * u), juce::Justification::centredLeft, true);
        g.setColour (vista.chicaAviso ? tinta::rojo : tinta::cielo);
        g.setFont (letra (sans, 13.5f * u));
        g.drawText (vista.fraseChica, x, juce::roundToInt (38.0f * u), w, juce::roundToInt (20.0f * u), juce::Justification::centredLeft, true);
    }
private:
    Vista& vista;
};
} // namespace grav
