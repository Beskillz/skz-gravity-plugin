#include "Analizador.h"

namespace grav
{
namespace
{
    // El filtro para el pico real: 4 veces más muestras con un sinc de 48 coeficientes (ventana Blackman), en cuatro fases de 12
    // (el mismo del boceto).
    std::array<std::array<float, 12>, 4> crearFir()
    {
        constexpr int N = 48;
        double h[N];
        const double fcut = 0.125, m = (N - 1) / 2.0, pi = juce::MathConstants<double>::pi;
        for (int k = 0; k < N; ++k)
        {
            const double x = k - m, s = x == 0.0 ? 2.0 * fcut : std::sin (2.0 * pi * fcut * x) / (pi * x);
            h[k] = 4.0 * s * (0.42 - 0.5 * std::cos (2.0 * pi * k / (N - 1)) + 0.08 * std::cos (4.0 * pi * k / (N - 1)));
        }
        std::array<std::array<float, 12>, 4> f {};
        for (int p = 0; p < 4; ++p)
            for (int j = 0; j < 12; ++j) f[(size_t) p][(size_t) j] = (float) h[p + 4 * j];
        return f;
    }
    inline float aDb (double x) { return (float) (10.0 * std::log10 (x + 1e-30)); }
    inline double lufsDe (double z) { return -0.691 + 10.0 * std::log10 (z + 1e-20); }
}

Analizador::Analizador() : juce::Thread ("SKZ GRAVITY analizador")
{
    for (auto* c : { &colaL, &colaR, &colaSL, &colaSR }) c->assign ((size_t) COLA, 0.0f);
    marcas.resize (2048);
    bloques400.reserve (400000);
    fir = crearFir();
    armar (48000.0);
    startThread (juce::Thread::Priority::low);
}

Analizador::~Analizador() { stopThread (3000); }

void Analizador::preparar (double nuevo)
{
    // Algunos DAW llaman a prepareToPlay cada vez que arrancan: si no cambió nada, la medida sigue como estaba.
    if (std::abs (nuevo - sr) < 0.5 && isThreadRunning()) return;
    stopThread (3000);
    fifo.reset();
    fifoMarcas.reset();
    pendientes.clear();
    empujadas = leidas = 0;
    actual = { 0, 0.0, false, false };
    armar (nuevo > 0 ? nuevo : 48000.0);
    startThread (juce::Thread::Priority::low);
}

void Analizador::armar (double nuevo)
{
    sr = nuevo;
    orden = ordenFFT (sr);
    N = 1 << orden;
    nbins = N / 2;
    hop = std::max (256, (int) std::lround (sr * 0.0427));   // unos 23 cuadros por segundo
    fft = std::make_unique<juce::dsp::FFT> (orden);
    ventana.resize ((size_t) N);
    const double pi = juce::MathConstants<double>::pi;
    for (int i = 0; i < N; ++i)
        ventana[(size_t) i] = (float) (0.42 - 0.5 * std::cos (2.0 * pi * i / (N - 1)) + 0.08 * std::cos (4.0 * pi * i / (N - 1)));
    for (auto* c : { &anilloL, &anilloR, &anilloSL, &anilloSR }) c->assign ((size_t) N, 0.0f);
    entradaC.assign ((size_t) N, {});
    salidaC.assign ((size_t) N, {});
    pos = 0; desdeCuadro = 0; muestrasCalladas = N;
    pasos = planFFT (sr / N, nbins);
    potM.assign ((size_t) nbins, 0.0);
    potS.assign ((size_t) nbins, 0.0);
    for (int c = 0; c < 4; ++c) { kp[c].poner (kPre (sr)); kr[c].poner (kRlb (sr)); kp[c].limpiar(); kr[c].limpiar(); }
    for (int c = 0; c < 2; ++c)
    {
        ondaLo[c].poner (rbj (true, sr, 200.0, 0.7071)); ondaLo[c].limpiar();
        ondaHi[c].poner (rbj (false, sr, 2500.0, 0.7071)); ondaHi[c].limpiar();
        ondaMi[c].limpiar();
    }
    ondaMi[0].poner (rbj (false, sr, 200.0, 0.7071));
    ondaMi[1].poner (rbj (true, sr, 2500.0, 0.7071));
    sub = (int) std::lround (sr * 0.1);
    acumK[0] = acumK[1] = 0.0; enSub = 0;
    std::memset (hist, 0, sizeof (hist));
    colActual = -1;
    pedidoReiniciar = true;
}

void Analizador::empujar (const float* l, const float* r, const float* sl, const float* sr_, int n, double tiempo, bool sonando)
{
    const bool conSalida = sl != nullptr && sr_ != nullptr;
    int a1, z1, a2, z2;
    fifoMarcas.prepareToWrite (1, a1, z1, a2, z2);
    if (z1 + z2 == 1)
    {
        marcas[(size_t) (z1 == 1 ? a1 : a2)] = { empujadas, tiempo, sonando, conSalida };
        fifoMarcas.finishedWrite (1);
    }
    fifo.prepareToWrite (n, a1, z1, a2, z2);
    if (z1 + z2 < n) perdidas += n - (z1 + z2);
    auto copiar = [&] (std::vector<float>& cola, const float* de)
    {
        if (z1 > 0) std::memcpy (cola.data() + a1, de, sizeof (float) * (size_t) z1);
        if (z2 > 0) std::memcpy (cola.data() + a2, de + z1, sizeof (float) * (size_t) z2);
    };
    copiar (colaL, l);
    copiar (colaR, r);
    if (conSalida) { copiar (colaSL, sl); copiar (colaSR, sr_); }
    fifo.finishedWrite (z1 + z2);
    empujadas += z1 + z2;
    tiempoAhora = tiempo + (sonando ? n / sr : 0.0);
    sonandoAhora = sonando;
}

bool Analizador::tomarAprendido (int& parte, Aprendido& a)
{
    const int p = parteLista.exchange (-2);
    if (p == -2) return false;
    parte = p;
    if (p >= 0) { std::lock_guard<std::mutex> l (llaveAprendido); a = aprendidoListo; }
    return true;
}

void Analizador::terminarAprender (bool vale)
{
    const int parte = aprendiendo.load();
    if (parte < 0) return;
    if (vale)
    {
        Aprendido a;
        a.hay = true;
        for (int b = 0; b < NB; ++b) { a.m[(size_t) b] = aDb (aprM[(size_t) b] / aprN); a.s[(size_t) b] = aDb (aprS[(size_t) b] / aprN); }
        a.t0 = aprT0;
        a.t1 = aprT0 >= 0.0 ? horaActual() : -1.0;
        a.segundos = (float) aprSeg;
        std::lock_guard<std::mutex> l (llaveAprendido);
        aprendidoListo = a;
    }
    aprendiendo = -1;
    avanceAprender = 0.0f;
    parteLista = vale ? parte : -1;
}

void Analizador::run()
{
    juce::ScopedNoDenormals sinDenormales;
    double usado = 0.0, real = 0.0;
    while (! threadShouldExit())
    {
        if (pedidoReiniciar.exchange (false))
        {
            accM.fill (0); accS.fill (0); accMS.fill (0); accSS.fill (0);
            maxTot = 0; calent = 0; silencio = 0; nTema = 0; nCuadros = 0; hayCurva = hayCurvaS = false; conSonido = false;
            for (int c = 0; c < 4; ++c) picoVer[c] = holdVer[c] = -120.0f;
            pasoMax[0] = pasoMax[1] = -120.0f;
            ultimos[0].fill (0); ultimos[1].fill (0); iUlt = nUlt = 0; n4 = 0; bloques400.clear();
            histCorto.fill (0); nHistCorto = 0;
            lufsCorto[0] = lufsCorto[1] = lufsInt = lufsFuerte = -std::numeric_limits<float>::infinity();
            std::lock_guard<std::mutex> lk (llaveFoto);
            publicada = Foto();
        }
        if (pedidoMax.exchange (false)) pasoMax[0] = pasoMax[1] = -120.0f;
        if (const int parte = pedidoAprender.exchange (-1); parte >= 0)
        {
            aprM.fill (0); aprS.fill (0); aprN = 0; aprSeg = 0.0; aprT0 = -1.0;
            avanceAprender = 0.0f;
            aprendiendo = parte;
        }
        if (pedidoCortar.exchange (false)) terminarAprender (aprSeg >= SEG_MINIMO && aprN >= 10);
        int a1, z1, a2, z2;
        const int nm = fifoMarcas.getNumReady();
        if (nm > 0)
        {
            fifoMarcas.prepareToRead (nm, a1, z1, a2, z2);
            for (int i = 0; i < z1; ++i) pendientes.push_back (marcas[(size_t) (a1 + i)]);
            for (int i = 0; i < z2; ++i) pendientes.push_back (marcas[(size_t) (a2 + i)]);
            fifoMarcas.finishedRead (z1 + z2);
            while (pendientes.size() > 4096) pendientes.pop_front();
        }
        const int hay = fifo.getNumReady();
        if (hay < 64) { wait (4); continue; }
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        const int n = std::min (hay, 4096);
        fifo.prepareToRead (n, a1, z1, a2, z2);
        if (z1 > 0) procesar (colaL.data() + a1, colaR.data() + a1, colaSL.data() + a1, colaSR.data() + a1, z1);
        if (z2 > 0) procesar (colaL.data() + a2, colaR.data() + a2, colaSL.data() + a2, colaSR.data() + a2, z2);
        fifo.finishedRead (z1 + z2);
        usado += juce::Time::getMillisecondCounterHiRes() - t0;
        real += 1000.0 * n / sr;
        if (real > 1000.0) { cpuHilo = (float) (usado / real); usado = real = 0.0; }
    }
}

void Analizador::procesar (const float* l, const float* r, const float* sl, const float* sr_, int n)
{
    for (int i = 0; i < n; ++i)
    {
        while (! pendientes.empty() && pendientes.front().inicio <= leidas) { actual = pendientes.front(); pendientes.pop_front(); }
        const bool conS = actual.conSalida;
        const float x[4] { l[i], r[i], conS ? sl[i] : l[i], conS ? sr_[i] : r[i] };
        anilloL[(size_t) pos] = x[0];
        anilloR[(size_t) pos] = x[1];
        anilloSL[(size_t) pos] = x[2];
        anilloSR[(size_t) pos] = x[3];
        pos = (pos + 1) & (N - 1);
        if (std::abs (x[0]) < 1.0e-6f && std::abs (x[1]) < 1.0e-6f) { if (muestrasCalladas < N) ++muestrasCalladas; }
        else muestrasCalladas = 0;

        // Pico real. Para ahorrar cuentas, solo se interpola cerca de lo más alto del bloque; la compuerta mira las dos muestras
        // del CENTRO del filtro (que es lo que el filtro calcula: 6 muestras atrás), no la que acaba de llegar.
        const int canales = conS ? 4 : 2;
        const int i5 = (ih + 7) % 12, i6 = (ih + 6) % 12;
        for (int c = 0; c < canales; ++c)
        {
            hist[c][ih] = x[c];
            const float ax = std::abs (x[c]);
            if (ax > picoBloque[c]) picoBloque[c] = ax;
            if (std::max (std::abs (hist[c][i5]), std::abs (hist[c][i6])) > picoBloque[c] * 0.5f)
                for (int p = 0; p < 4; ++p)
                {
                    float s = 0.0f;
                    const auto& f = fir[(size_t) p];
                    for (int j = 0; j < 12; ++j) s += f[(size_t) j] * hist[c][(ih - j + 12) % 12];
                    if (std::abs (s) > picoBloque[c]) picoBloque[c] = std::abs (s);
                }
        }
        ih = (ih + 1) % 12;

        // loudness (K de BS.1770, bloques de 100 ms): [0] lo que entra, [1] lo que sale
        const double e0 = kr[0] (kp[0] (x[0])), e1 = kr[1] (kp[1] (x[1]));
        acumK[0] += e0 * e0 + e1 * e1;
        if (conS) { const double s0 = kr[2] (kp[2] (x[2])), s1 = kr[3] (kp[3] (x[3])); acumK[1] += s0 * s0 + s1 * s1; }
        else acumK[1] = acumK[0];
        if (++enSub >= sub)
        {
            for (int q = 0; q < 2; ++q)
            {
                ultimos[q][(size_t) iUlt] = acumK[q] / sub;
                double s = 0; const int cuantos = std::min (30, nUlt + 1);
                for (int k = 0; k < cuantos; ++k) s += ultimos[q][(size_t) k];
                lufsCorto[q] = cuantos >= 4 ? (float) lufsDe (s / cuantos) : -std::numeric_limits<float>::infinity();
            }
            const double z = acumK[1] / sub;
            acumK[0] = acumK[1] = 0.0; enSub = 0;
            iUlt = (iUlt + 1) % 30; nUlt = std::min (30, nUlt + 1);
            if (nUlt >= 30 && lufsCorto[1] > -70.0f)   // la parte fuerte: de las ventanas de 3 s enteras, la que deja al 95 % debajo
            {
                ++histCorto[(size_t) juce::jlimit (0, 799, (int) std::lround ((lufsCorto[1] + 70.0f) * 10.0f))];
                ++nHistCorto;
            }
            ultimos4[0] = ultimos4[1]; ultimos4[1] = ultimos4[2]; ultimos4[2] = ultimos4[3]; ultimos4[3] = z;
            if (++n4 >= 4 && bloques400.size() < 400000) bloques400.push_back ((ultimos4[0] + ultimos4[1] + ultimos4[2] + ultimos4[3]) / 4.0);
            desdeIntegrado += 0.1;
            if (desdeIntegrado >= 1.0)
            {
                desdeIntegrado = 0.0;
                double s1 = 0; int n1 = 0;
                for (double q : bloques400) if (lufsDe (q) > -70.0) { s1 += q; ++n1; }
                if (n1 > 0)
                {
                    const double rel = lufsDe (s1 / n1) - 10.0;
                    double s2 = 0; int n2 = 0;
                    for (double q : bloques400) if (lufsDe (q) > -70.0 && lufsDe (q) > rel) { s2 += q; ++n2; }
                    lufsInt = n2 > 0 ? (float) lufsDe (s2 / n2) : -std::numeric_limits<float>::infinity();
                }
                if (nHistCorto >= 10)
                {
                    int faltan = std::max (1, (int) std::ceil (0.05 * nHistCorto)), k = 799;
                    for (; k > 0; --k) { faltan -= histCorto[(size_t) k]; if (faltan <= 0) break; }
                    lufsFuerte = -70.0f + (float) k * 0.1f;
                }
            }
        }

        // forma de onda: graves, medios y agudos de lo que entra, una columna cada 10 ms ubicada por la hora del DAW
        const double mono = 0.5 * (x[0] + x[1]);
        const float lo = (float) std::abs (ondaLo[1] (ondaLo[0] (mono)));
        const float mi = (float) std::abs (ondaMi[1] (ondaMi[0] (mono)));
        const float hi = (float) std::abs (ondaHi[1] (ondaHi[0] (mono)));
        if (actual.sonando)
        {
            const double t = actual.t + (double) (leidas - actual.inicio) / sr;
            const int c = (int) std::floor (t / Onda::PASO);
            if (c != colActual)
            {
                if (colActual >= 0) onda.poner (colActual, colLo, colMi, colHi);
                colActual = c; colLo = colMi = colHi = 0.0f;
            }
            colLo = std::max (colLo, lo); colMi = std::max (colMi, mi); colHi = std::max (colHi, hi);
        }
        else if (colActual >= 0)
        {
            onda.poner (colActual, colLo, colMi, colHi);
            colActual = -1;
        }
        ++leidas;
        if (++desdeCuadro >= hop) { desdeCuadro = 0; cuadro(); }
    }
}

// Centro y costados con UNA sola FFT compleja: el centro va en la parte real y los costados en la imaginaria, y después se
// separan (X[k] y X[N−k] guardan los dos). Da lo mismo que dos FFT reales, a mitad de precio.
void Analizador::bandasDe (const std::vector<float>& izq, const std::vector<float>& der)
{
    auto* cx = entradaC.data();
    for (int i = 0; i < N; ++i)
    {
        const int k = (pos + i) & (N - 1);
        const float l = izq[(size_t) k], r = der[(size_t) k], w = 0.5f * ventana[(size_t) i];
        cx[i] = { (l + r) * w, (l - r) * w };
    }
    fft->perform (entradaC.data(), salidaC.data(), false);
    const auto* X = salidaC.data();
    potM[0] = (double) X[0].real() * X[0].real();
    potS[0] = (double) X[0].imag() * X[0].imag();
    for (int k = 1; k < nbins; ++k)
    {
        const auto a = X[k], b = std::conj (X[N - k]);
        const double mr = 0.5 * ((double) a.real() + b.real()), mi = 0.5 * ((double) a.imag() + b.imag());
        const double sr_ = 0.5 * ((double) a.imag() - b.imag()), si = -0.5 * ((double) a.real() - b.real());
        potM[(size_t) k] = mr * mr + mi * mi;
        potS[(size_t) k] = sr_ * sr_ + si * si;
    }
    potenciaBandas (potM.data(), pasos, bM.data());
    potenciaBandas (potS.data(), pasos, bS.data());
    ++nFft;
}

void Analizador::cuadro()
{
    const double dt = hop / sr;
    reloj += dt;
    ++nCuadros;
    desdeEntrada += dt;

    const bool conS = actual.conSalida;
    // medidores: caen 20 dB por segundo y el máximo queda 1,5 s (sin proceso, sale lo que entra)
    for (int c = 0; c < 4; ++c)
    {
        const float v = 20.0f * std::log10 (picoBloque[(c >= 2 && ! conS) ? c - 2 : c] + 1e-9f);
        picoVer[c] = std::max (v, picoVer[c] - (float) (20.0 * dt));
        if (v > holdVer[c] || reloj - holdT[c] > 1.5) { holdVer[c] = v; holdT[c] = reloj; }
        pasoMax[c >= 2 ? 0 : 1] = std::max (pasoMax[c >= 2 ? 0 : 1], v);
    }
    for (auto& p : picoBloque) p = 0.0f;

    const bool aprende = aprendiendo.load() >= 0;
    const int vel = velocidad.load();
    if (vel != velAntes) { if (vel == 2) nTema = 0; velAntes = vel; }
    auto paso = [vel] (bool& hayC, juce::int64& nT, bool fuerte_, double dtE)
    {
        if (! hayC) { hayC = true; nT = fuerte_ ? 1 : 0; return 1.0; }
        if (vel == 2) return fuerte_ ? 1.0 / (double) (++nT) : 0.0;
        return 1.0 - std::exp (-dtE / (vel == 1 ? 0.35 : 3.0));
    };

    // Con la ventana cerrada se mide uno de cada ocho cuadros (alcanza para que la curva esté lista al abrirla).
    if (! aprende && ! ventanaAbierta.load() && (nCuadros % 8) != 0) { publicar(); return; }

    // Cuando SHAPE cambia el sonido, lo que SALE se mide en el MISMO cuadro que lo que entra (el mismo instante: así la
    // diferencia entre las dos curvas es exactamente lo que hizo SHAPE). Para no gastar más, en ese caso se mide un cuadro sí y
    // uno no: son dos FFT cada dos cuadros, lo mismo que antes.
    const bool mideSalida = conS && ! aprende && hayCurva && conSonido;
    if (mideSalida)
    {
        turnoSalida = ! turnoSalida;
        if (turnoSalida) { publicar(); return; }
    }
    if (! conS) hayCurvaS = false;

    // En silencio no se hace la FFT.
    const bool callado = muestrasCalladas >= N;
    double tot = 0;
    if (! callado)
    {
        bandasDe (anilloL, anilloR);
        for (int b = 0; b < NB; ++b) tot += bM[(size_t) b] + bS[(size_t) b];
    }
    const double dtE = desdeEntrada;
    desdeEntrada = 0.0;
    const double escala = ((double) N / 16384.0) * ((double) N / 16384.0);
    const bool sonido = tot > 1e-4 * escala;   // más o menos −110 dBFS
    if (sonido) { silencio = 0; calent += dtE; }
    else { silencio += dtE; if (silencio > 0.3) calent = 0; }
    conSonido = sonido;
    if (tot > maxTot) maxTot = tot; else maxTot *= std::exp (-dtE / 20.0);
    fuerte = sonido && tot > maxTot * 0.0316;   // hasta 15 dB debajo de lo más fuerte de los últimos segundos

    // se aprende solo cuando la ventana entera ya tiene sonido nuevo (si no, el arranque cortado la ensucia)
    if (sonido && calent >= (double) N / sr)
    {
        const double k = paso (hayCurva, nTema, fuerte, dtE);
        if (k > 0)
            for (int b = 0; b < NB; ++b)
            {
                accM[(size_t) b] += (bM[(size_t) b] - accM[(size_t) b]) * k;
                accS[(size_t) b] += (bS[(size_t) b] - accS[(size_t) b]) * k;
            }
        if (aprende && fuerte)
        {
            for (int b = 0; b < NB; ++b) { aprM[(size_t) b] += bM[(size_t) b]; aprS[(size_t) b] += bS[(size_t) b]; }
            ++aprN;
            aprSeg += dtE;
            if (aprT0 < 0.0) aprT0 = horaActual();
            avanceAprender = (float) std::min (1.0, aprSeg / SEG_APRENDER);
            if (aprSeg >= SEG_APRENDER) terminarAprender (true);
        }
        if (mideSalida)
        {
            const auto eM = bM, eS = bS;   // lo que entra en este cuadro
            bandasDe (anilloSL, anilloSR);
            // Al empezar, o apenas cambia lo que hace SHAPE, la historia de lo que sale ya no sirve y esperar al promedio
            // (3 s) sería ver mal un rato. Entonces: medio segundo de espera (hasta que la ventana de la FFT tenga solo sonido
            // ya corregido) y después, durante 1,2 s, la curva de lo que sale es la de lo que entra por lo que SHAPE hizo en
            // ese rato (la suma de esos cuadros: uno solo engaña cuando hay armónicos). De ahí en más, el promedio de siempre.
            const bool pedido = pedidoSalidaNueva.exchange (false);
            if (! hayCurvaS || pedido)
            {
                salidaDesde = reloj;
                if (! hayCurvaS) { accMS = accM; accSS = accS; }
                for (auto* s : { &sumEM, &sumES, &sumSM, &sumSS }) s->fill (0.0);
            }
            const double edad = reloj - salidaDesde;
            const bool sumando = edad >= 0.5 && edad < 1.7;
            for (int b = 0; b < NB; ++b)
            {
                if (sumando)
                {
                    sumEM[(size_t) b] += eM[(size_t) b]; sumSM[(size_t) b] += bM[(size_t) b];
                    sumES[(size_t) b] += eS[(size_t) b]; sumSS[(size_t) b] += bS[(size_t) b];
                    accMS[(size_t) b] = accM[(size_t) b] * juce::jlimit (1.0e-3, 1.0e3, sumSM[(size_t) b] / (sumEM[(size_t) b] + 1.0e-30));
                    accSS[(size_t) b] = accS[(size_t) b] * juce::jlimit (1.0e-3, 1.0e3, sumSS[(size_t) b] / (sumES[(size_t) b] + 1.0e-30));
                }
                else if (k > 0)
                {
                    accMS[(size_t) b] += (bM[(size_t) b] - accMS[(size_t) b]) * k;
                    accSS[(size_t) b] += (bS[(size_t) b] - accSS[(size_t) b]) * k;
                }
            }
            hayCurvaS = true;
        }
    }
    publicar();
}

void Analizador::publicar()
{
    std::lock_guard<std::mutex> lk (llaveFoto);
    auto& f = publicada;
    if (hayCurva && calent >= 1.2) f.hay = true;   // una vez que se mostró, queda (aunque se pare)
    f.sonido = conSonido;
    f.calent = (float) calent;
    f.conSalida = actual.conSalida && hayCurvaS;
    if (hayCurva)
        for (int b = 0; b < NB; ++b)
        {
            const double m = accM[(size_t) b], s = accS[(size_t) b];
            f.t[(size_t) b] = aDb (m + s); f.m[(size_t) b] = aDb (m); f.s[(size_t) b] = aDb (s);
            const double ms = f.conSalida ? accMS[(size_t) b] : m, ss = f.conSalida ? accSS[(size_t) b] : s;
            f.ts[(size_t) b] = aDb (ms + ss); f.ms[(size_t) b] = aDb (ms); f.ss[(size_t) b] = aDb (ss);
        }
    for (int c = 0; c < 4; ++c) { f.pico[c] = picoVer[c]; f.hold[c] = holdVer[c]; }
    f.lufsCortoE = lufsCorto[0];
    f.lufsCorto = lufsCorto[1];
    f.lufsInt = lufsInt;
    f.lufsFuerte = lufsFuerte;
    f.pasoMax = pasoMax[0];
    f.pasoMaxE = pasoMax[1];
    f.cuadros = nCuadros;
    f.ffts = nFft;
    f.perdidas = perdidas.load();
}

bool Analizador::ondaDeTema (juce::AudioFormatReader& lector, Onda& o, const std::atomic<bool>& cortar, std::atomic<float>& avance)
{
    const double fs = lector.sampleRate;
    if (fs < 8000.0) return false;
    Biquad lo[2], mi[2], hi[2];
    for (int c = 0; c < 2; ++c) { lo[c].poner (rbj (true, fs, 200.0, 0.7071)); hi[c].poner (rbj (false, fs, 2500.0, 0.7071)); }
    mi[0].poner (rbj (false, fs, 200.0, 0.7071));
    mi[1].poner (rbj (true, fs, 2500.0, 0.7071));
    const int paso = 8192;
    juce::AudioBuffer<float> buf (2, paso);
    const juce::int64 total = lector.lengthInSamples;
    int col = -1;
    float cl = 0, cm = 0, ch = 0;
    for (juce::int64 p = 0; p < total; p += paso)
    {
        if (cortar.load()) return false;
        const int n = (int) std::min<juce::int64> (paso, total - p);
        buf.clear();
        lector.read (&buf, 0, n, p, true, true);
        const float* a = buf.getReadPointer (0);
        const float* b = buf.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const double x = 0.5 * (a[i] + b[i]);
            const float vl = (float) std::abs (lo[1] (lo[0] (x))), vm = (float) std::abs (mi[1] (mi[0] (x))), vh = (float) std::abs (hi[1] (hi[0] (x)));
            const int c = (int) std::floor ((double) (p + i) / fs / Onda::PASO);
            if (c != col) { if (col >= 0) o.poner (col, cl, cm, ch); col = c; cl = cm = ch = 0; }
            cl = std::max (cl, vl); cm = std::max (cm, vm); ch = std::max (ch, vh);
        }
        avance = (float) ((double) p / (double) total);
    }
    if (col >= 0) o.poner (col, cl, cm, ch);
    avance = 1.0f;
    return true;
}
} // namespace grav
