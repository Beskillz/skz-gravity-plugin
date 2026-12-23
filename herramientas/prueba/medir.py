# -*- coding: utf-8 -*-
"""Comprobación POR AFUERA de lo que hace SHAPE: lee los WAV que dejó skzg-prueba y los mide con otra cuenta (numpy y ffmpeg).

  py -I medir.py <carpeta de la prueba>

A) AUTO GAIN: LUFS integrados de la entrada y de cada salida, medidos por ffmpeg (ebur128).
B) Las zonas contra el objetivo, antes y después de SHAPE.
C) Armónicos: cuánto sube cada zona de verdad contra lo que el plugin dijo que iba a subir.
D) Armónicos: el golpe del bombo (cresta de los graves y corrimiento) y lo que aparece arriba de 16 kHz.
E) Fase mínima contra fase lineal, con la curva de SHAPE al 100 %: corrimiento del bombo, eco antes del golpe y latencia."""
import json, os, re, subprocess, sys
import numpy as np
import scipy.signal as sg

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import comparar as C

carpeta = sys.argv[1]
d = json.load(open(os.path.join(carpeta, 'prueba.json'), encoding='utf-8'))
objT, objZ, zsd = np.array(d['objetivoT']), np.array(d['objetivoZ']), np.array(d['objetivoZsd'])
ruta = lambda n: os.path.join(carpeta, n + '.wav')
NOMBRES = [z[0] for z in C.ZONAS]
sale = {}


def lufs_ffmpeg(p):
    r = subprocess.run(['ffmpeg', '-hide_banner', '-nostats', '-i', p, '-af', 'ebur128=peak=true', '-f', 'null', '-'],
                       capture_output=True, text=True, encoding='utf-8', errors='replace')
    return float(re.findall(r'I:\s+(-?[\d.]+) LUFS', r.stderr)[-1]), float(re.findall(r'Peak:\s+(-?[\d.]+) dBFS', r.stderr)[-1])


def curva(x, fs):
    """potencia por banda (dB) de lo fuerte: centro + costados"""
    _, cs = C.cuadros(x, fs, 4096)
    tot = np.array([c[1].sum() + c[2].sum() for c in cs])
    return 10 * np.log10(np.mean([c[1] + c[2] for c, t in zip(cs, tot) if t > tot.max() * 0.0316], 0) + 1e-30)


def alisar_pot(db, oct_):
    sgm = max(0.05, oct_ / 2.355) * 12
    r = int(np.ceil(sgm * 3))
    p = 10 ** (db / 10)
    out = np.zeros(C.NB)
    for i in range(C.NB):
        k = np.arange(max(0, i - r), min(C.NB - 1, i + r) + 1)
        q = np.exp(-0.5 * ((k - i) / sgm) ** 2)
        out[i] = 10 * np.log10((q * p[k]).sum() / q.sum() + 1e-30)
    return out


def energia_zonas(db):
    return np.array([10 * np.log10((10 ** (db[(C.fc >= de) & (C.fc < a)] / 10)).sum() + 1e-30) for _, de, a in C.ZONAS])


def contra_objetivo(db):
    s = alisar_pot(db, 1 / 3)
    m = (C.fc >= 30) & (C.fc <= 16000) & (s > -110)
    return energia_zonas(db) + np.median((objT - s)[m]) - objZ


def fila(v, fmt='%+5.1f'):
    return '  '.join(('%s ' + fmt) % (n, x) for n, x in zip(NOMBRES, v))


print('A) AUTO GAIN · LUFS integrados medidos por ffmpeg')
li, pi = lufs_ffmpeg(ruta('entrada'))
print('   entrada: %.1f LUFS, pico real %.1f dBTP' % (li, pi))
sale['lufs'] = {'entrada': li}
for n in ['shape-040', 'shape-100', 'shape-100-ms', 'shape-100-ms-12']:
    lo_, po = lufs_ffmpeg(ruta(n))
    sale['lufs'][n] = lo_
    print('   %-16s %.1f LUFS (%+.1f LU contra la entrada), pico real %.1f dBTP  %s' % (n, lo_, lo_ - li, po, 'ok' if abs(lo_ - li) <= 0.1 else 'MAL'))

