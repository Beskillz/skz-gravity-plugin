#include "Letras.h"
#include "BinaryData.h"

namespace skz
{
namespace
{
    // los nombres que les pone JUCE a los archivos de recursos/fuentes (si alguno no está, se usa la letra del sistema)
    const char* const ARCHIVOS[4] { "BodoniModaRegular_ttf", "BodoniModaItalic_ttf", "JostRegular_ttf", "JostMedium_ttf" };
    juce::Typeface::Ptr propia (int cual)
    {
        static auto& caras = *new std::array<juce::Typeface::Ptr, 4>();
        static auto& vistas = *new std::array<bool, 4> { false, false, false, false };
        static const bool anotada = alVaciar ([] { for (auto& c : caras) c = nullptr; vistas.fill (false); });
        juce::ignoreUnused (anotada);
        if (! vistas[(size_t) cual])
        {
            vistas[(size_t) cual] = true;
            int n = 0;
            if (const char* d = BinaryData::getNamedResource (ARCHIVOS[cual], n); d != nullptr && n > 0)
                caras[(size_t) cual] = juce::Typeface::createSystemTypefaceFor (d, (size_t) n);
        }
        return caras[(size_t) cual];
    }
    juce::String delSistema (bool conSerif)
    {
        static auto& nombres = *new std::array<juce::String, 2>();
        auto& q = nombres[conSerif ? 0 : 1];
        if (q.isEmpty())
        {
            const auto hay = juce::Font::findAllTypefaceNames();
           #if JUCE_MAC
            const juce::StringArray busco = conSerif ? juce::StringArray { "Bodoni 72", "Didot" } : juce::StringArray { "Futura", "Avenir Next", "Helvetica Neue" };
           #else
            const juce::StringArray busco = conSerif ? juce::StringArray { "Bodoni MT", "Sitka Banner", "Georgia" } : juce::StringArray { "Century Gothic", "Segoe UI" };
           #endif
            for (const auto& b : busco) if (hay.contains (b)) { q = b; break; }
            if (q.isEmpty()) q = conSerif ? juce::Font::getDefaultSerifFontName() : juce::Font::getDefaultSansSerifFontName();
        }
        return q;
    }
}

bool letrasPropias() { return propia (0) != nullptr && propia (2) != nullptr; }

juce::Font letra (Letra cual, float cuerpo)
{
    static auto& guardadas = *new std::map<int, juce::Font>();
    static const bool anotada = alVaciar ([] { guardadas.clear(); });
    juce::ignoreUnused (anotada);
    const int clave = (int) cual * 100000 + juce::roundToInt (cuerpo * 10.0f);
    if (auto it = guardadas.find (clave); it != guardadas.end()) return it->second;
    if (guardadas.size() > 300) guardadas.clear();   // al estirar la ventana pasan muchos tamaños
    const auto cara = propia ((int) cual);
    const bool it = cual == serifItalica;
    auto o = cara != nullptr ? juce::FontOptions (cara) : juce::FontOptions (delSistema (cual == serif || it), 12.0f, it ? juce::Font::italic : juce::Font::plain);
    return guardadas.emplace (clave, juce::Font (o.withPointHeight (cuerpo))).first->second;
}

void escribir (juce::Graphics& g, const juce::String& s, float x, float y, const juce::Font& f, juce::Colour c, juce::Justification j)
{
    if (s.isEmpty() || c.getAlpha() == 0) return;
    // si cae afuera del pedazo que se está rehaciendo, ni se mide
    if (const int alto = (int) std::ceil (f.getHeight()) + 2; ! g.clipRegionIntersects ({ 0, (int) std::floor (y) - alto, 1 << 20, 2 * alto })) return;
    if (! s.containsAnyOf ("0123456789%")) { pintar::rotulo (g, s, x, y, f, c, j); return; }
    const float w = pintar::anchoGuardado (f, s) + 4.0f;
    float x0 = x;
    if (j.testFlags (juce::Justification::horizontallyCentred)) x0 = x - w * 0.5f;
    else if (j.testFlags (juce::Justification::right)) x0 = x - w;
    if (! g.clipRegionIntersects (juce::Rectangle<float> (x0, y - f.getAscent(), w, f.getHeight()).getSmallestIntegerContainer())) return;
    g.setFont (f);
    g.setColour (c);
    g.drawText (s, juce::Rectangle<float> (x0, y - f.getAscent(), w, f.getHeight()), j.getOnlyHorizontalFlags() | juce::Justification::top, false);
}
float ancho (const juce::Font& f, const juce::String& s) { return pintar::anchoGuardado (f, s); }

// ───────────── los controles ─────────────
AspectoMarea& aspectoDeCarteles() { static auto& a = *new AspectoMarea(); return a; }
namespace
{
    // en un cartel nadie les puso tipo: el primer botón es el que importa; los otros y las listas, como los de AVANZADO
    juce::String tipoAca (const juce::Component& c)
    {
        auto t = tipoDe (c);
        if (t.isEmpty())
            if (auto* w = dynamic_cast<juce::AlertWindow*> (c.getParentComponent()))
                return w->getNumButtons() > 0 && w->getButton (0) == &c ? "cta" : "agua";
        return t;
    }
}
AspectoMarea::AspectoMarea()
{
    setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff0a1019));
    setColour (juce::AlertWindow::outlineColourId, juce::Colour (0x3a9fc4ff));
    setColour (juce::AlertWindow::textColourId, tinta::nombre);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b1826));
    setColour (juce::TextEditor::textColourId, tinta::blanca);
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0x2e9fc4ff));
    setColour (juce::TextEditor::focusedOutlineColourId, tinta::oro.withAlpha (0.7f));
    setColour (juce::TextEditor::highlightColourId, tinta::oro.withAlpha (0.30f));
    setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    setColour (juce::CaretComponent::caretColourId, tinta::oro);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff101114));
    setColour (juce::PopupMenu::textColourId, juce::Colour (0xffece9e3));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0x18ffffff));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonOnColourId, col::dorado.withAlpha (0.18f));
    setColour (juce::TextButton::textColourOnId, juce::Colour (0xffffd27a));
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xf5101114));
    setColour (juce::TooltipWindow::textColourId, juce::Colour (0xffece9e3));
}

