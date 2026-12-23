#include "Paneles.h"

namespace grav
{
using namespace skz;
using skz::pintar::texto;

// ───────────── Vista ─────────────
juce::String Vista::num (float v, int dec, bool signo) const
{
    auto s = fmtDb (v, dec, signo);
    return en ? s : s.replaceCharacter ('.', ',');
}

juce::String Vista::hz (double f) const
{
    if (f >= 1000.0)
    {
        auto s = num ((float) (f / 1000.0), 1);
        if (s.endsWith (en ? ".0" : ",0")) s = s.dropLastCharacters (2);
        return s + " kHz";
    }
    return juce::String (juce::roundToInt (f)) + " Hz";
}

void Vista::calcular()
{
    hay = foto.hay;
    Zonas zm {};
    // Escuchando «solo lo que cambia» o «solo los armónicos», lo que sale no es el tema: ahí se muestra lo que ENTRA.
    const bool soloResto = sh.escucha >= 2;
    hayEntra = hay && foto.conSalida && ! soloResto;
    if (hay)
    {
        // Todo se compara por ENERGÍA en tercios de octava, igual que está hecho el objetivo: la curva blanca es lo que sale
        // alisado así (la finita de atrás es el detalle) y cada zona es la suma de su potencia.
        const auto& cT = soloResto ? foto.t : foto.ts;
        const auto suave = alisarPot (cT, 1.0 / 3.0), sM = alisarPot (soloResto ? foto.m : foto.ms, 1.0 / 3.0), sS = alisarPot (soloResto ? foto.s : foto.ss, 1.0 / 3.0);
        off = desplazamiento (obj.paraAlinear(), suave);
        for (int b = 0; b < NB; ++b)
        {
            mezcla[(size_t) b] = suave[(size_t) b] + off;
            fina[(size_t) b] = cT[(size_t) b] + off;
            mezM[(size_t) b] = sM[(size_t) b] + off;
            mezS[(size_t) b] = sS[(size_t) b] + off;
        }
        zm = energiaZonas (cT);
        if (hayEntra)   // cómo entraba, con la misma alineación: se ve cuánto lo movió SHAPE
        {
            const auto sE = alisarPot (foto.t, 1.0 / 3.0);
            const auto zE = energiaZonas (foto.t);
            for (int b = 0; b < NB; ++b) entra[(size_t) b] = sE[(size_t) b] + off;
            for (int i = 0; i < NZ; ++i) difEntra[(size_t) i] = zE[(size_t) i] + off - obj.z[(size_t) i];
        }
    }
    // Una zona está afuera cuando pasa la franja; el color de la columna y la frase usan LA MISMA cuenta, con 0,15 dB de
    // histéresis para que en el borde no parpadee.
    int peor = -1;
    float peorFuera = 0.0f;
    for (int i = 0; i < NZ; ++i)
    {
        auto& v = z[(size_t) i];
        v.dif = hay ? zm[(size_t) i] + off - obj.z[(size_t) i] : 0.0f;
        v.sd = obj.zsd[(size_t) i];
        const float fuera = std::abs (v.dif) - v.sd;
        if (! hay) v.adentro = true;
        else if (! habia) v.adentro = fuera <= 0.0f;
        else if (v.adentro) { if (fuera > 0.15f) v.adentro = false; }
        else if (fuera < -0.15f) v.adentro = true;
        if (hay && ! v.adentro && (peor < 0 || fuera > peorFuera)) { peorFuera = fuera; peor = i; }
    }
    // la zona que nombra la frase no cambia por unas décimas
    if (peor >= 0 && peorAntes >= 0 && peorAntes != peor && ! z[(size_t) peorAntes].adentro
        && std::abs (z[(size_t) peorAntes].dif) - z[(size_t) peorAntes].sd + 0.3f >= peorFuera) peor = peorAntes;
    peorAntes = hay ? peor : -1;
    habia = hay;
    if (! hay)
    {
        fraseNivel = 2;
        fraseChica = {};
        if (foto.sonido) frase = T ("Escuchando… en un segundo aparece tu curva.", "Listening… your curve shows up in a second.");
        else if (app && ! hayTema) frase = T ("Abrí un tema (o soltalo acá) y dale play.", "Open a track (or drop it here) and press play.");
        else frase = T ("Dale play: SKZ GRAVITY mide lo que suena.", "Press play: SKZ GRAVITY measures what is playing.");
    }
    else
    {
        if (peor >= 0)
        {
            const auto& v = z[(size_t) peor];
            const auto& zz = zonas()[(size_t) peor];
            auto desde = hz (zz.de);
            if ((zz.de >= 1000.0) == (zz.a >= 1000.0)) desde = desde.upToFirstOccurrenceOf (" ", false, false);   // «60 a 110 Hz», «600 Hz a 2,5 kHz»
            const auto rango_ = " (" + desde + T (" a ", " to ") + hz (zz.a) + ").";
            if (v.dif < 0) frase = (en ? "You are " + num (std::abs (v.dif)) + " dB short in " : "Te faltan " + num (std::abs (v.dif)) + " dB en ") + nombreZona (peor) + rango_;
            else frase = (en ? juce::String() : T ("Te sobran ", "")) + num (std::abs (v.dif)) + (en ? " dB too much in " : " dB en ") + nombreZona (peor) + rango_;
            fraseNivel = v.dif < 0 ? -1 : 1;
        }
        else { frase = T ("Todas las zonas están adentro de la franja: suena al estilo.", "Every zone is inside the band: it sounds like the style."); fraseNivel = 0; }
        fraseChica = ! foto.sonido ? T ("En pausa: queda la última medida.", "Paused: the last measurement stays.")
                                   : T ("Tu mezcla, la línea blanca, contra el estilo, la dorada.", "Your mix, the white line, against the style, the gold one.");
    }
    // ── lo que dice de SHAPE ──
    chicaAviso = false;
    const auto nombreParte = [] (int p) { return juce::String (p == 2 ? "BREAK" : "DROP"); };
    if (sh.aprendiendo >= 0)
    {
        fraseNivel = 2;
        if (sh.calibrando) { frase = T ("Calculando la corrección…", "Working out the correction…"); fraseChica = {}; }
        else
        {
            const auto que = sh.aprendiendo == 0 ? T ("la parte más fuerte", "the loudest part") : (en ? "the " : "el ") + nombreParte (sh.aprendiendo).toLowerCase();
            frase = foto.sonido ? T ("SHAPE está escuchando: dejá sonar ", "SHAPE is listening: let ") + que + T (".", " play.")
                                : T ("Dale play: SHAPE aprende mientras suena.", "Press play: SHAPE learns while it plays.");
            fraseChica = T ("Junta 20 segundos. Tocá de nuevo para cortar antes (desde los 4 s).", "It gathers 20 seconds. Click again to stop earlier (from 4 s on).");
        }
    }
    else if (hay && soloResto)
    {
        fraseNivel = 2;
        frase = sh.escucha == 2 ? T ("Estás escuchando solo lo que SHAPE cambia.", "You are hearing only what SHAPE changes.")
                                : T ("Estás escuchando solo los armónicos que agrega.", "You are hearing only the harmonics it adds.");
        fraseChica = T ("Las curvas muestran lo que entra. Volvé a Con para escuchar el resultado.", "The curves show the input. Go back to With to hear the result.");
    }
    else if (hay)
    {
        const bool faltaParte = sh.partes && ! (sh.hayParte[1] && sh.hayParte[2]);
        if (activoConPico())
        {
            chicaAviso = true;
            fraseChica = T ("Ojo: con SHAPE el pico pasa de 0 dBTP (", "Careful: with SHAPE the peak goes over 0 dBTP (") + num (foto.pasoMax, 1, true)
                       + T ("). Bajá lo que entra o dejá un limitador después.", "). Lower the input or put a limiter after it.");
        }
        else if (faltaParte && (sh.hayParte[1] || sh.hayParte[2]))
        {
            const int falta = sh.hayParte[1] ? 2 : 1;
            fraseChica = (en ? "Still to learn: the " + nombreParte (falta).toLowerCase() + ". Play it and click Learn " + nombreParte (falta).toLowerCase() + "."
                             : "Falta aprender el " + nombreParte (falta).toLowerCase() + ": ponelo a sonar y tocá Aprender el " + nombreParte (falta).toLowerCase() + ".");
        }
        else if (! sh.hay && sh.seteo > 0)
            fraseChica = T ("Graves: ", "Low end: ") + nombreSeteo (sh.seteo)
                       + T (", con dB fijos. Tocá Aprender y sale de lo que le falta a tu mezcla contra la referencia.",
                            ", with fixed dB. Click Learn and it comes from what your mix is missing against the reference.");
        else if (! sh.hay && sh.hayBoost())
            fraseChica = T ("Hay retoques a mano. Para el REF y el retoque inteligente, tocá Aprender: SHAPE tiene que escuchar tu mezcla.",
                            "There are manual tweaks. For REF and the smart tweak, click Learn: SHAPE has to listen to your mix.");
        else if (! sh.hay)
            fraseChica = sh.partes ? T ("Poné a sonar el drop y tocá Aprender el drop; después, lo mismo con el break.", "Play the drop and click Learn drop; then do the same with the break.")
                                   : T ("Poné a sonar la parte más fuerte y tocá Aprender: SHAPE la escucha 20 s y la acerca al estilo.",
                                        "Play the loudest part and click Learn: SHAPE listens for 20 s and moves it towards the style.");
        else if (sh.escucha == 1) fraseChica = T ("Estás escuchando sin SHAPE: sale lo mismo que entra.", "You are listening without SHAPE: what comes out is what goes in.");
        else if (sh.cantidad < 0.005f && ! sh.hayBoost()) fraseChica = T ("SHAPE está en 0 %: subí la luna para acercarte al estilo.", "SHAPE is at 0 %: raise the moon to move towards the style.");
        else if (foto.sonido)
        {
            // las dos zonas que más mueve
            int a = -1, b = -1;
            for (int i = 0; i < NZ; ++i)
            {
                const float m = std::abs (sh.mueve[(size_t) i]);
                if (m < 0.2f) continue;
                if (a < 0 || m > std::abs (sh.mueve[(size_t) a])) { b = a; a = i; }
                else if (b < 0 || m > std::abs (sh.mueve[(size_t) b])) b = i;
            }
            juce::String s = (sh.partes ? nombreParte (sh.parte) + U (" \xc2\xb7 ") : juce::String()) + T ("SHAPE al ", "SHAPE at ") + juce::String (juce::roundToInt (sh.cantidad * 100.0f)) + " %";
            if (sh.cantidad >= 0.005f)
            {
                s << ": ";
                if (a < 0) s << T ("casi no hace falta mover nada", "there is almost nothing to move");
                else
                {
                    s << nombreZona (a) << " " << num (sh.mueve[(size_t) a], 1, true);
                    if (b >= 0) s << U (" \xc2\xb7 ") << nombreZona (b) << " " << num (sh.mueve[(size_t) b], 1, true);
                    s << " dB";
                }
            }
            // con un seteo de graves, se nombra; los boosts de las otras zonas se cuentan aparte
            int conBoost = 0;
            for (int i = 0; i < NZ; ++i) conBoost += sh.tocada (i) && ! sh.porSeteo (i) ? 1 : 0;
            if (sh.seteo > 0) s << U (" \xc2\xb7 ") << T ("graves: ", "low end: ") << nombreSeteo (sh.seteo);
            if (conBoost > 0) s << U (" \xc2\xb7 ") << T ("retoques en ", "tweaks on ") << conBoost << (conBoost == 1 ? T (" zona", " zone") : T (" zonas", " zones"));
            if (sh.autoGain) s << U (" \xc2\xb7 ") << "AUTO GAIN " << num (sh.autoGainDb, 1, true) << " dB";
            fraseChica = s + ".";
        }
    }
    // el rango de la curva se acomoda solo
    float lo = 1e9f, hi = -1e9f;
    for (int b = 0; b < NB; ++b)
        if (fc (b) >= 25.0 && fc (b) <= 18000.0)
        {
            lo = std::min (lo, obj.t[(size_t) b] - obj.sd[(size_t) b]);
            hi = std::max (hi, obj.t[(size_t) b] + obj.sd[(size_t) b]);
            if (hay) { lo = std::min (lo, mezcla[(size_t) b]); hi = std::max (hi, mezcla[(size_t) b]); }
            if (hay && ms) { lo = std::min ({ lo, obj.s[(size_t) b], mezS[(size_t) b] }); }
        }
    if (lo < hi)
    {
        const float a = std::floor (lo - 4.0f), b = std::ceil (hi + 4.0f);
        if (! hay) { rango[0] = a - 2.0f; rango[1] = b + 2.0f; }
        else { rango[0] += (a - rango[0]) * 0.08f; rango[1] += (b - rango[1]) * 0.08f; }
    }
}

// ───────────── la forma de onda ─────────────
namespace
{
    // cuánto se agranda cada banda de la onda (SKZ_ONDA=graves,medios,agudos para probar otras)
    float escalaOnda (int i, float fabrica)
    {
        const auto v = juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("SKZ_ONDA", {}), ",", "");
        return v.size() == 3 ? (float) v[i].getDoubleValue() : fabrica;
    }
}
void PanelOnda::paint (juce::Graphics& g)
{
    const Cronometro::Tramo medir (reloj);
    const auto r = getLocalBounds().toFloat();
    pintar::marco (g, r, c::fondo, c::linea, 8.0f);
    const float W = r.getWidth(), H = r.getHeight(), mid = H * 0.5f, xc = W * 0.35f;
    const double pps = W / segundos, t0 = vista.tiempo;
    static const float kLo = escalaOnda (0, 1.0f), kMi = escalaOnda (1, 1.1f), kHi = escalaOnda (2, 0.95f);
    // Antes eran unos 900 rectángulos por cuadro, 30 veces por segundo: para la placa, lo más caro de la ventana (medido). Ahora es
    // una imagen chica que se llena a mano y se estampa una vez.
    const float esc = juce::jlimit (1.0f, 2.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w2 = std::max (1, juce::roundToInt (W * esc)), h2 = std::max (1, juce::roundToInt (H * esc));
    if (lienzo.getWidth() != w2 || lienzo.getHeight() != h2) lienzo = juce::Image (juce::Image::ARGB, w2, h2, true);
    static const auto tonos = []   // los ocho colores posibles: qué bandas se tapan en ese punto
    {
        std::array<juce::PixelARGB, 8> t;
        for (int i = 0; i < 8; ++i)
        {
            auto col_ = juce::Colours::transparentBlack;
            if ((i & 1) != 0) col_ = col_.overlaidWith (c::lo.withAlpha (0.92f));
            if ((i & 2) != 0) col_ = col_.overlaidWith (c::mi.withAlpha (0.88f));
            if ((i & 4) != 0) col_ = col_.overlaidWith (c::hi.withAlpha (0.92f));
            t[(size_t) i] = col_.getPixelARGB();
        }
        return t;
    }();
    int dibujadas = 0;
    {
    const juce::Image::BitmapData puntos (lienzo, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h2; ++y) juce::zeromem (puntos.getLinePointer (y), (size_t) w2 * (size_t) puntos.pixelStride);
    for (float px = 2.0f; px < W - 2.0f; px += 2.0f)
    {
        const double ta = t0 + (px - xc) / pps, tb = t0 + (px + 2.0f - xc) / pps;
        if (tb < 0.0) continue;
        if (vista.app && vista.duracion > 0.0 && ta > vista.duracion) break;
        const int i0 = (int) std::floor (ta / Onda::PASO), i1 = std::max (i0 + 1, (int) std::floor (tb / Onda::PASO));
        float ml = 0, mm = 0, mh = 0, l, m, h;
        bool alguna = false;
        for (int i = i0; i < i1; ++i)
            if (onda.leer (i, l, m, h)) { ml = std::max (ml, l); mm = std::max (mm, m); mh = std::max (mh, h); alguna = true; }
        if (! alguna) continue;
        ++dibujadas;
        const float a = mid - 3.0f;
        auto alto = [a] (float v, float k) { return std::min (a, v * k * a); };
        const float hl = alto (ml, kLo), hm = alto (mm, kMi), hh = alto (mh, kHi);
        const int x0 = juce::jlimit (0, w2, juce::roundToInt (px * esc)), x1 = juce::jlimit (0, w2, juce::roundToInt ((px + 2.0f) * esc));
        const float mas = std::max ({ hl, hm, hh });
        for (int y = std::max (0, (int) std::floor ((mid - mas) * esc)), hasta = std::min (h2, (int) std::ceil ((mid + mas) * esc)); y < hasta; ++y)
        {
            const float d = std::abs (((float) y + 0.5f) / esc - mid);
            const auto tono = tonos[(size_t) ((d <= hl ? 1 : 0) | (d <= hm ? 2 : 0) | (d <= hh ? 4 : 0))];
            for (int x = x0; x < x1; ++x) *reinterpret_cast<juce::PixelARGB*> (puntos.getPixelPointer (x, y)) = tono;
        }
    }
    }
    g.setOpacity (1.0f);
    g.drawImage (lienzo, r);
    // el tramo del que aprendió SHAPE (y el que está juntando ahora)
    auto tramo = [&] (double de, double a, const juce::String& nombre, juce::Colour color)
    {
        if (de < 0.0 || a <= de) return;
        const float xa = juce::jlimit (1.0f, W - 1.0f, (float) (xc + (de - t0) * pps)), xb = juce::jlimit (1.0f, W - 1.0f, (float) (xc + (a - t0) * pps));
        if (xb - xa < 1.0f) return;
        g.setColour (color.withAlpha (0.09f)); g.fillRect (juce::Rectangle<float> (xa, 1.0f, xb - xa, H - 2.0f));
        g.setColour (color.withAlpha (0.95f));
        g.fillRect (juce::Rectangle<float> (xa, 1.0f, xb - xa, 2.0f));
        g.fillRect (juce::Rectangle<float> (xa, 1.0f, 1.5f, H - 2.0f));
        g.fillRect (juce::Rectangle<float> (xb - 1.5f, 1.0f, 1.5f, H - 2.0f));
        if (xb - xa > pintar::anchoGuardado (fTitulo (9.5f), nombre) + 12.0f) texto (g, nombre, xa + 6.0f, H - 6.0f, fTitulo (9.5f), color);
    };
    const auto& sh = vista.sh;
    if (sh.partes)
    {
        if (sh.hayParte[1]) tramo (sh.tramo[1][0], sh.tramo[1][1], vista.T ("SHAPE APRENDIÓ EL DROP", "SHAPE LEARNED THE DROP"), col::dorado);
        if (sh.hayParte[2]) tramo (sh.tramo[2][0], sh.tramo[2][1], vista.T ("SHAPE APRENDIÓ EL BREAK", "SHAPE LEARNED THE BREAK"), col::hielo);
    }
    else if (sh.hayParte[0]) tramo (sh.tramo[0][0], sh.tramo[0][1], vista.T ("SHAPE APRENDIÓ ACÁ", "SHAPE LEARNED HERE"), col::dorado);
    if (aprendeDesde >= 0.0) tramo (aprendeDesde, t0, vista.T ("ESCUCHANDO", "LISTENING"), col::ok);
    // el cursor
    g.setColour (c::texto);
    g.fillRect (juce::Rectangle<float> (std::round (xc) - 0.75f, 1.0f, 1.5f, H - 2.0f));
    const int seg = (int) std::max (0.0, t0);
    g.setColour (juce::Colour (0xd0050506));
    g.fillRect (juce::Rectangle<float> (xc + 3.0f, 2.0f, 38.0f, 15.0f));
    texto (g, juce::String (seg / 60) + ":" + juce::String (seg % 60).paddedLeft ('0', 2), xc + 6.0f, 13.0f, fNumero (11.0f), c::texto);
    if (vista.app && vista.ondaAvance < 0.999f)
        texto (g, vista.T ("midiendo el tema… ", "measuring the track… ") + juce::String (juce::roundToInt (vista.ondaAvance * 100.0f)) + " %", W - 10.0f, 13.0f, fNumero (11.0f), col::plataB, juce::Justification::right);
    else if (dibujadas == 0)
        texto (g, vista.T ("La forma de onda aparece cuando suena, pegada al cursor.", "The waveform shows up while it plays, locked to the playhead."),
               W * 0.5f, mid + 4.0f, fTexto (12.5f), col::plataB, juce::Justification::horizontallyCentred, W);
}

void PanelOnda::mouseDown (const juce::MouseEvent& e)
{
    if (! vista.app || alBuscar == nullptr || ! vista.hayTema) return;
    const double pps = getWidth() / segundos;
    alBuscar (std::max (0.0, vista.tiempo + (e.position.x - getWidth() * 0.35f) / pps));
}

void PanelOnda::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (w.deltaY == 0.0f) return;
    segundos = juce::jlimit (3.0, 120.0, segundos * (w.deltaY > 0 ? 0.8 : 1.25));
    repaint();
}

