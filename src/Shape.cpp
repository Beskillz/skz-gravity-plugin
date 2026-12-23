#include "Shape.h"
#include <map>

namespace grav
{
namespace
{
    const double PI = juce::MathConstants<double>::pi;

    // |H|² de un filtro de dos polos en la frecuencia w (radianes por muestra); c = b0 b1 b2 a1 a2
    double mag2 (const std::array<double, 5>& c, double w)
    {
        const double c1 = std::cos (w), c2 = std::cos (2.0 * w);
        const double num = c[0] * c[0] + c[1] * c[1] + c[2] * c[2] + 2.0 * (c[0] * c[1] + c[1] * c[2]) * c1 + 2.0 * c[0] * c[2] * c2;
        const double den = 1.0 + c[3] * c[3] + c[4] * c[4] + 2.0 * (c[3] + c[3] * c[4]) * c1 + 2.0 * c[4] * c2;
        return num / den;
    }

    // El que ajusta las campanas a la curva pedida. Las campanas se pisan entre sí (cada una mueve también a sus vecinas), así
    // que no alcanza con ponerle a cada una lo que se pide en su frecuencia: se resuelve todo junto por mínimos cuadrados sobre
    // 250 frecuencias y se repasa tres veces con la respuesta de verdad. Se arma una vez por cada frecuencia de muestreo.
    struct Ajustador
    {
        static constexpr int M = 250;
        double sr = 48000.0;
        std::array<double, NC> cosw {}, alfa {};
        std::array<bool, NC> vale {};
        std::array<double, M> w {}, banda {}, c1 {}, c2 {};   // c1, c2: cos (w) y cos (2w), que no cambian
        std::array<double, NB> b1 {}, b2 {};                  // lo mismo en el centro de cada banda
        std::vector<double> A, L;   // A: M × NC (dB que mueve cada campana por cada dB suyo) · L: Cholesky de AᵀA + λI

        explicit Ajustador (double sr_) : sr (sr_), A ((size_t) M * NC, 0.0), L ((size_t) NC * NC, 0.0)
        {
            for (int i = 0; i < NC; ++i) baseCampana (i, sr, cosw[(size_t) i], alfa[(size_t) i], vale[(size_t) i]);
            for (int b = 0; b < NB; ++b)
            {
                const double wb = 2.0 * PI * std::min (fc (b), 0.499 * sr) / sr;
                b1[(size_t) b] = std::cos (wb);
                b2[(size_t) b] = std::cos (2.0 * wb);
            }
            for (int k = 0; k < M; ++k)
            {
                const double f = std::min (0.499 * sr, F0 * std::pow (2.0, (k + 0.5) / 24.0));
                w[(size_t) k] = 2.0 * PI * f / sr;
                c1[(size_t) k] = std::cos (w[(size_t) k]);
                c2[(size_t) k] = std::cos (2.0 * w[(size_t) k]);
                banda[(size_t) k] = juce::jlimit (0.0, (double) NB - 1.001, indice (f));
                for (int i = 0; i < NC; ++i)
                    if (vale[(size_t) i])
                        A[(size_t) (k * NC + i)] = 10.0 * std::log10 (mag2 (coefCampana (cosw[(size_t) i], alfa[(size_t) i], 3.0), w[(size_t) k])) / 3.0;
            }
            std::vector<double> n ((size_t) NC * NC, 0.0);
            for (int i = 0; i < NC; ++i)
                for (int j = 0; j <= i; ++j)
                {
                    double s = 0.0;
                    for (int k = 0; k < M; ++k) s += A[(size_t) (k * NC + i)] * A[(size_t) (k * NC + j)];
                    n[(size_t) (i * NC + j)] = s + (i == j ? 0.02 : 0.0);
                }
            for (int i = 0; i < NC; ++i)
                for (int j = 0; j <= i; ++j)
                {
                    double s = n[(size_t) (i * NC + j)];
                    for (int k = 0; k < j; ++k) s -= L[(size_t) (i * NC + k)] * L[(size_t) (j * NC + k)];
                    L[(size_t) (i * NC + j)] = i == j ? std::sqrt (std::max (1e-12, s)) : s / L[(size_t) (j * NC + j)];
                }
        }

        double respuesta (const std::array<float, NC>& g, double wRad) const   // dB
        {
            double s = 0.0;
            for (int i = 0; i < NC; ++i)
                if (vale[(size_t) i] && std::abs (g[(size_t) i]) > 1e-6f)
                    s += 10.0 * std::log10 (mag2 (coefCampana (cosw[(size_t) i], alfa[(size_t) i], g[(size_t) i]), wRad));
            return s;
        }

        // Lo mismo para una lista entera de frecuencias de una vez (con sus cosenos ya hechos). Es la cuenta que más se repite
        // —el boost por zona rehace el ajuste varias veces—, así que va sin potencias ni logaritmos adentro: por cada campana
        // sus coeficientes una sola vez, se multiplican los cocientes y el logaritmo se saca al final, uno por frecuencia.
        void respuestas (const std::array<float, NC>& g, const double* k1, const double* k2, int n, double* out) const   // dB
        {
            std::fill (out, out + n, 1.0);
            for (int i = 0; i < NC; ++i)
            {
                if (! vale[(size_t) i] || std::abs (g[(size_t) i]) <= 1e-6f) continue;
                const auto c = coefCampana (cosw[(size_t) i], alfa[(size_t) i], g[(size_t) i]);
                const double n0 = c[0] * c[0] + c[1] * c[1] + c[2] * c[2], n1 = 2.0 * (c[0] * c[1] + c[1] * c[2]), n2 = 2.0 * c[0] * c[2];
                const double d0 = 1.0 + c[3] * c[3] + c[4] * c[4], d1 = 2.0 * (c[3] + c[3] * c[4]), d2 = 2.0 * c[4];
                for (int k = 0; k < n; ++k) out[k] *= (n0 + n1 * k1[k] + n2 * k2[k]) / (d0 + d1 * k1[k] + d2 * k2[k]);
            }
            for (int k = 0; k < n; ++k) out[k] = 10.0 * std::log10 (out[k]);
        }

