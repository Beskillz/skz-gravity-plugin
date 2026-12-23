# Fabrica un «tema» de prueba de 24 segundos (bombo, bajo, un acorde y platos, con un break en el medio) para probar el motor
# donde no hay un tema de verdad: la Mac de GitHub. Está hecho para dar el mismo archivo en cualquier computadora: no usa nada
# al azar (el ruido sale de una cuenta entera), el seno sale de una tabla redondeada a enteros y las caídas son multiplicaciones.
# La receta de Mac anota la huella del archivo: si coincide con la de la PC, lo que mide la Mac se compara número por número.
# Uso: python tema_de_prueba.py salida.wav
import math, struct, sys, wave

SR, SEG, BPM = 44100, 24, 128
N = SR * SEG
TABLA = [round(math.sin(2 * math.pi * i / 4096) * 30000) for i in range(4096)]


def seno(vueltas):
    return TABLA[int(vueltas * 4096) & 4095] / 30000.0


semilla = 12345
def ruido():
    global semilla
    semilla = (semilla * 1103515245 + 12345) & 0x7FFFFFFF
    return semilla / 1073741824.0 - 1.0


negra = SR * 60 // BPM
K_TONO, K_BOMBO, K_PLATO = 1.0 - 38.0 / SR, 1.0 - 7.5 / SR, 1.0 - 55.0 / SR   # caídas: cada muestra, un poquito menos
izq, der = [0.0] * N, [0.0] * N
faseBombo, tono, golpe, plato, ant = 0.0, 0.0, 0.0, 0.0, 0.0
for n in range(N):
    t = n / SR
    enBreak = 10.0 <= t < 14.0
    p = n % negra
    if p == 0: faseBombo, tono, golpe = 0.0, 102.0, 0.85           # el bombo arranca en 150 Hz y baja a 48
    if (n + negra // 2) % negra == 0: plato = 0.16                 # el plato, en el contratiempo
    faseBombo += (48.0 + tono) / SR
    bombo = 0.0 if enBreak else seno(faseBombo) * golpe
    tono *= K_TONO; golpe *= K_BOMBO
    # bajo: una sierra suave en La (55 Hz), que deja lugar al golpe del bombo
    f = 55.0 * t
    entra = min(1.0, p / SR * 9.0)
    bajo = (seno(f) + 0.5 * seno(2 * f) + 0.33 * seno(3 * f) + 0.2 * seno(4 * f)) * 0.22 * (0.25 + 0.75 * entra)
    if enBreak: bajo *= 0.15
    # acorde: La menor, apenas más ancho de un lado que del otro
    ac = (seno(220.0 * t) + seno(261.63 * t) + seno(329.63 * t) + 0.5 * seno(440.0 * t) + 0.3 * seno(659.26 * t)) * 0.055
    ancho = 0.3 * seno(0.21 * t)
    # platos: ruido sin graves; en el break, un ruido que crece
    r = ruido()
    alto = r - ant
    ant = r
    chis = 0.0 if enBreak else alto * plato
    plato *= K_PLATO
    x = (t - 10.0) / 4.0
    sube = alto * 0.10 * x * x if enBreak else 0.0
    voz = seno(880.0 * t + 0.4 * seno(5.0 * t)) * 0.03 * (0.5 + 0.5 * seno(0.5 * t))
    m = bombo + bajo + ac + voz
    izq[n] = m + ac * ancho + chis * 0.9 + sube
    der[n] = m - ac * ancho + chis * 1.1 + sube * 0.9

pico = max(max(abs(v) for v in izq), max(abs(v) for v in der))
k = 0.89 / pico
with wave.open(sys.argv[1], 'wb') as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
    w.writeframes(b''.join(struct.pack('<hh', int(round(izq[n] * k * 32767)), int(round(der[n] * k * 32767))) for n in range(N)))
print('tema de prueba:', sys.argv[1], N, 'muestras')
