#include "Motor.h"

namespace grav
{
namespace
{
    // las tres formas de deformar (u ya viene normalizada: su nivel medio ronda 1/3)
    inline float forma (int tipo, float d, float u, float k0)
    {
        if (tipo == 0) return tanhRapida (d * (u + 0.4f)) - k0;                    // pares: cálido
        if (tipo == 1) return tanhRapida (d * u);                                  // impares: filoso
        return tanhRapida (d * u) + 0.8f * std::sqrt (u * u + 1.0e-2f);            // mezcla (la esquina va redondeada: con la esquina viva aparecían frecuencias falsas en PLATOS)
    }
}

// ───────────── generador de armónicos ─────────────
void Generador::preparar (double sr, int g)
{
    const auto ba = bandaArm (g);
    nCanales = ba.mono ? 1 : 2;
    const double tope = 0.45 * sr;
    const double fa = std::min (ba.fuenteA, tope), dd = std::min (ba.destinoDe, tope), da = std::min (ba.destinoA, tope);
    for (int c = 0; c < 2; ++c)
    {
        fuenteHP[c].poner (rbj (false, sr, ba.fuenteDe, 0.7071));
        fuenteLP[c][0].poner (rbj (true, sr, fa, 0.5412)); fuenteLP[c][1].poner (rbj (true, sr, fa, 1.3066));
        destHP[c][0].poner (rbj (false, sr, dd, 0.5412)); destHP[c][1].poner (rbj (false, sr, dd, 1.3066));
        destLP[c][0].poner (rbj (true, sr, da, 0.5412)); destLP[c][1].poner (rbj (true, sr, da, 1.3066));
    }
    sobre = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) nCanales, (size_t) 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
    sobre->initProcessing ((size_t) MAXN);
    tmp.setSize (2, MAXN);
    limpiar();
}

void Generador::limpiar()
{
    for (int c = 0; c < 2; ++c)
    {
        fuenteHP[c].limpiar(); fuenteLP[c][0].limpiar(); fuenteLP[c][1].limpiar();
        destHP[c][0].limpiar(); destHP[c][1].limpiar(); destLP[c][0].limpiar(); destLP[c][1].limpiar();
    }
    if (sobre != nullptr) sobre->reset();
    tmp.clear();
}

juce::dsp::AudioBlock<float> Generador::subir (const float* const* in, int n, float norm)
{
    for (int c = 0; c < nCanales; ++c)
    {
        float* d = tmp.getWritePointer (c);
        const float* x = in[c];
        for (int i = 0; i < n; ++i) d[i] = (float) (fuenteLP[c][1] (fuenteLP[c][0] (fuenteHP[c] (x[i]))) * norm);
    }
    juce::dsp::AudioBlock<float> bloque (tmp.getArrayOfWritePointers(), (size_t) nCanales, (size_t) n);
    return sobre->processSamplesUp (bloque);
}

void Generador::deformar (juce::dsp::AudioBlock<float>& b, int tipo, float d, float c)
{
    const float k0 = tanhRapida (0.4f * d);
    for (size_t ch = 0; ch < b.getNumChannels(); ++ch)
    {
        float* x = b.getChannelPointer (ch);
        const size_t n = b.getNumSamples();
        for (size_t i = 0; i < n; ++i) x[i] = forma (tipo, d, x[i], k0) - c * x[i];
    }
}

void Generador::bajar (juce::dsp::AudioBlock<float>&, int n)
{
    juce::dsp::AudioBlock<float> bloque (tmp.getArrayOfWritePointers(), (size_t) nCanales, (size_t) n);
    sobre->processSamplesDown (bloque);
    for (int c = 0; c < nCanales; ++c)
    {
        float* d = tmp.getWritePointer (c);
        for (int i = 0; i < n; ++i) d[i] = (float) destLP[c][1] (destLP[c][0] (destHP[c][1] (destHP[c][0] (d[i]))));
    }
}

