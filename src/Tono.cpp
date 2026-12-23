#include "Tono.h"

namespace grav
{
namespace
{
    constexpr int RADIO = 8;            // semitonos a cada lado para el piso
    constexpr double PISO = 0.30;       // el piso deja al 30 % de las vecinas por debajo
    constexpr double GRAVES_MINIMO = 1.0e-3;   // los graves, a 30 dB del total como mucho: si no, no hay nota que buscar
    // Los armónicos de una nota caen justo sobre otras bandas: la octava (+12), la quinta de arriba (+19), dos octavas (+24),
    // la tercera (+28) y la quinta de más arriba (+31).
    struct Armonico { int bandas; double peso; };
    constexpr Armonico ARMONICOS[] { { 0, 1.0 }, { 12, 0.8 }, { 19, 0.6 }, { 24, 0.5 }, { 28, 0.35 }, { 31, 0.3 } };

    std::array<double, NB> sobreElPiso (const Curva& db)   // potencia de lo que sobresale, sin el corte de NOTAS_HASTA
    {
        const Curva piso = pisoSinNotas (db);
        std::array<double, NB> x {};
        for (int b = 0; b < NB; ++b)
            x[(size_t) b] = std::max (0.0, std::pow (10.0, db[(size_t) b] / 10.0) - std::pow (10.0, piso[(size_t) b] / 10.0));
        return x;
    }
    bool enGraves (int b) { return fc (b) >= GRAVES_DE && fc (b) <= GRAVES_A; }
    int notaDeBanda (int b) { return (b + 11) % 12; }   // la banda 22 es el LA de 55 Hz (midi 33)
}

Curva pisoSinNotas (const Curva& db)
{
    Curva piso {};
    std::array<float, 2 * RADIO + 1> v {};
    for (int b = 0; b < NB; ++b)
    {
        const int de = std::max (0, b - RADIO), a = std::min (NB - 1, b + RADIO), n = a - de + 1;
        for (int k = 0; k < n; ++k) v[(size_t) k] = db[(size_t) (de + k)];
        std::sort (v.begin(), v.begin() + n);
        const double x = PISO * (double) (n - 1);
        const int i = (int) std::floor (x);
        const double fr = x - (double) i;
        piso[(size_t) b] = (float) (v[(size_t) i] * (1.0 - fr) + v[(size_t) std::min (i + 1, n - 1)] * fr);
    }
    piso = alisar (piso, 0.5);
    for (int b = 0; b < NB; ++b) piso[(size_t) b] = std::min (piso[(size_t) b], db[(size_t) b]);
    return piso;
}

void partirNotas (const Curva& db, std::array<double, NB>& fijo, std::array<double, NB>& notas)
{
    const auto x = sobreElPiso (db);
    for (int b = 0; b < NB; ++b)
    {
        const double w = std::clamp (1.0 - std::log2 (fc (b) / NOTAS_HASTA), 0.0, 1.0);
        const double p = std::pow (10.0, db[(size_t) b] / 10.0);
        notas[(size_t) b] = x[(size_t) b] * w;
        fijo[(size_t) b] = std::max (0.0, p - notas[(size_t) b]);
    }
}

Curva correrNotas (const Curva& db, int semitonos)
{
    if (semitonos == 0) return db;
    std::array<double, NB> fijo {}, notas {};
    partirNotas (db, fijo, notas);
    Curva out {};
    for (int b = 0; b < NB; ++b)
    {
        const int de = b - semitonos;
        const double n = de >= 0 && de < NB ? notas[(size_t) de] : 0.0;
        out[(size_t) b] = (float) (10.0 * std::log10 (fijo[(size_t) b] + n + 1e-30));
    }
    return out;
}

Tono tonoDe (const Curva& totalDb)
{
    Tono t;
    const auto x = sobreElPiso (totalDb);
    const Curva piso = pisoSinNotas (totalDb);
    // ¿hay notas? Alguna banda de los graves tiene que sobresalir 3 dB del piso (una curva de muestra no sobresale nada)
    float sobresale = 0.0f;
    for (int b = 0; b < NB; ++b) if (enGraves (b)) sobresale = std::max (sobresale, totalDb[(size_t) b] - piso[(size_t) b]);
    if (sobresale < 3.0f) return t;
    // …y los graves tienen que pesar: en un stem de platos o de voz lo que queda ahí abajo es ruido, no una nota
    double eGraves = 0.0, eTodo = 0.0;
    for (int b = 0; b < NB; ++b)
    {
        const double p = std::pow (10.0, totalDb[(size_t) b] / 10.0);
        eTodo += p;
        if (enGraves (b)) eGraves += p;
    }
    if (eGraves < eTodo * GRAVES_MINIMO) return t;
    std::array<double, 12> peso {};
    for (int b = 0; b < NB; ++b)
    {
        if (! enGraves (b)) continue;
        double s = 0.0;
        for (const auto& h : ARMONICOS) if (b + h.bandas < NB) s += h.peso * x[(size_t) (b + h.bandas)];
        peso[(size_t) notaDeBanda (b)] += s;
    }
    int primera = 0, segunda = -1;
    for (int n = 1; n < 12; ++n) if (peso[(size_t) n] > peso[(size_t) primera]) primera = n;
    for (int n = 0; n < 12; ++n) if (n != primera && (segunda < 0 || peso[(size_t) n] > peso[(size_t) segunda])) segunda = n;
    if (peso[(size_t) primera] <= 0.0) return t;
    t.nota = primera;
    t.claridad = (float) std::min (60.0, 10.0 * std::log10 (peso[(size_t) primera] / (peso[(size_t) segunda] + 1e-30)));
    t.banda = bandaDeNota (totalDb, primera);
    return t;
}

int bandaDeNota (const Curva& totalDb, int nota)
{
    if (nota < 0 || nota > 11) return -1;
    const auto x = sobreElPiso (totalDb);
    int mejor = -1;
    for (int b = 0; b < NB; ++b)
        if (enGraves (b) && notaDeBanda (b) == nota && x[(size_t) b] > 0.0 && (mejor < 0 || x[(size_t) b] > x[(size_t) mejor])) mejor = b;
    return mejor;
}

int semitonosAlTono (int de, int a, int bandaDe, int bandaA)
{
    if (de < 0 || a < 0) return 0;
    const int corto = ((a - de) % 12 + 18) % 12 - 6;   // de −6 a +5
    const int otro = corto > 0 ? corto - 12 : corto + 12;
    if (std::abs (otro) > TONO_MAX) return corto;
    // dos caminos: con las bandas a la vista, el que deja la nota más cerca de la del tema; si no, el más corto (el tritono, para abajo)
    if (bandaDe >= 0 && bandaA >= 0)
    {
        const int dc = std::abs (bandaDe + corto - bandaA), dotro = std::abs (bandaDe + otro - bandaA);
        if (dotro < dc) return otro;
        if (dc < dotro) return corto;
    }
    return std::abs (corto) < std::abs (otro) ? corto : std::min (corto, otro);
}
} // namespace grav