// ───────────── la curva ─────────────
void PanelCurva::mostrarZona (int i)
{
    if (i < 0) { zoom[0] = 15.0; zoom[1] = 20500.0; }
    else
    {
        const auto& zz = zonas()[(size_t) i];
        zoom[0] = std::max (15.0, zz.de / 1.6);
        zoom[1] = std::min (20500.0, zz.a * 1.6);
    }
    repaint();
}

void PanelCurva::paint (juce::Graphics& g)
{
    const Cronometro::Tramo medir (reloj);
    const auto r = getLocalBounds().toFloat();
    pintar::marco (g, r, c::fondo, c::linea, 8.0f);
    const float W = r.getWidth(), H = r.getHeight();
    const float centro = (vista.rango[0] + vista.rango[1]) * 0.5f, medio = (vista.rango[1] - vista.rango[0]) * 0.5f / zy;
    const float lo = centro - medio, hi = centro + medio;
    auto y = [=] (float db) { return H - 4.0f - (db - lo) / (hi - lo) * (H - 8.0f); };
    auto X = [this] (double f) { return (float) x (f); };
    // zonas: franjas muy suaves
    for (int i = 0; i < NZ; ++i)
    {
        const auto& zz = zonas()[(size_t) i];
        if (i % 2 == 0) { g.setColour (col::plata.withAlpha (0.025f)); g.fillRect (juce::Rectangle<float> (X (zz.de), 0.0f, X (zz.a) - X (zz.de), H)); }
        if (vista.zonaElegida == i)
        {
            g.setColour (col::dorado.withAlpha (0.06f)); g.fillRect (juce::Rectangle<float> (X (zz.de), 0.0f, X (zz.a) - X (zz.de), H));
            g.setColour (col::dorado.withAlpha (0.5f));
            g.fillRect (juce::Rectangle<float> (X (zz.de), 0.0f, 1.0f, H)); g.fillRect (juce::Rectangle<float> (X (zz.a) - 1.0f, 0.0f, 1.0f, H));
        }
    }
    // grilla
    g.setColour (c::linea);
    static const double marcas[] { 20, 30, 50, 100, 200, 300, 500, 1000, 2000, 3000, 5000, 10000, 20000 };
    for (double f : marcas) { const float xx = std::round (X (f)) + 0.5f; if (xx > 0 && xx < W) g.fillRect (juce::Rectangle<float> (xx, 0.0f, 1.0f, H)); }
    const float paso = (hi - lo) > 40.0f ? 12.0f : 6.0f;
    for (float d = std::ceil (lo / paso) * paso; d <= hi; d += paso) g.fillRect (juce::Rectangle<float> (0.0f, std::round (y (d)) + 0.5f, W, 1.0f));
    static const double rotulos[] { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    for (double f : rotulos)
    {
        const float xx = X (f);
        if (xx > 8.0f && xx < W - 30.0f) texto (g, f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), xx + 3.0f, 12.0f, fNumero (10.0f), col::plataB);
    }
    const auto& o = vista.obj;
    // Todo con rectángulos de 2 px de ancho (los hace la placa de video sola): las figuras rellenas y los trazos gruesos de
    // curvas, Windows los calcula en el procesador cada cuadro (lo aprendido en SKZ COSMOS 0.11.0).
    constexpr float col2 = 2.0f;
    const int nc = (int) std::ceil (W / col2);
    auto valor = [] (const Curva& v, double f)
    {
        const double i = juce::jlimit (0.0, (double) NB - 1.001, indice (f));
        const int i0 = (int) i;
        const float fr = (float) (i - i0);
        return v[(size_t) i0] * (1.0f - fr) + v[(size_t) i0 + 1] * fr;
    };
    std::vector<float> yT ((size_t) nc), yMz ((size_t) nc), yOs ((size_t) nc), yMs ((size_t) nc), yFina ((size_t) nc), yEn ((size_t) nc);
    juce::RectangleList<float> rFranja, rFalta, rSobra;
    for (int k = 0; k < nc; ++k)
    {
        const float x0 = k * col2;
        const double f = fDeX (x0 + col2 * 0.5);
        const float t = valor (o.t, f), sd = valor (o.sd, f);
        rFranja.addWithoutMerging ({ x0, y (t + sd), col2, y (t - sd) - y (t + sd) });
        yT[(size_t) k] = y (t);
        if (vista.ms) { yOs[(size_t) k] = y (valor (o.s, f)); yMs[(size_t) k] = y (valor (vista.mezS, f)); }
        if (vista.hay)
        {
            const float m = valor (vista.mezcla, f), ym = y (m);
            yMz[(size_t) k] = ym;
            yFina[(size_t) k] = y (valor (vista.fina, f));
            if (vista.hayEntra) yEn[(size_t) k] = y (valor (vista.entra, f));
            (m < t ? rFalta : rSobra).addWithoutMerging ({ x0, std::min (ym, yT[(size_t) k]), col2, std::abs (ym - yT[(size_t) k]) });
        }
    }
    g.setColour (col::dorado.withAlpha (0.10f)); g.fillRectList (rFranja);
    if (vista.hay)
    {
        g.setColour (c::falta.withAlpha (0.30f)); g.fillRectList (rFalta);
        g.setColour (c::sobra.withAlpha (0.30f)); g.fillRectList (rSobra);
    }
    // Una línea hecha de rectángulos de 1 px que unen cada píxel con el anterior (puntos = cada cuántos px un hueco).
    // Entre dos columnas de 2 px se interpola, así no queda escalonada.
    auto linea = [&] (const std::vector<float>& ys, float grosor, juce::Colour color, int puntos = 0)
    {
        juce::RectangleList<float> rl;
        float antes = ys[0];
        for (int px = 0; px < (int) W; ++px)
        {
            const int k = std::min (nc - 1, px / 2);
            const float fr = (px % 2) * 0.5f, ahora = k + 1 < nc ? ys[(size_t) k] * (1.0f - fr) + ys[(size_t) k + 1] * fr : ys[(size_t) k];
            if (puntos == 0 || (px / (2 * puntos)) % 2 == 0)
            {
                const float arriba = std::min (antes, ahora) - grosor * 0.5f, abajo = std::max (antes, ahora) + grosor * 0.5f;
                rl.addWithoutMerging ({ (float) px, arriba, 1.0f, abajo - arriba });
            }
            antes = ahora;
        }
        g.setColour (color);
        g.fillRectList (rl);
    };
    linea (yT, 2.0f, col::dorado);
    if (vista.ms)
    {
        linea (yOs, 1.5f, col::dorado.withAlpha (0.55f), 3);
        if (vista.hay) linea (yMs, 1.5f, c::faltaTxt, 3);
    }
    if (vista.hay)
    {
        linea (yFina, 1.0f, juce::Colours::white.withAlpha (0.30f));   // el detalle (sin alisar)
        if (vista.hayEntra) linea (yEn, 1.6f, col::plata.withAlpha (0.62f), 2);   // cómo entraba, antes de SHAPE (punteada)
        linea (yMz, 5.0f, juce::Colour (0xe6050506));
        linea (yMz, 2.2f, juce::Colours::white);
    }
    else texto (g, vista.T ("Tu curva (blanca) aparece acá, contra el estilo (dorado).", "Your curve (white) shows up here, against the style (gold)."),
                W * 0.5f, H * 0.5f + 4.0f, fTexto (12.5f), col::plataB, juce::Justification::horizontallyCentred, W);
    // la cortina: fuera de las dos manijas SHAPE no toca nada (queda oscurecido)
    {
        const auto& sh = vista.sh;
        const float xa = (float) x (sh.cortina[0]), xb = (float) x (sh.cortina[1]);
        g.setColour (juce::Colour (0xa6050506));
        if (sh.cortina[0] > 16.0f && xa > 1.0f) g.fillRect (juce::Rectangle<float> (1.0f, 1.0f, std::min (xa, W - 1.0f) - 1.0f, H - 2.0f));
        if (sh.cortina[1] < 20000.0f && xb < W - 1.0f) g.fillRect (juce::Rectangle<float> (std::max (1.0f, xb), 1.0f, W - 1.0f - std::max (1.0f, xb), H - 2.0f));
        const int encima = manija >= 0 ? manija : (raton.x >= 0.0f ? manijaEn (raton.x) : -1);
        for (int k = 0; k < 2; ++k)
        {
            const float xm = xManija (k);
            const bool puesta = k == 0 ? sh.cortina[0] > 16.0f : sh.cortina[1] < 20000.0f;
            g.setColour (col::dorado.withAlpha (puesta || encima == k ? 0.95f : 0.5f));
            if (puesta) g.fillRect (juce::Rectangle<float> (k == 0 ? xm : xm - 1.5f, 1.0f, 1.5f, H - 2.0f));
            g.fillRect (juce::Rectangle<float> (k == 0 ? xm : xm - 6.0f, H * 0.5f - 18.0f, 6.0f, 36.0f));   // de dónde se agarra
        }
    }
    // escala: cuánto son 6 dB
    g.setColour (col::plataB);
    g.fillRect (juce::Rectangle<float> (W - 22.0f, y (lo + paso * 1.5f), 1.0f, y (lo + paso * 0.5f) - y (lo + paso * 1.5f)));
    texto (g, juce::String ((int) paso) + " dB", W - 26.0f, y (lo + paso) + 4.0f, fNumero (10.0f), col::plataB, juce::Justification::right, 60.0f);
    // lo que hay debajo del mouse
    if (raton.x >= 0.0f && vista.hay)
    {
        const double f = fDeX (raton.x);
        const int b = juce::jlimit (0, NB - 1, (int) std::lround (indice (f)));
        const float d = vista.mezcla[(size_t) b] - o.t[(size_t) b];
        g.setColour (col::plata.withAlpha (0.35f)); g.fillRect (juce::Rectangle<float> (raton.x, 0.0f, 1.0f, H));
        const auto txt = vista.hz (f) + "  " + vista.num (d, 1, true) + " dB";
        texto (g, txt, raton.x < W - 150.0f ? raton.x + 6.0f : raton.x - 6.0f, H - 8.0f, fNumero (11.0f, true),
               std::abs (d) <= o.sd[(size_t) b] ? c::texto : (d < 0 ? c::faltaTxt : c::sobraTxt),
               raton.x < W - 150.0f ? juce::Justification::left : juce::Justification::right, 150.0f);
    }
}

