# Mide el parpadeo del mensaje final de un instalador armado con -Previa (no instala nada). Lee SOLO la superficie de la ventana
# del instalador (no la pantalla), lo mas rapido que puede, y cuenta los cuadros en que el texto ya escrito desaparece o se apaga.
# Uso: py medir_parpadeo.py <previa.exe> <carpeta>
import subprocess, os, sys, time, ctypes
from ctypes import wintypes
import numpy as np
from PIL import Image
u, g = ctypes.windll.user32, ctypes.windll.gdi32
ctypes.windll.shcore.SetProcessDpiAwareness(2)
exe, dest = sys.argv[1], sys.argv[2]
os.makedirs(dest, exist_ok=True)
env = dict(os.environ, SKZ_PRUEBA='1')
ATRAS = len(sys.argv) > 3   # la ventana va atras de todas, sin sacar el foco: solo sirve para las fotos
log = os.path.join(dest, 'previa.log')
pr = subprocess.Popen([exe, '/LOG=' + log], env=env)
EnumProc = ctypes.WINFUNCTYPE(ctypes.c_bool, wintypes.HWND, wintypes.LPARAM)
def texto(h):
    b = ctypes.create_unicode_buffer(600); u.GetWindowTextW(h, b, 600); return b.value
def clase(h):
    b = ctypes.create_unicode_buffer(200); u.GetClassNameW(h, b, 200); return b.value
def ventana():
    r = []
    def f(h, l):
        if u.IsWindowVisible(h) and clase(h) == 'TWizardForm': r.append(h)
        return True
    u.EnumWindows(EnumProc(f), 0); return r[0] if r else None
def hijos(h):
    r = []
    def f(c, l): r.append(c); return True
    u.EnumChildWindows(h, EnumProc(f), 0); return r
def clic(h, empieza):
    for c in hijos(h):
        t = texto(c).replace('&', '')
        if u.IsWindowVisible(c) and u.IsWindowEnabled(c) and t.startswith(empieza):
            u.PostMessageW(c, 0x00F5, 0, 0); return t
    return None
class BI(ctypes.Structure): _fields_ = [('s', wintypes.DWORD), ('w', ctypes.c_long), ('h', ctypes.c_long), ('p', wintypes.WORD), ('b', wintypes.WORD), ('c', wintypes.DWORD), ('z', wintypes.DWORD), ('x', ctypes.c_long), ('y', ctypes.c_long), ('u', wintypes.DWORD), ('i', wintypes.DWORD)]
class Lector:
    def __init__(s, h, x, y, w, hh):
        s.h, s.x, s.y, s.w, s.hh = h, x, y, w, hh
        s.dc = u.GetWindowDC(h); s.m = g.CreateCompatibleDC(s.dc)
        bi = BI(40, w, -hh, 1, 32, 0, 0, 0, 0, 0, 0); p = ctypes.c_void_p()
        g.CreateDIBSection.restype = ctypes.c_void_p
        g.SelectObject.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
        s.bmp = g.CreateDIBSection(s.dc, ctypes.byref(bi), 0, ctypes.byref(p), None, 0)
        g.SelectObject(s.m, s.bmp)
        s.a = np.ctypeslib.as_array(ctypes.cast(p, ctypes.POINTER(ctypes.c_uint8)), (hh, w, 4))
    def leer(s):
        g.BitBlt(s.m, 0, 0, s.w, s.hh, s.dc, s.x, s.y, 0x00CC0020); g.GdiFlush()
        return s.a[:, :, :3].max(axis=2).copy()
h = None
for _ in range(100):
    h = ventana()
    if h: break
    time.sleep(0.02 if ATRAS else 0.2)
if ATRAS: u.SetWindowPos(h, 1, 0, 0, 0, 0, 0x13)
time.sleep(1.2); clic(h, 'Siguiente'); time.sleep(0.8)
clic(h, '1'); time.sleep(0.4); clic(h, '2'); time.sleep(4.2)
def hayFin(): return any(u.IsWindowVisible(c) and texto(c).replace('&', '').startswith('Finalizar') for c in hijos(h))
t0 = time.time()
while not hayFin() and time.time() - t0 < 30:
    clic(h, 'Siguiente') or clic(h, 'Instalar'); time.sleep(0.6)
rc = wintypes.RECT(); u.GetWindowRect(h, ctypes.byref(rc)); W, H = rc.right - rc.left, rc.bottom - rc.top
# la zona del mensaje: a la derecha del avatar, debajo del titulo (proporcion de la ventana, igual para el de antes y el de ahora)
x, y, w, hh = int(W * 0.375), int(H * 0.17), int(W * 0.60), int(H * 0.42)
L = Lector(h, x, y, w, hh)
cuadros, tiempos = [], []
t0 = time.time()
while time.time() - t0 < 9.0:
    a = L.leer(); cuadros.append((a > 120).sum()); tiempos.append(time.time() - t0)
    if len(cuadros) in (400,): Image.fromarray(a).save(os.path.join(dest, 'zona.png'))
Image.fromarray(L.leer()).save(os.path.join(dest, 'zona-final.png'))
LV = Lector(h, 0, 0, W, H); u.PrintWindow(h, LV.m, 2); g.GdiFlush()   # la ventana sola, nunca lo que tiene detras
Image.fromarray(LV.a[:, :, 2::-1].copy()).save(os.path.join(dest, 'ventana-final.png'))
c = np.array(cuadros, float); t = np.array(tiempos)
tope = np.maximum.accumulate(c)
roto = (tope > 200) & (c < tope * 0.93)                     # se ve menos tinta que la que ya habia: el texto se borro
tramos = int(((roto[1:]) & (~roto[:-1])).sum())
escribe = t[np.argmax(c >= c.max() * 0.995)] if c.max() else 0
print(f'lecturas {len(c)} en 9 s ({len(c)/9:.0f} por segundo) | tinta final {int(c[-1])} | termina de escribir a los {escribe:.1f} s')
print(f'PARPADEOS: {tramos} | lecturas con el texto borrado: {int(roto.sum())} ({100*roto.mean():.2f} %) | lo peor: queda {100*(c[tope>200]/tope[tope>200]).min() if (tope>200).any() else 0:.0f} % del texto')
clic(h, 'Finalizar'); time.sleep(1.0)
try: pr.wait(8)
except Exception: subprocess.run(['taskkill', '/T', '/F', '/PID', str(pr.pid)], capture_output=True)
if os.path.exists(log):
    for r in open(log, encoding='utf-8', errors='ignore'):
        if any(k in r for k in ('tic:', 'avatar:', 'texto:', 'Exception')): print('  log:', r.strip()[:160])
