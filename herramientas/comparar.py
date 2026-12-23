# -*- coding: utf-8 -*-
"""Comprueba con números lo que mide SKZ GRAVITY, contra una cuenta hecha aparte en Python (numpy), con la misma receta.

  py -I comparar.py propio  tema.wav objetivo.json     el objetivo propio (medido offline) contra la misma cuenta
  py -I comparar.py vivo    tema.wav volcado.json      la curva en vivo en modo TEMA (la app tocó el tema entero)

Lo que se compara: las curvas (en dB, alineadas por la mediana entre 30 Hz y 16 kHz, como hace el plugin), las siete zonas y
los LUFS integrados (BS.1770-4)."""
import json, sys
import numpy as np
import scipy.io.wavfile as wf
import scipy.signal as sg

F0, NB = 15.0, 125
lo = F0 * 2 ** (np.arange(NB) / 12)
hi = F0 * 2 ** ((np.arange(NB) + 1) / 12)
fc = F0 * 2 ** ((np.arange(NB) + 0.5) / 12)
ZONAS = [('SUB', 30, 60), ('BOMBO', 60, 110), ('BAJO', 110, 250), ('CUERPO', 250, 600), ('VOZ', 600, 2500), ('PRESENCIA', 2500, 6000), ('PLATOS', 6000, 16000)]


def leer(p):
    fs, x = wf.read(p)
    x = x / 32768.0 if x.dtype == np.int16 else (x / 2147483648.0 if x.dtype == np.int32 else x.astype(np.float64))
    return fs, (x if x.ndim == 2 else np.stack([x, x], 1)).astype(np.float64)


def plan(binHz, nbins):
    p = []
    for b in range(NB):
        k0, k1 = int(np.ceil(lo[b] / binHz)), min(nbins - 1, int(np.floor(hi[b] / binHz - 1e-9)))
        if k1 - k0 + 1 >= 2:
            p.append((True, k0, k1, 0, 0, 0))
        else:
            xx = np.sqrt(lo[b] * hi[b]) / binHz
            kk = min(nbins - 2, int(np.floor(xx)))
            p.append((False, 0, 0, kk, xx - kk, (hi[b] - lo[b]) / binHz))
    return p


def bandas(pw, pl):
    out = np.zeros(NB)
    for b, (suma, k0, k1, kk, fr, ancho) in enumerate(pl):
        out[b] = pw[k0:k1 + 1].sum() if suma else (pw[kk] * (1 - fr) + pw[kk + 1] * fr) * ancho
    return out