void PanelCurva::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (w.deltaY == 0.0f) return;
    const double k = w.deltaY > 0 ? 0.8 : 1.25;
    if (e.mods.isShiftDown() || e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        zy = (float) juce::jlimit (0.5, 4.0, zy / k);
        repaint();
        return;
    }
    const double f = fDeX (e.position.x), rel = e.position.x / std::max (1, getWidth());
    const double total = std::log (20500.0 / 15.0);
    const double span = juce::jlimit (std::log (2.0), total, std::log (zoom[1] / zoom[0]) * k);
    double z0 = f / std::exp (span * rel);
    z0 = juce::jlimit (15.0, 20500.0 / std::exp (span), z0);
    zoom[0] = z0;
    zoom[1] = z0 * std::exp (span);
    repaint();
}

// Las manijas de la cortina: una en cada borde. Si el zoom deja una afuera, se dibuja (y se agarra) en el borde.
float PanelCurva::xManija (int cual) const { return juce::jlimit (0.0f, (float) getWidth(), (float) x (vista.sh.cortina[cual])); }

int PanelCurva::manijaEn (float px) const
{
    const float d0 = std::abs (px - xManija (0)), d1 = std::abs (px - xManija (1));
    if (std::min (d0, d1) > 9.0f) return -1;
    return d0 <= d1 ? 0 : 1;
}