// Mide cómo responde cada generador con el tramo grabado. La energía se mide IGUAL que las zonas de la ventana (sumando el
// espectro adentro de la zona de destino, ni un Hz afuera): lo que ya había, lo que deja cada forma de deformar y cuánto se
// parecen entre sí. Con filtros comunes, cuando el sonido cae en picada (un tema apagado) se colaba lo de la zona de abajo y
// los armónicos subían más del doble de lo anunciado.
void calibrarArmonicos (const std::vector<float>& l, const std::vector<float>& r, double sr, std::array<CalibArm, NG>& sale)
{
    juce::ScopedNoDenormals sinDenormales;
    const int total = (int) std::min (l.size(), r.size());
    const PlanShape fabrica;
    std::vector<float> mono ((size_t) std::max (0, total));
    for (int i = 0; i < total; ++i) mono[(size_t) i] = 0.5f * (l[(size_t) i] + r[(size_t) i]);
    const int orden = 13, N = 1 << orden, salto = N / 2;
    juce::dsp::FFT fft (orden);
    std::vector<float> ventana ((size_t) N), fa ((size_t) N * 2), fb ((size_t) N * 2);
    for (int i = 0; i < N; ++i) ventana[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / N));
    // de dos señales (lo que había y lo nuevo), adentro de la zona: energía de cada una y el producto cruzado
    auto medir = [&] (const float* a, const float* b, int k0, int k1, double& ea, double& eb, double& cruz)
    {
        for (int ini = 0; ini + N <= total; ini += salto)
        {
            for (int i = 0; i < N; ++i) { fa[(size_t) i] = a[ini + i] * ventana[(size_t) i]; fb[(size_t) i] = b[ini + i] * ventana[(size_t) i]; }
            fft.performRealOnlyForwardTransform (fa.data(), true);
            fft.performRealOnlyForwardTransform (fb.data(), true);
            for (int k = k0; k <= k1; ++k)
            {
                const double ar = fa[(size_t) (2 * k)], ai = fa[(size_t) (2 * k + 1)], br = fb[(size_t) (2 * k)], bi = fb[(size_t) (2 * k + 1)];
                ea += ar * ar + ai * ai;
                eb += br * br + bi * bi;
                cruz += ar * br + ai * bi;
            }
        }
    };
    std::vector<float> nuevo[2];
    for (int g = 0; g < NG; ++g)
    {
        auto& cal = sale[(size_t) g];
        cal = CalibArm();
        if (total < (int) sr) continue;   // menos de un segundo grabado: no alcanza
        Generador gen;
        gen.preparar (sr, g);
        const int nc = gen.canales();
        const float* fuente[2] { nc == 1 ? mono.data() : l.data(), r.data() };
        const float d = fabrica.armFuerza[(size_t) g];
        const float k0f = tanhRapida (0.4f * d);
        // una pasada por el tramo: en cada trozo se llama a «hacer» con el bloque subido de muestras
        auto pasada = [&] (float norm, auto&& hacer)
        {
            gen.limpiar();
            for (int i = 0; i < total; i += Generador::MAXN)
            {
                const int n = std::min (Generador::MAXN, total - i);
                const float* in[2] { fuente[0] + i, fuente[1] + i };
                auto b = gen.subir (in, n, norm);
                hacer (b, n, i);
            }
        };
        // 1) el nivel de lo que alimenta al generador
        double suu = 0.0;
        pasada (1.0f, [&] (juce::dsp::AudioBlock<float>& b, int, int)
        {
            for (size_t ch = 0; ch < b.getNumChannels(); ++ch) { const float* x = b.getChannelPointer (ch); for (size_t k = 0; k < b.getNumSamples(); ++k) suu += (double) x[k] * x[k]; }
        });
        const double rms = std::sqrt (suu / ((double) total * 4.0 * nc));
        if (rms < 1.0e-6) continue;       // ahí abajo no hay nada de donde sacar armónicos
        const float norm = (float) (1.0 / (3.0 * rms));
        // 2) cuánto de lo deformado es «lo mismo que entró» (se va a restar: queda solo lo nuevo)
        double sfu[3] {}, s2 = 0.0;
        pasada (norm, [&] (juce::dsp::AudioBlock<float>& b, int, int)
        {
            for (size_t ch = 0; ch < b.getNumChannels(); ++ch)
            {
                const float* x = b.getChannelPointer (ch);
                for (size_t k = 0; k < b.getNumSamples(); ++k)
                {
                    const float u = x[k];
                    s2 += (double) u * u;
                    for (int t = 0; t < 3; ++t) sfu[t] += (double) forma (t, d, u, k0f) * u;
                }
            }
        });
        // 3) lo que deja cada forma en la zona de destino, medido en el espectro
        const auto ba = bandaArm (g);
        const double bin = sr / N;
        const int k0 = juce::jlimit (1, N / 2 - 1, (int) std::ceil (ba.destinoDe / bin)), k1 = juce::jlimit (k0, N / 2 - 1, (int) std::floor (std::min (ba.destinoA, 0.49 * sr) / bin - 1.0e-9));
        for (int c = 0; c < nc; ++c) nuevo[c].assign ((size_t) total, 0.0f);
        bool alguno = false;
        for (int t = 0; t < 3; ++t)
        {
            cal.c[t] = (float) (sfu[t] / s2);
            pasada (norm, [&] (juce::dsp::AudioBlock<float>& b, int n, int i)
            {
                Generador::deformar (b, t, d, cal.c[t]);
                gen.bajar (b, n);
                for (int c = 0; c < nc; ++c) std::copy (gen.salida (c), gen.salida (c) + n, nuevo[c].begin() + i);
            });
            double ea = 0.0, eb = 0.0, cruz = 0.0;
            for (int c = 0; c < nc; ++c) medir (fuente[c], nuevo[c].data(), k0, k1, ea, eb, cruz);
            cal.eDest = (float) ea;
            cal.eGen[t] = (float) eb;
            cal.cruz[t] = (float) cruz;
            alguno = alguno || eb > 0.0;
        }
        cal.rms = (float) rms;
        cal.hay = alguno && cal.eDest > 0.0f;
    }
}

