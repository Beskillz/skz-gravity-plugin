#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

// Las bandas en que SKZ GRAVITY mira el sonido (las mismas del boceto): 125 de 1/12 de octava, de 15 Hz a 20,5 kHz,
// y las siete zonas con nombre que se ven en columnas.
namespace grav
{
constexpr int NB = 125;
constexpr double F0 = 15.0;
using Curva = std::array<float, NB>;

struct Plan
{
    std::array<double, NB> fc {}, lo {}, hi {};
    Plan()
    {
        for (int i = 0; i < NB; ++i)
        {
            lo[(size_t) i] = F0 * std::pow (2.0, i / 12.0);
            hi[(size_t) i] = F0 * std::pow (2.0, (i + 1) / 12.0);
            fc[(size_t) i] = F0 * std::pow (2.0, (i + 0.5) / 12.0);
        }
    }
};
inline const Plan& plan() { static const Plan p; return p; }
inline double fc (int b) { return plan().fc[(size_t) b]; }
inline double indice (double f) { return std::log2 (f / F0) * 12.0 - 0.5; }   // banda fraccional de una frecuencia

struct Zona { const char* es; const char* en; double de, a; };
constexpr int NZ = 7;
inline const std::array<Zona, NZ>& zonas()
{
    static const std::array<Zona, NZ> z { {
        { "SUB", "SUB", 30, 60 }, { "BOMBO", "KICK", 60, 110 }, { "BAJO", "BASS", 110, 250 },
        { "CUERPO", "BODY", 250, 600 }, { "VOZ", "VOICE", 600, 2500 },
        { "PRESENCIA", "PRESENCE", 2500, 6000 }, { "PLATOS", "CYMBALS", 6000, 16000 } } };
    return z;
}

inline float mediana (std::vector<float> v)
{
    if (v.empty()) return 0.0f;
    std::sort (v.begin(), v.end());
    const size_t n = v.size();
    return n % 2 ? v[n / 2] : 0.5f * (v[n / 2 - 1] + v[n / 2]);
}

// Cuánto subir la mezcla para que «en el medio» coincida con el objetivo (la mediana de la diferencia entre 30 Hz y 16 kHz).
inline float desplazamiento (const Curva& objetivo, const Curva& mezcla)
{
    std::vector<float> d;
    d.reserve (NB);
    for (int i = 0; i < NB; ++i)
        if (fc (i) >= 30.0 && fc (i) <= 16000.0 && mezcla[(size_t) i] > -110.0f) d.push_back (objetivo[(size_t) i] - mezcla[(size_t) i]);
    return mediana (d);
}

// Alisa una curva con una campana de «oct» octavas de ancho (a media altura).
inline Curva alisar (const Curva& v, double oct)
{
    const double sg = std::max (0.05, oct / 2.355) * 12.0;
    const int r = (int) std::ceil (sg * 3.0);
    Curva out {};
    for (int i = 0; i < NB; ++i)
    {
        double s = 0.0, w = 0.0;
        for (int k = std::max (0, i - r); k <= std::min (NB - 1, i + r); ++k)
        {
            const double q = std::exp (-0.5 * ((k - i) / sg) * ((k - i) / sg));
            s += q * v[(size_t) k];
            w += q;
        }
        out[(size_t) i] = (float) (s / w);
    }
    return out;
}

inline float sumaDb (float a, float b) { return (float) (10.0 * std::log10 (std::pow (10.0, a / 10.0) + std::pow (10.0, b / 10.0))); }

// ── Por ENERGÍA (desde la revisión del 06/12) ──
// Las zonas y la comparación con el objetivo se hacen sumando potencia, no promediando dB: así una nota sola del bajo y un
// ruido parejo con la misma energía dan lo mismo (con el promedio de dB, el mismo sub daba 3,5 dB distinto según la nota).
using Zonas = std::array<float, NZ>;

inline const std::array<int, NB>& zonaDeBanda()   // a qué zona pertenece cada banda (−1: a ninguna)
{
    static const std::array<int, NB> tabla = []
    {
        std::array<int, NB> v {};
        for (int b = 0; b < NB; ++b)
        {
            v[(size_t) b] = -1;
            for (int i = 0; i < NZ; ++i)
                if (fc (b) >= zonas()[(size_t) i].de && fc (b) < zonas()[(size_t) i].a) v[(size_t) b] = i;
        }
        return v;
    }();
    return tabla;
}

// La ventana de una zona: pareja adentro, con bordes de un tercio de octava centrados en el límite. Dos zonas vecinas con
// lo mismo suman parejo (las dos ventanas se cruzan a la mitad justo en el límite). La usan el BOOST y la referencia por zona.
inline float ventanaZona (int z, int b)
{
    const auto& zz = zonas()[(size_t) z];
    auto borde = [] (double x)   // x: bandas hacia adentro desde el límite
    {
        if (x <= -2.0) return 0.0;
        if (x >= 2.0) return 1.0;
        return 0.5 - 0.5 * std::cos (3.14159265358979323846 * (x + 2.0) / 4.0);
    };
    return (float) (borde (std::log2 (fc (b) / zz.de) * 12.0) * borde (std::log2 (zz.a / fc (b)) * 12.0));
}
// Las zonas de a grupos, para ponerles la misma referencia: 0 GRAVES (SUB, BOMBO, BAJO) · 1 MEDIOS (CUERPO, VOZ) · 2 AGUDOS
// (PRESENCIA, PLATOS). zonasDeGrupo devuelve un bit por zona.
inline int grupoDeZona (int z) { return z <= 2 ? 0 : (z <= 4 ? 1 : 2); }
inline unsigned zonasDeGrupo (int g) { return g == 0 ? 0x07u : (g == 1 ? 0x18u : 0x60u); }

// La energía de cada zona, en dB (la suma de la potencia de sus bandas).
inline Zonas energiaZonas (const Curva& db)
{
    std::array<double, NZ> s {};
    for (int b = 0; b < NB; ++b)
        if (const int z = zonaDeBanda()[(size_t) b]; z >= 0) s[(size_t) z] += std::pow (10.0, db[(size_t) b] / 10.0);
    Zonas out {};
    for (int i = 0; i < NZ; ++i) out[(size_t) i] = (float) (10.0 * std::log10 (s[(size_t) i] + 1e-30));
    return out;
}

// Alisa promediando POTENCIA con una campana de «oct» octavas (a media altura): lo que mediría un analizador de tercios de
// octava. La energía se conserva.
inline Curva alisarPot (const Curva& db, double oct)
{
    const double sg = std::max (0.05, oct / 2.355) * 12.0;
    const int r = (int) std::ceil (sg * 3.0);
    std::array<double, NB> p {};
    for (int i = 0; i < NB; ++i) p[(size_t) i] = std::pow (10.0, db[(size_t) i] / 10.0);
    Curva out {};
    for (int i = 0; i < NB; ++i)
    {
        double s = 0.0, w = 0.0;
        for (int k = std::max (0, i - r); k <= std::min (NB - 1, i + r); ++k)
        {
            const double q = std::exp (-0.5 * ((k - i) / sg) * ((k - i) / sg));
            s += q * p[(size_t) k];
            w += q;
        }
        out[(size_t) i] = (float) (10.0 * std::log10 (s / w + 1e-30));
    }
    return out;
}

// Cómo se suma cada banda a partir de una FFT: si tiene 2 bins o más, se suman; si es más angosta, se interpola la densidad
// en su centro (la misma regla del boceto).
struct PasoBanda { bool suma; int k0, k1, kk; double fr, ancho; };
inline std::array<PasoBanda, NB> planFFT (double binHz, int nbins)
{
    std::array<PasoBanda, NB> p {};
    for (int b = 0; b < NB; ++b)
    {
        const double lo = plan().lo[(size_t) b], hi = plan().hi[(size_t) b];
        const int k0 = (int) std::ceil (lo / binHz), k1 = std::min (nbins - 1, (int) std::floor (hi / binHz - 1e-9));
        if (k1 - k0 + 1 >= 2) { p[(size_t) b] = { true, k0, k1, 0, 0.0, 0.0 }; continue; }
        const double x = std::sqrt (lo * hi) / binHz;
        const int kk = std::min (nbins - 2, (int) std::floor (x));
        p[(size_t) b] = { false, 0, 0, kk, x - kk, (hi - lo) / binHz };
    }
    return p;
}
template <typename T>
inline void potenciaBandas (const T* p, const std::array<PasoBanda, NB>& plan, double* out)
{
    for (int b = 0; b < NB; ++b)
    {
        const auto& q = plan[(size_t) b];
        if (q.suma) { double s = 0.0; for (int k = q.k0; k <= q.k1; ++k) s += p[k]; out[b] = s; }
        else out[b] = ((double) p[q.kk] * (1.0 - q.fr) + (double) p[q.kk + 1] * q.fr) * q.ancho;
    }
}

// Un filtro de dos polos (forma directa II transpuesta).
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void poner (const std::array<double, 5>& c) { b0 = c[0]; b1 = c[1]; b2 = c[2]; a1 = c[3]; a2 = c[4]; }
    void limpiar() { z1 = z2 = 0; }
    inline double operator() (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};
// pasa bajos y pasa altos de la receta de siempre (Audio EQ Cookbook)
inline std::array<double, 5> rbj (bool bajos, double sr, double f, double q)
{
    const double w = 2.0 * 3.14159265358979323846 * f / sr, cs = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
    if (bajos) return { (1 - cs) / 2 / a0, (1 - cs) / a0, (1 - cs) / 2 / a0, -2 * cs / a0, (1 - al) / a0 };
    return { (1 + cs) / 2 / a0, -(1 + cs) / a0, (1 + cs) / 2 / a0, -2 * cs / a0, (1 - al) / a0 };
}
// la ponderación K de BS.1770 (fórmulas de libebur128, valen para cualquier frecuencia de muestreo)
inline std::array<double, 5> kPre (double sr)
{
    const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
    const double K = std::tan (3.14159265358979323846 * f0 / sr), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
    const double a0 = 1 + K / Q + K * K;
    return { (Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0 };
}
inline std::array<double, 5> kRlb (double sr)
{
    const double f0 = 38.13547087602444, Q = 0.5003270373238773;
    const double K = std::tan (3.14159265358979323846 * f0 / sr), d = 1 + K / Q + K * K;
    return { 1, -2, 1, 2 * (K * K - 1) / d, (1 - K / Q + K * K) / d };
}
// el tamaño de la FFT: siempre cerca de 3 Hz por bin
inline int ordenFFT (double sr) { return sr <= 50000.0 ? 14 : (sr <= 100000.0 ? 15 : 16); }
} // namespace grav
