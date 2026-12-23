#include "Objetivos.h"
#include <juce_dsp/juce_dsp.h>

namespace grav
{
namespace
{
    double sig (double x) { return 1.0 / (1.0 + std::exp (-x)); }
    double gauss (double f, double f0, double w) { const double q = std::log2 (f / f0) / w; return std::exp (-0.5 * q * q); }

    // Los parámetros de una curva de MUESTRA (los mismos del boceto: pendiente hasta 2 kHz y desde ahí, joroba del bombo,
    // barro, presencia, aire, dónde cae el sub y cuánto se abren los costados).
    struct Param { double s1, s2, hump, fh, fsub, barro = 0, pres = 0, fp = 3000, aire = 0, ancho = 0, lufs = 0; };

    Objetivo curvaMuestra (const char* id, const char* nombre, const char* grupo, const Param& p)
    {
        Objetivo o;
        o.id = id; o.nombre = juce::String::fromUTF8 (nombre); o.grupo = grupo; o.muestra = true; o.lufs = (float) p.lufs;
        for (int i = 0; i < NB; ++i)
        {
            const double f = fc (i), oc = std::log2 (f / 1000.0);
            double v = oc < 1.0 ? p.s1 * oc : p.s1 + p.s2 * (oc - 1.0);
            v += p.hump * gauss (f, p.fh, 0.9) + p.barro * gauss (f, 300, 0.8) + p.pres * gauss (f, p.fp, 0.7) + p.aire * sig (std::log2 (f / 10000.0) / 0.5);
            if (f < p.fsub) v -= 18.0 * std::log2 (p.fsub / f);
            if (f > 16000.0) v -= 24.0 * std::log2 (f / 16000.0);
            const double r = -25.0 + 18.0 * sig (std::log2 (f / 300.0) / 0.7) + 2.0 * sig (std::log2 (f / 5000.0) / 0.5) + p.ancho;   // costados respecto del total
            const double s = v + std::min (-3.5, r);
            o.t[(size_t) i] = (float) v;
            o.s[(size_t) i] = (float) s;
            o.m[(size_t) i] = (float) (10.0 * std::log10 (std::max (1e-12, std::pow (10.0, v / 10.0) - std::pow (10.0, s / 10.0))));
            o.sd[(size_t) i] = (float) (1.2 + 1.3 * gauss (f, 40, 1) + 1.8 * sig (std::log2 (f / 9000.0) / 0.6));
        }
        o.zonasDeLaCurva();
        return o;
    }
    // Con 9 cifras un número de 32 bits vuelve EXACTO al leerlo: el objetivo guardado en el proyecto es el mismo que había en
    // memoria, y el proyecto suena idéntico al abrirlo de nuevo.
    double exacto (float v) { return juce::String::formatted ("%.9g", (double) v).getDoubleValue(); }
    juce::Array<juce::var> numerosZ (const Zonas& c)
    {
        juce::Array<juce::var> a;
        for (float v : c) a.add (exacto (v));
        return a;
    }
    bool zonasDe (const juce::var& v, Zonas& c)
    {
        auto* a = v.getArray();
        if (a == nullptr || a->size() != NZ) return false;
        for (int i = 0; i < NZ; ++i)
        {
            const double x = (double) (*a)[i];
            if (! std::isfinite (x) || std::abs (x) > 400.0) return false;
            c[(size_t) i] = (float) x;
        }
        return true;
    }
    float numeroO (const juce::var& v) { return v.isDouble() || v.isInt() ? (float) (double) v : std::numeric_limits<float>::quiet_NaN(); }
    // La franja con pocos temas: lo que difieren entre sí mezclado con la fija de 1,5 dB (que pesa como dos temas). Con uno
    // solo queda la fija; con veinte manda lo medido.
    float franja (double sumaCuadrados, size_t n)
    {
        const double v = (sumaCuadrados + 2.0 * 1.5 * 1.5) / ((double) n - 1.0 + 2.0);
        return (float) std::max (0.8, std::sqrt (v));
    }

