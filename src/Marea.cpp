#include "Marea.h"

using namespace skz;

namespace grav
{
namespace
{
    constexpr float HONDO = 0.42f;   // cuánto sube el horizonte al hundirse
    float cl (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
    float mezclar (float a, float b, float m) { return a + (b - a) * m; }
    double segundos() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
    float curva (int paso, float x)
    {
        constexpr float pi = juce::MathConstants<float>::pi;
        switch (paso)
        {
            case 1: return 0.5f - 0.5f * std::cos (pi * x);
            case 2: return x < 0.5f ? 4.0f * x * x * x : 1.0f - std::pow (2.0f - 2.0f * x, 3.0f) * 0.5f;
            case 3: return 1.0f - std::pow (1.0f - x, 3.0f);
            case 4: return 1.0f - (1.0f - x) * (1.0f - x);
            default: return x;
        }
    }
    const double MARCAS[] { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
    const char* const NOMBRES_MARCA[] { "50", "100", "200", "500", "1k", "2k", "5k", "10k" };
    const juce::Justification AL_MEDIO { juce::Justification::horizontallyCentred };
}

float Marea::Pista::en (double t) const
{
    if (dura <= 0.0f || t >= t0 + dura) return a;
    if (t <= t0) return de;
    return de + (a - de) * curva ((int) paso, (float) ((t - t0) / dura));
}

float Marea::xDe (double f)
{
    const auto& z = zonas();
    if (f <= z[0].de) return 0.0f;
    if (f >= z[NZ - 1].a) return 1.0f;
    for (int k = 0; k < NZ; ++k)
        if (f < z[(size_t) k].a) return (float) ((k + std::log (f / z[(size_t) k].de) / std::log (z[(size_t) k].a / z[(size_t) k].de)) / NZ);
    return 1.0f;
}
double Marea::fEn (float x)
{
    if (x <= 0.004f) return 15.0;
    if (x >= 0.996f) return 20500.0;
    const int k = std::min (NZ - 1, (int) (x * NZ));
    const auto& z = zonas()[(size_t) k];
    return z.de * std::pow (z.a / z.de, (double) (x * NZ) - k);
}

Marea::Marea (Vista& v, const Onda& o)
    : vista (v), onda (o), pulso (this, [this] { cuadro(); })
{
    setOpaque (true);
    addAndMakeVisible (capa);
    quieto = Mar::menosMovimiento();
    ahora = antes = despierta = segundos();
    for (int i = 0; i < CuadroMar::NU; ++i)
    {
        const double b = indice (fEn (cl (((float) i + 0.5f) / CuadroMar::NU, 0.0041f, 0.9959f)));
        const int b0 = juce::jlimit (0, NB - 2, (int) std::floor (b));
        const float f = cl ((float) (b - b0), 0.0f, 1.0f);
        for (int z = 0; z < NZ; ++z) ventana[(size_t) z][(size_t) i] = mezclar (ventanaZona (z, b0), ventanaZona (z, b0 + 1), f);
    }
    for (auto* p : { &intro, &lunaS, &shapeDib, &aFrase, &aDer, &aDer0, &aEtiq }) p->fijo (1.0f);
}
Marea::~Marea() = default;

// ───────────── las animaciones ─────────────
void Marea::entrar (bool completa)
{
    ahora = segundos();
    if (quieto) { saltar(); return; }
    if (! completa)   // la corta: se enciende y listo
    {
        vela.entre (ahora, 1.0f, 0.0f, 0.5f, 0.05f, seno);
        shapeDib.entre (ahora, 0.0f, 1.0f, 0.9f, 0.1f, frena);
        for (auto* p : { &aFrase, &aDer, &aDer0, &aEtiq }) p->entre (ahora, 0.0f, 1.0f, 0.5f, 0.2f, seno);
        return;
    }
    // La entera: amanece la luna, el mar se calma y recién ahí aparece el tema. La luz de SHAPE se llena de 0 a donde está (es
    // solo el dibujo: el valor de verdad no se toca).
    vela.entre (ahora, 1.0f, 0.0f, 1.6f, 0.0f, seno);
    intro.entre (ahora, 0.0f, 1.0f, 2.1f, 3.5f, seno);
    lunaS.entre (ahora, 0.0f, 1.0f, 4.4f, 0.5f, seno);
    hor.entre (ahora, -0.05f, 0.0f, 4.6f, 0.3f, seno);
    bravo.entre (ahora, 1.0f, 0.0f, 4.2f, 0.8f, cubica);
    llena.entre (ahora, 1.0f, 0.0f, 1.5f, 3.9f, seno);
    titulo.entre (ahora, 0.0f, 0.94f, 2.0f, 0.9f, frena);
    tituloY.entre (ahora, 70.0f, 0.0f, 2.0f, 0.9f, frena);
    tituloDesde = ahora;
    aFrase.entre (ahora, 0.0f, 1.0f, 1.3f, 4.5f, seno);
    aFraseX.entre (ahora, -22.0f, 0.0f, 1.3f, 4.5f, frena);
    for (auto* p : { &aDer, &aDer0, &aEtiq }) p->entre (ahora, 0.0f, 1.0f, 1.2f, 4.7f, seno);
    shapeDib.entre (ahora, 0.0f, 1.0f, 1.9f, 5.5f, cubica);
}

void Marea::saltar()
{
    for (auto* p : { &intro, &lunaS, &llena, &bravo, &hor, &vela, &av, &tub, &suelta, &shapeDib, &tituloY, &aFrase, &aFraseX, &aDer, &aDer0, &aEtiq }) p->fijo (p->a);
    for (auto& p : aPanel) p.fijo (p.a);
    titulo.fijo (0.0f);
    tituloDesde = -100.0;
}

bool Marea::quieta() const
{
    for (auto* p : { &intro, &lunaS, &llena, &bravo, &hor, &vela, &av, &tub, &suelta, &shapeDib, &aFrase, &aDer, &aDer0, &aEtiq }) if (! p->lista (ahora)) return false;
    for (const auto& p : aPanel) if (! p.lista (ahora)) return false;
    return cambiaEn < 0.0 && bolasEn < 0.0 && ahora - tituloDesde > 4.3;
}

void Marea::hundir (bool si, bool ya)
{
    if (abierto == si && ! ya) return;
    ahora = segundos();
    if (entrando()) saltar();
    abierto = si;
    const float x = si ? 1.0f : 0.0f;
    if (ya || quieto)
    {
        saltar();
        hor.fijo (si ? HONDO : 0.0f); av.fijo (x); tub.fijo (x); suelta.fijo (si ? 7.0f : 0.0f);
        aFrase.fijo (1.0f - x); aDer.fijo (1.0f - x); aEtiq.fijo (1.0f);
        for (auto& p : aPanel) p.fijo (x);
        cambiaEn = bolasEn = -1.0;
        enHondo = si;
        adentro.fill (si);
        ubicar();
        for (size_t k = 0; k < (size_t) NZ; ++k) { yb[k] = q.linB - cl (metaDif[k], -8.6f, 8.6f) * q.dbB; vb[k] = bu[k] = spl[k] = 0.0f; }
        if (alCambiar) alCambiar();
        return;
    }
    cambiaEn = ahora + 0.24;
    if (si)
    {
        bolasEn = -1.0;
        adentro.fill (false);
        suelta.fijo (0.0f);
        aFrase.ir (ahora, 0.0f, 0.3f);
        aDer.ir (ahora, 0.0f, 0.3f);
        aEtiq.ir (ahora, 0.0f, 0.22f);
        hor.ir (ahora, HONDO, 1.55f, 0.05f, cubica);
        av.ir (ahora, 1.0f, 1.55f, 0.05f, cubica);
        tub.ir (ahora, 1.0f, 0.9f, 0.85f, frenaSuave);
        suelta.ir (ahora, 7.0f, 0.85f, 0.75f);
    }
    else
    {
        bolasEn = ahora + 1.0;
        for (auto& p : aPanel) p.ir (ahora, 0.0f, 0.2f);
        aEtiq.ir (ahora, 0.0f, 0.2f);
        tub.ir (ahora, 0.0f, 0.45f, 0.05f);
        hor.ir (ahora, 0.0f, 1.3f, 0.22f, cubica);
        av.ir (ahora, 0.0f, 1.3f, 0.22f, cubica);
    }
}

// ───────────── dónde va cada cosa ─────────────
void Marea::resized() { capa.setBounds (getLocalBounds()); ubicar(); }

void Marea::ubicar()
{
    const float W = (float) std::max (1, getWidth()), H = (float) std::max (1, getHeight());
    escU = std::min (W / 1180.0f, H / 700.0f);
    escV = H / 700.0f;
    lunaC = { W * 0.5f, (enHondo ? 28.0f : 192.5f) * escV };
    lunaR = (enHondo ? 23.6f : 82.6f) * escU;
    // los tubos, en las medidas del dibujo: el ancho de la ventana son 1180
    const float k = 1180.0f / W, y0 = 258.0f * escV * k, al = std::max (90.0f, (H - 176.0f * escV) * k - y0);
    q.tb[0] = 0.0f; q.tb[1] = y0; q.tb[2] = 1180.0f; q.tb[3] = al;
    q.linB = y0 + al * 0.5f;
    q.dbB = (al * 0.5f - BOLA - 5.0f) / 8.6f;
    capa.repaint();
}

float Marea::pixelesPorDb() const { return enHondo ? std::max (2.0f, q.dbB * (float) getWidth() / 1180.0f) : 15.0f * escU; }

juce::Rectangle<float> Marea::zona (int i) const
{
    const float W = (float) getWidth(), H = (float) getHeight(), w = W / NZ;
    const float y0 = enHondo ? 258.0f * escV : H * 0.55f, y1 = enHondo ? H - 108.0f * escV : H;
    return { (float) i * w, y0, w, std::max (10.0f, y1 - y0) };
}
juce::Rectangle<float> Marea::zonaRef (int i) const
{
    const float w = (float) getWidth() / NZ, cx = ((float) i + 0.5f) * w, yc = (float) getHeight() - 143.0f * escV - 9.0f * escU;
    return juce::Rectangle<float> (34.0f * escU, 18.0f * escU).withCentre ({ cx + (i == NZ - 1 ? 60.0f : -60.0f) * escU, yc });
}
juce::Rectangle<float> Marea::zonaDe (int i) const
{
    const float w = (float) getWidth() / NZ;
    return juce::Rectangle<float> (w * 0.92f, 28.0f * escU).withCentre ({ ((float) i + 0.5f) * w, (float) getHeight() - 94.5f * escV });
}
float Marea::xMango (int cual) const
{
    const float W = (float) getWidth(), f = vista.sh.cortina[cual], m = 13.0f * escU;
    if (cual == 0 && f <= 16.0f) return m;
    if (cual == 1 && f >= 20000.0f) return W - m;
    return cl (xDe (f) * W, m, W - m);
}
juce::Rectangle<float> Marea::mango (int cual) const { return { xMango (cual) - 13.0f * escU, 108.0f * escV, 26.0f * escU, 148.0f * escV }; }
juce::Rectangle<float> Marea::frase() const { return { 36.0f * escU, 120.0f * escV, 400.0f * escU, 130.0f * escV }; }
juce::Rectangle<float> Marea::agua() const
{
    const float W = (float) getWidth(), H = (float) getHeight();
    return enHondo ? juce::Rectangle<float> (4.0f, 108.0f * escV, W - 8.0f, 150.0f * escV) : juce::Rectangle<float> (4.0f, H * 0.60f, W - 8.0f, H * 0.23f);
}
juce::Rectangle<float> Marea::tubos() const { const auto a = zona (0); return { 4.0f, a.getY() - 4.0f, (float) getWidth() - 8.0f, a.getHeight() + 4.0f }; }

// ───────────── lo medido ─────────────
void Marea::leer()
{
    Curva d {}, e {};
    if (vista.hay)
    {
        for (size_t b = 0; b < (size_t) NB; ++b)
        {
            d[b] = cl (vista.mezcla[b] - vista.obj.t[b], -24.0f, 24.0f);
            e[b] = vista.hayEntra ? cl (vista.entra[b] - vista.obj.t[b], -24.0f, 24.0f) : d[b];
        }
        d = alisar (d, 0.34);
        e = vista.hayEntra ? alisar (e, 0.34) : d;
    }
    for (int i = 0; i < CuadroMar::NU; ++i)
    {
        const double b = indice (fEn (cl (((float) i + 0.5f) / CuadroMar::NU, 0.0041f, 0.9959f)));
        const auto b0 = (size_t) juce::jlimit (0, NB - 2, (int) std::floor (b));
        const float f = cl ((float) (b - (double) b0), 0.0f, 1.0f);
        auto en = [b0, f] (const Curva& c) { return mezclar (c[b0], c[b0 + 1], f); };
        const auto j = (size_t) (i * 4);
        metaDato[j] = en (d);
        metaDato[j + 1] = en (e);
        metaDato[j + 3] = std::max (0.5f, en (vista.obj.sd));
    }
    for (size_t k = 0; k < (size_t) NZ; ++k) metaDif[k] = vista.hay ? cl (vista.z[k].dif, -24.0f, 24.0f) : 0.0f;
    if (++vueltas % 3 == 0 || agarrado != nada)
    {
        cifras = leidas();
        for (int k = 0; k < NZ; ++k) tonos[(size_t) k] = colorZona (k);
    }   // los números, diez veces por segundo: se leen
    textos();
    mirar();
}

// Los textos que cambiaron desde la última vez. Cada grupo tiene su huella (lo que dice, de qué color, si el mouse está encima) y
// su pedazo de la capa. Mientras algo entra o se va, la capa se rehace entera en cada cuadro (ver cuadro()).
void Marea::mirar()
{
    const float U = escU, V = escV, W = (float) getWidth(), H = (float) getHeight(), w = W / NZ;
    const auto& v = vista;
    const auto& sh = v.sh;
    const auto p = getMouseXYRelative().toFloat();
    const bool dentro = isMouseOver();
    auto ver = [this] (size_t i, const juce::String& s, juce::Rectangle<float> donde)
    {
        const auto h = s.hashCode64();
        if (h == huellas[i]) return;
        huellas[i] = h;
        capa.repaint (donde.getSmallestIntegerContainer().expanded (2));
    };
    const juce::String modo = (enHondo ? "h" : "s") + juce::String (v.en ? "e" : "c");
    ver (0, enHondo ? juce::String() : modo + f1 + "|" + f2 + "|" + f3 + "|" + pie + juce::String (colorFrase) + (pieAviso ? "!" : ""), { 0.0f, 112.0f * V, 480.0f * U, 112.0f * V + 130.0f * U });
    const float ys = (enHondo ? 43.0f : 318.0f) * V;
    ver (1, modo + juce::String (juce::roundToInt (sh.cantidad * 100.0f)) + (sh.escucha == 1 ? "-" : "+"), { W * 0.5f - 130.0f * U, ys - 30.0f * U, 330.0f * U, 42.0f * U });
    if (enHondo)
    {
        const float l = std::isfinite (v.foto.lufsInt) ? v.foto.lufsInt : v.foto.lufsCorto;
        if (vueltas % 3 == 0)
            ver (2, modo + v.num (l) + "|" + v.num (v.foto.pasoMax) + "|" + (sh.autoGain ? v.num (sh.autoGainDb) : "-") + "|" + pie + f1 + f2 + f3, { 0.0f, 80.0f * V, 640.0f * U, 48.0f * U });
        ver (3, modo + v.hz (sh.cortina[0]) + v.hz (sh.cortina[1]) + juce::String (agarrado == elMango ? 10 + tomado : (dentro ? mangoEn (p) : -1)), { 0.0f, 104.0f * V, W, 156.0f * V });
    }
    for (int k = 0; k < NZ; ++k)
    {
        const auto i = (size_t) k;
        juce::String s = modo + (v.hay ? v.num (cifras[i], 1, true) : juce::String ("-")) + tonos[i].toString() + nota (k) + v.nombreZona (k) + (k < 3 ? sh.nota[i] : juce::String())
                       + ((agarrado == laZona ? tomado : foco) == k ? "*" : "");
        if (enHondo) s << v.refNombre[i] << (sh.hay ? (sh.zonaRef[i] ? "R" : "r") : "") << (dentro && zonaDe (k).contains (p) ? "d" : "") << (dentro && zonaRef (k).expanded (3.0f).contains (p) ? "f" : "");
        ver (4 + i, s, { (float) k * w, H - 172.0f * V, w, enHondo ? 98.0f * V : 172.0f * V });
    }
}

// El pulso del tema, zona por zona: sale de la forma de onda (graves, medios y agudos a esta hora). No mide nada nuevo.
void Marea::energias (float dt)
{
    float ya[3] { -90.0f, -90.0f, -90.0f };
    if (vista.sonando || vista.foto.sonido)
    {
        const int i = (int) (vista.tiempo / Onda::PASO);
        float m[3] {};
        for (int j = i - 5; j <= i; ++j)
        {
            float a = 0.0f, b = 0.0f, c = 0.0f;
            if (onda.leer (j, a, b, c)) { m[0] = std::max (m[0], a); m[1] = std::max (m[1], b); m[2] = std::max (m[2], c); }
        }
        for (int j = 0; j < 3; ++j) ya[j] = m[j] > 1.0e-4f ? 20.0f * std::log10 (m[j]) : -80.0f;
    }
    float e3[3];
    for (int j = 0; j < 3; ++j)
    {
        rapidas[j] += (ya[j] - rapidas[j]) * (1.0f - std::exp (-dt / 0.05f));
        lentas[j] += (ya[j] - lentas[j]) * (1.0f - std::exp (-dt / 2.5f));
        picos[j] = std::max (ya[j], std::max (-46.0f, picos[j] - dt * 3.0f));
        e3[j] = cl ((ya[j] - picos[j] + 15.0f) / 15.0f, 0.0f, 1.0f);
    }
    const float meta[NZ] { e3[0] * 0.92f, e3[0], 0.72f * e3[0] + 0.28f * e3[1], 0.35f * e3[0] + 0.65f * e3[1], e3[1], 0.5f * (e3[1] + e3[2]), e3[2] };
    const float afloja[NZ] { 0.26f, 0.15f, 0.22f, 0.20f, 0.17f, 0.14f, 0.11f };
    for (size_t k = 0; k < (size_t) NZ; ++k) ener[k] += (meta[k] - ener[k]) * (1.0f - std::exp (-dt / (meta[k] > ener[k] ? 0.02f : afloja[k])));
    const float pico = std::max (vista.foto.pico[2], vista.foto.pico[3]);
    const float n = vista.foto.sonido ? cl ((pico + 24.0f) / 24.0f, 0.0f, 1.0f) : 0.0f;
    nivel += (n - nivel) * (1.0f - std::exp (-dt / 0.12f));
}

// Las bolas: caen del cielo, pegan en el agua, se frenan y las agarra el imán de su tubo.
void Marea::fisica (float dt)
{
    if (av.en (ahora) < 0.001f && ! abierto) { adentro.fill (false); bu.fill (0.0f); spl.fill (0.0f); return; }
    const float kv = 1180.0f * (float) getHeight() / (float) std::max (1, getWidth());
    const float sup = (0.5f - q.hor + q.alto / 6.0f) * kv, K = 0.0125f * kv, sale = suelta.en (ahora);
    const int pasos = std::max (1, juce::roundToInt (dt / 0.006f));
    const float h = dt / (float) pasos;
    for (int k = 0; k < NZ; ++k)
    {
        const auto i = (size_t) k;
        const float dz = q.df[k], meta = q.linB - cl (dz, -8.6f, 8.6f) * q.dbB + (quieto ? 0.0f : std::sin (T * 1.1f + (float) k * 1.7f) * 1.6f) - ener[i] * 4.0f;
        if (quieto) { yb[i] = meta; vb[i] = 0.0f; adentro[i] = true; continue; }
        if (abierto && sale <= (float) k + 0.01f) { if (! adentro[i]) { yb[i] = -BOLA * 2.0f; vb[i] = 0.0f; } continue; }
        const float ys = sup - cl (dz, -8.5f, 8.5f) * K;
        for (int p = 0; p < pasos; ++p)
        {
            float ac = 0.0f;
            if (! adentro[i])
            {
                ac = 2500.0f;
                if (yb[i] > ys - BOLA * 0.4f) { adentro[i] = true; spl[i] = 1.0f; bu[i] = 1.0f; vb[i] *= 0.45f; }
            }
            else ac = abierto ? (meta - yb[i]) * 44.0f - vb[i] * 6.6f : 1500.0f - vb[i] * 2.0f;
            vb[i] += ac * h;
            yb[i] += vb[i] * h;
        }
        const float me = cl (std::abs (vb[i]) / 230.0f - 0.08f, 0.0f, 1.0f);
        bu[i] += (me - bu[i]) * (1.0f - std::exp (-dt * (me > bu[i] ? 9.0f : 1.1f)));
        spl[i] *= std::exp (-dt * 1.9f);
        if (spl[i] < 0.004f) spl[i] = 0.0f;
    }
}

// ───────────── una vez por cuadro ─────────────
void Marea::cuadro()
{
    const double ya = segundos();
    auto* peer = getPeer();
    if (! isShowing() || peer == nullptr || peer->isMinimised() || getWidth() < 8 || getHeight() < 8) { antes = ya; return; }
    // Cuántos cuadros por segundo: 55 a 60 mientras se toca algo o algo entra; con el tema sonando y nadie tocando, 40 a 50 si la
    // pantalla es rápida (de 60 siguen siendo 60); en pausa, 30; y si hace rato que no pasa nada, 20.
    if (ya - ultimoPulso < 0.1) cadaPulso += (ya - ultimoPulso - cadaPulso) * 0.05;
    ultimoPulso = ya;
    ahora = ya;
    const bool tocando = agarrado != nada || ya - movida < 1.5 || ! quieta(), suena = vista.sonando || vista.foto.sonido;
    if (tocando || suena) despierta = ya;
    // En bajo rendimiento: 30 mientras se toca algo, 20 con el tema sonando, 15 en pausa y 10 si hace rato que no pasa nada.
    const bool liv = dibujante.liviano();
    const double paso = liv ? (tocando ? 0.032 : (suena || fraseEntra() ? 0.049 : (ya - despierta < 20.0 ? 0.065 : 0.099)))
                            : (tocando ? 0.0135 : (suena || fraseEntra() ? (cadaPulso < 0.011 ? 0.0195 : 0.0135) : (ya - despierta < 20.0 ? 0.030 : 0.048)));
    const bool simple = dibujante.estado() == Mar::sinPlaca;
    if (ya - ultimo < (simple ? std::max (paso, liv ? 0.065 : 0.045) : paso)) return;
    ultimo = ya;
    const Cronometro::Tramo medir (relojCuadro);
    const float dt = cl ((float) (ya - antes), 0.001f, 0.1f);
    antes = ya;
    T += dt * (quieto ? 0.25f : 1.0f);

    if (cambiaEn >= 0.0 && ahora >= cambiaEn)   // a mitad de camino: se van unos controles y vienen los otros
    {
        cambiaEn = -1.0;
        enHondo = abierto;
        ubicar();
        if (abierto)
        {
            aEtiq.entre (ahora, 0.0f, 1.0f, 0.5f, 1.06f, seno);
            for (size_t i = 0; i < aPanel.size(); ++i) aPanel[i].entre (ahora, 0.0f, 1.0f, 0.55f, 1.01f + 0.08f * (float) i, frena);
        }
        else
        {
            for (auto& p : aPanel) p.fijo (0.0f);
            for (auto* p : { &aFrase, &aDer, &aEtiq }) p->entre (ahora, 0.0f, 1.0f, 0.5f, 0.81f, seno);
            aFraseX.fijo (0.0f);
        }
        if (alCambiar) alCambiar();
    }
    if (bolasEn >= 0.0 && ahora >= bolasEn) bolasEn = -1.0;

    // el mouse, que apenas mueve la cámara
    float mx = 0.0f, my = 0.0f;
    if (isMouseOver (true) && ! quieto)
    {
        const auto p = getMouseXYRelative().toFloat();
        mx = cl (p.x / (float) getWidth() * 2.0f - 1.0f, -1.0f, 1.0f);
        my = cl (p.y / (float) getHeight() * 2.0f - 1.0f, -1.0f, 1.0f);
    }
    const float kr = 1.0f - std::exp (-dt / 0.18f), kd = 1.0f - std::exp (-dt / 0.12f);
    raton[0] += (mx - raton[0]) * kr;
    raton[1] += (my - raton[1]) * kr;

    energias (dt);
    // Las zonas siguen a lo medido. La que se está moviendo con el mouse va pegada a la mano: lo medido llega enseguida, pero un
    // poco después (hay que escuchar el cambio), y en pausa no llega.
    float desvio = 0.0f;
    for (size_t k = 0; k < (size_t) NZ; ++k)
    {
        dif[k] += (metaDif[k] - dif[k]) * kd;
        const bool enMano = (agarrado == laZona && arrastro && tomado == (int) k) || ahora < agarreHasta[k];
        if (enMano) empuje[k] = agarre[k] - dif[k];
        else if (vista.foto.sonido || ! vista.hay) empuje[k] *= std::exp (-dt / 0.5f);
        q.df[k] = cl (dif[k] + empuje[k], -24.0f, 24.0f);
        q.sz[k] = vista.z[k].sd;
        desvio += std::min (6.0f, std::abs (q.df[k])) / NZ;
    }
    const float balMeta = vista.hay ? std::exp (-(desvio / 1.7f) * (desvio / 1.7f)) : 0.0f;
    bal += (balMeta - bal) * (1.0f - std::exp (-dt / 0.3f));
    // lo que suena ahora en cada columna: entre los graves, los medios y los agudos de la onda
    float s3[3];
    for (int j = 0; j < 3; ++j) s3[j] = cl ((rapidas[j] - lentas[j]) / 12.0f, -1.0f, 1.0f);
    const float ks = 1.0f - std::exp (-dt / 0.03f);
    for (int i = 0; i < CuadroMar::NU; ++i)
    {
        const auto j = (size_t) (i * 4);
        float mas = 0.0f;
        for (size_t k = 0; k < (size_t) NZ; ++k) if (std::abs (empuje[k]) > 0.01f) mas += empuje[k] * ventana[k][(size_t) i];
        q.dato[j] += (metaDato[j] + mas - q.dato[j]) * (mas != 0.0f ? std::max (kd, 0.35f) : kd);
        q.dato[j + 1] += (metaDato[j + 1] - q.dato[j + 1]) * kd;
        const float x = (float) i / CuadroMar::NU * NZ;   // 0 a 3 graves, 3 a 5 medios, 5 a 7 agudos
        const float s = x < 2.2f ? s3[0] : (x < 3.6f ? mezclar (s3[0], s3[1], (x - 2.2f) / 1.4f) : (x < 4.8f ? s3[1] : (x < 6.0f ? mezclar (s3[1], s3[2], (x - 4.8f) / 1.2f) : s3[2])));
        q.dato[j + 2] += (s - q.dato[j + 2]) * ks;
        q.dato[j + 3] = metaDato[j + 3];
    }

    const auto& sh = vista.sh;
    const float W = (float) getWidth(), H = (float) getHeight(), m = av.en (ahora);
    q.T = T;
    for (size_t k = 0; k < (size_t) NZ; ++k) q.E[k] = ener[k];
    q.M[0] = raton[0]; q.M[1] = raton[1];
    q.shape = std::max (sh.cantidad * shapeDib.en (ahora), llena.en (ahora));
    q.bal = bal;
    q.golpe = ener[1];
    q.peso = sh.aprendiendo >= 0 ? 0.0f : 1.0f;
    q.apr = sh.aprendiendo >= 0 ? (sh.calibrando ? 1.0f : cl (sh.avance, 0.0f, 1.0f)) : -1.0f;
    q.foco = agarrado == laZona ? (float) tomado : (float) foco;
    q.intro = intro.en (ahora);
    q.nivel = nivel;
    q.hor = hor.en (ahora) + raton[1] * 0.006f;
    q.alto = 1.15f + raton[1] * 0.05f * (1.0f - m * 0.7f);
    q.radio = mezclar (82.6f, 23.6f, m) * escU / H * 0.94f;
    q.bravo = bravo.en (ahora);
    q.lejos = 6.0f;
    const float ly = mezclar (0.5f - 0.275f, 0.5f - 0.04f - HONDO, m);
    q.luna[0] = raton[0] * 0.004f;
    q.luna[1] = -0.16f + (ly + 0.16f) * lunaS.en (ahora);
    q.av = m;
    q.tub = tub.en (ahora);
    q.bola = abierto || bolasEn >= 0.0 ? 1.0f : 0.0f;
    q.cor[0] = xDe (sh.cortina[0]);
    q.cor[1] = xDe (sh.cortina[1]);
    q.vela = vela.en (ahora);
    fisica (dt);
    for (size_t k = 0; k < (size_t) NZ; ++k) { q.yb[k] = yb[k]; q.bu[k] = bu[k]; q.spl[k] = spl[k]; }

    if (alCuadro) alCuadro();
    if (! quieta() || agarrado != nada) capa.repaint();
    else if (fraseEntra()) capa.repaint (juce::Rectangle<float> (0.0f, 112.0f * escV, 480.0f * escU, 112.0f * escV + 130.0f * escU).toNearestInt());
    if (simple) { repaint(); return; }
    const auto tam = Mar::tamano (W, H, juce::Component::getApproximateScaleFactorForComponent (this) * (float) peer->getPlatformScaleFactor(), liv);
    dibujante.pedir (q, tam.x, tam.y);
    if (dibujante.retirar (imagen)) repaint();   // los textos tienen su propia capa: no esperan a la placa
}

// ───────────── los textos ─────────────
std::array<float, NZ> Marea::leidas() const
{
    std::array<float, NZ> a {};
    for (size_t k = 0; k < (size_t) NZ; ++k) a[k] = q.df[k];
    return a;
}

void Marea::textos()
{
    const auto& v = vista;
    const auto& sh = v.sh;
    juce::String a, b, c, p;
    int color = 0;
    bool aviso = false;
    if (sh.aprendiendo >= 0)
    {
        if (sh.calibrando) { a = v.T ("Haciendo", "Doing"); b = v.T ("las cuentas", "the math"); c = v.T ("falta nada", "almost there"); }
        else if (! v.foto.sonido) { a = v.T ("Dale", "Press"); b = "play"; c = v.T ("SHAPE aprende mientras suena", "SHAPE learns while it plays"); }
        else
        {
            a = v.T ("Escuchando", "Listening to");
            b = sh.aprendiendo == 1 ? v.T ("el drop", "the drop") : (sh.aprendiendo == 2 ? v.T ("el break", "the break") : v.T ("tu tema", "your track"));
            c = juce::String (juce::roundToInt (sh.avance * 100.0f)) + " %";
            p = v.T ("Junta 20 segundos. Tocá de nuevo para cortar antes.", "It gathers 20 seconds. Click again to stop earlier.");
        }
    }
    else if (! v.hay)
    {
        if (v.foto.sonido) { a = v.T ("Escuchando", "Listening"); c = v.T ("en un segundo aparece tu curva", "your curve shows up in a second"); }
        else if (v.app && ! v.hayTema) { a = v.T ("Abrí", "Open"); b = v.T ("un tema", "a track"); c = v.T ("o soltalo acá y dale play", "or drop it here and press play"); }
        else { a = v.T ("Dale", "Press"); b = "play"; c = v.T ("SKZ GRAVITY mide lo que suena", "SKZ GRAVITY measures what is playing"); }
    }
    else if (sh.escucha >= 2)
    {
        a = v.T ("Solo", "Only");
        b = sh.escucha == 2 ? v.T ("el cambio", "the change") : v.T ("los armónicos", "the harmonics");
        c = v.T ("el mar muestra lo que entra", "the sea shows the input");
    }
    else if (v.fraseNivel != 0 && v.peorAntes >= 0)
    {
        const bool falta = v.z[(size_t) v.peorAntes].dif < 0.0f, varios = v.peorAntes == NZ - 1;
        color = falta ? -1 : 1;
        a = falta ? v.T (varios ? "Te faltan" : "Te falta", "You need more") : v.T (varios ? "Te sobran" : "Te sobra", "Too much");
        b = v.nombreZona (v.peorAntes).toLowerCase();
        c = v.num (std::abs (cifras[(size_t) v.peorAntes])) + " dB";   // el mismo número que se lee abajo
    }
    else { a = v.T ("Tu tema está", "Your track is"); b = v.T ("balanceado", "balanced"); c = v.T ("las siete zonas en su lugar", "all seven zones in place"); }

    // el renglón de abajo: solo cuando hay algo para hacer o para cuidar
    if (p.isEmpty() && v.hay && sh.aprendiendo < 0)
    {
        if (v.activoConPico())
        {
            aviso = true;
            p = v.T ("Ojo: con SHAPE el pico pasa de 0 (", "Careful: with SHAPE the peak goes over 0 (") + v.num (v.foto.pasoMax, 1, true)
              + v.T (" dBTP). Bajá lo que entra o dejá un limitador después.", " dBTP). Lower the input or put a limiter after it.");
        }
        else if (sh.escucha == 1) p = v.T ("Sin SHAPE: sale exactamente lo que entra.", "Without SHAPE: what comes out is exactly what goes in.");
        else if (sh.partes && sh.hayParte[1] != sh.hayParte[2])
            p = sh.hayParte[1] ? v.T ("Falta aprender el break: ponelo a sonar y tocá el botón.", "Still to learn: the break. Play it and click the button.")
                               : v.T ("Falta aprender el drop: ponelo a sonar y tocá el botón.", "Still to learn: the drop. Play it and click the button.");
        else if (! sh.hay && sh.escucha == 0) p = v.T ("Poné a sonar la parte más fuerte y tocá Aprender: la luna acerca tu tema al estilo.",
                                                       "Play the loudest part and click Learn: the moon brings your track closer to the style.");
        else if (! v.foto.sonido) p = v.T ("En pausa: queda la última medida.", "Paused: the last measurement stays.");
    }
    if (enHondo && v.midiendo.isNotEmpty()) { p = v.midiendo; aviso = false; }
    if (const auto clave = a + "|" + b; clave != claveFrase) { claveFrase = clave; fraseDesde = segundos(); }
    f1 = a; f2 = b; f3 = c; pie = p;
    colorFrase = color;
    pieAviso = aviso;
}

juce::String Marea::nota (int k) const
{
    const auto& sh = vista.sh;
    const auto i = (size_t) k;
    if (sh.porSeteo (k)) return vista.T ("seteo ", "preset ") + vista.num (sh.pedido (k), 1, true);
    if (sh.zonaRef[i]) return (enHondo && sh.hay ? juce::String() : juce::String ("REF ")) + vista.num (sh.pedido (k), 1, true);
    if (std::abs (sh.zonaDb[i]) > 0.04f) return vista.T ("vos ", "you ") + vista.num (sh.zonaDb[i], 1, true);
    if (! enHondo && vista.refNombre[i].isNotEmpty()) return vista.T ("ref. propia", "own ref.");
    return {};
}

juce::Colour Marea::colorZona (int k) const
{
    const auto& z = vista.z[(size_t) k];
    const float d = q.df[k];
    if (! vista.hay) return tinta::cielo;
    if (std::abs (empuje[(size_t) k]) > 0.2f ? std::abs (d) <= z.sd : z.adentro) return tinta::blanca;
    return d < 0.0f ? tinta::azul : tinta::rojo;
}

void Marea::paint (juce::Graphics& g)
{
    const Cronometro::Tramo medir (reloj);
    const auto r = getLocalBounds().toFloat();
    if (dibujante.estado() == Mar::sinPlaca) { const Cronometro::Tramo t (relojMar); pintarMarSimple (g, r, q); }
    else if (imagen.isValid())
    {
        const Cronometro::Tramo t (relojMar);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (imagen, r);
    }
    else g.fillAll (juce::Colours::black);
}

void Marea::pintarCapa (juce::Graphics& g)
{
    const Cronometro::Tramo t (relojTextos);
    pintarTextos (g);
    if (enHondo) pintarHondo (g);
}

void Marea::pintarTextos (juce::Graphics& g)
{
    const float U = escU, V = escV, W = (float) getWidth(), H = (float) getHeight();
    const auto& sh = vista.sh;
    // el título de la entrada
    if (const float a = titulo.en (ahora) * (1.0f - curva (1, cl ((float) (ahora - tituloDesde - 3.1) / 1.1f, 0.0f, 1.0f))); a > 0.01f)
    {
        const float y = H * 0.5f + tituloY.en (ahora) * U;
        escribir (g, "SKZ", W * 0.5f + 5.0f * U, y - 92.0f * U, letra (sans, 19.0f * U).withExtraKerningFactor (0.6f), juce::Colours::white.withAlpha (a), AL_MEDIO);
        escribir (g, "Gravity", W * 0.5f, y + 42.0f * U, letra (serifItalica, 148.0f * U), juce::Colours::white.withAlpha (a), AL_MEDIO);
    }
    // la marca
    if (const float a = aDer0.en (ahora); a > 0.01f)
        escribir (g, "SKZ GRAVITY", 44.0f * U, 49.0f * V, letra (sans, 14.0f * U).withExtraKerningFactor (0.3f), tinta::blanca.withAlpha (a));
    // la frase
    if (const float a = enHondo ? 0.0f : aFrase.en (ahora); a > 0.01f)
    {
        const float x = (44.0f + aFraseX.en (ahora)) * U;
        auto parte = [this, a] (int i, float& dx)   // al cambiar, cada parte entra un poquito después que la anterior
        {
            const float t = quieto ? 1.0f : curva (4, cl ((float) (ahora - fraseDesde - 0.1 * i) / 0.9f, 0.0f, 1.0f));
            dx = (t - 1.0f) * 14.0f * escU;
            return a * t;
        };
        const auto g1 = letra (serif, 60.0f * U).withExtraKerningFactor (-0.01f), g2 = letra (serifItalica, 60.0f * U).withExtraKerningFactor (-0.01f);
        const auto c = colorFrase < 0 ? tinta::azul : (colorFrase > 0 ? tinta::rojo : tinta::blanca);
        const float w1 = ancho (g1, f1) + 15.0f * U;
        const bool dos = f2.isNotEmpty() && w1 + ancho (g2, f2) > 420.0f * U;
        float y = 176.0f * V, dx = 0.0f;
        float al = parte (0, dx);
        escribir (g, f1, x + dx, y, g1, tinta::blanca.withAlpha (al));
        al = parte (1, dx);
        if (dos) y += 61.0f * U;
        escribir (g, f2, (dos ? x : x + w1) + dx, y, g2, c.withAlpha (al));
        al = parte (2, dx);
        y += 39.0f * U;
        escribir (g, f3, x + dx + 1.0f * U, y, letra (sans, 22.0f * U), c.withAlpha (al));
        if (pie.isNotEmpty())
        {
            g.setColour ((pieAviso ? tinta::rojo : tinta::cielo).withAlpha (al));
            g.setFont (letra (sans, 14.5f * U));
            g.drawFittedText (pie, juce::Rectangle<float> (x + 1.0f * U, y + 14.0f * U, 340.0f * U, 60.0f * U).toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
        }
    }
    const float a = aEtiq.en (ahora);
    if (a <= 0.01f) return;
    // SHAPE
    const auto fn = letra (sans, 13.0f * U).withExtraKerningFactor (0.22f), fv = letra (serif, 30.0f * U);
    const auto s = juce::String (juce::roundToInt (sh.cantidad * shapeDib.en (ahora) * 100.0f)) + " %";
    const float wn = ancho (fn, "SHAPE") + 8.0f * U, ys = (enHondo ? 43.0f : 318.0f) * V;
    const float xs = enHondo ? W * 0.5f + 34.0f * U : W * 0.5f - (wn + ancho (fv, "60 %")) * 0.5f;
    escribir (g, "SHAPE", xs, ys, fn, tinta::rotulo.withAlpha (a));
    escribir (g, s, xs + wn, ys, fv, (sh.escucha != 1 ? tinta::blanca : tinta::cielo).withAlpha (a));
    // las siete zonas
    const auto fz = letra (serif, (enHondo ? 27.0f : 34.0f) * U), fr = letra (sans, 14.5f * U).withExtraKerningFactor (0.16f), fb = letra (sans, 13.0f * U);
    const float yv = H - (enHondo ? 143.0f : 67.0f) * V, yn = H - (enHondo ? 122.0f : 42.0f) * V, y3 = H - (enHondo ? 144.0f : 21.0f) * V, w = W / NZ;
    for (int k = 0; k < NZ; ++k)
    {
        const float cx = ((float) k + 0.5f) * w;
        const bool sobre = (agarrado == laZona ? tomado : foco) == k;
        escribir (g, vista.num (vista.hay ? cifras[(size_t) k] : -INFINITY, 1, true), cx, yv, fz, tonos[(size_t) k].withAlpha (a), AL_MEDIO);
        const auto tono = k < 3 ? sh.nota[(size_t) k] : juce::String();   // la nota del bombo o del bajo, al lado del nombre
        const auto nom = vista.nombreZona (k);
        const float wz = ancho (fr, nom), wt = tono.isNotEmpty() ? ancho (fb, tono) + 6.0f * U : 0.0f, x0 = cx - (wz + wt) * 0.5f;
        escribir (g, nom, x0, yn, fr, (sobre ? juce::Colours::white : tinta::nombre).withAlpha (a));
        if (tono.isNotEmpty()) escribir (g, tono, x0 + wz + 4.0f * U, yn, fb, tinta::oro.withAlpha (a));
        if (const auto n = nota (k); n.isNotEmpty())
        {
            if (! enHondo) escribir (g, n, cx, y3, fb, tinta::oro.withAlpha (a), AL_MEDIO);
            else if (k == NZ - 1) escribir (g, n, cx - 38.0f * U, y3, fb, tinta::oro.withAlpha (a), juce::Justification::right);
            else escribir (g, n, cx + 38.0f * U, y3, fb, tinta::oro.withAlpha (a));
        }
    }
}

void Marea::pintarHondo (juce::Graphics& g)
{
    const float U = escU, V = escV, W = (float) getWidth();
    const auto& v = vista;
    const auto& sh = v.sh;
    const auto raton_ = getMouseXYRelative().toFloat();
    if (const float a = aPanel[0].en (ahora); a > 0.01f)   // LUFS, pico y AUTO GAIN
    {
        const auto fr = letra (sans, 14.0f * U), fv = letra (serif, 21.0f * U);
        float x = 44.0f * U;
        const float y = 102.0f * V + 12.0f * U * (1.0f - a);
        auto poner = [&] (const juce::String& n, const juce::String& s, juce::Colour c)
        {
            escribir (g, n, x, y, fr, tinta::rotulo.withAlpha (a));
            x += ancho (fr, n) + 6.0f * U;
            escribir (g, s, x, y, fv, c.withAlpha (a));
            x += ancho (fv, s) + 22.0f * U;
        };
        const float l = std::isfinite (v.foto.lufsInt) ? v.foto.lufsInt : v.foto.lufsCorto, p = v.foto.pasoMax;
        poner ("LUFS", l > -100.0f ? v.num (l) : v.num (-INFINITY), juce::Colours::white);   // sin sonido, una raya (no «−200,7»)
        poner (v.T ("Pico", "Peak"), p > -100.0f ? v.num (p, 1, p > 0.0f) + " dB" : v.num (-INFINITY), p > 0.0f ? tinta::rojo : juce::Colours::white);
        poner ("AUTO GAIN", sh.autoGain ? v.num (sh.autoGainDb, 1, true) + " dB" : v.T ("apagado", "off"), sh.autoGain ? juce::Colours::white : tinta::cielo);
        if (pie.isNotEmpty())   // acá abajo no hay frase: lo que haya que hacer o cuidar va en un renglón
        {
            const auto s = sh.aprendiendo >= 0 && ! sh.calibrando ? f1 + " " + f2 + " " + f3
                         : (pieAviso ? v.T ("El pico pasa de 0: bajá lo que entra o poné un limitador después.", "The peak goes over 0: lower the input or put a limiter after it.") : pie);
            g.setColour ((pieAviso ? tinta::rojo : tinta::cielo).withAlpha (a));
            g.setFont (letra (sans, 13.0f * U));
            g.drawFittedText (s, juce::Rectangle<float> (44.0f * U, y + 7.0f * U, 560.0f * U, 18.0f * U).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
        }
    }
    if (const float a = aPanel[2].en (ahora); a > 0.01f)   // las frecuencias y los dos hilos de la cortina
    {
        const auto f = letra (sans, 12.0f * U);
        for (int i = 0; i < 8; ++i) escribir (g, NOMBRES_MARCA[i], xDe (MARCAS[i]) * W, 251.0f * V, f, juce::Colour (0xff9fb0c6).withAlpha (a), AL_MEDIO);
        const int encima = isMouseOver() ? mangoEn (raton_) : -1;
        for (int c = 0; c < 2; ++c)
        {
            const auto m = mango (c);
            const float x = m.getCentreX();
            const bool abierta = c == 0 ? sh.cortina[0] <= 16.0f : sh.cortina[1] >= 20000.0f, sobre = agarrado == elMango ? tomado == c : encima == c;
            g.setColour (tinta::oro.withAlpha (a * (abierta ? 0.35f : 1.0f)));
            g.fillRect (juce::Rectangle<float> (x - U, m.getY(), 2.0f * U, m.getHeight()));
            if (sobre) { g.setColour (tinta::oro.withAlpha (a * 0.22f)); g.fillRoundedRectangle (juce::Rectangle<float> (18.0f * U, 48.0f * U).withCentre (m.getCentre()), 9.0f * U); }
            g.setColour (tinta::oro.withAlpha (a));
            g.fillRoundedRectangle (juce::Rectangle<float> (10.0f * U, 40.0f * U).withCentre (m.getCentre()), 5.0f * U);
            if (! abierta) escribir (g, v.hz (sh.cortina[c]), c == 0 ? x + 8.0f * U : x - 8.0f * U, m.getY() + 9.0f * U, f, tinta::oro.withAlpha (a), c == 0 ? juce::Justification::left : juce::Justification::right);
        }
    }
    if (const float a = aPanel[3].en (ahora); a > 0.01f)   // a quién mira cada zona, y el REF (el imán que la lleva solo)
    {
        const auto f = letra (sans, 13.0f * U), fr = letra (sansMedia, 11.0f * U);
        const auto puntos = skz::U ("\xe2\x80\xa6");
        const float baja = 12.0f * U * (1.0f - a);
        for (int k = 0; k < NZ; ++k)
        {
            const auto r = zonaDe (k).translated (0.0f, baja);
            const bool propia = v.refNombre[(size_t) k].isNotEmpty(), sobre = isMouseOver() && r.contains (raton_);
            auto s = propia ? v.refNombre[(size_t) k] : v.T ("la del estilo", "the style's");
            const float entra = r.getWidth() - 30.0f * U;
            if (ancho (f, s) > entra) { while (s.length() > 2 && ancho (f, s + puntos) > entra) s = s.dropLastCharacters (1); s = s.trimEnd() + puntos; }
            const float w = ancho (f, s), x = r.getCentreX() - (w + 12.0f * U) * 0.5f, y = r.getCentreY() + 4.5f * U;
            const auto c = propia ? tinta::oro : (sobre ? juce::Colours::white : tinta::refe);
            if (sobre) { g.setColour (juce::Colour (0xff1a3046).withAlpha (a)); g.fillRoundedRectangle (juce::Rectangle<float> (w + 34.0f * U, 26.0f * U).withCentre (r.getCentre()), 5.0f * U); }
            escribir (g, s, x, y, f, c.withAlpha (a));
            juce::Path p;
            const float tx = x + w + 7.0f * U, ty = y - 6.5f * U;
            p.addTriangle (tx, ty, tx + 6.0f * U, ty, tx + 3.0f * U, ty + 4.5f * U);
            g.setColour (c.withAlpha (a * 0.7f));
            g.fillPath (p);
            if (! sh.hay) continue;
            const auto z = zonaRef (k).translated (0.0f, baja);
            const bool si = sh.zonaRef[(size_t) k], enc = isMouseOver() && z.expanded (3.0f).contains (raton_);
            g.setColour ((si ? tinta::oro : (enc ? juce::Colour (0xff1a3046) : juce::Colour (0x900b1826))).withMultipliedAlpha (a));
            g.fillRoundedRectangle (z, 4.0f * U);
            if (! si) { g.setColour (juce::Colour (0x2e9fc4ff).withMultipliedAlpha (a)); g.drawRoundedRectangle (z.reduced (0.5f), 4.0f * U, 1.0f); }
            escribir (g, "REF", z.getCentreX(), z.getCentreY() + 4.0f * U, fr, (si ? juce::Colour (0xff160d00) : tinta::rotulo).withAlpha (a), AL_MEDIO);
        }
    }
}

// ───────────── lo que se agarra ─────────────
bool Marea::enLuna (juce::Point<float> p) const
{
    if (p.getDistanceFrom (lunaC) <= lunaR + 4.0f) return true;
    const auto r = enHondo ? juce::Rectangle<float> (lunaC.x + 28.0f * escU, 10.0f * escV, 160.0f * escU, 42.0f * escV)
                           : juce::Rectangle<float> (200.0f * escU, 44.0f * escU).withCentre ({ lunaC.x, 310.0f * escV });
    return r.contains (p);
}
int Marea::mangoEn (juce::Point<float> p) const
{
    if (! enHondo) return -1;
    const bool a = mango (0).contains (p), b = mango (1).contains (p);
    if (a && b) return std::abs (p.x - xMango (0)) <= std::abs (p.x - xMango (1)) ? 0 : 1;
    return a ? 0 : (b ? 1 : -1);
}

void Marea::mouseMove (const juce::MouseEvent& e)
{
    movida = segundos();
    const auto p = e.position;
    const int m = mangoEn (p), z = zonaEn (p.x);
    foco = m < 0 && ! enLuna (p) && zona (z).contains (p) ? z : -1;
    mirar();
    const bool botoncito = enHondo && (zonaDe (z).contains (p) || (vista.sh.hay && zonaRef (z).expanded (3.0f).contains (p)));
    setMouseCursor (m >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                           : botoncito ? juce::MouseCursor::PointingHandCursor
                                       : foco >= 0 || enLuna (p) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void Marea::mouseDown (const juce::MouseEvent& e)
{
    movida = segundos();
    if (entrando()) saltar();   // tocar corta la entrada
    const auto p = e.position;
    const auto& sh = vista.sh;
    agarrado = nada;
    arrastro = false;
    const int z = zonaEn (p.x);
    const bool enZona = zona (z).contains (p) && ! enLuna (p), derecho = e.mods.isPopupMenu();
    if (const int m = mangoEn (p); m >= 0 && ! derecho) { agarrado = elMango; tomado = m; return; }
    if (enHondo)
    {
        if (zonaDe (z).contains (p)) { if (alMenu) alMenu (z); return; }
        if (sh.hay && zonaRef (z).expanded (3.0f).contains (p) && ! derecho) { if (alRef) alRef (z, ! sh.zonaRef[(size_t) z]); return; }
    }
    if (derecho) { if (enZona && alMenu) alMenu (z); return; }
    if (enLuna (p)) { agarrado = laLuna; alEmpezar = sh.cantidad; return; }
    if (! enZona) return;
    agarrado = laZona;
    tomado = z;
    alEmpezar = sh.zonaDb[(size_t) z];
    difAlEmpezar = q.df[z];
    escalaAlEmpezar = std::max (0.5f, pixelesPorDb());
}

void Marea::ponerShape (float v)
{
    shapeDib.fijo (1.0f);
    llena.fijo (0.0f);
    if (alShape) alShape (cl (v, 0.0f, 1.0f));
}

void Marea::mouseDrag (const juce::MouseEvent& e)
{
    movida = segundos();
    const float dx = e.position.x - e.mouseDownPosition.x, dy = e.position.y - e.mouseDownPosition.y;
    if (agarrado == laLuna) { ponerShape (alEmpezar + (dx * 0.6f - dy) / (e.mods.isShiftDown() ? 770.0f : 230.0f)); return; }
    if (agarrado == elMango)
    {
        const float W = (float) std::max (1, getWidth()), borde = 16.0f * escU;
        const float px = e.position.x;
        double f = px <= borde ? 15.0 : (px >= W - borde ? 20500.0 : fEn (px / W));
        for (int k = 1; k < NZ; ++k) if (std::abs (px - (float) k * W / NZ) <= 6.0f) f = zonas()[(size_t) k].de;   // se pega al borde de las zonas
        auto& c = vista.sh.cortina;
        const double minimo = std::pow (2.0, 1.0 / 3.0);   // los dos nunca quedan a menos de un tercio de octava
        c[tomado] = (float) (tomado == 0 ? std::min (f, c[1] / minimo) : std::max (f, c[0] * minimo));
        if (alCortina) alCortina (c[0], c[1]);
        return;
    }
    if (agarrado != laZona) return;
    if (! arrastro && std::abs (dy) < 4.0f) return;   // un clic con el pulso flojo no es un arrastre
    arrastro = true;
    const auto i = (size_t) tomado;
    const float v = cl (std::round ((alEmpezar - dy / escalaAlEmpezar * (e.mods.isShiftDown() ? 0.25f : 1.0f)) * 10.0f) / 10.0f, -BOOST_MAX, BOOST_MAX);
    agarre[i] = difAlEmpezar + (vista.sh.escucha == 1 ? 0.0f : v - alEmpezar);
    agarreHasta[i] = segundos() + 0.45;
    if (v != vista.sh.zonaDb[i]) { vista.sh.zonaDb[i] = v; if (alBoost) alBoost (tomado, v); }
}

void Marea::mouseUp (const juce::MouseEvent& e)
{
    movida = segundos();
    if (agarrado == laZona && ! arrastro && e.mods.isShiftDown() && e.getNumberOfClicks() < 2 && alSolo) alSolo (tomado);
    agarrado = nada;
    arrastro = false;
    tomado = -1;
}

void Marea::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (const int m = mangoEn (p); m >= 0)   // ese hilo se abre del todo
    {
        auto& c = vista.sh.cortina;
        c[m] = m == 0 ? 15.0f : 20500.0f;
        if (alCortina) alCortina (c[0], c[1]);
        return;
    }
    if (enLuna (p)) { ponerShape (0.4f); return; }
    const int k = zonaEn (p.x);
    if (! zona (k).contains (p) || (enHondo && (zonaDe (k).contains (p) || (vista.sh.hay && zonaRef (k).expanded (3.0f).contains (p))))) return;
    const auto i = (size_t) k;   // su BOOST vuelve a 0 (con REF prendido, queda justo en la referencia)
    if (vista.sh.escucha != 1) { agarre[i] = q.df[k] - vista.sh.zonaDb[i]; agarreHasta[i] = segundos() + 0.45; }
    vista.sh.zonaDb[i] = 0.0f;
    if (alBoost) alBoost (k, 0.0f);
}

void Marea::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    movida = segundos();
    if (w.deltaY == 0.0f || ! enLuna (e.position)) return;
    const float paso = e.mods.isShiftDown() ? 0.01f : 0.05f;
    ponerShape (std::round ((vista.sh.cantidad + (w.deltaY > 0 ? paso : -paso)) * 100.0f) / 100.0f);
}

juce::String Marea::getTooltip()
{
    const auto p = getMouseXYRelative().toFloat();
    const auto& v = vista;
    const int k = zonaEn (p.x);
    if (agarrado != nada) return {};
    if (mangoEn (p) >= 0) return v.T ("La CORTINA: corré los dos hilos y SHAPE actúa solo en el medio. Doble clic: ese hilo se abre del todo.",
                                      "The CURTAIN: move the two threads and SHAPE only acts between them. Double click: that thread opens fully.");
    if (enLuna (p)) return v.T ("SHAPE: cuánto se acerca tu tema al estilo (primero, Aprender). Arrastrá para arriba o para abajo, o usá la rueda; con Mayús va más fino. Doble clic: 40 %.",
                                "SHAPE: how close your track gets to the style (Learn first). Drag up or down, or use the wheel; Shift is finer. Double click: 40 %.");
    if (enHondo && zonaDe (k).contains (p)) return v.T ("A qué mira esta zona: la del estilo o una tuya (los platos de un tema, la voz de otro, un stem). Acá también están la nota y los seteos de graves.",
                                                        "What this zone looks at: the style's or your own (the cymbals of one track, the voice of another, a stem). The note and the low-end presets are here too.");
    if (enHondo && v.sh.hay && zonaRef (k).expanded (3.0f).contains (p)) return v.T ("REF: el imán lleva esta bola sola a la línea. Otro clic la suelta y queda donde estaba.",
                                                                                     "REF: the magnet takes this ball to the line by itself. Another click lets go and it stays where it was.");
    if (zona (k).contains (p))
        return v.T ("Arrastrá para arriba o para abajo: esa zona sube o baja lo que marcás (Mayús: más fino; doble clic: 0). Clic derecho: la nota, los seteos de graves y la referencia propia. Mayús + clic: SHAPE actúa solo ahí.",
                    "Drag up or down: that zone goes up or down by what you set (Shift: finer; double click: 0). Right click: the note, the low-end presets and its own reference. Shift + click: SHAPE only acts there.");
    if (agua().contains (p)) return v.T ("La línea dorada es el estilo y el agua, tu tema. Azul: te falta. Roja: te sobra. El hilo punteado es cómo entraba antes de SHAPE.",
                                         "The gold line is the style and the water is your track. Blue: missing. Red: too much. The dashed thread is how it came in before SHAPE.");
    return {};
}
} // namespace grav
