# Fotos de cada página del instalador de SKZ GRAVITY armado con -Previa (no instala nada). Copiado de SKZ COSMOS
# (C:\dev\skzc-avatar\fotos.py), sin la parte que lee la pantalla: cada foto es de la ventana sola (PrintWindow).
# Con SKZ_PRUEBA=1 no abre el navegador ni anota que siguió. Uso: py herramientas\fotos_instalador.py <previa.exe> <carpeta>
import subprocess, os, sys, time, ctypes
from ctypes import wintypes
from PIL import Image
u, g = ctypes.windll.user32, ctypes.windll.gdi32
ctypes.windll.shcore.SetProcessDpiAwareness(2)
exe, dest = sys.argv[1], sys.argv[2]
os.makedirs(dest, exist_ok=True)
env = dict(os.environ, SKZ_PRUEBA='1')
pr = subprocess.Popen([exe, '/LOG=' + os.path.join(os.environ.get('TEMP', '.'), 'skzg-previa.log')], env=env)
EnumProc = ctypes.WINFUNCTYPE(ctypes.c_bool, wintypes.HWND, wintypes.LPARAM)
def texto(h):
    b = ctypes.create_unicode_buffer(400); u.GetWindowTextW(h, b, 400); return b.value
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
def foto(h, nombre):
    rc = wintypes.RECT(); u.GetWindowRect(h, ctypes.byref(rc)); w, hh = rc.right - rc.left, rc.bottom - rc.top
    dc = u.GetWindowDC(h); mdc = g.CreateCompatibleDC(dc); bmp = g.CreateCompatibleBitmap(dc, w, hh); g.SelectObject(mdc, bmp)
    u.PrintWindow(h, mdc, 2)
    class BI(ctypes.Structure): _fields_ = [('s', wintypes.DWORD), ('w', ctypes.c_long), ('h', ctypes.c_long), ('p', wintypes.WORD), ('b', wintypes.WORD), ('c', wintypes.DWORD), ('z', wintypes.DWORD), ('x', ctypes.c_long), ('y', ctypes.c_long), ('u', wintypes.DWORD), ('i', wintypes.DWORD)]
    bi = BI(40, w, -hh, 1, 32, 0, 0, 0, 0, 0, 0); buf = ctypes.create_string_buffer(w * hh * 4)
    g.GetDIBits(mdc, bmp, 0, hh, buf, ctypes.byref(bi), 0)
    Image.frombuffer('RGBA', (w, hh), buf, 'raw', 'BGRA', 0, 1).convert('RGB').save(os.path.join(dest, nombre + '.png'))
    g.DeleteObject(bmp); g.DeleteDC(mdc); u.ReleaseDC(h, dc)
def clic(h, empieza):
    for c in hijos(h):
        t = texto(c).replace('&', '')
        if u.IsWindowVisible(c) and t.startswith(empieza):
            u.PostMessageW(c, 0x00F5, 0, 0); return t
    return None
h = None
for _ in range(100):
    h = ventana()
    if h: break
    time.sleep(0.2)
print('ventana', h, texto(h))
time.sleep(1.2); foto(h, '1-bienvenida'); print(clic(h, 'Siguiente')); time.sleep(0.9)
foto(h, '2-seguir-antes'); print(clic(h, '1')); time.sleep(1.0); foto(h, '3-seguir-contando'); time.sleep(2.6); foto(h, '3-seguir-falta-uno'); print(clic(h, '2')); time.sleep(1.2); print('siguiente prendido a 1,2 s:', [u.IsWindowEnabled(c) for c in hijos(h) if texto(c).replace('&','').startswith('Siguiente')]); time.sleep(2.4); foto(h, '4-seguir-listo'); print('siguiente prendido a 3,6 s:', [u.IsWindowEnabled(c) for c in hijos(h) if texto(c).replace('&','').startswith('Siguiente')])
print(clic(h, 'Siguiente')); time.sleep(0.9); foto(h, '5-componentes')
def hayFin(): return any(u.IsWindowVisible(c) and texto(c).replace('&', '').startswith('Finalizar') for c in hijos(h))
for k in range(5):
    if hayFin(): break
    t = clic(h, 'Siguiente') or clic(h, 'Instalar'); print(t); time.sleep(1.0)
    if k == 0: foto(h, '6-tareas')
for _ in range(40):
    if hayFin(): break
    time.sleep(0.25)
time.sleep(1.3); foto(h, '7-final-a'); time.sleep(1.6); foto(h, '7-final-b'); time.sleep(4.5); foto(h, '7-final-c'); time.sleep(5); foto(h, '7-final-d')
print([texto(c) for c in hijos(h) if u.IsWindowVisible(c) and texto(c)][:14])
clic(h, 'Finalizar'); time.sleep(1.0)
try: pr.wait(8)
except Exception: pr.kill()
