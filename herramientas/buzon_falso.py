# -*- coding: utf-8 -*-
"""Un buzón de FIX de mentira, en esta misma PC, para probar el botón MANDAR sin publicar nada.
   Uso: py -I buzon_falso.py <puerto> <carpeta> [ok|500] [segundos]
   Guarda cada sobre que llega en <carpeta>/sobre-N.json y sus fotos en <carpeta>/<nombre>.png; se cierra solo."""
import sys, os, json, base64, threading
from http.server import BaseHTTPRequestHandler, HTTPServer

puerto, carpeta = int(sys.argv[1]), sys.argv[2]
modo = sys.argv[3] if len(sys.argv) > 3 else 'ok'
segundos = float(sys.argv[4]) if len(sys.argv) > 4 else 120
os.makedirs(carpeta, exist_ok=True)
cuenta = [0]


class Buzon(BaseHTTPRequestHandler):
    def do_POST(self):
        cuerpo = self.rfile.read(int(self.headers.get('Content-Length', '0')))
        cuenta[0] += 1
        n = cuenta[0]
        resumen = {'ruta': self.path, 'tipo': self.headers.get('Content-Type'), 'programa': self.headers.get('X-Skz-Programa'), 'bytes': len(cuerpo)}
        try:
            sobre = json.loads(cuerpo.decode('utf-8'))
            for f in sobre.get('fotos', []):
                png = base64.b64decode(f.pop('png'))
                f['bytes'] = len(png)
                f['esPng'] = png[:8] == b'\x89PNG\r\n\x1a\n'
                open(os.path.join(carpeta, os.path.basename(f['nombre'])), 'wb').write(png)
            resumen['sobre'] = sobre
        except Exception as e:
            resumen['error'] = repr(e)
        json.dump(resumen, open(os.path.join(carpeta, 'sobre-%d.json' % n), 'w', encoding='utf-8'), ensure_ascii=False, indent=1)
        if modo == '500':
            self.send_response(500); self.end_headers(); self.wfile.write(b'roto'); return
        dicho = json.dumps({'ok': True, 'id': resumen.get('sobre', {}).get('fix', {}).get('id')}).encode()
        self.send_response(200)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(dicho)))
        self.end_headers()
        self.wfile.write(dicho)

    def log_message(self, *a):
        pass


servidor = HTTPServer(('127.0.0.1', puerto), Buzon)
threading.Timer(segundos, servidor.shutdown).start()
servidor.serve_forever()