print('\nB) Zonas contra el objetivo (dB; adentro = dentro de la franja)')
fs, ent = C.leer(ruta('entrada'))
ce = curva(ent, fs)
antes = contra_objetivo(ce)
print('   franja            ' + fila(zsd, '%5.1f'))
print('   entrada           ' + fila(antes) + '   adentro: %d de 7' % (np.abs(antes) <= zsd).sum())
sale['zonas'] = {'entrada': antes.tolist()}
for n in ['shape-040', 'shape-100', 'shape-100-ms-12']:
    _, o = C.leer(ruta(n))
    z = contra_objetivo(curva(o, fs))
    sale['zonas'][n] = z.tolist()
    print('   %-17s ' % n + fila(z) + '   adentro: %d de 7' % (np.abs(z) <= zsd).sum())

print('\nC) Armónicos: lo que sube cada zona de verdad (con armónicos contra solo ecualizador) y lo que anunció el plugin')
sale['armonicos'] = []
for a in d['armonicos']:
    m = a['material']
    _, eq = C.leer(ruta('arm-%s-eq' % m))
    _, con = C.leer(ruta('arm-%s-con' % m))
    sube = energia_zonas(curva(con, fs)) - energia_zonas(curva(eq, fs))
    # el AUTO GAIN cambia al prender los armónicos (baja todo un poco): se descuenta con la zona que menos se movió
    dicho = np.array(a['armSube'])
    quietas = dicho == 0
    sube -= np.median(sube[quietas])
    peor = np.abs(sube - dicho).max()
    sale['armonicos'].append({'material': m, 'dicho': dicho.tolist(), 'medido': sube.tolist()})
    print('   %-10s dicho  ' % m + fila(dicho))
    print('   %-10s medido ' % '' + fila(sube) + '   peor diferencia %.2f dB  %s' % (peor, 'ok' if peor <= 1.0 else 'MAL'))

print('\nD) Armónicos: el golpe del bombo y lo que aparece arriba')
sos = sg.butter(4, [40, 150], 'bandpass', fs=fs, output='sos')
cresta = lambda x: 20 * np.log10(np.abs(x).max() / np.sqrt((x ** 2).mean()))
_, eq = C.leer(ruta('arm-sinbombo-eq'))
_, con = C.leer(ruta('arm-sinbombo-con'))
ge, gc = sg.sosfilt(sos, eq.mean(1)), sg.sosfilt(sos, con.mean(1))
n0, n1 = fs * 2, fs * 12
xc = sg.correlate(gc[n0:n1], ge[n0:n1], 'full', 'fft')
lag = int(np.argmax(xc)) - (n1 - n0 - 1)
# la subida del golpe: cuánto crece la envolvente de los graves en los 10 ms más bruscos
env = lambda x: np.abs(sg.hilbert(x))
paso = int(fs * 0.01)
subida = lambda x: np.max(env(x)[n0 + paso:n1] - env(x)[n0:n1 - paso]) / np.sqrt((x[n0:n1] ** 2).mean())
subida_abs = lambda x: np.max(env(x)[n0 + paso:n1] - env(x)[n0:n1 - paso])
print('   sin bombo, graves: el salto más brusco de la envolvente en 10 ms, sin dividir por el volumen: %.4f solo EQ, %.4f con armónicos (%+.1f %%); el volumen de los graves sube %.2f dB'
      % (subida_abs(ge), subida_abs(gc), 100 * (subida_abs(gc) / subida_abs(ge) - 1), 10 * np.log10((gc[n0:n1] ** 2).mean() / (ge[n0:n1] ** 2).mean())))
print('   sin bombo, graves (40 a 150 Hz): cresta %.2f dB solo EQ, %.2f dB con armónicos · corrimiento %d muestras · subida del golpe %.3f y %.3f (más = más golpe)'
      % (cresta(ge[n0:n1]), cresta(gc[n0:n1]), lag, subida(ge), subida(gc)))