    juce::Array<juce::var> numeros (const Curva& c)
    {
        juce::Array<juce::var> a;
        for (float v : c) a.add (exacto (v));
        return a;
    }
    bool curvaDe (const juce::var& v, Curva& c)
    {
        auto* a = v.getArray();
        if (a == nullptr || a->size() != NB) return false;
        for (int i = 0; i < NB; ++i)
        {
            const double x = (double) (*a)[i];
            if (! std::isfinite (x) || std::abs (x) > 400.0) return false;
            c[(size_t) i] = (float) x;
        }
        return true;
    }
}

juce::File carpetaDatos()
{
    const auto prueba = juce::SystemStats::getEnvironmentVariable ("SKZ_GRAVITY_CARPETA", {});
    if (prueba.isNotEmpty()) return juce::File (prueba);
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("SKZ GRAVITY");
}
juce::File carpetaObjetivos() { return carpetaDatos().getChildFile ("objetivos"); }
juce::File carpetaReferencias() { return carpetaDatos().getChildFile ("referencias"); }

void Objetivo::zonasDeLaCurva()
{
    z = energiaZonas (t);
    std::array<double, NZ> suma {};
    std::array<int, NZ> n {};
    for (int b = 0; b < NB; ++b)
        if (const int i = zonaDeBanda()[(size_t) b]; i >= 0) { suma[(size_t) i] += sd[(size_t) b]; ++n[(size_t) i]; }
    for (int i = 0; i < NZ; ++i) zsd[(size_t) i] = n[(size_t) i] > 0 ? (float) (suma[(size_t) i] / n[(size_t) i]) : 1.5f;
}

Objetivos::Objetivos()
{
    // de MUESTRA, hechos a mano (los mismos números del boceto)
    lista.push_back (curvaMuestra ("peak", "Techno peak time / driving", "fabrica", { -1.5, -2.6, 9, 60, 30, 0, 0.5, 3000, 0, 0, -7 }));
    lista.push_back (curvaMuestra ("raw", "Techno raw / hipnótico / deep", "fabrica", { -1.8, -3.0, 8.5, 55, 28, 0, -0.5, 3000, 0, 0, -8 }));
    lista.push_back (curvaMuestra ("melodic", "Melodic house & techno", "fabrica", { -1.3, -2.3, 7, 65, 32, 0, 1, 2500, 1, 1.5, -8 }));
    lista.push_back (curvaMuestra ("hard", "Hard techno", "fabrica", { -1.1, -2.0, 10, 70, 34, 0, 1.5, 3000, 0, 0, -5.5 }));
    lista.push_back (curvaMuestra ("techhouse", "Tech house", "fabrica", { -1.5, -2.5, 8, 80, 35, 0, 0.5, 3000, 0, 0, -7 }));
    lista.push_back (curvaMuestra ("house", "House y deep house", "fabrica", { -1.7, -2.8, 7, 70, 33, 0.5, 0, 3000, 0, 0, -8 }));
    lista.push_back (curvaMuestra ("progressive", "Progressive house", "fabrica", { -1.4, -2.4, 6.5, 60, 30, 0, 0, 3000, 1, 1.5, -8 }));
    lista.push_back (curvaMuestra ("afro", "Afro house", "fabrica", { -1.5, -2.6, 7.5, 75, 34, 0, 1, 1500, 0, 0, -7.5 }));
    lista.push_back (curvaMuestra ("minimal", "Minimal / deep tech", "fabrica", { -1.8, -2.9, 8.5, 55, 30, 0, 0, 3000, 0, 0, -8.5 }));
    lista.push_back (curvaMuestra ("academia-12", "Clase 12 · peak time de los alumnos", "academia", { -1.45, -2.5, 8.5, 62, 31, 0, 0.8, 3000, 0, 0, -7.5 }));
    fabricados = (int) lista.size();
    recargarPropios();
}

int Objetivos::cantidad() const { std::lock_guard<std::mutex> l (llave); return (int) lista.size(); }
Objetivo Objetivos::copia (int i) const
{
    std::lock_guard<std::mutex> l (llave);
    return lista[(size_t) juce::jlimit (0, (int) lista.size() - 1, i)];
}
int Objetivos::buscar (const juce::String& id) const
{
    std::lock_guard<std::mutex> l (llave);
    for (size_t i = 0; i < lista.size(); ++i) if (lista[i].id == id) return (int) i;
    return -1;
}

bool Objetivos::leer (const juce::var& v, Objetivo& o)
{
    if (! v.isObject()) return false;
    const auto formato = v["formato"].toString();
    if (formato.isNotEmpty() && ! formato.startsWith ("SKZ GRAVITY objetivo")) return false;
    if (! curvaDe (v["t"], o.t) || ! curvaDe (v["m"], o.m) || ! curvaDe (v["s"], o.s) || ! curvaDe (v["sd"], o.sd)) return false;
    o.id = v["id"].toString();
    o.nombre = v["nombre"].toString().substring (0, 80);
    if (o.nombre.isEmpty()) o.nombre = "Objetivo propio";
    o.grupo = "propio";
    o.muestra = false;
    o.lufs = numeroO (v["lufs"]);
    o.lufsFuerte = numeroO (v["lufsFuerte"]);
    o.temas = (int) v["temas"];
    if (zonasDe (v["z"], o.z) && zonasDe (v["zsd"], o.zsd)) o.formato = 2;
    else { o.formato = 1; o.zonasDeLaCurva(); }
    // el tono: lo fino (si lo trae) y la nota; los de antes no dicen la nota: se saca de la curva
    o.hayFina = curvaDe (v["mf"], o.mf) && curvaDe (v["sf"], o.sf);
    o.tono = -1;
    o.tonoAMano = false;
    o.tonoClaro = 0.0f;
    o.corrido = 0;
    if (v["tono"].isInt() || v["tono"].isDouble())
    {
        o.tono = juce::jlimit (-1, 11, (int) v["tono"]);
        o.tonoAMano = (bool) v["tonoAMano"];
        o.tonoClaro = std::isfinite (numeroO (v["tonoClaro"])) ? numeroO (v["tonoClaro"]) : 0.0f;
    }
    else o.medirTono();
    // la biblioteca
    o.genero = v["genero"].toString().substring (0, 40).trim();
    o.bpm = std::isfinite (numeroO (v["bpm"])) ? juce::jlimit (0.0f, 400.0f, numeroO (v["bpm"])) : 0.0f;
    o.bpmAMano = (bool) v["bpmAMano"];
    o.bpmMedido = std::isfinite (numeroO (v["bpmMedido"])) ? juce::jlimit (0.0f, 400.0f, numeroO (v["bpmMedido"])) : (o.bpmAMano ? 0.0f : o.bpm);
    o.segundos = v["segundos"].isDouble() || v["segundos"].isInt() ? (double) v["segundos"] : 0.0;
    o.fecha = v["fecha"].isDouble() || v["fecha"].isInt() || v["fecha"].isInt64() ? (juce::int64) (double) v["fecha"] : 0;
    o.archivo = {};
    o.esEstilo = false;
    return true;
}

bool Objetivos::deTexto (const juce::String& json, Objetivo& o) { return leer (juce::JSON::parse (json), o); }

void Objetivos::agregarDeProyecto (const Objetivo& o)
{
    std::lock_guard<std::mutex> l (llave);
    for (auto& q : lista) if (q.id == o.id) return;
    auto copia = o;
    copia.grupo = "proyecto";
    deProyecto.push_back (copia);
    lista.push_back (copia);
}

void Objetivos::recargarPropios()
{
    std::vector<Objetivo> propios;
    auto archivos = carpetaObjetivos().findChildFiles (juce::File::findFiles, false, "*.json");
    archivos.sort();
    for (const auto& a : archivos)
    {
        Objetivo o;
        if (a.getSize() < 400000 && leer (juce::JSON::parse (a), o))
        {
            if (o.id.isEmpty()) o.id = "propio-" + a.getFileNameWithoutExtension();
            propios.push_back (o);
        }
    }
    std::lock_guard<std::mutex> l (llave);
    lista.resize ((size_t) fabricados);
    for (auto& o : propios) lista.push_back (o);
    for (auto& o : deProyecto)
    {
        bool esta = false;
        for (auto& q : lista) esta = esta || q.id == o.id;
        if (! esta) lista.push_back (o);
    }
}

juce::String Objetivos::aTexto (const Objetivo& o)
{
    auto* d = new juce::DynamicObject();
    d->setProperty ("formato", "SKZ GRAVITY objetivo 2");
    d->setProperty ("id", o.id);
    d->setProperty ("nombre", o.nombre);
    d->setProperty ("lufs", std::isfinite (o.lufs) ? juce::var (std::round (o.lufs * 10.0) / 10.0) : juce::var());
    d->setProperty ("lufsFuerte", std::isfinite (o.lufsFuerte) ? juce::var (std::round (o.lufsFuerte * 10.0) / 10.0) : juce::var());
    d->setProperty ("temas", o.temas);
    d->setProperty ("z", numerosZ (o.z));
    d->setProperty ("zsd", numerosZ (o.zsd));
    d->setProperty ("t", numeros (o.t));
    d->setProperty ("m", numeros (o.m));
    d->setProperty ("s", numeros (o.s));
    d->setProperty ("sd", numeros (o.sd));
    if (! o.muestra)
    {
        if (o.genero.isNotEmpty()) d->setProperty ("genero", o.genero);
        if (o.bpm > 0.0f) d->setProperty ("bpm", std::round ((double) o.bpm * 100.0) / 100.0);
        if (o.bpmAMano) d->setProperty ("bpmAMano", true);
        if (o.bpmAMano && o.bpmMedido > 0.0f) d->setProperty ("bpmMedido", std::round ((double) o.bpmMedido * 100.0) / 100.0);
        if (o.segundos > 0.0) d->setProperty ("segundos", std::round (o.segundos));
        if (o.fecha > 0) d->setProperty ("fecha", (double) o.fecha);
        d->setProperty ("tono", o.tono);
        d->setProperty ("tonoClaro", std::round ((double) o.tonoClaro * 10.0) / 10.0);
        if (o.tonoAMano) d->setProperty ("tonoAMano", true);
        if (o.hayFina) { d->setProperty ("mf", numeros (o.mf)); d->setProperty ("sf", numeros (o.sf)); }
    }
    return juce::JSON::toString (juce::var (d), true);
}

namespace
{
    juce::String guardarPropio (const Objetivo& o)
    {
        const auto carpeta = carpetaObjetivos();
        if (! carpeta.createDirectory().wasOk()) return {};
        auto nombre = juce::File::createLegalFileName (o.nombre).substring (0, 50).trim();
        if (nombre.isEmpty()) nombre = "objetivo";
        const auto archivo = carpeta.getNonexistentChildFile (nombre, ".json", false);
        return archivo.replaceWithText (Objetivos::aTexto (o)) ? o.id : juce::String();
    }
}

Objetivo Objetivos::deTemas (const juce::String& nombre, const std::vector<MedidaTema>& medidas)
{
    // Cada tema se alisa por ENERGÍA a 1/3 de octava (el objetivo es el balance del estilo, no las notas de esos temas) y se
    // guarda aparte la energía de cada zona, medida tal cual. Los temas se promedian en dB (uno muy fuerte no manda).
    // El tono (22/12): con varios temas, cada uno trae sus graves en su nota y el promedio los desparrama. Las notas de cada
    // tema se pasan al tono del primero que lo tenga (con uno solo no cambia nada): el estilo queda con UNA nota, que después
    // se pasa a la del tema en que se trabaja.
    const size_t n = medidas.size();
    std::vector<Curva> m (n), s (n), t (n), mf (n), sf (n);
    std::vector<Zonas> zk (n);
    std::vector<float> offs (n);
    std::vector<Tono> tonos (n);
    Tono comun;
    for (size_t k = 0; k < n; ++k)
    {
        Curva cruda {};
        for (int i = 0; i < NB; ++i) cruda[(size_t) i] = sumaDb (medidas[k].m[(size_t) i], medidas[k].s[(size_t) i]);
        tonos[k] = tonoDe (cruda);
        if (comun.nota < 0) comun = tonos[k];
    }
    for (size_t k = 0; k < n; ++k)
    {
        const int corre = n > 1 ? semitonosAlTono (tonos[k].nota, comun.nota, tonos[k].banda, comun.banda) : 0;
        mf[k] = correrNotas (medidas[k].m, corre);
        sf[k] = correrNotas (medidas[k].s, corre);
        m[k] = alisarPot (mf[k], 1.0 / 3.0);
        s[k] = alisarPot (sf[k], 1.0 / 3.0);
        Curva cruda {};
        for (int i = 0; i < NB; ++i) cruda[(size_t) i] = sumaDb (mf[k][(size_t) i], sf[k][(size_t) i]);
        zk[k] = energiaZonas (cruda);
        std::vector<float> enMedio;
        for (int i = 0; i < NB; ++i)
        {
            t[k][(size_t) i] = sumaDb (m[k][(size_t) i], s[k][(size_t) i]);
            if (fc (i) >= 30.0 && fc (i) <= 16000.0) enMedio.push_back (t[k][(size_t) i]);
        }
        offs[k] = mediana (enMedio);
    }
    Objetivo o;
    o.id = "propio-" + juce::String (juce::Time::currentTimeMillis());
    o.nombre = nombre;
    o.grupo = "propio";
    o.temas = (int) n;
    for (int i = 0; i < NB; ++i)
    {
        double st = 0, sm = 0, ss = 0, smf = 0, ssf = 0;
        for (size_t k = 0; k < n; ++k)
        {
            st += t[k][(size_t) i] - offs[k]; sm += m[k][(size_t) i] - offs[k]; ss += s[k][(size_t) i] - offs[k];
            smf += mf[k][(size_t) i] - offs[k]; ssf += sf[k][(size_t) i] - offs[k];
        }
        o.t[(size_t) i] = (float) (st / (double) n);
        o.m[(size_t) i] = (float) (sm / (double) n);
        o.s[(size_t) i] = (float) (ss / (double) n);
        o.mf[(size_t) i] = juce::jlimit (-250.0f, 250.0f, (float) (smf / (double) n));
        o.sf[(size_t) i] = juce::jlimit (-250.0f, 250.0f, (float) (ssf / (double) n));
        double v = 0;
        for (size_t k = 0; k < n; ++k) { const double d = t[k][(size_t) i] - offs[k] - o.t[(size_t) i]; v += d * d; }
        o.sd[(size_t) i] = franja (v, n);
    }
    for (int i = 0; i < NZ; ++i)
    {
        double sz = 0, v = 0;
        for (size_t k = 0; k < n; ++k) sz += zk[k][(size_t) i] - offs[k];
        o.z[(size_t) i] = (float) (sz / (double) n);
        for (size_t k = 0; k < n; ++k) { const double d = zk[k][(size_t) i] - offs[k] - o.z[(size_t) i]; v += d * d; }
        o.zsd[(size_t) i] = franja (v, n);
    }
    double sl = 0, sfu = 0; int nl = 0, nf = 0;
    for (auto& r : medidas)
    {
        if (std::isfinite (r.lufsI)) { sl += r.lufsI; ++nl; }
        if (std::isfinite (r.lufsFuerte)) { sfu += r.lufsFuerte; ++nf; }
    }
    if (nl > 0) o.lufs = (float) (std::round (10.0 * sl / nl) / 10.0);
    if (nf > 0) o.lufsFuerte = (float) (std::round (10.0 * sfu / nf) / 10.0);
    o.hayFina = true;
    o.medirTono();
    // para la biblioteca: el tempo (si los temas coinciden), cuánto duran y cuándo se midió
    float bMin = 1.0e9f, bMax = 0.0f, bSuma = 0.0f;
    for (const auto& r : medidas) { bMin = std::min (bMin, r.bpm); bMax = std::max (bMax, r.bpm); bSuma += r.bpm; o.segundos += r.duracion; }
    if (bMin > 0.0f && bMax <= bMin * 1.03f) o.bpm = n == 1 ? medidas[0].bpm : std::round (bSuma / (float) n);
    o.bpmMedido = o.bpm;
    o.fecha = juce::Time::currentTimeMillis();
    return o;
}

// ───────────── el tono ─────────────
Curva Objetivo::fina() const
{
    if (! hayFina) return t;
    Curva c {};
    for (int i = 0; i < NB; ++i) c[(size_t) i] = sumaDb (mf[(size_t) i], sf[(size_t) i]);
    return c;
}

void Objetivo::medirTono()
{
    if (tonoAMano) return;
    // sin las notas enteras (medido con una versión anterior) no se adivina: de la curva alisada la nota sale mal
    const auto medido = muestra || ! hayFina ? Tono() : tonoDe (fina());
    tono = medido.nota;
    tonoClaro = medido.claridad;
}

Objetivo enTono (const Objetivo& o, int semitonos)
{
    Objetivo r = o;
    r.corrido = 0;
    if (semitonos == 0 || o.tono < 0 || o.muestra) return r;
    const int k = juce::jlimit (-TONO_MAX, TONO_MAX, semitonos);
    // de lo fino (o, si no lo trae, de lo alisado) salen las notas; lo que cambia al correrlas se le suma a las curvas de siempre
    const Curva& m0 = o.hayFina ? o.mf : o.m;
    const Curva& s0 = o.hayFina ? o.sf : o.s;
    const Curva m1 = correrNotas (m0, k), s1 = correrNotas (s0, k);
    auto lisa = [&o] (const Curva& c) { return o.hayFina ? alisarPot (c, 1.0 / 3.0) : c; };
    const Curva ma = lisa (m0), mb = lisa (m1), sa = lisa (s0), sb = lisa (s1);
    Curva cruda0 {}, cruda1 {};
    for (int i = 0; i < NB; ++i)
    {
        const size_t j = (size_t) i;
        r.m[j] = juce::jlimit (-250.0f, 250.0f, o.m[j] + mb[j] - ma[j]);
        r.s[j] = juce::jlimit (-250.0f, 250.0f, o.s[j] + sb[j] - sa[j]);
        r.t[j] = juce::jlimit (-250.0f, 250.0f, o.t[j] + sumaDb (mb[j], sb[j]) - sumaDb (ma[j], sa[j]));
        cruda0[j] = sumaDb (m0[j], s0[j]);
        cruda1[j] = sumaDb (m1[j], s1[j]);
    }
    // la energía de cada zona: lo que tenía, más lo que entró o salió con las notas
    const Zonas zAntes = energiaZonas (cruda0), zAhora = energiaZonas (cruda1);
    for (int i = 0; i < NZ; ++i) r.z[(size_t) i] = o.z[(size_t) i] + juce::jlimit (-30.0f, 30.0f, zAhora[(size_t) i] - zAntes[(size_t) i]);
    r.hayFina = false;   // lo fino que queda es el del original: no vale para el corrido
    r.tono = ((o.tono + k) % 12 + 12) % 12;
    r.corrido = k;
    return r;
}

// ───────────── la referencia propia de cada zona ─────────────
Objetivo Objetivos::referenciaDeTemas (const juce::String& nombre, const std::vector<MedidaTema>& medidas)
{
    auto o = deTemas (nombre, medidas);
    o.id = "ref-" + juce::String (juce::Time::currentTimeMillis());
    o.grupo = "referencia";
    // Un stem tiene zonas enteras vacías (y su «medio» cae en el vacío): los números se acotan para que el archivo se pueda leer.
    for (auto* c : { &o.t, &o.m, &o.s }) for (auto& v : *c) v = juce::jlimit (-250.0f, 250.0f, v);
    for (auto& v : o.z) v = juce::jlimit (-250.0f, 250.0f, v);
    return o;
}

bool Objetivos::guardarReferencia (const Objetivo& o)
{
    const auto carpeta = carpetaReferencias();
    if (! carpeta.createDirectory().wasOk()) return false;
    auto nombre = juce::File::createLegalFileName (o.nombre).substring (0, 60).trim();
    if (nombre.isEmpty()) nombre = "referencia";
    const auto archivo = carpeta.getChildFile (nombre + ".json");
    auto nueva = o;
    if (Objetivo vieja; archivo.existsAsFile() && leer (juce::JSON::parse (archivo), vieja))   // se midió de nuevo: lo que el usuario le había puesto queda
    {
        if (nueva.genero.isEmpty()) nueva.genero = vieja.genero;
        if (vieja.bpmAMano && ! nueva.bpmAMano) { nueva.bpm = vieja.bpm; nueva.bpmAMano = true; }
        if (vieja.tonoAMano && ! nueva.tonoAMano) { nueva.tono = vieja.tono; nueva.tonoClaro = vieja.tonoClaro; nueva.tonoAMano = true; }
    }
    return archivo.replaceWithText (aTexto (nueva));
}

bool Objetivos::guardarTono (const Objetivo& o)
{
    bool alguno = false;
    for (const auto& carpeta : { carpetaObjetivos(), carpetaReferencias() })
        for (const auto& a : carpeta.findChildFiles (juce::File::findFiles, false, "*.json"))
        {
            Objetivo q;
            if (a.getSize() >= 400000 || ! leer (juce::JSON::parse (a), q)) continue;
            const bool esRef = carpeta == carpetaReferencias();
            if (q.id.isEmpty()) q.id = (esRef ? "ref-" : "propio-") + a.getFileNameWithoutExtension();
            if (q.id != o.id && ! (esRef && q.nombre == o.nombre)) continue;
            q.tono = o.tono;
            q.tonoClaro = o.tonoClaro;
            q.tonoAMano = o.tonoAMano;
            alguno = a.replaceWithText (aTexto (q)) || alguno;
        }
    if (alguno) recargarPropios();
    std::lock_guard<std::mutex> l (llave);   // y los que solo viven en el proyecto
    for (auto* v : { &lista, &deProyecto })
        for (auto& q : *v) if (q.id == o.id) { q.tono = o.tono; q.tonoClaro = o.tonoClaro; q.tonoAMano = o.tonoAMano; }
    return alguno;
}

// ───────────── la biblioteca ─────────────
std::vector<Objetivo> Objetivos::biblioteca()
{
    std::vector<Objetivo> todo;
    for (int vuelta = 0; vuelta < 2; ++vuelta)
    {
        const bool estilos = vuelta == 1;
        const auto carpeta = estilos ? carpetaObjetivos() : carpetaReferencias();
        for (const auto& a : carpeta.findChildFiles (juce::File::findFiles, false, "*.json"))
        {
            Objetivo o;
            if (todo.size() >= 3000 || a.getSize() >= 400000 || ! leer (juce::JSON::parse (a), o)) continue;
            if (o.id.isEmpty()) o.id = (estilos ? "propio-" : "ref-") + a.getFileNameWithoutExtension();
            o.grupo = estilos ? "propio" : "referencia";
            o.esEstilo = estilos;
            o.archivo = a.getFullPathName();
            if (o.fecha <= 0) o.fecha = a.getLastModificationTime().toMilliseconds();
            todo.push_back (o);
        }
    }
    return todo;
}

bool Objetivos::guardarDatos (const Objetivo& o)
{
    const juce::File a (o.archivo);
    Objetivo q;
    if (o.archivo.isEmpty() || ! a.existsAsFile() || ! leer (juce::JSON::parse (a), q)) return false;
    if (q.fecha <= 0) q.fecha = a.getLastModificationTime().toMilliseconds();   // al reescribirlo no pierde cuándo se cargó
    q.nombre = o.nombre.substring (0, 80);
    q.genero = o.genero.substring (0, 40).trim();
    q.bpmAMano = o.bpmAMano && o.bpm > 0.0f;
    q.bpm = q.bpmAMano ? juce::jlimit (0.0f, 400.0f, o.bpm) : q.bpmMedido;   // «el que encontró solo»: vuelve al medido
    if (o.tonoAMano) { q.tono = juce::jlimit (-1, 11, o.tono); q.tonoClaro = 0.0f; q.tonoAMano = true; }
    else if (q.tonoAMano) { q.tonoAMano = false; q.medirTono(); }   // se lo vuelve a buscar en sus notas
    return a.replaceWithText (aTexto (q));
}

bool Objetivos::borrarDeBiblioteca (const Objetivo& o)
{
    const juce::File a (o.archivo);
    // solo un archivo .json de una de las dos carpetas de SKZ GRAVITY
    if (o.archivo.isEmpty() || ! a.existsAsFile() || a.getFileExtension().toLowerCase() != ".json") return false;
    if (a.getParentDirectory() != carpetaReferencias() && a.getParentDirectory() != carpetaObjetivos()) return false;
    // en las pruebas (con su carpeta aparte) se borra y listo: a la papelera del usuario no va nada
    if (juce::SystemStats::getEnvironmentVariable ("SKZ_GRAVITY_CARPETA", {}).isNotEmpty()) return a.deleteFile();
    return a.moveToTrash() || ! a.existsAsFile();
}

void Objetivos::agregarDeBiblioteca (const Objetivo& o)
{
    std::lock_guard<std::mutex> l (llave);
    auto copia = o;
    if (copia.grupo != "propio") copia.grupo = "referencia";   // en la lista de estilos va con su título: «De tus referencias»
    for (auto& q : lista) if (q.id == o.id) { const auto grupo = q.grupo; q = copia; q.grupo = grupo; return; }   // ya estaba: con los datos de ahora
    deProyecto.push_back (copia);
    lista.push_back (copia);
}

std::vector<Objetivo> Objetivos::referenciasGuardadas()
{
    auto archivos = carpetaReferencias().findChildFiles (juce::File::findFiles, false, "*.json");
    std::sort (archivos.begin(), archivos.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
    std::vector<Objetivo> lista;
    for (const auto& a : archivos)
    {
        Objetivo o;
        if (lista.size() >= 40 || a.getSize() >= 400000 || ! leer (juce::JSON::parse (a), o)) continue;
        if (o.id.isEmpty()) o.id = "ref-" + a.getFileNameWithoutExtension();
        o.grupo = "referencia";
        lista.push_back (o);
    }
    return lista;
}

bool pareceStem (const Objetivo& ref, const Objetivo& base)
{
    float lo = 1.0e9f, hi = -1.0e9f;
    for (int i = 0; i < NZ; ++i)
    {
        const float d = ref.z[(size_t) i] - base.z[(size_t) i];
        lo = std::min (lo, d);
        hi = std::max (hi, d);
    }
    return hi - lo > STEM_DB;
}

Objetivo componer (const Objetivo& base, const RefsZona& refs)
{
    Objetivo o = base;
    bool alguna = false;
    for (const auto& r : refs) alguna = alguna || r.hay;
    if (! alguna) return o;
    o.tAlinea = base.paraAlinear();
    o.hayAlinea = true;
    auto pot = [] (float db) { return std::pow (10.0, (double) db / 10.0); };
    auto en = [] (double a, double b) { return (float) (10.0 * std::log10 ((a + 1e-30) / (b + 1e-30))); };
    auto juntas = [&refs] (int i, int j)   // dos zonas puestas juntas, con la misma referencia
    {
        const auto& a = refs[(size_t) i];
        const auto& b = refs[(size_t) j];
        return a.hay && b.hay && a.nivel == b.nivel && a.grupo == b.grupo && a.o.id == b.o.id;
    };
    // 1. Cuánto hay que correr cada referencia para ponerla a la altura del objetivo:
    //    · con su volumen: se alinea «en el medio», igual que una mezcla contra el objetivo;
    //    · solo la forma: la energía de la zona (o de las zonas puestas juntas) queda la que tenía el objetivo.
    std::array<float, NZ> k {}, kz {};
    for (int i = 0; i < NZ; ++i)
    {
        const auto& r = refs[(size_t) i];
        if (! r.hay) continue;
        if (r.nivel) { k[(size_t) i] = kz[(size_t) i] = desplazamiento (base.t, r.o.t); continue; }
        double eb = 0.0, er = 0.0, zb = 0.0, zr = 0.0;
        for (int j = 0; j < NZ; ++j) if (juntas (i, j)) { zb += pot (base.z[(size_t) j]); zr += pot (r.o.z[(size_t) j]); }
        for (int b = 0; b < NB; ++b)
            if (const int j = zonaDeBanda()[(size_t) b]; j >= 0 && juntas (i, j)) { eb += pot (base.t[(size_t) b]); er += pot (r.o.t[(size_t) b]); }
        k[(size_t) i] = en (eb, er);
        kz[(size_t) i] = en (zb, zr);
    }
    // 2. Lo que cada zona le cambia a la curva (dB por banda), con tope: un hueco de un stem no arma un pozo en el objetivo.
    std::array<Curva, NZ> d {};
    for (int i = 0; i < NZ; ++i)
    {
        const auto& r = refs[(size_t) i];
        if (! r.hay) continue;
        const float tope = r.nivel ? REF_NIVEL_MAX : REF_FORMA_MAX;
        for (int b = 0; b < NB; ++b) d[(size_t) i][(size_t) b] = juce::jlimit (-tope, tope, r.o.t[(size_t) b] + k[(size_t) i] - base.t[(size_t) b]);
    }
    auto total = [&]
    {
        Curva t = base.t;
        for (int b = 0; b < NB; ++b)
        {
            double suma = 0.0;
            for (int i = 0; i < NZ; ++i) if (refs[(size_t) i].hay) suma += (double) ventanaZona (i, b) * d[(size_t) i][(size_t) b];
            t[(size_t) b] += (float) suma;
        }
        return t;
    };
    // «solo la forma»: con el tope y los bordes, la energía se corre unas décimas; se vuelve a poner en su lugar
    for (int vuelta = 0; vuelta < 3; ++vuelta)
    {
        const Curva t = total();
        for (int i = 0; i < NZ; ++i)
        {
            if (! refs[(size_t) i].hay || refs[(size_t) i].nivel) continue;
            bool primera = true;
            for (int j = 0; j < i; ++j) primera = primera && ! juntas (i, j);
            if (! primera) continue;
            double eb = 0.0, ec = 0.0;
            for (int b = 0; b < NB; ++b)
                if (const int j = zonaDeBanda()[(size_t) b]; j >= 0 && juntas (i, j)) { eb += pot (base.t[(size_t) b]); ec += pot (t[(size_t) b]); }
            const float c = en (eb, ec);
            for (int j = 0; j < NZ; ++j)
                if (juntas (i, j))
                    for (int b = 0; b < NB; ++b) d[(size_t) j][(size_t) b] = juce::jlimit (-REF_FORMA_MAX, REF_FORMA_MAX, d[(size_t) j][(size_t) b] + c);
        }
    }
    // 3. Las curvas: el total, el centro, los costados y la franja
    for (int b = 0; b < NB; ++b)
    {
        double dt = 0.0, dm = 0.0, ds = 0.0, dsd = 0.0;
        for (int i = 0; i < NZ; ++i)
        {
            const auto& r = refs[(size_t) i];
            if (! r.hay) continue;
            const double w = ventanaZona (i, b);
            if (w <= 0.0) continue;
            const float di = d[(size_t) i][(size_t) b];
            dt += w * di;
            if (r.nivel)
            {
                // un tema entero trae su centro y sus costados (los costados de un tema mono no bajan más de 60 dB del total)
                const float corre = base.t[(size_t) b] + di - r.o.t[(size_t) b], piso = r.o.t[(size_t) b] - 60.0f;
                dm += w * (std::max (r.o.m[(size_t) b], piso) + corre - base.m[(size_t) b]);
                ds += w * (std::max (r.o.s[(size_t) b], piso) + corre - base.s[(size_t) b]);
            }
            else { dm += w * di; ds += w * di; }   // de un stem, el reparto entre centro y costados queda el del objetivo
            dsd += w * (r.o.sd[(size_t) b] - base.sd[(size_t) b]);
        }
        o.t[(size_t) b] = base.t[(size_t) b] + (float) dt;
        o.m[(size_t) b] = base.m[(size_t) b] + (float) dm;
        o.s[(size_t) b] = base.s[(size_t) b] + (float) ds;
        o.sd[(size_t) b] = std::max (0.8f, base.sd[(size_t) b] + (float) dsd);
    }
    // 4. La energía de cada zona (lo que comparan las columnas, REF y los seteos)
    for (int i = 0; i < NZ; ++i)
    {
        const auto& r = refs[(size_t) i];
        if (! r.hay) continue;
        const float tope = r.nivel ? REF_NIVEL_MAX : REF_FORMA_MAX;
        o.z[(size_t) i] = base.z[(size_t) i] + juce::jlimit (-tope, tope, r.o.z[(size_t) i] + kz[(size_t) i] - base.z[(size_t) i]);
        if (r.nivel) o.zsd[(size_t) i] = r.o.zsd[(size_t) i];
    }
    return o;
}

juce::String Objetivos::agregarDeTemas (const juce::String& nombre, const std::vector<MedidaTema>& temas)
{
    if (temas.empty()) return {};
    const auto o = deTemas (nombre, temas);
    const auto id = guardarPropio (o);
    if (id.isNotEmpty()) recargarPropios();
    return id;
}

juce::String Objetivos::agregarDeTexto (const juce::String& json)
{
    Objetivo o;
    if (! leer (juce::JSON::parse (json), o)) return {};
    o.id = "propio-" + juce::String (juce::Time::currentTimeMillis());
    const auto id = guardarPropio (o);
    if (id.isNotEmpty()) recargarPropios();
    return id;
}

// Un tema entero, de punta a punta: la curva del centro y de los costados (promedio de los cuadros fuertes: hasta 15 dB debajo
// del 90 % más fuerte, así un break o un silencio no la corren) y los LUFS integrados (BS.1770, compuertas de −70 y −10).
bool Objetivos::medirTema (juce::AudioFormatReader& lector, MedidaTema& r, const std::atomic<bool>& cortar, std::atomic<float>& avance)
{
    const double sr = lector.sampleRate;
    if (sr < 8000.0 || lector.lengthInSamples < (juce::int64) (sr * 2.0)) return false;
    const int orden = ordenFFT (sr), N = 1 << orden, hop = N / 2, nbins = N / 2;
    juce::dsp::FFT fft (orden);
    std::vector<float> ventana ((size_t) N), l ((size_t) N, 0.0f), rr ((size_t) N, 0.0f), datos ((size_t) N * 2);
    for (int i = 0; i < N; ++i)   // Blackman, la misma del analizador en vivo
        ventana[(size_t) i] = (float) (0.42 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / (N - 1)) + 0.08 * std::cos (4.0 * juce::MathConstants<double>::pi * i / (N - 1)));
    const auto pasos = planFFT (sr / N, nbins);
    std::vector<double> pM ((size_t) nbins), pS ((size_t) nbins);
    struct Cuadro { double tot; std::array<double, NB> m, s; };
    std::vector<Cuadro> cuadros;
    cuadros.reserve ((size_t) (lector.lengthInSamples / hop + 2));

    // loudness: K de BS.1770 y bloques de 100 ms
    Biquad kp[2], kr[2];
    for (int c = 0; c < 2; ++c) { kp[c].poner (kPre (sr)); kr[c].poner (kRlb (sr)); }
    const int sub = (int) std::round (sr * 0.1);
    std::vector<double> sub100;
    double acum = 0; int enSub = 0;
    // el tempo: cada 4 ms, cuánto suena en los graves (hasta unos 150 Hz) y en todo
    const int pasoT = std::max (1, (int) std::round (sr / TEMPO_CUADROS));
    const double kGraves = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 150.0 / sr);
    double g1 = 0, g2 = 0, eGraves = 0, eTodo = 0; int enT = 0;
    std::vector<float> suenaGraves, suenaTodo;
    suenaGraves.reserve ((size_t) (lector.lengthInSamples / pasoT + 2));
    suenaTodo.reserve ((size_t) (lector.lengthInSamples / pasoT + 2));

