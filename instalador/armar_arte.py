# Arma el arte del instalador de SKZ GRAVITY (fondo, lateral, icono chico y los cuadros del avatar) en C:\dev\skzg-build\instalador-arte.
# Es el instalador de SKZ COSMOS (oscuro, «seguime» y el avatar de BE SKILLZ bailando la Macarena al final) con «La marea»: el mar de
# noche del plugin, con la luna detrás del avatar. No toca el icono.
# El mar sale del mismo dibujo del boceto (PLUGIN-BALANCE-TONAL\bocetos-estetica\src\arte.html, en un Chrome sin ventana).
# El lateral y el recuadro del avatar son el MISMO pedazo del fondo, así no se ve la costura: por eso las MEDIDAS, que las escribe el
# instalador de prueba (-Previa) en su registro («medidas: …»).
# Uso: py instalador\armar_arte.py [carpeta de cuadros]
import os, sys, subprocess, tempfile, shutil
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

aqui = os.path.dirname(os.path.abspath(__file__))
recursos = os.path.join(aqui, '..', 'recursos')
src = os.environ.get('SKZ_GRAVITY_BOCETO', '')   # la carpeta del boceto del mar (arte.html): no viene en este repositorio
cuadros = sys.argv[1] if len(sys.argv) > 1 else r'C:\dev\skzc-avatar\frames'
out = r'C:\dev\skzg-build\instalador-arte'
os.makedirs(out, exist_ok=True)
VENTANA, LATERAL = (994, 720), (0, 0, 336, 643)   # ancho y alto de la ventana por dentro; x, y, ancho y alto del lateral
ORO, TINTA, CIELO = (255, 176, 0), (242, 240, 236), (164, 177, 198)
K = 1.6                                             # el fondo va más grande que la ventana: en pantallas con zoom no se ve borroso
W, H = round(VENTANA[0] * K), round(VENTANA[1] * K)


def mar(nombre, consulta):
    """Una foto del mar, sin textos."""
    d = tempfile.mkdtemp(prefix='skzg-arte-'); f = os.path.join(out, nombre)
    if os.path.exists(f): os.remove(f)
    subprocess.run([r'C:\Program Files\Google\Chrome\Application\chrome.exe', '--headless=new', '--user-data-dir=' + d, '--no-first-run', '--disable-extensions',
                    '--use-angle=d3d11', '--enable-gpu', '--ignore-gpu-blocklist', '--hide-scrollbars', '--allow-file-access-from-files', '--window-size=%d,%d' % (W, H),
                    '--virtual-time-budget=4000', '--screenshot=' + f, 'file:///' + src.replace('\\', '/').replace(' ', '%20') + '/arte.html?w=%d&h=%d&%s' % (W, H, consulta)],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=90)
    shutil.rmtree(d, ignore_errors=True)
    return Image.open(f).convert('RGB').resize((W, H), Image.LANCZOS)


def letra(archivo, tam): return ImageFont.truetype(os.path.join(recursos, 'fuentes', archivo), round(tam))


def centrado(dr, cx, y, txt, ft, color, esp=0):
    ancho = sum(dr.textlength(ch, font=ft) + esp for ch in txt) - esp; x = cx - ancho / 2
    if esp == 0: dr.text((x, y), txt, font=ft, fill=color, anchor='ls'); return
    for ch in txt: dr.text((x, y), ch, font=ft, fill=color, anchor='ls'); x += dr.textlength(ch, font=ft) + esp


