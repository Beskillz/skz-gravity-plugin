#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "Letras.h"

// La ayuda paso a paso, pedida el 03/12: aparece la primera vez que se abre SKZ GRAVITY (cuando termina la entrada) y
// después con el botón ?. Oscurece todo menos la parte de la que habla cada paso.
namespace grav
{
class Guia final : public juce::Component
{
public:
    struct Paso { juce::String titulo, texto; };
    // dondeEsta (i) dice qué parte de la ventana resalta el paso i (en coordenadas de la ventana)
    Guia (std::vector<Paso> p, std::function<juce::Rectangle<int> (int)> dondeEsta, bool en, std::function<void()> alTerminar)
        : pasos (std::move (p)), zona (std::move (dondeEsta)), ingles (en), terminar (std::move (alTerminar))
    {
        setWantsKeyboardFocus (true);
        addAndMakeVisible (bSaltar);
        addAndMakeVisible (bSeguir);
        bSaltar.setButtonText (ingles ? "Skip" : "Saltar");
        bSaltar.onClick = [this] { cerrar(); };
        bSeguir.onClick = [this] { if (paso + 1 < (int) pasos.size()) { ++paso; resized(); repaint(); } else cerrar(); };
        skz::ponerTipo (bSaltar, "linea", 14.5f);
        skz::ponerTipo (bSeguir, "cta", 15.0f);
    }
    float u = 1.0f;   // la escala de la ventana
    void irA (int i) { paso = juce::jlimit (0, (int) pasos.size() - 1, i); resized(); repaint(); }

    void paint (juce::Graphics& g) override
    {
        using namespace skz;
        const auto z = zona (paso).toFloat().expanded (6.0f);
        juce::Path sombra;
        sombra.addRectangle (getLocalBounds().toFloat());
        sombra.addRoundedRectangle (z, 10.0f);
        sombra.setUsingNonZeroWinding (false);
        g.setColour (juce::Colour (0xc2020408));
        g.fillPath (sombra);
        g.setColour (tinta::oro.withAlpha (0.75f));
        g.drawRoundedRectangle (z, 10.0f, 1.2f);
        g.setColour (juce::Colour (0xf80a1019));
        g.fillRoundedRectangle (tarjeta.toFloat(), 8.0f);
        g.setColour (juce::Colour (0x3a9fc4ff));
        g.drawRoundedRectangle (tarjeta.toFloat().reduced (0.5f), 8.0f, 1.0f);
        const auto& p = pasos[(size_t) paso];
        const auto t = tarjeta.toFloat().reduced (24.0f * e(), 20.0f * e());
        escribir (g, juce::String (paso + 1) + " / " + juce::String ((int) pasos.size()), t.getRight(), t.getY() + 12.0f * e(), letra (sans, 12.5f * e()), tinta::cielo, juce::Justification::right);
        escribir (g, p.titulo, t.getX(), t.getY() + 22.0f * e(), letra (serif, 27.0f * e()), tinta::blanca);
        g.setColour (tinta::nombre);
        g.setFont (letra (sans, 15.0f * e()));
        g.drawFittedText (p.texto, t.withTrimmedTop (38.0f * e()).withTrimmedBottom (44.0f * e()).toNearestInt(), juce::Justification::topLeft, 6, 1.0f);
    }

    void resized() override
    {
        // la tarjeta va abajo, arriba, a la izquierda o a la derecha de lo resaltado: donde entre
        const auto z = zona (paso).expanded (6);
        const int w = std::min (juce::roundToInt (430.0f * e()), getWidth() - 40), h = juce::roundToInt (214.0f * e());
        juce::Rectangle<int> t;
        if (getHeight() - z.getBottom() > h + 24) t = { z.getCentreX() - w / 2, z.getBottom() + 16, w, h };
        else if (z.getY() > h + 24) t = { z.getCentreX() - w / 2, z.getY() - 16 - h, w, h };
        else if (z.getX() > w + 24) t = { z.getX() - 16 - w, z.getCentreY() - h / 2, w, h };
        else t = { z.getRight() + 16, z.getCentreY() - h / 2, w, h };
        tarjeta = t.constrainedWithin (getLocalBounds().reduced (12));
        auto b = tarjeta.reduced (juce::roundToInt (24.0f * e()), juce::roundToInt (18.0f * e())).removeFromBottom (juce::roundToInt (34.0f * e()));
        bSeguir.setButtonText (paso + 1 < (int) pasos.size() ? (ingles ? "Next" : "Siguiente") : (ingles ? "Done" : "Listo"));
        bSeguir.setBounds (b.removeFromRight (juce::roundToInt (std::ceil (skz::AspectoMarea::anchoBoton (bSeguir, bSeguir.getButtonText(), e())))));
        b.removeFromRight (juce::roundToInt (20.0f * e()));
        bSaltar.setBounds (b.removeFromRight (juce::roundToInt (std::ceil (skz::AspectoMarea::anchoBoton (bSaltar, bSaltar.getButtonText(), e())))));
        bSaltar.setVisible (paso + 1 < (int) pasos.size());
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { cerrar(); return true; }
        if (k == juce::KeyPress::rightKey || k == juce::KeyPress::returnKey) { bSeguir.triggerClick(); return true; }
        return false;
    }
    void mouseDown (const juce::MouseEvent&) override {}   // mientras está, no se toca lo de abajo

private:
    float e() const { return juce::jlimit (0.9f, 1.5f, u); }
    std::vector<Paso> pasos;
    std::function<juce::Rectangle<int> (int)> zona;
    bool ingles;
    std::function<void()> terminar;
    int paso = 0;
    juce::Rectangle<int> tarjeta;
    juce::TextButton bSaltar, bSeguir;
    void cerrar() { if (terminar) juce::MessageManager::callAsync ([f = terminar] { f(); }); }
};
} // namespace grav