        void resolver (const std::array<double, M>& r, std::array<double, NC>& x) const
        {
            std::array<double, NC> y {};
            for (int i = 0; i < NC; ++i)
            {
                double s = 0.0;
                for (int k = 0; k < M; ++k) s += A[(size_t) (k * NC + i)] * r[(size_t) k];
                for (int k = 0; k < i; ++k) s -= L[(size_t) (i * NC + k)] * y[(size_t) k];
                y[(size_t) i] = s / L[(size_t) (i * NC + i)];
            }
            for (int i = NC - 1; i >= 0; --i)
            {
                double s = y[(size_t) i];
                for (int k = i + 1; k < NC; ++k) s -= L[(size_t) (k * NC + i)] * x[(size_t) k];
                x[(size_t) i] = s / L[(size_t) (i * NC + i)];
            }
        }

        std::array<float, NC> ajustar (const Curva& pedido, Curva& logrado, float& error) const
        {
            std::array<float, NC> g {};
            logrado.fill (0.0f);
            error = 0.0f;
            float mayor = 0.0f;
            for (float v : pedido) mayor = std::max (mayor, std::abs (v));
            if (mayor < 1e-4f) return g;
            std::array<double, M> t {}, r {};
            for (int k = 0; k < M; ++k)
            {
                const int i0 = (int) banda[(size_t) k];
                const double fr = banda[(size_t) k] - i0;
                t[(size_t) k] = pedido[(size_t) i0] * (1.0 - fr) + pedido[(size_t) i0 + 1] * fr;
            }
            r = t;
            std::array<double, NC> gd {}, dx {};
            std::array<double, M> hecho {};
            for (int vuelta = 0; vuelta < 8; ++vuelta)
            {
                resolver (r, dx);
                for (int i = 0; i < NC; ++i) { gd[(size_t) i] = juce::jlimit (-24.0, 24.0, gd[(size_t) i] + dx[(size_t) i]); g[(size_t) i] = vale[(size_t) i] ? (float) gd[(size_t) i] : 0.0f; }
                respuestas (g, c1.data(), c2.data(), M, hecho.data());
                for (int k = 0; k < M; ++k) r[(size_t) k] = t[(size_t) k] - hecho[(size_t) k];
            }
            std::array<double, NB> enBanda {};
            respuestas (g, b1.data(), b2.data(), NB, enBanda.data());
            for (int b = 0; b < NB; ++b)
            {
                if (fc (b) >= 0.499 * sr) continue;
                logrado[(size_t) b] = (float) enBanda[(size_t) b];
                if (fc (b) >= 20.0 && fc (b) <= 18000.0) error = std::max (error, std::abs (logrado[(size_t) b] - pedido[(size_t) b]));
            }
            return g;
        }
    };

    const Ajustador& ajustador (double sr)
    {
        // Nunca se devuelven («*new»): si el programa se cierra con un hilo todavía midiendo, no encuentra la llave ya rota
        // (en Mac eso es un cierre de golpe: «mutex lock failed»).
        static auto& llave = *new std::mutex();
        static auto& hechos = *new std::map<int, std::unique_ptr<Ajustador>>();
        std::lock_guard<std::mutex> l (llave);
        auto& a = hechos[juce::roundToInt (sr)];
        if (a == nullptr) a = std::make_unique<Ajustador> (sr);
        return *a;
    }

    // Lo que hay que mover (dB por banda) para acercar la mezcla al objetivo, como en el boceto: no se sube lo que casi no
    // suena (50 dB debajo de lo más fuerte) ni los costados debajo de 150 Hz; se alisa, se le pone el tope, la cantidad y la cortina.
    // La mezcla se mira por ENERGÍA en tercios de octava, igual que está hecho el objetivo.
    // «freno» (de 0 a 1 por banda) frena solo lo que sube: en el break, lo que el tema sacó a propósito no se inventa.
    Curva corregir (const Curva& mix, const Curva& obj, float off, const ConfigShape& cfg, bool lado, float cantidad, const Curva& freno)
    {
        const Curva suave = alisarPot (mix, 1.0 / 3.0);
        float tope = -1e9f;
        for (float v : suave) tope = std::max (tope, v);
        tope -= 50.0f;
        Curva dif {};
        for (int i = 0; i < NB; ++i)
        {
            float d = obj[(size_t) i] - (suave[(size_t) i] + off);
            if (suave[(size_t) i] < tope && d > 0.0f) d = 0.0f;
            // los costados no suben debajo de 150 Hz; de 150 a 212 Hz suben de a poco (un escalón ahí no se puede ecualizar bien)
            if (lado && d > 0.0f) d *= (float) juce::jlimit (0.0, 1.0, std::log2 (fc (i) / 150.0) * 2.0);
            if (d > 0.0f) d *= freno[(size_t) i];
            dif[(size_t) i] = d;
        }
        const Curva al = alisar (dif, juce::jlimit (1.0 / 6.0, 1.0, (double) cfg.alisado));
        Curva out {};
        for (int i = 0; i < NB; ++i)
            out[(size_t) i] = cantidad * juce::jlimit (-cfg.maximo, cfg.maximo, al[(size_t) i]) * pesoCortina (fc (i), cfg.cortina);
        return out;
    }