def rampa(w, a, b):
    """0 a la izquierda de «a», 1 a la derecha de «b» (en proporción del ancho), suave."""
    t = np.clip((np.linspace(0, 1, w) - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


# la luna, en el medio del lateral y a la altura de la cabeza del avatar (en la página final)
lx, ly, lw, lh = LATERAL
cx = (lx + lw / 2) / VENTANA[0]
MIRA = 'hor=-0.13&alto=1.0'
LX = (cx - 0.5) * VENTANA[0] / VENTANA[1]
con = np.asarray(mar('mar-con-luna.png', MIRA + '&lx=%.4f&ly=0.215&r=0.135' % LX)).astype('float32')
alta = np.asarray(mar('mar-luna-alta.png', MIRA + '&lx=%.4f&ly=0.265&r=0.185' % LX)).astype('float32')   # la del avatar: más grande, detrás de la cabeza
sin = np.asarray(mar('mar-sin-luna.png', MIRA + '&lx=-0.95&ly=0.215&r=0.10&shape=0.9')).astype('float32')

# 1) el fondo de todas las páginas: el mar sin la luna y más oscuro, para que se lean los textos
y = np.linspace(0, 1, H)[:, None, None]
fondo = sin * (0.62 - 0.20 * np.clip((y - 0.70) / 0.25, 0, 1))
Image.fromarray(np.clip(fondo, 0, 255).astype('uint8')).save(os.path.join(out, 'fondo.png'))

# 2) el pedazo de la izquierda, con la luna: hacia su borde derecho se va volviendo el fondo
x0, y0, x1, y1 = [round(v * K) for v in (lx, ly, lx + lw, ly + lh)]
mx = rampa(x1 - x0, 0.60, 0.97)[None, :, None]; my = rampa(y1 - y0, 0.80, 0.97)[:, None, None]   # y hacia abajo también
m = 1 - (1 - mx) * (1 - my)


def pedazo(foto): return Image.fromarray(np.clip(foto[y0:y1, x0:x1] * (1 - m) + fondo[y0:y1, x0:x1] * m, 0, 255).astype('uint8'))


# el lateral de la bienvenida: como la entrada del plugin
lat = pedazo(con); w, h = lat.size
s = Image.new('L', (w, h), 0); ImageDraw.Draw(s).ellipse((w * -0.1, h * 0.36, w * 1.1, h * 0.64), fill=120)   # una sombra suave detrás del nombre
lat = Image.composite(Image.new('RGB', (w, h), (2, 5, 11)), lat, s.filter(ImageFilter.GaussianBlur(w * 0.10)))
dr = ImageDraw.Draw(lat)
centrado(dr, w / 2, h * 0.462, 'SKZ', letra('Jost-Regular.ttf', h * 0.026), TINTA, h * 0.017)
centrado(dr, w / 2, h * 0.552, 'Gravity', letra('BodoniModa-Italic.ttf', h * 0.118), TINTA)
centrado(dr, w / 2, h * 0.075, 'SKZ MACHINES', letra('Jost-Medium.ttf', h * 0.0195), ORO, h * 0.0062)
centrado(dr, w / 2, h * 0.110, 'por BE SKILLZ', letra('Jost-Regular.ttf', h * 0.0195), CIELO)
lat.save(os.path.join(out, 'lateral.bmp'))

# 3) el icono chico de arriba a la derecha
ico = Image.open(os.path.join(recursos, 'icono-512.png')).convert('RGBA'); chico = Image.new('RGB', ico.size, tuple(int(v) for v in fondo[: round(H * 0.08)].mean((0, 1))))
chico.paste(ico, (0, 0), ico); chico.resize((220, 220), Image.LANCZOS).save(os.path.join(out, 'chico.bmp'))

# 4) los cuadros del avatar, con la luna grande atrás (el reflejo en el agua ya le hace de piso)
fh = 506; fw = round(fh * lw / lh); base = pedazo(alta).resize((fw, fh), Image.LANCZOS)
nombres = sorted(f for f in os.listdir(cuadros) if f.endswith('.png'))
for k, n in enumerate(nombres):
    av = Image.open(os.path.join(cuadros, n)).convert('RGBA').resize((264, int(264 * 760 / 400)), Image.LANCZOS)
    c = base.copy(); c.paste(av, ((fw - 264) // 2, fh - av.height + 2), av); c.save(os.path.join(out, 'av%03d.bmp' % k))
print('cuadros', len(nombres), (fw, fh), 'lateral', lat.size, 'fondo', (W, H), '->', out)