// ───────────── detector de drop y break ─────────────
void Detector::preparar (double sr_)
{
    sr = sr_;
    orden = sr <= 50000.0 ? 13 : 14;
    N = 1 << orden;
    hop = N / 2;
    fft = std::make_unique<juce::dsp::FFT> (orden);
    ventana.resize ((size_t) N);
    for (int i = 0; i < N; ++i) ventana[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / N));
    anillo.assign ((size_t) N, 0.0f);
    datos.assign ((size_t) N * 2, 0.0f);
    const double bin = sr / N;
    for (int b = 0; b < NP; ++b)
    {
        const double f = 40.0 * std::pow (2.0, b / 3.0);
        int k0 = (int) std::ceil (f * std::pow (2.0, -1.0 / 6.0) / bin), k1 = (int) std::floor (f * std::pow (2.0, 1.0 / 6.0) / bin);
        if (k1 < k0) k0 = k1 = (int) std::lround (f / bin);
        bandas[(size_t) b] = { juce::jlimit (1, N / 2 - 1, k0), juce::jlimit (1, N / 2 - 1, k1) };
    }
    limpiar();
}

void Detector::limpiar()
{
    std::fill (anillo.begin(), anillo.end(), 0.0f);
    pos = desde = 0;
    hayViva = false;
    elegido = candidato = 0;
    tiempoCandidato = 0.0;
    maxTot = 0.0;
}

void Detector::alimentar (const float* l, const float* r, int n, const PlanParte* drop, const PlanParte* brk)
{
    for (int i = 0; i < n; ++i)
    {
        anillo[(size_t) pos] = 0.5f * (l[i] + r[i]);
        pos = (pos + 1) & (N - 1);
        if (++desde >= hop) { desde = 0; cuadro (drop, brk); }
    }
}