float AspectoMarea::cuerpo (const juce::Component& c) { return (float) (double) c.getProperties().getWithDefault ("cuerpo", 14.0); }

juce::Font AspectoMarea::getTextButtonFont (juce::TextButton& b, int alto)
{
    const auto t = tipoAca (b);
    if (t.isEmpty()) return Aspecto::getTextButtonFont (b, alto);
    return letra (t == "cta" || t == "agua" ? sansMedia : sans, cuerpo (b) * u);
}

float AspectoMarea::anchoBoton (const juce::Button& b, const juce::String& s, float u)
{
    const auto t = tipoAca (b);
    const float w = ancho (letra (t == "cta" || t == "agua" ? sansMedia : sans, cuerpo (b) * u), s);
    return std::ceil (w + (t == "cta" ? 60.0f : (t == "agua" ? 24.0f : (t == "chico" ? 8.0f : 1.0f))) * u);
}

void AspectoMarea::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool encima, bool apretado)
{
    const auto t = tipoAca (b);
    if (t.isEmpty()) { Aspecto::drawButtonBackground (g, b, c, encima, apretado); return; }
    auto r = b.getLocalBounds().toFloat();
    const float a = b.isEnabled() ? 1.0f : 0.45f;
    const bool si = b.getToggleState();
    if (t == "cta")
    {
        g.setColour ((apretado ? juce::Colour (0xffd9dee7) : (encima ? juce::Colours::white : juce::Colour (0xffeef1f5))).withMultipliedAlpha (a));
        g.fillRoundedRectangle (r, 3.0f * u);
    }
    else if (t == "agua")
    {
        g.setColour ((si ? tinta::oro : (encima ? juce::Colour (0xff1a3046) : juce::Colour (0xb80b1826))).withMultipliedAlpha (a));
        g.fillRoundedRectangle (r, 5.0f * u);
        if (! si) { g.setColour (juce::Colour (0x2e9fc4ff)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f * u, 1.0f); }
    }
    else if (t == "linea")
    {
        g.setColour (si || encima ? tinta::oro : tinta::clara.withAlpha (0.27f));
        g.fillRect (r.removeFromBottom (1.0f));
    }
    juce::ignoreUnused (apretado);
}