    Curva total (const Curva& m, const Curva& s)
    {
        Curva t {};
        for (int b = 0; b < NB; ++b) t[(size_t) b] = sumaDb (m[(size_t) b], s[(size_t) b]);
        return t;
    }
    // cuánto cambia la energía entre dos frecuencias al pasar de una curva a otra (dB)
    float cambioEnergia (const Curva& antes, const Curva& despues, double de, double a)
    {
        double sa = 0.0, sd = 0.0;
        for (int b = 0; b < NB; ++b)
            if (fc (b) >= de && fc (b) < a) { sa += std::pow (10.0, antes[(size_t) b] / 10.0); sd += std::pow (10.0, despues[(size_t) b] / 10.0); }
        return sa > 0.0 ? (float) (10.0 * std::log10 (sd / sa)) : 0.0f;
    }
    Curva mas (const Curva& a, const Curva& b)
    {
        Curva o {};
        for (int i = 0; i < NB; ++i) o[(size_t) i] = a[(size_t) i] + b[(size_t) i];
        return o;
    }

    // ── BOOST por zona ──
    constexpr float AMP_MAX = 20.0f, PEDIDO_MAX = 20.0f;   // dB: lo más que empuja una zona y lo más que se le pide a una banda
    // Afinada, la campana es angosta: la nota sube hasta 9 dB (o baja hasta 6) y, si con eso la zona no llega a lo pedido, lo
    // que falta se reparte parejo en el resto de la zona. Así nunca queda un pico de 15 dB ni una nota vaciada.
    constexpr float AFINADO_SUBE = 9.0f, AFINADO_BAJA = 6.0f;

    // Afinada: una campana angosta (poco más de un cuarto de octava a media altura) en cada frecuencia de la nota.
    float ventanaNotas (const std::vector<double>& notas, int b)
    {
        double v = 0.0;
        for (double f : notas)
        {
            const double d = ((double) b - indice (f)) / 1.4;
            v = std::max (v, std::exp (-0.5 * d * d));
        }
        return (float) v;
    }

    struct BoostZonas
    {
        std::array<Curva, NZ> forma {};     // por zona: cuánto le toca a cada banda (de 0 a 1)
        std::array<Curva, NZ> dev {};       // por zona: cuánto le falta a cada banda contra la referencia, sin el promedio de la zona (dB)
        std::array<bool, NZ> tocada {}, fina {};
        std::array<bool, NZ> afinada {};
        std::array<Curva, NZ> resto {};     // afinada: el resto de la zona (pareja, menos donde está la nota), para lo que no entra en la nota

        // El pedido (dB por banda) con cada zona empujada «amp» dB. Con el boost inteligente, adentro de la zona sube más donde
        // más falta (y baja más donde más sobra), pero nunca más de tres cuartos del empuje: un boost no llega a bajar nada.
        Curva armar (const std::array<float, NZ>& amp) const
        {
            Curva o {};
            for (int z = 0; z < NZ; ++z)
            {
                const auto i = (size_t) z;
                const float a = amp[i];
                if (! tocada[i] || a == 0.0f) continue;
                if (afinada[i])
                {
                    const float enNota = juce::jlimit (-AFINADO_BAJA, AFINADO_SUBE, a), sobra = a - enNota;
                    for (int b = 0; b < NB; ++b) o[(size_t) b] += forma[i][(size_t) b] * enNota + resto[i][(size_t) b] * sobra;
                    continue;
                }
                const float lim = 0.75f * std::abs (a);
                for (int b = 0; b < NB; ++b)
                {
                    const float w = forma[i][(size_t) b];
                    if (w <= 0.0f) continue;
                    o[(size_t) b] += w * (fina[i] ? a + juce::jlimit (-lim, lim, dev[i][(size_t) b]) : a);
                }
            }
            return o;
        }