void Detector::cuadro (const PlanParte* drop, const PlanParte* brk)
{
    for (int i = 0; i < N; ++i) datos[(size_t) i] = anillo[(size_t) ((pos + i) & (N - 1))] * ventana[(size_t) i];
    fft->performRealOnlyForwardTransform (datos.data(), true);
    std::array<double, NP> p {};
    double tot = 0.0;
    for (int b = 0; b < NP; ++b)
    {
        double s = 0.0;
        for (int k = bandas[(size_t) b].k0; k <= bandas[(size_t) b].k1; ++k)
        {
            const double re = datos[(size_t) (2 * k)], im = datos[(size_t) (2 * k + 1)];
            s += re * re + im * im;
        }
        p[(size_t) b] = s;
        tot += s;
    }
    const double dt = hop / sr;
    const bool sonido = tot > 1.0e-11 * (double) N * (double) N;
    if (tot > maxTot) maxTot = tot; else maxTot *= std::exp (-dt / 20.0);
    const bool fuerte = sonido && tot > maxTot * 0.0316;
    if (juntando && fuerte) { for (int b = 0; b < NP; ++b) acum[(size_t) b] += p[(size_t) b]; ++nAcum; }
    if (! sonido) return;
    // Dos promedios de lo que suena: uno lento (1,2 s) y uno rápido (0,25 s). Para ENTRAR al drop se mira el rápido y alcanza
    // con un cuarto de segundo (el bombo tiene que encontrar su corrección enseguida); para salir al break, el lento y 0,8 s
    // (si tarda, no pasa nada: la corrección del drop sobre un break casi no tiene qué mover).
    const double kl = hayViva ? 1.0 - std::exp (-dt / 1.2) : 1.0, kr = hayViva ? 1.0 - std::exp (-dt / 0.25) : 1.0;
    for (int b = 0; b < NP; ++b)
    {
        const double v = 10.0 * std::log10 (p[(size_t) b] + 1.0e-30);
        viva[(size_t) b] += (v - viva[(size_t) b]) * kl;
        rapida[(size_t) b] += (v - rapida[(size_t) b]) * kr;
    }
    hayViva = true;
    if (drop == nullptr || brk == nullptr || ! drop->hayPerfil || ! brk->hayPerfil) return;
    // A cuál se parece: la diferencia con cada huella, sin contar el volumen (se le saca la mediana).
    const auto& ahora = elegido == 1 ? rapida : viva;
    auto distancia = [&ahora] (const PlanParte& q)
    {
        std::array<double, NP> d {}, o {};
        for (int b = 0; b < NP; ++b) d[(size_t) b] = o[(size_t) b] = ahora[(size_t) b] - q.perfil[(size_t) b];
        std::nth_element (o.begin(), o.begin() + NP / 2, o.end());
        const double med = o[(size_t) (NP / 2)];
        double s = 0.0;
        for (int b = 0; b < NP; ++b) s += std::abs (d[(size_t) b] - med);
        return s / NP;
    };
    const double dd = distancia (*drop), db = distancia (*brk);
    int quiere = elegido;
    if (dd + 0.3 < db) quiere = 0;
    else if (db + 0.3 < dd) quiere = 1;
    if (quiere == elegido) { candidato = elegido; tiempoCandidato = 0.0; return; }
    if (quiere != candidato) { candidato = quiere; tiempoCandidato = 0.0; }
    tiempoCandidato += dt;
    if (tiempoCandidato >= (quiere == 0 ? 0.25 : 0.8))
    {
        elegido = quiere;
        tiempoCandidato = 0.0;
        if (quiere == 0) viva = rapida;   // el lento arranca desde lo que suena ahora (si no, volvería enseguida al break)
    }
}

bool Detector::huella (std::array<float, NP>& perfil) const
{
    if (nAcum < 8) return false;
    for (int b = 0; b < NP; ++b) perfil[(size_t) b] = (float) (10.0 * std::log10 (acum[(size_t) b] / nAcum + 1.0e-30));
    return true;
}

// ───────────── el motor ─────────────
void Motor::preparar (double sr_)
{
    sr = sr_ > 0.0 ? sr_ : 48000.0;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < NC; ++i)
        {
            auto& cm = campanas[c][(size_t) i];
            baseCampana (i, sr, cm.cosw, cm.alfa, cm.vale);
            cm.g = 0.0f; cm.identidad = true; cm.rampa = false; cm.f.limpiar();
        }
    kG = (float) (1.0 - std::exp (-(double) TROZO / (sr * 0.05)));
    kW = (float) (1.0 - std::exp (-(double) TROZO / (sr * 0.3)));
    kWr = (float) (1.0 - std::exp (-(double) TROZO / (sr * 0.12)));   // hacia el drop pasa más rápido
    kE = 1.0 - std::exp (-1.0 / (sr * 0.008));
    for (int g = 0; g < NG; ++g) generadores[(size_t) g].preparar (sr, g);
    detector.preparar (sr);
    for (auto& s : seco) s.assign ((size_t) MAXBLOQUE, 0.0f);
    const auto largo = (size_t) (sr * SEG_GRABAR);
    if (grabL.size() != largo && ! grabL.empty()) { grabL.assign (largo, 0.0f); grabR.assign (largo, 0.0f); }
    grabando = false; pedidoGrabar = false; pedidoParar = false;
    limpiar();
}