void PanelCurva::mouseMove (const juce::MouseEvent& e)
{
    raton = e.position;
    setMouseCursor (manijaEn (e.position.x) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void PanelCurva::mouseDown (const juce::MouseEvent& e) { manija = manijaEn (e.position.x); }

void PanelCurva::mouseDrag (const juce::MouseEvent& e)
{
    if (manija < 0) return;
    raton = e.position;
    const float px = juce::jlimit (0.0f, (float) getWidth(), e.position.x);
    double f = juce::jlimit (15.0, 20500.0, fDeX (px));
    // se pega a los bordes de las zonas (y a los dos extremos, que es «sin cortina de ese lado»)
    double cerca = 7.0;
    auto pegar = [&] (double borde) { const double d = std::abs (x (borde) - px); if (d < cerca) { cerca = d; f = borde; } };
    pegar (15.0);
    pegar (20500.0);
    for (const auto& zz : zonas()) { pegar (zz.de); pegar (zz.a); }
    float c0 = vista.sh.cortina[0], c1 = vista.sh.cortina[1];
    if (manija == 0) c0 = (float) std::min (f, c1 / 1.26);   // entre las dos, por lo menos un tercio de octava
    else c1 = (float) std::max (f, c0 * 1.26);
    vista.sh.cortina[0] = c0;
    vista.sh.cortina[1] = c1;
    if (alCortina) alCortina (c0, c1);
    repaint();
}

void PanelCurva::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int k = manijaEn (e.position.x); k >= 0)   // doble clic en una manija: esa cortina se abre del todo
    {
        if (k == 0) vista.sh.cortina[0] = 15.0f; else vista.sh.cortina[1] = 20500.0f;
        if (alCortina) alCortina (vista.sh.cortina[0], vista.sh.cortina[1]);
        repaint();
        return;
    }
    zy = 1.0f;
    mostrarZona (vista.zonaElegida);
}