void AspectoMarea::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool encima, bool apretado)
{
    const auto t = tipoAca (b);
    if (t.isEmpty()) { Aspecto::drawButtonText (g, b, encima, apretado); return; }
    const auto f = getTextButtonFont (b, b.getHeight());
    const bool si = b.getToggleState();
    auto c = t == "cta" ? juce::Colour (0xff10141c)
           : t == "agua" ? (si ? juce::Colour (0xff160d00) : juce::Colour (0xffe3eaf4))
           : t == "chico" ? (si ? tinta::oro : (encima ? juce::Colours::white : tinta::cielo))
                          : (si || encima ? tinta::oro : tinta::clara);
    if (! b.isEnabled()) c = c.withMultipliedAlpha (0.45f);
    const float y = (float) b.getHeight() * 0.5f + cuerpo (b) * u * 0.345f;   // el medio de las letras en el medio del botón
    escribir (g, b.getButtonText(), (float) b.getWidth() * 0.5f, y, f, c, juce::Justification::horizontallyCentred);
}

juce::Font AspectoMarea::getComboBoxFont (juce::ComboBox& b) { return tipoAca (b).isEmpty() ? Aspecto::getComboBoxFont (b) : letra (sans, cuerpo (b) * u); }
void AspectoMarea::positionComboBoxText (juce::ComboBox& b, juce::Label& l)
{
    if (tipoAca (b).isEmpty()) { Aspecto::positionComboBoxText (b, l); return; }
    l.setBounds (b.getLocalBounds());
    l.setFont (getComboBoxFont (b));
}
void AspectoMarea::drawLabel (juce::Graphics& g, juce::Label& l)
{
    if (auto* b = dynamic_cast<juce::ComboBox*> (l.getParentComponent()); b != nullptr && tipoAca (*b).isNotEmpty()) return;   // lo escribe drawComboBox
    Aspecto::drawLabel (g, l);
}
void AspectoMarea::drawComboBox (juce::Graphics& g, int w, int h, bool apretado, int bx, int by, int bw, int bh, juce::ComboBox& b)
{
    const auto t = tipoAca (b);
    if (t.isEmpty()) { Aspecto::drawComboBox (g, w, h, apretado, bx, by, bw, bh, b); return; }
    const auto f = getComboBoxFont (b);
    const bool encima = b.isMouseOver (true);
    const float flecha = 18.0f * u;
    float x = 0.0f;
    if (t == "agua")
    {
        const juce::Rectangle<float> r (0.0f, 0.0f, (float) w, (float) h);
        g.setColour (encima ? juce::Colour (0xff1a3046) : juce::Colour (0xb80b1826));
        g.fillRoundedRectangle (r, 5.0f * u);
        g.setColour (juce::Colour (0x2e9fc4ff));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f * u, 1.0f);
        x = 12.0f * u;
    }
    auto s = b.getProperties()["antes"].toString() + b.getText();
    const float entra = (float) w - x * 2.0f - flecha;
    if (ancho (f, s) > entra) { while (s.isNotEmpty() && ancho (f, s + juce::String::fromUTF8 ("…")) > entra) s = s.dropLastCharacters (1); s = s.trimEnd() + juce::String::fromUTF8 ("…"); }
    const auto c = t == "cielo" ? (encima ? tinta::oro : tinta::blanca) : juce::Colour (0xffe3eaf4);
    const float y = (float) h * 0.5f + cuerpo (b) * u * 0.345f;
    escribir (g, s, x, y, f, c);
    const float q = cuerpo (b) * u * 0.21f, cx = x + ancho (f, s) + 10.0f * u + q, cy = (float) h * 0.5f;
    juce::Path p;
    p.startNewSubPath (cx - q, cy - q * 0.5f); p.lineTo (cx, cy + q * 0.5f); p.lineTo (cx + q, cy - q * 0.5f);
    g.setColour (c.withMultipliedAlpha (0.8f));
    g.strokePath (p, juce::PathStrokeType (1.4f));
}