void Motor::limpiar()
{
    for (auto& fila : campanas) for (auto& cm : fila) { cm.f.limpiar(); cm.g = 0.0f; cm.identidad = true; cm.rampa = false; }
    for (auto& g : generadores) g.limpiar();
    armGan.fill (0.0f); armActivo.fill (false); hayArm = false;
    detector.limpiar();
    w = 0.0f; agDb = 0.0f; agLin = 1.0f;
    desde = 0;
    fresco = true;   // en el primer bloque las ganancias se ponen de una (sin rampa): así una exportación arranca ya asentada
}

void Motor::ponerPlan (const PlanShape& p)
{
    const juce::SpinLock::ScopedLockType l (llavePlan);
    pendiente = p;
    hayPendiente = true;
}

void Motor::tomarPlan()
{
    if (! hayPendiente.load()) return;
    const juce::SpinLock::ScopedTryLockType l (llavePlan);
    if (! l.isLocked()) return;
    plan = pendiente;
    hayPendiente = false;
    planNuevo = true;   // en el próximo trozo se ve si ahora hay algo que hacer
}

void Motor::ajustar (bool deUna)
{
    int pa = 0, pb = 0;
    float wObj = 0.0f;
    if (plan.partes)
    {
        const bool hd = plan.parte[1].hay, hb = plan.parte[2].hay;
        if (hd && hb) { pa = 1; pb = 2; wObj = detector.elegido == 1 ? 1.0f : 0.0f; }
        else pa = pb = hb ? 2 : 1;
    }
    w = deUna ? wObj : w + (wObj - w) * (wObj < w ? kWr : kW);
    if (std::abs (wObj - w) < 1.0e-4f) w = wObj;
    pesoBreak.store (pa == pb ? (pa == 2 ? 1.0f : 0.0f) : w, std::memory_order_relaxed);
    const auto& A = plan.parte[pa];
    const auto& B = plan.parte[pb];
    const float wa = A.hay ? 1.0f - w : 0.0f, wb = B.hay ? w : 0.0f;
    bool algo = false;
    for (int c = 0; c < 2; ++c)
    {
        const auto& ga = c == 0 ? A.gM : A.gS;
        const auto& gb = c == 0 ? B.gM : B.gS;
        for (int i = 0; i < NC; ++i)
        {
            auto& cm = campanas[c][(size_t) i];
            if (! cm.vale) continue;
            if (cm.rampa)   // la rampa del trozo anterior termina justo en su destino
            {
                cm.f.poner (cm.hasta);
                cm.rampa = false;
                if (cm.g == 0.0f) { cm.identidad = true; cm.f.limpiar(); }
            }
            const float obj = ga[(size_t) i] * wa + gb[(size_t) i] * wb;
            if (cm.g != obj)
            {
                float g = deUna ? obj : cm.g + (obj - cm.g) * kG;
                if (std::abs (obj - g) < 0.0005f) g = obj;
                if (deUna)
                {
                    cm.f.limpiar();
                    cm.identidad = g == 0.0f;
                    if (! cm.identidad) cm.f.poner (coefCampana (cm.cosw, cm.alfa, g));
                }
                else
                {
                    if (cm.identidad) { cm.f.poner (coefCampana (cm.cosw, cm.alfa, 0.0)); cm.f.limpiar(); cm.identidad = false; }
                    cm.hasta = coefCampana (cm.cosw, cm.alfa, g);
                    const double ahora[5] { cm.f.b0, cm.f.b1, cm.f.b2, cm.f.a1, cm.f.a2 };
                    for (size_t q = 0; q < 5; ++q) cm.paso[q] = (cm.hasta[q] - ahora[q]) / (double) TROZO;
                    cm.rampa = true;
                }
                cm.g = g;
            }
            algo = algo || ! cm.identidad;
        }
    }
    const float agObj = A.autoGain * wa + B.autoGain * wb;
    if (agDb != agObj)
    {
        agDb = deUna ? agObj : agDb + (agObj - agDb) * kG;
        if (std::abs (agObj - agDb) < 0.0005f) agDb = agObj;
        agLin = std::pow (10.0f, agDb / 20.0f);
    }
    algo = algo || agDb != 0.0f;
    hayArm = false;
    for (int g = 0; g < NG; ++g)
    {
        const auto i = (size_t) g;
        const float ga = A.armGan[i] * wa, gb = B.armGan[i] * wb, obj = ga + gb;
        if (armGan[i] != obj)
        {
            armGan[i] = deUna ? obj : armGan[i] + (obj - armGan[i]) * kG;
            if (std::abs (obj - armGan[i]) < 1.0e-7f + 1.0e-3f * std::abs (obj)) armGan[i] = obj;
        }
        // el nivel de referencia y lo que se resta: de la parte que tiene armónicos (si las dos, mezclados)
        const bool ha = A.armGan[i] != 0.0f, hb = B.armGan[i] != 0.0f;
        const float pa_ = ha && hb ? 1.0f - w : (ha ? 1.0f : 0.0f);
        armNorm[i] = A.armNorm[i] * pa_ + B.armNorm[i] * (1.0f - pa_);
        armC[i] = A.armC[i] * pa_ + B.armC[i] * (1.0f - pa_);
        const bool act = armGan[i] != 0.0f;   // puede ser negativa: lo nuevo se suma dado vuelta cuando así es como suma
        if (! act && armActivo[i]) generadores[i].limpiar();
        armActivo[i] = act;
        hayArm = hayArm || act;
    }
    hayAlgo = algo || hayArm;
    planNuevo = false;
}