// ───────────── medidores y LUFS: lo que entra y lo que sale ─────────────
void PanelMedidores::paint (juce::Graphics& g)
{
    const Cronometro::Tramo medir (reloj);
    const auto r = getLocalBounds().toFloat();
    pintar::marco (g, r, c::fondo, c::linea, 8.0f);
    const float W = r.getWidth(), H = r.getHeight();
    const auto& f = vista.foto;
    const auto& sh = vista.sh;
    const float piso = -48.0f, techo = 3.0f;
    auto posDe = [=] (float db) { return juce::jlimit (0.0f, 1.0f, (db - piso) / (techo - piso)); };
    const bool cambia = sh.activo;   // SHAPE está cambiando el sonido: lo que sale ya no es lo que entra
    texto (g, cambia ? vista.T ("ENTRA · SALE", "IN · OUT") : vista.T ("ENTRA · SALE IGUAL", "IN · OUT THE SAME"), 12.0f, 17.0f, fTitulo (11.5f), col::plataB);
    const juce::String raya (U ("\xe2\x80\x94"));
    auto lufs = [&] (float v) { return v > -70.0f ? vista.num (v, 1) + " LUFS" : raya; };   // en silencio, «—» (no «−200»)
    // el renglón de SHAPE: a qué volumen entraba y cuánto corrige el AUTO GAIN
    juce::String renglon;
    if ((sh.hay && sh.cantidad > 0.004f) || sh.hayBoost())
    {
        renglon = sh.autoGain ? "AUTO GAIN " + vista.num (sh.autoGainDb, 1, true) + " dB" : vista.T ("AUTO GAIN apagado", "AUTO GAIN off");
        if (cambia && f.lufsCortoE > -70.0f) renglon = vista.T ("entra ", "in ") + vista.num (f.lufsCortoE, 1) + U (" \xc2\xb7 ") + renglon;
    }
    const auto& o = vista.obj;
    const float mx = std::max (f.hold[2], f.hold[3]);
    if (H < 250.0f)   // poco alto (ventana chica en Avanzado): barras acostadas y los LUFS en renglones
    {
        const float x0 = 30.0f, x1 = W - 70.0f, ancho = x1 - x0;
        for (int c2 = 0; c2 < 2; ++c2)
        {
            const float yb = 27.0f + c2 * 15.0f;
            texto (g, c2 == 0 ? "L" : "R", 14.0f, yb + 10.0f, fTitulo (10.5f), col::plataB);
            g.setColour (col::plata.withAlpha (0.07f));
            g.fillRect (juce::Rectangle<float> (x0, yb, ancho, 12.0f));
            g.setColour (col::plata.withAlpha (0.55f));   // arriba, finita: lo que entra
            g.fillRect (juce::Rectangle<float> (x0, yb, posDe (f.pico[c2]) * ancho, 3.0f));
            const auto colorPico = f.pico[c2 + 2] > -3.0f ? col::brasa : (f.pico[c2 + 2] > -12.0f ? juce::Colour (0xffd7c64a) : juce::Colour (0xff3a8f6a));
            g.setColour (colorPico);
            g.fillRect (juce::Rectangle<float> (x0, yb + 4.0f, posDe (f.pico[c2 + 2]) * ancho, 8.0f));
            g.setColour (f.hold[c2 + 2] > 0.0f ? col::brasa : c::texto);
            g.fillRect (juce::Rectangle<float> (x0 + posDe (f.hold[c2 + 2]) * ancho - 1.0f, yb + 4.0f, 2.0f, 8.0f));
        }
        texto (g, mx > -100.0f ? vista.num (mx, 1) : raya, W - 12.0f, 40.0f, fNumero (14.0f, true), mx > 0.0f ? col::brasa : c::texto, juce::Justification::right, 60.0f);
        texto (g, "dBTP", W - 12.0f, 54.0f, fNumero (9.5f), col::plataB, juce::Justification::right, 60.0f);
        const float yl = 78.0f;
        texto (g, vista.T ("ESTILO", "STYLE"), 12.0f, yl, fTitulo (10.5f), col::plataB);
        texto (g, std::isfinite (o.lufs) ? vista.num (o.lufs, 1) + " LUFS" : raya, W - 12.0f, yl, fNumero (13.0f, true), col::dorado, juce::Justification::right, 140.0f);
        if (H > yl + 22.0f)
        {
            texto (g, vista.T ("TU TEMA", "YOUR TRACK"), 12.0f, yl + 18.0f, fTitulo (10.5f), col::plataB);
            texto (g, lufs (f.lufsCorto), W - 12.0f, yl + 18.0f, fNumero (13.0f, true), c::texto, juce::Justification::right, 140.0f);
        }
        float yy = yl + 33.0f;
        if (renglon.isNotEmpty() && H > yy + 4.0f) { texto (g, renglon, W - 12.0f, yy, fTexto (10.5f), col::dorado, juce::Justification::right, W - 20.0f); yy += 14.0f; }
        if (f.lufsInt > -70.0f && H > yy + 4.0f)
            texto (g, vista.T ("integrado ", "integrated ") + vista.num (f.lufsInt, 1), W - 12.0f, yy, fTexto (10.5f), col::plataB, juce::Justification::right, W - 20.0f);
        return;
    }
    const float pie = renglon.isNotEmpty() ? 112.0f : 96.0f;
    const float top = 28.0f, bot = H - pie, alto = bot - top;
    // lo que entra: dos barras finitas; lo que sale: las dos anchas
    const float bwE = 8.0f, xE = 14.0f, bw = std::min (28.0f, (W - 152.0f) / 2.0f), x0 = xE + 2.0f * bwE + 3.0f + 10.0f;
    auto barra = [&] (float bx, float ancho, float pico, float hold, const char* clave, float alfa)
    {
        g.setColour (col::plata.withAlpha (0.07f));
        g.fillRect (juce::Rectangle<float> (bx, top, ancho, alto));
        const float h = posDe (pico) * alto;
        // el degradado entero se hace una vez (imagen en la placa) y en cada cuadro se muestra solo hasta donde llega el pico
        if (h > 0.5f)
        {
            juce::Graphics::ScopedSaveState guardado (g);
            g.reduceClipRegion (juce::Rectangle<float> (bx, bot - h, ancho, h).getSmallestIntegerContainer());
            pintar::estampa (g, clave, { bx, top, ancho, alto }, alfa, [] (juce::Graphics& gi, juce::Rectangle<float> z)
            {
                juce::ColourGradient gr (juce::Colour (0xff3a8f6a), 0.0f, z.getBottom(), col::brasa, 0.0f, z.getY(), false);
                gr.addColour (0.75, juce::Colour (0xffd7c64a));
                gi.setGradientFill (gr);
                gi.fillRect (z);
            });
        }
        g.setColour (hold > 0.0f ? col::brasa : c::texto.withAlpha (alfa));
        g.fillRect (juce::Rectangle<float> (bx, bot - posDe (hold) * alto - 1.0f, ancho, 2.0f));
    };
    for (int c2 = 0; c2 < 2; ++c2)
    {
        barra (xE + c2 * (bwE + 3.0f), bwE, f.pico[c2], f.hold[c2], "barraE", 0.6f);
        const float bx = x0 + c2 * (bw + 8.0f);
        barra (bx, bw, f.pico[c2 + 2], f.hold[c2 + 2], "barra", 1.0f);
        texto (g, c2 == 0 ? "L" : "R", bx + bw * 0.5f, bot + 14.0f, fTitulo (11.0f), col::plataB, juce::Justification::horizontallyCentred, bw);
    }
    texto (g, vista.T ("ENTRA", "IN"), xE + bwE + 1.5f, bot + 13.0f, fTitulo (8.5f), col::plataB, juce::Justification::horizontallyCentred, 40.0f);
    // la escala
    const float xs = x0 + 2.0f * bw + 8.0f + 6.0f;
    for (float d : { 0.0f, -6.0f, -12.0f, -24.0f, -36.0f })
    {
        const float yy = bot - posDe (d) * alto;
        g.setColour (col::plataB.withAlpha (0.8f)); g.fillRect (juce::Rectangle<float> (xs, yy, 5.0f, 1.0f));
        texto (g, vista.num (d, 0), xs + 8.0f, yy + 4.0f, fNumero (10.0f), col::plataB);
    }
    // el pico más alto de lo que sale (y, si SHAPE lo movió, el de lo que entraba)
    const float xn = xs + 42.0f;
    texto (g, vista.T ("PICO", "PEAK"), xn, top + 10.0f, fTitulo (10.5f), col::plataB);
    texto (g, mx > -100.0f ? vista.num (mx, 1) : raya, xn, top + 30.0f, fNumero (17.0f, true), mx > 0.0f ? col::brasa : c::texto);
    texto (g, "dBTP", xn, top + 44.0f, fNumero (10.0f), col::plataB);
    texto (g, vista.T ("MÁX.", "MAX"), xn, top + 70.0f, fTitulo (10.5f), col::plataB);
    texto (g, f.pasoMax > -119.0f ? vista.num (f.pasoMax, 1) : raya, xn, top + 88.0f, fNumero (13.0f), f.pasoMax > 0.0f ? col::brasa : c::texto);
    float yy = top + 102.0f;
    if (f.pasoMax > 0.0f) { texto (g, vista.T ("pasa de 0", "over 0"), xn, yy, fTexto (11.0f), col::brasa); yy += 14.0f; }
    if (cambia && f.pasoMaxE > -119.0f && yy < bot)
        texto (g, vista.T ("entra ", "in ") + vista.num (f.pasoMaxE, 1), xn, yy, fTexto (11.0f), col::plataB);

    // LUFS: el del estilo contra el tuyo (el de lo que sale)
    const float yl = H - pie + 26.0f;
    g.setColour (c::linea); g.fillRect (juce::Rectangle<float> (10.0f, yl - 10.0f, W - 20.0f, 1.0f));
    texto (g, vista.T ("ESTILO", "STYLE"), 12.0f, yl + 6.0f, fTitulo (11.0f), col::plataB);
    texto (g, std::isfinite (o.lufs) ? vista.num (o.lufs, 1) + " LUFS" : raya, W - 12.0f, yl + 6.0f, fNumero (14.0f, true), col::dorado, juce::Justification::right, 140.0f);
    texto (g, vista.T ("TU TEMA", "YOUR TRACK"), 12.0f, yl + 26.0f, fTitulo (11.0f), col::plataB);
    const bool hayInt = f.lufsInt > -70.0f;
    texto (g, lufs (f.lufsCorto), W - 12.0f, yl + 26.0f, fNumero (14.0f, true), c::texto, juce::Justification::right, 140.0f);
    juce::String pieTxt = vista.T ("corto (3 s)", "short-term (3 s)");
    if (hayInt) pieTxt << vista.T (" · integrado ", " · integrated ") << vista.num (f.lufsInt, 1);
    texto (g, pieTxt, W - 12.0f, yl + 42.0f, fTexto (11.0f), col::plataB, juce::Justification::right, W - 20.0f);
    if (hayInt && std::isfinite (o.lufs))
    {
        const float d = f.lufsInt - o.lufs;
        const auto s = std::abs (d) < 0.5f ? vista.T ("al volumen del estilo", "at the style's loudness")
                                           : vista.num (std::abs (d), 1) + (d < 0 ? vista.T (" dB abajo del estilo", " dB below the style") : vista.T (" dB arriba del estilo", " dB above the style"));
        texto (g, s, W - 12.0f, yl + 58.0f, fTexto (11.5f, true), std::abs (d) < 0.5f ? col::ok : (d < 0 ? c::faltaTxt : c::sobraTxt), juce::Justification::right, W - 20.0f);
    }
    if (renglon.isNotEmpty()) texto (g, renglon, W - 12.0f, yl + 75.0f, fTexto (11.0f), col::dorado, juce::Justification::right, W - 20.0f);
}
} // namespace grav
