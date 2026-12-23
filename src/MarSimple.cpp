#include "Mar.h"
#include "Estilo.h"

// El mismo mar, dibujado por el procesador (sin olas ni reflejos), para cuando no hay placa de video: escritorio remoto, una
// máquina virtual o un controlador muy viejo. Va a 20 cuadros por segundo y se ve lo mismo: la línea, el agua, la luna y las bolas.
namespace grav
{
void pintarMarSimple (juce::Graphics& g, juce::Rectangle<float> r, const CuadroMar& c)
{
    const float W = r.getWidth(), H = r.getHeight(), x0 = r.getX(), y0 = r.getY();
    const float yh = y0 + (0.5f - c.hor) * H, sup = y0 + (0.5f - c.hor + c.alto / 6.0f) * H, K = 0.0125f * H;
    const juce::Colour oro (0xffffd27a);
    g.fillAll (juce::Colours::black);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff04060c), 0.0f, y0, juce::Colour (0xff141a2c), 0.0f, yh, false));
    g.fillRect (juce::Rectangle<float> (x0, y0, W, std::max (0.0f, yh - y0)));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0c1622), 0.0f, yh, juce::Colour (0xff03060b), 0.0f, y0 + H, false));
    g.fillRect (juce::Rectangle<float> (x0, yh, W, y0 + H - yh));
    juce::Random azar (7);
    for (int i = 0; i < 90; ++i)
    {
        const float x = x0 + azar.nextFloat() * W, y = y0 + azar.nextFloat() * H * 0.5f, a = 0.10f + azar.nextFloat() * 0.4f;
        if (y < yh - 6.0f) { g.setColour (juce::Colours::white.withAlpha (a)); g.fillRect (x, y, 1.3f, 1.3f); }
    }
    {   // la luna: un disco oscuro y, adentro, la parte con luz
        const float R = c.radio * H, cx = x0 + W * 0.5f + c.luna[0] * H, cy = y0 + (0.5f - c.luna[1] - c.hor) * H, s = juce::jlimit (0.0f, 1.0f, c.shape);
        skz::brillo (g, juce::Colour (0xffcfe3ff), cx, cy, R * 2.6f, 0.10f + 0.25f * s);
        g.setColour (juce::Colour (0xff1a1f2a));
        g.fillEllipse (cx - R, cy - R, 2.0f * R, 2.0f * R);
        juce::Path p;
        const float pi = juce::MathConstants<float>::pi, borde = 2.0f * s - 1.0f;   // −1 nueva · 0 media · 1 llena
        p.addArc (cx - R, cy - R, 2.0f * R, 2.0f * R, 2.0f * pi, pi, true);
        for (int i = 0; i <= 24; ++i) { const float t = pi * 0.5f - pi * (float) i / 24.0f; p.lineTo (cx + std::cos (t) * R * borde, cy + std::sin (t) * R); }
        p.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f1ea), cx - R, cy - R * 0.4f, juce::Colour (0xffb9b6b0), cx + R, cy + R, false));
        g.fillPath (p);
        {   // las manchas (los mares de siempre, con el sur arriba como se la ve desde acá), solo sobre la parte con luz
            static const float mares[][4] = { { -0.28f, 0.58f, 0.33f, 0.29f }, { 0.31f, 0.49f, 0.19f, 0.18f }, { 0.54f, 0.15f, 0.25f, 0.20f }, { 1.03f, 0.30f, 0.16f, 0.13f }, { 0.89f, -0.14f, 0.15f, 0.22f }, { 0.61f, -0.26f, 0.10f, 0.10f },
                                              { -0.90f, 0.38f, 0.36f, 0.44f }, { -0.80f, -0.03f, 0.30f, 0.26f }, { -0.68f, -0.42f, 0.12f, 0.12f }, { -0.30f, -0.37f, 0.22f, 0.17f }, { -0.40f, -0.10f, 0.20f, 0.14f } };   // longitud, latitud y radios
            juce::Path manchas;
            for (const auto& m : mares)
            {
                const float cl = std::cos (m[1]), x = std::sin (m[0]) * cl, y = std::sin (m[1]), rx = m[2] * std::cos (m[0]) * cl * 0.9f * R, ry = m[3] * cl * 0.9f * R;
                manchas.addEllipse (cx - x * R - rx, cy + y * R - ry, 2.0f * rx, 2.0f * ry);
            }
            juce::Graphics::ScopedSaveState guarda (g);
            g.reduceClipRegion (p);
            g.setColour (juce::Colour (0xff6b7079).withAlpha (0.46f));
            g.fillPath (manchas);
        }
    }
    {   // el camino de luz de la luna sobre el agua: rayitas cortas, más anchas y más separadas cuanto más cerca
        juce::Random camino (11);
        const float cxl = x0 + W * 0.5f + c.luna[0] * H, luz = 0.15f + 0.85f * juce::jlimit (0.0f, 1.0f, c.shape), hasta = std::min (sup, y0 + H);
        for (int i = 0; i < 54 && hasta > yh + 8.0f; ++i)
        {
            const float k = camino.nextFloat(), y = yh + 2.0f + k * k * (hasta - yh - 6.0f), ancho = c.radio * H * (0.6f + 2.4f * k);
            const float x = cxl + (camino.nextFloat() - 0.5f) * ancho * 1.5f, largo = ancho * (0.08f + 0.26f * camino.nextFloat());
            g.setColour (juce::Colour (0xffe6edff).withAlpha ((0.05f + 0.15f * camino.nextFloat()) * luz));
            g.fillRect (x - largo * 0.5f, y, largo, 1.3f);
        }
    }
    juce::Path linea, arriba, abajo;   // el agua contra la línea
    for (int i = 0; i < CuadroMar::NU; i += 2)
    {
        const float x = x0 + ((float) i + 0.5f) / CuadroMar::NU * W, y = sup - juce::jlimit (-9.0f, 9.0f, c.dato[(size_t) (i * 4)]) * K * c.intro;
        if (i == 0) { linea.startNewSubPath (x0, y); arriba.startNewSubPath (x0, sup); abajo.startNewSubPath (x0, sup); }
        linea.lineTo (x, y);
        arriba.lineTo (x, std::min (y, sup));
        abajo.lineTo (x, std::max (y, sup));
    }
    linea.lineTo (x0 + W, linea.getCurrentPosition().y);
    arriba.lineTo (x0 + W, sup); arriba.closeSubPath();
    abajo.lineTo (x0 + W, sup); abajo.closeSubPath();
    g.setColour (juce::Colour (0xffd0283a).withAlpha (0.62f)); g.fillPath (arriba);
    g.setColour (juce::Colour (0xff2a62c8).withAlpha (0.55f)); g.fillPath (abajo);
    g.setColour (oro);
    g.fillRect (juce::Rectangle<float> (x0, sup - 1.0f, W, 2.0f));
    for (int k = 1; k < 7; ++k) g.fillRect (juce::Rectangle<float> (x0 + (float) k * W / 7.0f - 1.0f, sup - H * 0.02f, 2.0f, H * 0.04f));
    g.setColour (juce::Colour (0xffe9f6ff));
    g.strokePath (linea, juce::PathStrokeType (3.0f));
    if (c.bola > 0.5f)   // los tubos, la línea y las bolas
    {
        const float e = W / c.esc, tw = c.tb[2] / 7.0f * e, hw = std::min (c.tb[2] / 7.0f * 0.245f, 40.0f) * e, rb = hw * 0.86f, ty = y0 + c.tb[1] * e, al = c.tb[3] * e;
        for (int k = 0; k < 7; ++k)
        {
            const juce::Rectangle<float> t (x0 + ((float) k + 0.5f) * tw - hw, ty, 2.0f * hw, al);
            g.setColour (juce::Colour (0xff0a121c).withAlpha (0.55f * c.tub)); g.fillRoundedRectangle (t, hw);
            g.setColour (juce::Colour (0xffb0713a).withAlpha (0.8f * c.tub)); g.drawRoundedRectangle (t.reduced (1.0f), hw, 2.0f);
        }
        g.setColour (oro.withAlpha (c.tub));
        g.fillRect (juce::Rectangle<float> (x0, y0 + c.linB * e - 1.0f, W, 2.0f));
        for (int k = 0; k < 7; ++k)
        {
            const float cx = x0 + ((float) k + 0.5f) * tw, by = y0 + c.yb[k] * e;
            const bool fuera = std::abs (c.df[k]) > c.sz[k];
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeaf3f8), cx - rb * 0.3f, by - rb * 0.5f,
                                                     fuera ? (c.df[k] < 0 ? juce::Colour (0xff2f5f9a) : juce::Colour (0xff9a2f3c)) : juce::Colour (0xff4a5560), cx + rb * 0.6f, by + rb, true));
            g.fillEllipse (cx - rb, by - rb, 2.0f * rb, 2.0f * rb);
        }
    }
    if (c.vela > 0.01f) { g.setColour (juce::Colours::black.withAlpha (juce::jmin (1.0f, c.vela))); g.fillRect (r); }
}
} // namespace grav