bool Motor::procesar (float* l, float* r, int n)
{
    tomarPlan();
    if (pedidoLimpiar.exchange (false)) limpiar();
    if (pedidoGrabar.exchange (false)) { grabPos = grabLlenas = 0; detector.empezarHuella(); grabando = true; }
    if (pedidoParar.exchange (false)) { detector.pararHuella(); grabando = false; }
    if (fresco) { ajustar (true); desde = 0; }
    const bool graba = grabando.load (std::memory_order_relaxed) && ! grabL.empty();
    const bool dos = plan.partes && plan.parte[1].hay && plan.parte[2].hay;
    // Sin nada que hacer, «con SHAPE» es lo mismo que «sin»: sale lo seco.
    const int pedida = escucha.load (std::memory_order_relaxed);
    const int esc = (! hayAlgo && pedida == 0) ? 1 : pedida;
    auto objetivos = [&] (double* o)
    {
        if (esc == 0) { o[0] = agLin; o[1] = 0.0; o[2] = agLin; }
        else if (esc == 1) { o[0] = 0.0; o[1] = 1.0; o[2] = 0.0; }
        else if (esc == 2) { o[0] = 1.0; o[1] = -1.0; o[2] = 1.0; }
        else { o[0] = 0.0; o[1] = 0.0; o[2] = 1.0; }
    };
    if (fresco) objetivos (pesos);
    fresco = false;
    auto alimentar = [&] (const float* dl, const float* dr, int k)
    {
        if (graba || dos) detector.alimentar (dl, dr, k, dos ? &plan.parte[1] : nullptr, dos ? &plan.parte[2] : nullptr);
        if (graba)
            for (int j = 0; j < k; ++j)
            {
                grabL[(size_t) grabPos] = dl[j]; grabR[(size_t) grabPos] = dr[j];
                if (++grabPos >= (int) grabL.size()) grabPos = 0;
                if (grabLlenas < (int) grabL.size()) ++grabLlenas;
            }
    };
    const bool secoQuieto = esc == 1 && pesos[0] == 0.0 && pesos[1] == 1.0 && pesos[2] == 0.0;
    if (! hayAlgo && secoQuieto && ! planNuevo)
    {
        alimentar (l, r, n);
        desde = (desde + n) % TROZO;
        return false;   // el audio no se toca
    }
    std::memcpy (seco[0].data(), l, sizeof (float) * (size_t) n);
    std::memcpy (seco[1].data(), r, sizeof (float) * (size_t) n);
    bool cambio = false;
    for (int i = 0; i < n;)
    {
        if (desde == 0) ajustar (false);
        const int k = std::min (n - i, TROZO - desde);
        const float* dl = seco[0].data() + i;
        const float* dr = seco[1].data() + i;
        alimentar (dl, dr, k);
        // el ecualizador: centro y costados, campana por campana
        for (int j = 0; j < k; ++j) { tm[j] = 0.5 * ((double) dl[j] + dr[j]); ts[j] = 0.5 * ((double) dl[j] - dr[j]); }
        for (int c = 0; c < 2; ++c)
        {
            double* x = c == 0 ? tm : ts;
            for (auto& cm : campanas[c])
                if (! cm.identidad)
                {
                    Biquad f = cm.f;
                    if (cm.rampa)
                    {
                        const double p0 = cm.paso[0], p1 = cm.paso[1], p2 = cm.paso[2], p3 = cm.paso[3], p4 = cm.paso[4];
                        for (int j = 0; j < k; ++j) { f.b0 += p0; f.b1 += p1; f.b2 += p2; f.a1 += p3; f.a2 += p4; x[j] = f (x[j]); }
                    }
                    else for (int j = 0; j < k; ++j) x[j] = f (x[j]);
                    cm.f = f;
                }
        }
        for (int j = 0; j < k; ++j) { wetL[j] = (float) (tm[j] + ts[j]); wetR[j] = (float) (tm[j] - ts[j]); }
        // los armónicos: se sacan de lo ya ecualizado y se suman aparte
        if (hayArm)
        {
            for (int j = 0; j < k; ++j) { monoF[j] = (float) tm[j]; armL[j] = armR[j] = 0.0f; }
            for (int g = 0; g < NG; ++g)
            {
                const auto ig = (size_t) g;
                if (! armActivo[ig]) continue;
                auto& gen = generadores[ig];
                const bool mono = gen.canales() == 1;
                const float* in[2] { mono ? monoF : wetL, wetR };
                auto b = gen.subir (in, k, armNorm[ig]);
                Generador::deformar (b, plan.armTipo[ig], plan.armFuerza[ig], armC[ig]);
                gen.bajar (b, k);
                const float gan = armGan[ig];
                const float* o0 = gen.salida (0);
                const float* o1 = mono ? o0 : gen.salida (1);
                for (int j = 0; j < k; ++j) { armL[j] += gan * o0[j]; armR[j] += gan * o1[j]; }
            }
        }
        // la mezcla según la escucha (cambia de a poco: 8 ms)
        double obj[3];
        objetivos (obj);
        const bool quieto = esc == 1 && pesos[0] == 0.0 && pesos[1] == 1.0 && pesos[2] == 0.0;
        if (! quieto)
        {
            for (int j = 0; j < k; ++j)
            {
                for (int q = 0; q < 3; ++q) pesos[q] += (obj[q] - pesos[q]) * kE;
                const double al = hayArm ? armL[j] : 0.0f, ar = hayArm ? armR[j] : 0.0f;
                l[i + j] = (float) (pesos[0] * wetL[j] + pesos[1] * dl[j] + pesos[2] * al);
                r[i + j] = (float) (pesos[0] * wetR[j] + pesos[1] * dr[j] + pesos[2] * ar);
            }
            // cuando ya llegó (a menos de −140 dB) queda clavado: escuchando SIN, desde acá el audio no se toca más
            if (std::abs (obj[0] - pesos[0]) < 1.0e-7 && std::abs (obj[1] - pesos[1]) < 1.0e-7 && std::abs (obj[2] - pesos[2]) < 1.0e-7)
                for (int q = 0; q < 3; ++q) pesos[q] = obj[q];
            cambio = true;
        }
        i += k;
        desde = (desde + k) % TROZO;
    }
    return cambio;
}