print('   sin bombo, todo: cresta %.2f dB solo EQ, %.2f dB con armónicos' % (cresta(eq[n0:n1].mean(1)), cresta(con[n0:n1].mean(1))))
sale['golpe'] = {'crestaEq': cresta(ge[n0:n1]), 'crestaCon': cresta(gc[n0:n1]), 'corrimiento': lag, 'subidaEq': subida(ge), 'subidaCon': subida(gc)}
_, solo = C.leer(ruta('arm-apagado-solo'))
_, con = C.leer(ruta('arm-apagado-con'))
f, p = sg.welch(solo.mean(1), fs, nperseg=8192)
f, pc = sg.welch(con.mean(1), fs, nperseg=8192)
db = lambda v: 10 * np.log10(v + 1e-30)
print('   apagado, lo que agregan los armónicos: de 6 a 16 kHz %.1f dB debajo de toda la salida; arriba de 16 kHz %.1f dB debajo de lo que agregan de 6 a 16'
      % (db(pc.sum()) - db(p[(f >= 6000) & (f < 16000)].sum()), db(p[(f >= 6000) & (f < 16000)].sum()) - db(p[f >= 16000].sum())))

print('\nE) Fase mínima (lo que hace el plugin) contra fase lineal, con la curva de SHAPE al 100 %')
ped = np.array(d['medido100'])
nfft = 1 << 16
fl = np.fft.rfftfreq(nfft, 1 / fs)
mag_db = np.interp(np.log2(np.maximum(fl, 1.0)), np.log2(C.fc), ped)
mag_db[fl < 18] = 0
mag_db[fl > 20000] = 0
mag = 10 ** (mag_db / 20)
# lineal: respuesta simétrica (la mitad antes del golpe)
h_lin = np.fft.fftshift(np.fft.irfft(mag, nfft)) * sg.windows.hann(nfft)
# mínima: por el cepstrum
cep = np.fft.irfft(np.log(np.maximum(mag, 1e-9)), nfft)
cep[1:nfft // 2] *= 2
cep[nfft // 2 + 1:] = 0
h_min = np.fft.irfft(np.exp(np.fft.rfft(cep, nfft)), nfft)
gd = -np.diff(np.unwrap(np.angle(np.fft.rfft(h_min)))) / np.diff(2 * np.pi * fl) * 1000
zona = (fl[1:] >= 30) & (fl[1:] <= 200)
k = np.argmax(np.abs(gd[zona]))
centro = nfft // 2
e = h_lin ** 2
antes_ms = [ms for ms in (5, 10, 20, 50, 100) ]
print('   fase mínima: latencia 0; lo que más se corre entre 30 y 200 Hz: %.2f ms (a %.0f Hz); todo lo que resuena queda DESPUÉS del golpe' % (gd[zona][k], fl[1:][zona][k]))
pre = {ms: 10 * np.log10(e[:centro - int(fs * ms / 1000)].sum() / e.sum() + 1e-30) for ms in antes_ms}
print('   fase lineal: energía que queda ANTES del golpe (eco previo), contra todo el golpe: ' + '  '.join('más de %d ms antes: %.0f dB' % (ms, v) for ms, v in pre.items()))
for taps in (4096, 8192, 16384):
    print('     con %5d coeficientes: latencia %d muestras = %.0f ms; resolución en graves ~%.0f Hz' % (taps, taps // 2, taps / 2 / fs * 1000, fs / taps * 2))
# con el tema: el bombo antes y después (plugin, fase mínima)
_, o100 = C.leer(ruta('shape-100'))
ge, gs = sg.sosfilt(sos, ent.mean(1)), sg.sosfilt(sos, o100.mean(1))
xc = sg.correlate(gs[n0:n1], ge[n0:n1], 'full', 'fft')
lag = int(np.argmax(xc)) - (n1 - n0 - 1)
print('   con el tema (plugin): los graves salen corridos %d muestras (%.2f ms) contra la entrada; cresta de todo %.2f dB antes y %.2f dB después'
      % (lag, lag / fs * 1000, cresta(ent[n0:n1].mean(1)), cresta(o100[n0:n1].mean(1))))
sale['fase'] = {'minimaMs': float(gd[zona][k]), 'minimaHz': float(fl[1:][zona][k]), 'lineal': {str(k_): float(v) for k_, v in pre.items()}, 'corrimientoTema': lag}
json.dump(sale, open(os.path.join(carpeta, 'medir.json'), 'w', encoding='utf-8'), indent=1)