    juce::AudioBuffer<float> buf (2, hop);
    const juce::int64 total = lector.lengthInSamples;
    int llenas = 0;
    for (juce::int64 pos = 0; pos < total; pos += hop)
    {
        if (cortar.load()) return false;
        const int n = (int) std::min<juce::int64> (hop, total - pos);
        buf.clear();
        lector.read (&buf, 0, n, pos, true, true);
        const float* a = buf.getReadPointer (0);
        const float* b = buf.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const double x0 = kr[0] (kp[0] (a[i])), x1 = kr[1] (kp[1] (b[i]));
            acum += x0 * x0 + x1 * x1;
            if (++enSub == sub) { sub100.push_back (acum / sub); acum = 0; enSub = 0; }
            const double mono = 0.5 * ((double) a[i] + (double) b[i]);
            g1 += kGraves * (mono - g1);
            g2 += kGraves * (g1 - g2);
            eGraves += g2 * g2;
            eTodo += mono * mono;
            if (++enT == pasoT)
            {
                suenaGraves.push_back ((float) std::sqrt (eGraves / pasoT));
                suenaTodo.push_back ((float) std::sqrt (eTodo / pasoT));
                eGraves = eTodo = 0;
                enT = 0;
            }
        }
        // corre la ventana y suma lo nuevo
        std::memmove (l.data(), l.data() + hop, sizeof (float) * (size_t) (N - hop));
        std::memmove (rr.data(), rr.data() + hop, sizeof (float) * (size_t) (N - hop));
        for (int i = 0; i < hop; ++i) { l[(size_t) (N - hop + i)] = i < n ? a[i] : 0.0f; rr[(size_t) (N - hop + i)] = i < n ? b[i] : 0.0f; }
        llenas += hop;
        if (llenas < N || n < hop) { avance = (float) ((double) pos / (double) total); continue; }
        Cuadro q {};
        for (int canal = 0; canal < 2; ++canal)
        {
            std::fill (datos.begin(), datos.end(), 0.0f);
            for (int i = 0; i < N; ++i)
                datos[(size_t) i] = (canal == 0 ? (l[(size_t) i] + rr[(size_t) i]) : (l[(size_t) i] - rr[(size_t) i])) * 0.5f * ventana[(size_t) i];
            fft.performRealOnlyForwardTransform (datos.data(), true);
            auto& p = canal == 0 ? pM : pS;
            for (int k = 0; k < nbins; ++k)
            {
                const double re = datos[(size_t) (2 * k)], im = datos[(size_t) (2 * k + 1)];
                p[(size_t) k] = re * re + im * im;
                q.tot += p[(size_t) k];
            }
            potenciaBandas (p.data(), pasos, canal == 0 ? q.m.data() : q.s.data());
        }
        cuadros.push_back (q);
        avance = (float) ((double) pos / (double) total);
    }
    if (cuadros.size() < 4) return false;
    std::vector<double> orden2;
    for (auto& c : cuadros) orden2.push_back (c.tot);
    std::sort (orden2.begin(), orden2.end());
    const double ref = orden2[(size_t) std::floor (0.9 * (double) (orden2.size() - 1))], umbral = ref * std::pow (10.0, -1.5);
    std::array<double, NB> sm {}, ss {};
    int k = 0;
    for (auto& c : cuadros)
        if (c.tot >= umbral && c.tot > 0)
        {
            for (int i = 0; i < NB; ++i) { sm[(size_t) i] += c.m[(size_t) i]; ss[(size_t) i] += c.s[(size_t) i]; }
            ++k;
        }
    if (k == 0) return false;
    for (int i = 0; i < NB; ++i)
    {
        r.m[(size_t) i] = (float) (10.0 * std::log10 (sm[(size_t) i] / k + 1e-30));
        r.s[(size_t) i] = (float) (10.0 * std::log10 (ss[(size_t) i] / k + 1e-30));
    }
    r.cuadros = k;
    r.duracion = (double) total / sr;
    r.bpm = tempoDe (suenaGraves, suenaTodo, sr / pasoT);
    // LUFS integrados: bloques de 400 ms que avanzan de a 100 ms
    std::vector<double> bloques;
    for (size_t i = 3; i < sub100.size(); ++i) bloques.push_back ((sub100[i] + sub100[i - 1] + sub100[i - 2] + sub100[i - 3]) / 4.0);
    auto lufsDe = [] (double z) { return -0.691 + 10.0 * std::log10 (z + 1e-20); };
    double s1 = 0; int n1 = 0;
    for (double z : bloques) if (lufsDe (z) > -70.0) { s1 += z; ++n1; }
    if (n1 > 0)
    {
        const double rel = lufsDe (s1 / n1) - 10.0;
        double s2 = 0; int n2 = 0;
        for (double z : bloques) if (lufsDe (z) > -70.0 && lufsDe (z) > rel) { s2 += z; ++n2; }
        if (n2 > 0) r.lufsI = (float) lufsDe (s2 / n2);
    }
    // el volumen de la parte fuerte: de todas las ventanas de 3 s (corto plazo), la que deja al 95 % debajo
    std::vector<double> cortos;
    for (size_t i = 29; i < sub100.size(); ++i)
    {
        double z = 0;
        for (size_t q = i - 29; q <= i; ++q) z += sub100[q];
        if (lufsDe (z / 30.0) > -70.0) cortos.push_back (lufsDe (z / 30.0));
    }
    if (cortos.size() >= 10)
    {
        std::sort (cortos.begin(), cortos.end());
        r.lufsFuerte = (float) cortos[(size_t) std::floor (0.95 * (double) (cortos.size() - 1))];
    }
    avance = 1.0f;
    return true;
}
} // namespace grav
