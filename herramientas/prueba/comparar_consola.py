# Compara lo que dio la consola del motor en otra computadora (la Mac de GitHub) con lo que dio en la PC con el mismo tema
# fabricado (tema_de_prueba.py). El tema no es música de verdad y varias pruebas dan «MAL» en los dos lados: lo que importa es
# que den LO MISMO. Los tiempos y el gasto de procesador cambian de una máquina a otra: esos números no se comparan.
# Uso: python comparar_consola.py esperado.txt obtenido.txt
import re, sys

NUM = re.compile(r'[-+−]?\d+(?:[.,]\d+)?')
RELOJ = ('de reloj', ' ms', ' %', 'veces lo de', 'aprendió el drop')   # líneas con tiempos o gasto: solo se mira si dicen ok o MAL


def leer(ruta):
    return [l.rstrip() for l in open(ruta, encoding='utf-8', errors='replace').read().splitlines()]


def estado(l):
    t = l.strip()
    return 'ok' if t.startswith('ok ') else ('MAL' if t.startswith('MAL') else '')


def numeros(l):
    return [float(x.replace('−', '-').replace(',', '.')) for x in NUM.findall(l)]


def molde(l):
    l = re.sub(r'[A-Za-z]:\\\S+|/\S*(?:tmp|Users|private)\S*', '<carpeta>', l)
    return NUM.sub('#', l)


a, b = leer(sys.argv[1]), leer(sys.argv[2])
print('== la consola del motor: esta máquina contra la PC')
print('la PC: %d líneas, %d ok, %d MAL · esta máquina: %d líneas, %d ok, %d MAL' % (
    len(a), sum(estado(l) == 'ok' for l in a), sum(estado(l) == 'MAL' for l in a),
    len(b), sum(estado(l) == 'ok' for l in b), sum(estado(l) == 'MAL' for l in b)))
cambian, otras, corridas = [], [], 0
if len(a) != len(b):
    print('OJO: no tienen las mismas líneas (¿se cortó?). Las últimas de esta máquina:')
    for l in b[-12:]: print('   ', l[:300])
for i, (x, y) in enumerate(zip(a, b)):
    if x == y: continue
    if estado(x) != estado(y): cambian.append((i + 1, x, y)); continue
    if molde(x) != molde(y): otras.append((i + 1, x, y)); continue
    if any(r in x for r in RELOJ): continue
    nx, ny = numeros(x), numeros(y)
    peor = max((abs(p - q) for p, q in zip(nx, ny)), default=0.0)
    if peor > 0.05: otras.append((i + 1, x, y))
    else: corridas += 1
print('líneas que cambian de ok a MAL (o al revés): %d' % len(cambian))
for n, x, y in cambian: print('  línea %d\n    PC : %s\n    acá: %s' % (n, x[:330], y[:330]))
print('líneas con otro texto o con números a más de 0,05: %d (y %d con diferencias más chicas que eso)' % (len(otras), corridas))
for n, x, y in otras[:30]: print('  línea %d\n    PC : %s\n    acá: %s' % (n, x[:330], y[:330]))
igual = not cambian and len(a) == len(b)
print('consola: IGUAL QUE LA PC' if igual else 'consola: DISTINTA DE LA PC')