        // Busca cuánto empujar cada zona tocada para que su energía quede en «meta» (dB) sobre el espectro «base».
        void resolver (const Curva& base, const Zonas& meta, std::array<float, NZ>& amp) const
        {
            for (int vuelta = 0; vuelta < 16; ++vuelta)
            {
                const Zonas e = energiaZonas (mas (base, armar (amp)));
                bool listo = true;
                auto nueva = amp;
                for (int z = 0; z < NZ; ++z)
                {
                    const auto i = (size_t) z;
                    if (! tocada[i]) continue;
                    const float err = meta[i] - e[i];
                    if (std::abs (err) < 0.002f) continue;
                    listo = false;
                    // cuánto sube la zona por cada dB de empuje (afinada sube menos: el boost va solo a la nota)
                    auto prueba = amp;
                    prueba[i] += 0.25f;
                    const float pend = juce::jlimit (0.08f, 1.5f, (energiaZonas (mas (base, armar (prueba)))[i] - e[i]) / 0.25f);
                    nueva[i] = juce::jlimit (-AMP_MAX, AMP_MAX, amp[i] + err / pend);
                }
                amp = nueva;
                if (listo) break;
            }
        }
    };
}

float pesoCortina (double f, const float* c)
{
    double w = 1.0;
    if (f < c[0]) w = juce::jlimit (0.0, 1.0, 1.0 - std::log2 (c[0] / f) * 3.0);
    else if (f > c[1]) w = juce::jlimit (0.0, 1.0, 1.0 - std::log2 (f / c[1]) * 3.0);
    w = 0.5 - 0.5 * std::cos (PI * w);   // la cortina cae en un tercio de octava, sin escalón
    if (f < 25.0) w *= std::max (0.0, (f - 18.0) / 7.0);
    if (f > 17000.0) w *= std::max (0.0, (20000.0 - f) / 3000.0);
    return (float) w;
}

BandaArm bandaArm (int g)
{
    const auto& z = zonas()[(size_t) g + 1];
    return { z.de / 3.0, z.de * 0.8, z.de, z.a, z.de < 200.0, g + 1 };
}

double respuestaCampanas (const std::array<float, NC>& g, double sr, double f)
{
    return ajustador (sr).respuesta (g, 2.0 * PI * std::min (f, 0.499 * sr) / sr);
}

// ───────────── las notas ─────────────
double hzDeNota (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }

std::vector<double> notasEnZona (int nota, int zona)
{
    std::vector<double> v;
    if (nota < 0 || nota > 11 || zona < 0 || zona >= NZ) return v;
    const auto& zz = zonas()[(size_t) zona];
    for (int midi = nota; midi < 128; midi += 12)   // el midi 0 es un DO
    {
        const double f = hzDeNota (midi);
        if (f >= zz.de && f < zz.a) v.push_back (f);
    }
    return v;
}

std::vector<double> afinacionDeZona (const ConfigShape& c, int zona)
{
    if (zona == 1) return notasEnZona (c.notaBombo, 1);
    if (zona == 2) return notasEnZona (c.notaBajo, 2);
    if (zona != 0) return {};
    // el SUB sigue al bombo, al bajo o a los dos; si el elegido no tiene nota puesta, al que la tenga
    const bool hayBombo = c.notaBombo >= 0, hayBajo = c.notaBajo >= 0;
    const bool conBombo = hayBombo && (c.subDe != 1 || ! hayBajo), conBajo = hayBajo && (c.subDe != 0 || ! hayBombo);
    std::vector<double> v;
    if (conBombo) v = notasEnZona (c.notaBombo, 0);
    if (conBajo)
        for (double f : notasEnZona (c.notaBajo, 0))
            if (std::find (v.begin(), v.end(), f) == v.end()) v.push_back (f);
    return v;
}

int notaQueSuena (const Aprendido& a, int zona, double* hz)
{
    if (! a.hay || zona < 0 || zona >= NZ) return -1;
    int mejor = -1;
    float pico = -1e9f;
    std::vector<float> todas;
    for (int b = 0; b < NB; ++b)
    {
        if (zonaDeBanda()[(size_t) b] != zona) continue;
        const float v = sumaDb (a.m[(size_t) b], a.s[(size_t) b]);
        todas.push_back (v);
        if (v > pico) { pico = v; mejor = b; }
    }
    if (mejor < 0 || pico < mediana (todas) + 3.0f) return -1;   // nada sobresale
    const int midi = mejor + 11;   // las bandas van de a semitono y caen justo sobre las notas: la banda 22 es el LA de 55 Hz
    if (hz != nullptr) *hz = hzDeNota (midi);
    return midi % 12;
}

int quienLlevaElSub (const Aprendido& a, const Objetivo& obj, int notaBombo, int notaBajo, float* dif)
{
    if (dif != nullptr) *dif = 0.0f;
    if (! a.hay || notaBombo < 0 || notaBajo < 0 || notaBombo == notaBajo) return -1;
    const auto fb = notasEnZona (notaBombo, 0), fj = notasEnZona (notaBajo, 0);
    if (fb.empty() || fj.empty()) return -1;
    // Abajo de 60 Hz la medida ve de a 3 Hz y cada pico se desparrama unos 9 Hz: más pegadas que eso, no se separan.
    if (std::abs (fb[0] - fj[0]) < 9.0) return -1;
    auto nivel = [&a, &obj] (double f)   // cuánto sobresale contra el objetivo en esa frecuencia
    {
        const auto k = (size_t) juce::jlimit (0, NB - 1, (int) std::lround (indice (f)));
        return sumaDb (a.m[k], a.s[k]) - obj.t[k];
    };
    const float d = nivel (fb[0]) - nivel (fj[0]);
    if (dif != nullptr) *dif = d;
    if (std::abs (d) < 2.0f) return -1;
    return d > 0.0f ? 0 : 1;
}

float recetaSeteo (int seteo, int zona, float falta, bool aprendida)
{
    if (seteo < 1 || seteo > SETEOS || zona < 0 || zona > 2) return 0.0f;
    if (seteo == 3) return aprendida ? juce::jlimit (-BOOST_MAX, BOOST_MAX, falta) : 1.5f;   // como REF
    // El que va adelante llega a 1,5 dB arriba de la referencia (el SUB, que va con él, a 1 dB); si ya estaba más arriba,
    // queda como está: nunca baja. El otro queda 1 dB abajo de la referencia; si ya estaba más abajo, no se toca: nunca sube
    // ni se cava donde ya falta.
    const int lider = seteo == 1 ? 1 : 2;
    float v;
    if (zona == 0) v = aprendida ? std::max (falta + 1.0f, 0.0f) : 2.0f;
    else if (zona == lider) v = aprendida ? std::max (falta + 1.5f, 0.0f) : 2.5f;
    else v = aprendida ? std::min (falta - 1.0f, 0.0f) : -1.0f;
    return juce::jlimit (-SETEO_MAX, SETEO_MAX, v);
}

void ponerSeteo (ConfigShape& c, int seteo)
{
    c.seteo = juce::jlimit (0, SETEOS, seteo);
    if (c.seteo == 0) return;
    c.subDe = c.seteo == 1 ? 0 : (c.seteo == 2 ? 1 : 2);
    for (size_t i = 0; i < 3; ++i) { c.zonaDb[i] = 0.0f; c.zonaRef[i] = false; }
}

// ───────────── el plan ─────────────
void calcularPlan (const std::array<ParteAprendida, PARTES>& aprendido, const Objetivo& obj, const ConfigShape& cfg, double sr,
                   PlanShape& plan, std::array<ResultadoParte, PARTES>& res)
{
    plan = PlanShape();
    for (auto& r : res) r = ResultadoParte();
    plan.partes = cfg.partes;
    static const int tipoDeZona[NG] { 2, 2, 0, 0, 2, 1 };
    for (int g = 0; g < NG; ++g) plan.armTipo[(size_t) g] = cfg.armTipo == 0 ? tipoDeZona[g] : juce::jlimit (0, 2, cfg.armTipo - 1);
    const auto& aj = ajustador (sr);
    const auto kp = kPre (sr), kr = kRlb (sr);
    // «aprendida» es falso cuando no se aprendió nada y solo hay boost a mano: ahí «ap» trae el espectro del objetivo como
    // suposición (para que el boost afinado y el AUTO GAIN tengan con qué hacer la cuenta) y la perilla no corrige nada.
    auto hacer = [&] (int p, const ParteAprendida& ap, bool aprendida)
    {
        auto& pp = plan.parte[p];
        auto& r = res[(size_t) p];
        const Curva t = total (ap.a.m, ap.a.s);
        const Curva tSuave = alisarPot (t, 1.0 / 3.0);
        // En el break, lo que el tema sacó a propósito (el bombo, el bajo) no se inventa: donde el break tiene mucho menos que
        // el drop —comparado con lo que sí quedó sonando— SHAPE no sube nada (bajar, sí). Con 2 dB de menos sube todo; con
        // 6 dB o más, nada. Y para alinear el break con el objetivo se mira solo lo que quedó.
        Curva freno;
        freno.fill (1.0f);
        float off = desplazamiento (obj.paraAlinear(), tSuave);
        if (aprendida && p == 2 && aprendido[1].a.hay)
        {
            const Curva dSuave = alisarPot (total (aprendido[1].a.m, aprendido[1].a.s), 1.0 / 3.0);
            std::vector<float> rel;
            for (int b = 0; b < NB; ++b)
                if (fc (b) >= 30.0 && fc (b) <= 16000.0) rel.push_back (tSuave[(size_t) b] - dSuave[(size_t) b]);
            std::sort (rel.begin(), rel.end());
            const float ref = rel[(size_t) (0.75 * (double) (rel.size() - 1))];
            std::vector<float> quedo;
            for (int b = 0; b < NB; ++b)
            {
                const float cayo = ref - (tSuave[(size_t) b] - dSuave[(size_t) b]);
                freno[(size_t) b] = juce::jlimit (0.0f, 1.0f, 1.0f - (cayo - 2.0f) / 4.0f);
                if (fc (b) >= 30.0 && fc (b) <= 16000.0 && freno[(size_t) b] >= 0.5f && tSuave[(size_t) b] > -110.0f)
                    quedo.push_back (obj.paraAlinear()[(size_t) b] - tSuave[(size_t) b]);
            }
            if (quedo.size() >= 12) off = mediana (quedo);
        }
        if (aprendida)
        {
            r.pedM = cfg.ms ? corregir (ap.a.m, obj.m, off, cfg, false, cfg.cantidad, freno) : corregir (t, obj.t, off, cfg, false, cfg.cantidad, freno);
            r.pedS = cfg.ms ? corregir (ap.a.s, obj.s, off, cfg, true, cfg.cantidad, freno) : r.pedM;
        }
        float e1 = 0.0f, e2 = 0.0f;
        auto ajustarTodo = [&]
        {
            pp.gM = aj.ajustar (r.pedM, r.respM, e1);
            if (cfg.ms) pp.gS = aj.ajustar (r.pedS, r.respS, e2);
            else { pp.gS = pp.gM; r.respS = r.respM; }
        };
        ajustarTodo();
        const Zonas zPre = energiaZonas (t);
        // lo que queda con la perilla sola: de ahí para arriba (o para abajo) se cuenta el boost de cada zona
        const Curva tK = total (mas (ap.a.m, r.respM), mas (ap.a.s, r.respS));
        const Zonas zK = energiaZonas (tK);

        // ── BOOST por zona ──
        // Cada zona tocada (a mano, o con REF) tiene que quedar con una energía dada. Se busca cuánto empujar cada una sobre el
        // espectro, se le pide al ecualizador, se mira lo que hizo DE VERDAD y se corrige: tres pasadas. Con REF la meta es que
        // la columna quede en la referencia (más lo puesto a mano), con la misma alineación que usa la ventana para dibujarla.
        // Con un seteo de graves, SUB, BOMBO y BAJO siguen su receta (y lo arrastrado se suma encima).
        BoostZonas bo;
        std::array<bool, NZ> conRef {}, conSeteo {};
        bool algunBoost = false;
        for (int z = 0; z < NZ; ++z)
        {
            const auto i = (size_t) z;
            conSeteo[i] = cfg.seteo >= 1 && cfg.seteo <= SETEOS && z < 3;
            conRef[i] = aprendida && cfg.zonaRef[i] && ! conSeteo[i];
            bo.tocada[i] = conRef[i] || conSeteo[i] || std::abs (cfg.zonaDb[i]) > 0.005f;
            algunBoost = algunBoost || bo.tocada[i];
        }
        if (algunBoost)
        {
            // Boost inteligente: adentro de la zona, cuánto le falta a cada banda contra la referencia (ya con la perilla puesta).
            const bool fina = aprendida && cfg.zonaFina;
            Curva falta {};
            if (fina)
            {
                const Curva kSuave = alisarPot (tK, 1.0 / 3.0);
                for (int b = 0; b < NB; ++b) falta[(size_t) b] = obj.t[(size_t) b] - kSuave[(size_t) b];
                falta = alisar (falta, juce::jlimit (1.0 / 6.0, 1.0, (double) cfg.alisado));
            }
            std::array<float, NZ> frenoZona;
            frenoZona.fill (1.0f);
            for (int z = 0; z < NZ; ++z)
            {
                const auto i = (size_t) z;
                if (! bo.tocada[i]) continue;
                // afinada: el boost va a la nota (campanas angostas); si no, a toda la zona
                const auto notas = afinacionDeZona (cfg, z);
                double sw = 0.0, sd = 0.0, sf = 0.0;
                for (int b = 0; b < NB; ++b)
                {
                    const float w = notas.empty() ? ventanaZona (z, b) : ventanaNotas (notas, b);
                    bo.forma[i][(size_t) b] = w;
                    sw += w; sd += w * falta[(size_t) b]; sf += w * freno[(size_t) b];
                }
                bo.fina[i] = fina && notas.empty();
                bo.afinada[i] = ! notas.empty();
                if (bo.afinada[i])
                    for (int b = 0; b < NB; ++b) bo.resto[i][(size_t) b] = ventanaZona (z, b) * (1.0f - bo.forma[i][(size_t) b]);
                const float media = sw > 0.0 ? (float) (sd / sw) : 0.0f;
                for (int b = 0; b < NB; ++b) bo.dev[i][(size_t) b] = falta[(size_t) b] - media;
                if (sw > 0.0) frenoZona[i] = (float) (sf / sw);
            }
            const Curva pedM0 = r.pedM, pedS0 = r.pedS;
            float offEst = desplazamiento (obj.paraAlinear(), alisarPot (tK, 1.0 / 3.0));
            Zonas corr {};
            std::array<float, NZ> amp {};
            for (int pasada = 0; pasada < 3; ++pasada)
            {
                Zonas quiere {}, meta {};
                for (int z = 0; z < NZ; ++z)
                {
                    const auto i = (size_t) z;
                    if (! bo.tocada[i]) continue;
                    float q = juce::jlimit (-BOOST_MAX, BOOST_MAX, cfg.zonaDb[i]);
                    if (conSeteo[i])
                    {
                        // la receta, con lo que le falta a la zona ahora; en el break, lo que sube se frena igual que el REF
                        const float leFalta = aprendida ? obj.z[i] - offEst - zK[i] : 0.0f;
                        float v = recetaSeteo (cfg.seteo, z, leFalta, aprendida);
                        if (v > 0.0f) v *= frenoZona[i];
                        r.automatico[i] = v;
                        q += v;
                    }
                    else if (conRef[i])
                    {
                        // en el break, lo que el tema sacó a propósito tampoco lo inventa el REF
                        r.automatico[i] = juce::jlimit (-BOOST_MAX, BOOST_MAX, frenoZona[i] * (obj.z[i] - offEst - zK[i]));
                        q += r.automatico[i];
                    }
                    quiere[i] = q;
                    meta[i] = zK[i] + q - corr[i];
                }
                bo.resolver (tK, meta, amp);
                r.pedBoost = bo.armar (amp);
                for (int b = 0; b < NB; ++b)
                {
                    const auto i = (size_t) b;
                    r.pedM[i] = juce::jlimit (-PEDIDO_MAX, PEDIDO_MAX, pedM0[i] + r.pedBoost[i]);
                    r.pedS[i] = juce::jlimit (-PEDIDO_MAX, PEDIDO_MAX, pedS0[i] + r.pedBoost[i]);
                }
                ajustarTodo();
                const Curva tR = total (mas (ap.a.m, r.respM), mas (ap.a.s, r.respS));
                const Zonas zR = energiaZonas (tR);
                for (int z = 0; z < NZ; ++z)
                    if (bo.tocada[(size_t) z]) corr[(size_t) z] += zR[(size_t) z] - (zK[(size_t) z] + quiere[(size_t) z]);
                offEst = desplazamiento (obj.paraAlinear(), alisarPot (tR, 1.0 / 3.0));
            }
        }
        r.errorAjuste = std::max (e1, e2);
        r.hay = aprendida;
        r.activo = pp.hay = true;
        // lo que queda después del ecualizador, zona por zona (por energía)
        const Curva mPost = mas (ap.a.m, r.respM), sPost = mas (ap.a.s, r.respS), tPost = total (mPost, sPost);
        const Zonas zPost = energiaZonas (tPost);
        for (int i = 0; i < NZ; ++i)
        {
            r.shape[(size_t) i] = zPost[(size_t) i] - zPre[(size_t) i];
            r.boost[(size_t) i] = zPost[(size_t) i] - zK[(size_t) i];
        }

        // Armónicos: solo donde el ecualizador NO alcanza ni con la perilla al máximo (porque pasa el tope o porque casi no
        // hay nada que subir). Lo que falta lo agregan, con tope por zona y su DRY/WET.
        if (aprendida && cfg.armonicos)
        {
            const Curva fullM = cfg.ms ? corregir (ap.a.m, obj.m, off, cfg, false, 1.0f, freno) : corregir (t, obj.t, off, cfg, false, 1.0f, freno);
            const Curva fullS = cfg.ms ? corregir (ap.a.s, obj.s, off, cfg, true, 1.0f, freno) : fullM;
            const Zonas zFull = energiaZonas (total (mas (ap.a.m, fullM), mas (ap.a.s, fullS)));
            static const float tope[NG] { 3.0f, 3.0f, 2.0f, 3.0f, 3.0f, 3.0f };
            for (int g = 0; g < NG; ++g)
            {
                const auto ba = bandaArm (g);
                const auto z = (size_t) ba.zona;
                const auto& cal = ap.arm[(size_t) g];
                const int tipo = plan.armTipo[(size_t) g];
                if (! cfg.armZona[z] || ! cal.hay || cal.eGen[tipo] <= 0.0f || cal.rms <= 0.0f || cal.eDest <= 0.0f) continue;
                // Entran solo en las zonas que, aun con SHAPE al máximo, quedan debajo de la franja (y nunca en lo que el
                // break sacó a propósito). Lo que ya sube el boost de la zona también cuenta como alcanzado; y si la zona
                // se bajó a mano, no entran: sería pelear contra lo que se pidió.
                if (cfg.zonaDb[z] < -0.005f || r.boost[z] < -0.05f) continue;
                const float falta = obj.z[z] - (zPre[z] + off), alcanza = zFull[z] - zPre[z] + std::max (0.0f, r.boost[z]), resto = falta - alcanza;
                if (resto < std::max (0.5f, obj.zsd[z])) continue;
                float frenoZona = 0.0f;
                int bandasZona = 0;
                for (int b = 0; b < NB; ++b) if (zonaDeBanda()[(size_t) b] == ba.zona) { frenoZona += freno[(size_t) b]; ++bandasZona; }
                if (bandasZona > 0 && frenoZona / (float) bandasZona < 0.5f) continue;
                const float sube = std::min (tope[g], resto) * cfg.cantidad * juce::jlimit (0.0f, 1.0f, cfg.armMezcla[z])
                                 * pesoCortina (std::sqrt (ba.destinoDe * ba.destinoA), cfg.cortina);
                if (sube < 0.05f) continue;
                const float eqFuente = ba.mono ? cambioEnergia (ap.a.m, mPost, ba.fuenteDe, ba.fuenteA) : cambioEnergia (t, tPost, ba.fuenteDe, ba.fuenteA);
                // Lo nuevo no es ruido suelto: sale de la misma música, así que se parece a lo que ya hay en la zona. La cuenta
                // lo tiene en cuenta (si no, sube de más o de menos): energía final = a²·D + 2·g·a·X + g²·G, y se despeja g
                // para que la zona suba justo «sube» dB. Si lo nuevo va al revés de lo que hay (X < 0), se suma dado vuelta.
                const double a = std::pow (10.0, r.shape[z] / 20.0), R = std::pow (10.0, sube / 10.0);
                const double G = cal.eGen[tipo], D = cal.eDest, X = std::abs ((double) cal.cruz[tipo]);
                const double gan = a * (std::sqrt (X * X + G * D * (R - 1.0)) - X) / G;
                pp.armGan[(size_t) g] = (float) (cal.cruz[tipo] < 0.0f ? -gan : gan);
                pp.armC[(size_t) g] = cal.c[tipo];
                pp.armNorm[(size_t) g] = (float) (1.0 / (3.0 * cal.rms * std::pow (10.0, eqFuente / 20.0)));
                r.armSube[z] = sube;
            }
        }

        // AUTO GAIN: cuánto cambiaría el volumen (ponderación K, como los LUFS) con el tramo aprendido, y se compensa. Queda quieto.
        if (cfg.autoGain)
        {
            double antes = 0.0, despues = 0.0;
            for (int b = 0; b < NB; ++b)
            {
                if (fc (b) >= 0.499 * sr) continue;
                const double wb = 2.0 * PI * fc (b) / sr, k2 = mag2 (kp, wb) * mag2 (kr, wb);
                const double pm = std::pow (10.0, ap.a.m[(size_t) b] / 10.0), ps = std::pow (10.0, ap.a.s[(size_t) b] / 10.0);
                const int z = zonaDeBanda()[(size_t) b];
                const double arm = z >= 0 ? std::pow (10.0, r.armSube[(size_t) z] / 10.0) : 1.0;
                antes += k2 * (pm + ps);
                despues += k2 * arm * (pm * std::pow (10.0, r.respM[(size_t) b] / 10.0) + ps * std::pow (10.0, r.respS[(size_t) b] / 10.0));
            }
            if (antes > 0.0 && despues > 0.0) r.autoGain = (float) (-10.0 * std::log10 (despues / antes));
        }
        pp.autoGain = r.autoGain;
        pp.hayPerfil = ap.hayPerfil;
        pp.perfil = ap.perfil;
    };
    for (int p = 0; p < PARTES; ++p)
    {
        const auto& ap = aprendido[(size_t) p];
        if ((cfg.partes ? p == 0 : p != 0) || ! ap.a.hay) continue;
        // Con drop y break, el break solo no se aplica: hace falta el drop para saber qué sacó el tema a propósito (y una
        // corrección de break puesta sobre un drop le subiría los graves que el break no tiene).
        if (cfg.partes && p == 2 && ! aprendido[1].a.hay) continue;
        hacer (p, ap, true);
    }
    // Sin haber aprendido, el boost a mano anda igual (el REF y el boost inteligente no: necesitan saber cómo es la mezcla).
    const int base = cfg.partes ? 1 : 0;
    const bool nada = cfg.partes ? ! plan.parte[1].hay && ! plan.parte[2].hay : ! plan.parte[0].hay;
    bool aMano = false;
    for (float v : cfg.zonaDb) aMano = aMano || std::abs (v) > 0.005f;
    aMano = aMano || (cfg.seteo >= 1 && cfg.seteo <= SETEOS);
    if (nada && aMano)
    {
        ParteAprendida supuesta;
        supuesta.a.hay = true;
        supuesta.a.m = obj.m;
        supuesta.a.s = obj.s;
        hacer (base, supuesta, false);
    }
}

// ───────────── guardar en el proyecto ─────────────
namespace
{
    // Con 9 cifras un número de 32 bits vuelve EXACTO: lo que se guarda en el proyecto es lo mismo que había en memoria, así
    // que el proyecto, al abrirlo de nuevo, suena idéntico (ni una centésima de dB distinto).
    template <typename V> juce::String unir (const V& v)
    {
        juce::StringArray a;
        for (auto x : v) a.add (juce::String::formatted ("%.9g", (double) x));
        return a.joinIntoString (" ");
    }
    template <typename V> bool separar (const juce::String& s, V& v)
    {
        const auto a = juce::StringArray::fromTokens (s, " ", "");
        if (a.size() != (int) v.size()) return false;
        for (size_t i = 0; i < v.size(); ++i)
        {
            const double x = a[(int) i].getDoubleValue();
            if (! std::isfinite (x)) return false;
            v[i] = (typename V::value_type) x;
        }
        return true;
    }
}

juce::ValueTree aArbol (const ConfigShape& c)
{
    juce::ValueTree v ("Ranura");
    v.setProperty ("cantidad", c.cantidad, nullptr);
    v.setProperty ("cortinaDe", c.cortina[0], nullptr);
    v.setProperty ("cortinaA", c.cortina[1], nullptr);
    v.setProperty ("alisado", c.alisado, nullptr);
    v.setProperty ("maximo", c.maximo, nullptr);
    v.setProperty ("ms", c.ms, nullptr);
    v.setProperty ("partes", c.partes, nullptr);
    v.setProperty ("autoGain", c.autoGain, nullptr);
    v.setProperty ("armonicos", c.armonicos, nullptr);
    v.setProperty ("armTipo", c.armTipo, nullptr);
    juce::String zonasOn;
    for (bool b : c.armZona) zonasOn << (b ? "1" : "0");
    v.setProperty ("armZona", zonasOn, nullptr);
    v.setProperty ("armMezcla", unir (c.armMezcla), nullptr);
    v.setProperty ("zonaDb", unir (c.zonaDb), nullptr);
    juce::String refOn;
    for (bool b : c.zonaRef) refOn << (b ? "1" : "0");
    v.setProperty ("zonaRef", refOn, nullptr);
    v.setProperty ("zonaFina", c.zonaFina, nullptr);
    v.setProperty ("notaBombo", c.notaBombo, nullptr);
    v.setProperty ("notaBajo", c.notaBajo, nullptr);
    v.setProperty ("subDe", c.subDe, nullptr);
    v.setProperty ("seteo", c.seteo, nullptr);
    return v;
}

void deArbol (const juce::ValueTree& v, ConfigShape& c)
{
    if (! v.isValid()) return;
    const ConfigShape f;
    c.cantidad = juce::jlimit (0.0f, 1.0f, (float) v.getProperty ("cantidad", f.cantidad));
    c.cortina[0] = juce::jlimit (15.0f, 20500.0f, (float) v.getProperty ("cortinaDe", f.cortina[0]));
    c.cortina[1] = juce::jlimit (c.cortina[0], 20500.0f, (float) v.getProperty ("cortinaA", f.cortina[1]));
    c.alisado = juce::jlimit (1.0f / 6.0f, 1.0f, (float) v.getProperty ("alisado", f.alisado));
    c.maximo = juce::jlimit (1.0f, 12.0f, (float) v.getProperty ("maximo", f.maximo));
    c.ms = (bool) v.getProperty ("ms", f.ms);
    c.partes = (bool) v.getProperty ("partes", f.partes);
    c.autoGain = (bool) v.getProperty ("autoGain", f.autoGain);
    c.armonicos = (bool) v.getProperty ("armonicos", f.armonicos);
    c.armTipo = juce::jlimit (0, 3, (int) v.getProperty ("armTipo", f.armTipo));
    const auto zonasOn = v.getProperty ("armZona").toString();
    if (zonasOn.length() == NZ) for (int i = 0; i < NZ; ++i) c.armZona[(size_t) i] = zonasOn[i] == '1';
    auto mezcla = c.armMezcla;
    if (separar (v.getProperty ("armMezcla").toString(), mezcla)) for (int i = 0; i < NZ; ++i) c.armMezcla[(size_t) i] = juce::jlimit (0.0f, 1.0f, mezcla[(size_t) i]);
    // el boost por zona (un proyecto de antes no lo trae: queda todo en cero)
    auto boost = c.zonaDb;
    c.zonaDb = f.zonaDb;
    if (separar (v.getProperty ("zonaDb").toString(), boost)) for (int i = 0; i < NZ; ++i) c.zonaDb[(size_t) i] = juce::jlimit (-BOOST_MAX, BOOST_MAX, boost[(size_t) i]);
    const auto refOn = v.getProperty ("zonaRef").toString();
    for (int i = 0; i < NZ; ++i) c.zonaRef[(size_t) i] = refOn.length() == NZ && refOn[i] == '1';
    c.zonaFina = (bool) v.getProperty ("zonaFina", f.zonaFina);
    c.notaBombo = juce::jlimit (-1, 11, (int) v.getProperty ("notaBombo", f.notaBombo));
    c.notaBajo = juce::jlimit (-1, 11, (int) v.getProperty ("notaBajo", f.notaBajo));
    c.subDe = juce::jlimit (0, 2, (int) v.getProperty ("subDe", f.subDe));
    c.seteo = juce::jlimit (0, SETEOS, (int) v.getProperty ("seteo", f.seteo));
}

juce::ValueTree aArbol (const ParteAprendida& p)
{
    juce::ValueTree v ("Parte");
    v.setProperty ("hay", p.a.hay, nullptr);
    if (! p.a.hay) return v;
    v.setProperty ("m", unir (p.a.m), nullptr);
    v.setProperty ("s", unir (p.a.s), nullptr);
    v.setProperty ("t0", p.a.t0, nullptr);
    v.setProperty ("t1", p.a.t1, nullptr);
    v.setProperty ("segundos", p.a.segundos, nullptr);
    if (p.hayPerfil) v.setProperty ("perfil", unir (p.perfil), nullptr);
    for (int g = 0; g < NG; ++g)
    {
        const auto& c = p.arm[(size_t) g];
        if (! c.hay) continue;
        const std::array<float, 11> n { c.rms, c.eDest, c.c[0], c.c[1], c.c[2], c.eGen[0], c.eGen[1], c.eGen[2], c.cruz[0], c.cruz[1], c.cruz[2] };
        v.setProperty ("arm" + juce::String (g), unir (n), nullptr);
    }
    return v;
}

void deArbol (const juce::ValueTree& v, ParteAprendida& p)
{
    p = ParteAprendida();
    if (! v.isValid() || ! (bool) v.getProperty ("hay", false)) return;
    if (! separar (v.getProperty ("m").toString(), p.a.m) || ! separar (v.getProperty ("s").toString(), p.a.s)) return;
    p.a.hay = true;
    p.a.t0 = (double) v.getProperty ("t0", -1.0);
    p.a.t1 = (double) v.getProperty ("t1", -1.0);
    p.a.segundos = (float) v.getProperty ("segundos", 0.0f);
    p.hayPerfil = separar (v.getProperty ("perfil").toString(), p.perfil);
    for (int g = 0; g < NG; ++g)
    {
        std::array<float, 11> n {};
        if (! separar (v.getProperty ("arm" + juce::String (g)).toString(), n)) continue;
        auto& c = p.arm[(size_t) g];
        c.hay = true; c.rms = n[0]; c.eDest = n[1];
        for (int k = 0; k < 3; ++k) { c.c[k] = n[(size_t) (2 + k)]; c.eGen[k] = n[(size_t) (5 + k)]; c.cruz[k] = n[(size_t) (8 + k)]; }
    }
}
} // namespace grav