void AspectoMarea::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a, float b, juce::Slider::SliderStyle e, juce::Slider& s)
{
    if (tipoDe (s).isEmpty()) { Aspecto::drawLinearSlider (g, x, y, w, h, pos, a, b, e, s); return; }
    const float cy = (float) y + (float) h * 0.5f, alto = 8.0f * u, r = 8.0f * u, x0 = (float) x - r, x1 = (float) (x + w) + r;
    g.setColour (juce::Colour (0xff3a3d42));
    g.fillRoundedRectangle (x0, cy - alto * 0.5f, x1 - x0, alto, alto * 0.5f);
    g.setColour (juce::Colour (0x66ffffff));
    g.drawRoundedRectangle (x0 + 0.5f, cy - alto * 0.5f + 0.5f, x1 - x0 - 1.0f, alto - 1.0f, alto * 0.5f, 1.0f);
    g.setColour (tinta::oro);
    g.fillRoundedRectangle (x0, cy - alto * 0.5f, pos - x0, alto, alto * 0.5f);
    g.fillEllipse (pos - r, cy - r, 2.0f * r, 2.0f * r);
}

// ───────────── los menús ─────────────
void AspectoMarea::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (juce::Colour (0xff101114));
    g.setColour (juce::Colour (0x26ffffff));
    g.drawRect (0, 0, w, h);
}
void AspectoMarea::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& r, const juce::String& s)
{
    g.setFont (letra (sans, 12.5f));
    g.setColour (juce::Colour (0xffb5b1a8));
    g.drawFittedText (s, r.getX() + 14, r.getY(), r.getWidth() - 18, r.getHeight() - 2, juce::Justification::bottomLeft, 1);
}
void AspectoMarea::getIdealPopupMenuItemSize (const juce::String& s, bool separador, int alto, int& w, int& h)
{
    Aspecto::getIdealPopupMenuItemSize (s, separador, alto, w, h);
    if (separador) { h = 9; return; }
    h = juce::roundToInt ((float) h * 1.12f);
    w += 22;
}
void AspectoMarea::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool separador, bool activo, bool encima, bool marcado, bool submenu,
                                      const juce::String& texto, const juce::String& atajo, const juce::Drawable*, const juce::Colour* propio)
{
    if (separador)
    {
        g.setColour (juce::Colour (0x1cffffff));
        g.fillRect (area.reduced (10, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }
    auto r = area.reduced (5, 1);
    if (encima && activo) { g.setColour (juce::Colour (0x18ffffff)); g.fillRoundedRectangle (r.toFloat(), 6.0f); }
    r.reduce (9, 0);
    auto c = propio != nullptr ? *propio : (marcado ? tinta::oro : juce::Colour (0xffece9e3));
    if (! activo) c = juce::Colour (0xff8e8b85);
    g.setColour (c);
    if (marcado)   // el elegido: en dorado y con un punto al final
    {
        const float q = 6.0f;
        g.fillEllipse ((float) r.getRight() - q - (submenu ? 16.0f : 0.0f), (float) r.getCentreY() - q * 0.5f, q, q);
    }
    if (submenu)
    {
        juce::Path p;
        const float x = (float) r.getRight() - 6.0f, y = (float) r.getCentreY();
        p.startNewSubPath (x, y - 4.0f); p.lineTo (x + 4.0f, y); p.lineTo (x, y + 4.0f);
        g.strokePath (p, juce::PathStrokeType (1.4f));
    }
    g.setFont (getPopupMenuFont());
    g.drawFittedText (texto, r.withTrimmedRight (marcado || submenu ? 18 : 0), juce::Justification::centredLeft, 1);
    if (atajo.isNotEmpty()) g.drawText (atajo, r, juce::Justification::centredRight, true);
}

// ───────────── los carteles ─────────────
juce::Array<int> AspectoMarea::getWidthsForTextButtons (juce::AlertWindow&, const juce::Array<juce::TextButton*>& botones)
{
    juce::Array<int> r;
    for (auto* b : botones) r.add (juce::roundToInt (ancho (letra (sansMedia, 14.0f), b->getButtonText())) + 48);
    return r;
}
juce::AlertWindow* AspectoMarea::createAlertWindow (const juce::String& titulo, const juce::String& dice, const juce::String& b1, const juce::String& b2, const juce::String& b3,
                                                    juce::MessageBoxIconType icono, int botones, juce::Component* de)
{
    auto* w = juce::LookAndFeel_V2::createAlertWindow (titulo, dice, b1, b2, b3, icono, botones, de);
    for (int i = 0; i < w->getNumButtons(); ++i)
        if (auto* b = w->getButton (i)) b->setSize (juce::roundToInt (ancho (letra (sansMedia, 14.0f), b->getButtonText())) + 48, getAlertWindowButtonHeight());
    w->setLookAndFeel (&aspectoDeCarteles());   // y con eso se acomoda de nuevo
    return w;
}
void AspectoMarea::drawAlertBox (juce::Graphics& g, juce::AlertWindow& w, const juce::Rectangle<int>&, juce::TextLayout& t)
{
    g.fillAll (w.findColour (juce::AlertWindow::backgroundColourId));
    g.setColour (w.findColour (juce::AlertWindow::outlineColourId));
    g.drawRect (w.getLocalBounds().toFloat(), 1.0f);
    t.draw (g, w.getLocalBounds().toFloat().reduced (20.0f, 22.0f));
}

// ───────────── los carteles de ayuda (al dejar el mouse quieto) ─────────────
namespace
{
    juce::TextLayout cartel (const juce::String& s, float w)
    {
        juce::AttributedString a;
        a.setJustification (juce::Justification::topLeft);
        a.append (s, letra (sans, 14.0f), juce::Colour (0xffece9e3));
        a.setLineSpacing (2.0f);
        juce::TextLayout t;
        t.createLayoutWithBalancedLineLengths (a, w);
        return t;
    }
}
juce::Rectangle<int> AspectoMarea::getTooltipBounds (const juce::String& s, juce::Point<int> p, juce::Rectangle<int> area)
{
    const auto t = cartel (s, 380.0f);
    const int w = (int) std::ceil (t.getWidth()) + 26, h = (int) std::ceil (t.getHeight()) + 18;
    return juce::Rectangle<int> (p.x > area.getCentreX() ? p.x - (w + 12) : p.x + 24, p.y > area.getCentreY() ? p.y - (h + 6) : p.y + 18, w, h).constrainedWithin (area);
}
void AspectoMarea::drawTooltip (juce::Graphics& g, const juce::String& s, int w, int h)
{
    const juce::Rectangle<float> r (0.0f, 0.0f, (float) w, (float) h);
    g.setColour (juce::Colour (0xff101114));
    g.fillRect (r);
    g.setColour (juce::Colour (0x26ffffff));
    g.drawRect (r, 1.0f);
    cartel (s, (float) w - 26.0f).draw (g, r.reduced (13.0f, 9.0f));
}
} // namespace skz
