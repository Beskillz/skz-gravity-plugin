#include "Tempo.h"
#include <algorithm>
#include <cmath>

namespace grav
{
float tempoDe (const std::vector<float>& graves, const std::vector<float>& todo, double fr)
{
    const size_t n = std::min (graves.size(), todo.size());
    if (fr < 50.0 || n < (size_t) (fr * 8.0)) return 0.0f;
    // los golpes: lo que sube de un cuadro al otro, en los graves y en todo, cada uno a su escala
    std::vector<float> o (n, 0.0f);
    for (const auto* x : { &graves, &todo })
    {
        double s = 0.0;
        for (size_t i = 1; i < n; ++i) s += std::max (0.0f, (*x)[i] - (*x)[i - 1]);
        if (s <= 0.0) continue;
        const float k = (float) ((double) n / s);
        for (size_t i = 1; i < n; ++i) o[i] += std::max (0.0f, (*x)[i] - (*x)[i - 1]) * k;
    }
    double media = 0.0, e0 = 0.0;
    for (float v : o) media += v;
    media /= (double) n;
    for (auto& v : o) { v -= (float) media; e0 += (double) v * v; }
    if (e0 <= 0.0) return 0.0f;
    // cuánto se parece a sí mismo corrido «lag» cuadros
    auto parecido = [&] (int lag) -> double
    {
        if (lag <= 0 || (size_t) lag * 2 > n) return 0.0;
        const size_t m = n - (size_t) lag;
        double s = 0.0;
        for (size_t i = 0; i < m; ++i) s += (double) o[i] * o[i + (size_t) lag];
        return s / e0 * ((double) n / (double) m);
    };
    const int lagMin = (int) std::floor (60.0 * fr / 200.0), lagMax = (int) std::ceil (60.0 * fr / 60.0);
    const int hasta = (int) std::min<size_t> ((size_t) lagMax * 4 + 2, n / 2);
    if (hasta < lagMax + 2) return 0.0f;
    std::vector<double> a ((size_t) hasta + 1, 0.0);
    for (int lag = lagMin; lag <= hasta; ++lag) a[(size_t) lag] = parecido (lag);
    auto en = [&] (double x) -> double   // entre dos cuadros, la recta
    {
        if (x < lagMin || x >= hasta) return 0.0;
        const int i = (int) std::floor (x);
        const double f = x - i;
        return a[(size_t) i] * (1.0 - f) + a[(size_t) i + 1] * f;
    };
    // el pulso: un golpe cada T cuadros se repite también cada 2T, 3T y 4T. Entre el doble y la mitad gana el que queda más cerca
    // de los 125 BPM (donde está casi toda la música de pista).
    double mejorT = 0.0, mejor = -1.0e9, fuerza = 0.0;
    for (double T = lagMin; T <= lagMax; T += 0.25)
    {
        const double f = (en (T) + en (2.0 * T) + en (3.0 * T) + en (4.0 * T)) / 4.0, oct = std::log2 (60.0 * fr / T / 125.0) / 0.6;
        const double puntos = f * std::exp (-0.5 * oct * oct);
        if (puntos > mejor) { mejor = puntos; mejorT = T; fuerza = f; }
    }
    if (mejorT <= 0.0 || fuerza < 0.04) return 0.0f;   // no se repite nada con claridad
    // afinar: el mismo golpe 4, 16 y 64 pulsos después dice el tempo cada vez con más decimales
    double T = mejorT;
    for (int veces : { 4, 16, 64 })
    {
        const double centro = veces * T;
        const int de = (int) std::floor (centro) - 2, al = (int) std::ceil (centro) + 2;
        if (de < 2 || (size_t) (al + 1) * 2 > n) break;
        std::vector<double> v;
        for (int lag = de - 1; lag <= al + 1; ++lag) v.push_back (lag <= hasta ? a[(size_t) lag] : parecido (lag));
        size_t pico = 1;
        for (size_t i = 1; i + 1 < v.size(); ++i) if (v[i] > v[pico]) pico = i;
        if (pico == 1 || pico + 2 == v.size() || v[pico] <= 0.0) break;   // el pico no está ahí: el tempo no es parejo, queda lo que había
        const double y0 = v[pico - 1], y1 = v[pico], y2 = v[pico + 1], den = y0 - 2.0 * y1 + y2;
        const double fino = (double) (de - 1) + (double) pico + (std::abs (den) > 1e-12 ? 0.5 * (y0 - y2) / den : 0.0);
        T = fino / veces;
    }
    const double bpm = 60.0 * fr / T;
    if (! std::isfinite (bpm) || bpm < 55.0 || bpm > 210.0) return 0.0f;
    const double entero = std::round (bpm);
    return (float) (std::abs (bpm - entero) < 0.08 ? entero : std::round (bpm * 10.0) / 10.0);
}
} // namespace grav