def cuadros(x, fs, hop):
    N = 16384 if fs <= 50000 else (32768 if fs <= 100000 else 65536)
    i = np.arange(N)
    win = 0.42 - 0.5 * np.cos(2 * np.pi * i / (N - 1)) + 0.08 * np.cos(4 * np.pi * i / (N - 1))
    pl = plan(fs / N, N // 2)
    M, S = (x[:, 0] + x[:, 1]) * 0.5, (x[:, 0] - x[:, 1]) * 0.5
    sale = []
    for fin in range(N, len(x) + 1, hop):   # el cuadro que termina en «fin»
        fm = np.fft.rfft(M[fin - N:fin] * win)[:N // 2]
        fs_ = np.fft.rfft(S[fin - N:fin] * win)[:N // 2]
        sale.append((fin, bandas(np.abs(fm) ** 2, pl), bandas(np.abs(fs_) ** 2, pl)))
    return N, sale


def lufs(x, fs):
    assert fs == 48000
    pre_b, pre_a = [1.53512485958697, -2.69169618940638, 1.19839281085285], [1.0, -1.69065929318241, 0.73248077421585]
    rlb_b, rlb_a = [1.0, -2.0, 1.0], [1.0, -1.99004745483398, 0.99007225036621]
    k = sg.lfilter(rlb_b, rlb_a, sg.lfilter(pre_b, pre_a, x, axis=0), axis=0)
    z = np.array([np.mean(k[i:i + 19200] ** 2, axis=0).sum() for i in range(0, len(k) - 19200 + 1, 4800)])
    l = -0.691 + 10 * np.log10(z + 1e-20)
    z1 = z[l > -70]
    rel = -0.691 + 10 * np.log10(z1.mean()) - 10
    return -0.691 + 10 * np.log10(z[(l > -70) & (l > rel)].mean())


def alisar(v, oct_):
    sgm = max(0.05, oct_ / 2.355) * 12
    r = int(np.ceil(sgm * 3))
    out = np.zeros(NB)
    for i in range(NB):
        k = np.arange(max(0, i - r), min(NB - 1, i + r) + 1)
        q = np.exp(-0.5 * ((k - i) / sgm) ** 2)
        out[i] = (q * v[k]).sum() / q.sum()
    return out


def alinear(a, b):
    """b corrido para que coincida con a en la mediana (30 Hz a 16 kHz)."""
    m = (fc >= 30) & (fc <= 16000)
    return b + np.median(a[m] - b[m])


def zonas(c, obj):
    return [float(np.mean(c[(fc >= de) & (fc < a)] - obj[(fc >= de) & (fc < a)])) for _, de, a in ZONAS]


def reporte(nombre, ref, plug):
    plug = alinear(ref, np.asarray(plug))
    m = (fc >= 25) & (fc <= 18000)
    d = plug - ref
    print('%-6s diferencia por banda (25 Hz a 18 kHz): máx %.3f dB, media %.3f dB' % (nombre, np.abs(d[m]).max(), np.abs(d[m]).mean()))
    print('       por zona:', '  '.join('%s %+.3f' % (z[0], v) for z, v in zip(ZONAS, zonas(plug, ref))))


def propio(wav, js):
    fs, x = leer(wav)
    N, cs = cuadros(x, fs, 8192 if fs <= 50000 else 16384)
    tot = np.array([c[1].sum() + c[2].sum() for c in cs])
    ref = np.sort(tot)[int(np.floor(0.9 * (len(tot) - 1)))]
    sel = [c for c, t in zip(cs, tot) if t >= ref * 10 ** -1.5 and t > 0]
    m = 10 * np.log10(np.mean([c[1] for c in sel], axis=0) + 1e-30)
    s = 10 * np.log10(np.mean([c[2] for c in sel], axis=0) + 1e-30)
    m, s = alisar(m, 1 / 3), alisar(s, 1 / 3)
    t = 10 * np.log10(10 ** (m / 10) + 10 ** (s / 10))
    o = json.load(open(js, encoding='utf-8'))
    for k, v in (('t', t), ('m', m), ('s', s)):
        reporte(k, v - np.median(t[(fc >= 30) & (fc <= 16000)]), o[k])
    print('LUFS   plugin %.2f · Python %.2f' % (o['lufs'], lufs(x, fs)))


def vivo(wav, js):
    """Repite la cuenta del analizador en vivo en modo TEMA: cuadros cada 0,0427 s, se aprende cuando la ventana ya está llena de
    sonido y solo los cuadros fuertes (hasta 15 dB debajo de lo más fuerte, que se olvida en 20 s)."""
    fs, x = leer(wav)
    hop = max(256, int(round(fs * 0.0427)))
    N, cs = cuadros(x, fs, hop)
    dt = hop / fs
    acc_m, acc_s, n, mx, calent, hay = np.zeros(NB), np.zeros(NB), 0, 0.0, 0.0, False
    esc = (N / 16384) ** 2
    for fin, bm, bs in cs:
        tot = bm.sum() + bs.sum()
        sonido = tot > 1e-4 * esc
        calent = calent + dt if sonido else 0.0   # (simplificado: el tema no tiene silencios largos)
        mx = tot if tot > mx else mx * np.exp(-dt / 20)
        fuerte = sonido and tot > mx * 0.0316
        if sonido and calent >= N / fs:
            if not hay:
                k, hay, n = 1.0, True, (1 if fuerte else 0)
            else:
                k = 0.0
                if fuerte:
                    n += 1
                    k = 1.0 / n
            acc_m += (bm - acc_m) * k
            acc_s += (bs - acc_s) * k
    t = 10 * np.log10(acc_m + acc_s + 1e-30)
    o = json.load(open(js, encoding='utf-8'))
    reporte('t', t, o['t'])
    print('LUFS integrado: plugin %.2f · Python %.2f (el plugin cuenta hasta el momento de la foto)' % (o['lufsInt'], lufs(x, fs)))
    print('zonas del plugin:', '  '.join('%s %+.2f' % (z['zona'], z['dif']) for z in o['zonas']))


if __name__ == '__main__':
    {'propio': propio, 'vivo': vivo}[sys.argv[1]](sys.argv[2], sys.argv[3])
