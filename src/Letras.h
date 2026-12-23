#pragma once
#include "PintarUtil.h"

// Las letras de «La marea»: una serif de mucho contraste para lo grande y una sans geométrica para lo chico. Van adentro del
// plugin (recursos/fuentes) para que se vean igual en cualquier computadora; si no están, se usan las del sistema más parecidas.
namespace skz
{
enum Letra { serif, serifItalica, sans, sansMedia };
juce::Font letra (Letra cual, float cuerpo);   // cuerpo: el tamaño como se dice en una web (no el alto del renglón)
bool letrasPropias();                          // ¿están las del plugin?

namespace tinta
{
    const juce::Colour blanca { 0xfff2f0ec }, cielo { 0xffa4b1c6 }, clara { 0xffcfd8e6 }, nombre { 0xffdfe7f2 }, rotulo { 0xffb9c4d6 },
        oro { 0xffffb000 }, rojo { 0xffff5d66 }, azul { 0xff7fb9ff }, refe { 0xffa9b8cc };
}

// Un texto con la línea de base en «y». Los que no llevan números se guardan hechos (ver pintar::rotulo).
void escribir (juce::Graphics&, const juce::String&, float x, float y, const juce::Font&, juce::Colour, juce::Justification = juce::Justification::left);
float ancho (const juce::Font&, const juce::String&);

// Los botones, menús y deslizadores de «La marea». Cada botón dice cómo se dibuja con la propiedad «tipo»:
//   cta (el claro, el que importa) · linea (subrayado) · chico (texto solo) · agua (los de AVANZADO) · sin nada: el de la casa.
class AspectoMarea final : public Aspecto
{
public:
    AspectoMarea();
    float u = 1.0f;   // la escala de la ventana: 1 = 1180 de ancho
    juce::Font getTextButtonFont (juce::TextButton&, int alto) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool encima, bool apretado) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool encima, bool apretado) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool apretado, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override { return juce::roundToInt (8.0f * u); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool separador, bool activo, bool encima, bool marcado, bool submenu,
                            const juce::String& texto, const juce::String& atajo, const juce::Drawable*, const juce::Colour*) override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;
    void getIdealPopupMenuItemSize (const juce::String&, bool separador, int alto, int& w, int& h) override;
    juce::Font getPopupMenuFont() override { return letra (sans, 14.5f); }
    // los carteles (FIX, guardar, avisos)
    juce::AlertWindow* createAlertWindow (const juce::String&, const juce::String&, const juce::String&, const juce::String&, const juce::String&,
                                          juce::MessageBoxIconType, int botones, juce::Component*) override;
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>&, juce::TextLayout&) override;
    juce::Array<int> getWidthsForTextButtons (juce::AlertWindow&, const juce::Array<juce::TextButton*>&) override;
    int getAlertWindowButtonHeight() override { return 38; }
    juce::Font getAlertWindowTitleFont() override { return letra (serif, 25.0f); }
    juce::Font getAlertWindowMessageFont() override { return letra (sans, 15.5f); }
    juce::Font getAlertWindowFont() override { return letra (sans, 12.5f); }
    int getPopupMenuBorderSize() override { return 7; }
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int w, int h) override;
    static float anchoBoton (const juce::Button&, const juce::String&, float u);   // lo que ocupa según su tipo
    static float cuerpo (const juce::Component&);                                   // el tamaño de su letra (sin escala)
};
inline juce::String tipoDe (const juce::Component& c) { return c.getProperties()["tipo"].toString(); }
// El aspecto de los menús y los carteles, que son ventanas aparte: uno solo para todos y no se borra nunca (un cartel puede quedar
// abierto después de que el programa cierre la ventana del plugin).
AspectoMarea& aspectoDeCarteles();
inline void ponerTipo (juce::Component& c, const char* t, float cuerpo = 0.0f)
{
    c.getProperties().set ("tipo", t);
    if (cuerpo > 0.0f) c.getProperties().set ("cuerpo", (double) cuerpo);
}
} // namespace skz