// ───────────── aprender ─────────────
void Motor::empezarAprender()
{
    const auto largo = (size_t) (sr * SEG_GRABAR);
    if (! grabando.load() && grabL.size() != largo) { grabL.assign (largo, 0.0f); grabR.assign (largo, 0.0f); }
    pedidoParar = false;
    pedidoGrabar = true;
}

void Motor::pararAprender()
{
    horaParar = juce::Time::getMillisecondCounterHiRes();
    pedidoParar = true;
}

bool Motor::aprenderQuieto() const
{
    return (! grabando.load() && ! pedidoParar.load()) || juce::Time::getMillisecondCounterHiRes() - horaParar.load() > 300.0;
}

void Motor::retirar (std::vector<float>& l, std::vector<float>& r, std::array<float, NP>& perfil, bool& hayPerfil)
{
    const int largo = (int) grabL.size(), n = std::min (grabLlenas, largo);
    l.resize ((size_t) n); r.resize ((size_t) n);
    const int desdeDonde = n < largo ? 0 : grabPos;
    for (int i = 0; i < n; ++i)
    {
        const auto k = (size_t) ((desdeDonde + i) % std::max (1, largo));
        l[(size_t) i] = grabL[k]; r[(size_t) i] = grabR[k];
    }
    hayPerfil = detector.huella (perfil);
}
} // namespace grav
