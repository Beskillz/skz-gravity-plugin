#include "Mar.h"
#include "BinaryData.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
 #include <GL/gl.h>
 #define SKZ_GL APIENTRY
 #ifdef small
  #undef small
 #endif
#else
 #define GL_SILENCE_DEPRECATION 1
 #include <OpenGL/OpenGL.h>
 #include <OpenGL/gl3.h>
 #include <objc/message.h>
 #include <objc/runtime.h>
 #define SKZ_GL
#endif

namespace grav
{
namespace
{
#if JUCE_WINDOWS
using GLchar = char;
using GLsizeiptr = ptrdiff_t;
using GLintptr = ptrdiff_t;
using GLuint64 = unsigned long long;
using GLsync = struct __GLsync*;
constexpr GLenum GL_VERTEX_SHADER = 0x8B31, GL_FRAGMENT_SHADER = 0x8B30, GL_COMPILE_STATUS = 0x8B81, GL_LINK_STATUS = 0x8B82,
                 GL_TEXTURE0 = 0x84C0, GL_CLAMP_TO_EDGE = 0x812F, GL_RGBA16F = 0x881A, GL_HALF_FLOAT = 0x140B, GL_BGRA = 0x80E1,
                 GL_FRAMEBUFFER = 0x8D40, GL_COLOR_ATTACHMENT0 = 0x8CE0, GL_FRAMEBUFFER_COMPLETE = 0x8CD5, GL_RENDERBUFFER = 0x8D41,
                 GL_PIXEL_PACK_BUFFER = 0x88EB, GL_STREAM_READ = 0x88E1, GL_MAP_READ_BIT = 0x0001, GL_SYNC_GPU_COMMANDS_COMPLETE = 0x9117,
                 GL_SYNC_FLUSH_COMMANDS_BIT = 0x0001, GL_ALREADY_SIGNALED = 0x911A, GL_CONDITION_SATISFIED = 0x911C, GL_WAIT_FAILED = 0x911D;
#endif

// Las funciones de OpenGL 3.2 que no están en el 1.1: en Windows se le piden a la placa, en Mac ya vienen. Cada hilo tiene su
// tabla: no hay nada global compartido entre ventanas.
#define SKZ_FUNCIONES(X) \
    X (GLuint, CreateShader, (GLenum)) X (void, ShaderSource, (GLuint, GLsizei, const GLchar* const*, const GLint*)) X (void, CompileShader, (GLuint)) \
    X (void, GetShaderiv, (GLuint, GLenum, GLint*)) X (void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*)) X (void, DeleteShader, (GLuint)) \
    X (GLuint, CreateProgram, ()) X (void, AttachShader, (GLuint, GLuint)) X (void, LinkProgram, (GLuint)) X (void, GetProgramiv, (GLuint, GLenum, GLint*)) \
    X (void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*)) X (void, DeleteProgram, (GLuint)) X (void, UseProgram, (GLuint)) \
    X (GLint, GetUniformLocation, (GLuint, const GLchar*)) X (void, Uniform1i, (GLint, GLint)) X (void, Uniform1fv, (GLint, GLsizei, const GLfloat*)) \
    X (void, Uniform2fv, (GLint, GLsizei, const GLfloat*)) X (void, Uniform4fv, (GLint, GLsizei, const GLfloat*)) \
    X (void, ActiveTexture, (GLenum)) X (void, GenerateMipmap, (GLenum)) \
    X (void, GenFramebuffers, (GLsizei, GLuint*)) X (void, DeleteFramebuffers, (GLsizei, const GLuint*)) X (void, BindFramebuffer, (GLenum, GLuint)) \
    X (void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) X (GLenum, CheckFramebufferStatus, (GLenum)) \
    X (void, GenRenderbuffers, (GLsizei, GLuint*)) X (void, DeleteRenderbuffers, (GLsizei, const GLuint*)) X (void, BindRenderbuffer, (GLenum, GLuint)) \
    X (void, RenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei)) X (void, FramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint)) \
    X (void, GenVertexArrays, (GLsizei, GLuint*)) X (void, DeleteVertexArrays, (GLsizei, const GLuint*)) X (void, BindVertexArray, (GLuint)) \
    X (void, GenBuffers, (GLsizei, GLuint*)) X (void, DeleteBuffers, (GLsizei, const GLuint*)) X (void, BindBuffer, (GLenum, GLuint)) \
    X (void, BufferData, (GLenum, GLsizeiptr, const void*, GLenum)) X (void*, MapBufferRange, (GLenum, GLintptr, GLsizeiptr, GLbitfield)) X (GLboolean, UnmapBuffer, (GLenum)) \
    X (GLsync, FenceSync, (GLenum, GLbitfield)) X (GLenum, ClientWaitSync, (GLsync, GLbitfield, GLuint64)) X (void, DeleteSync, (GLsync))

struct Funciones
{
   #define X(ret, nombre, args) ret (SKZ_GL* nombre) args = nullptr;
    SKZ_FUNCIONES (X)
   #undef X
    bool cargar()
    {
        bool todas = true;
       #if JUCE_WINDOWS
        #define X(ret, nombre, args) { void* f = (void*) wglGetProcAddress ("gl" #nombre); std::memcpy (&nombre, &f, sizeof (f)); todas = todas && f != nullptr; }
       #else
        #define X(ret, nombre, args) nombre = &::gl##nombre;
       #endif
        SKZ_FUNCIONES (X)
       #undef X
        return todas;
    }
};

// ───────────── el contexto: sin ventana a la vista, propio de este hilo ─────────────
#if JUCE_WINDOWS
class Contexto
{
public:
    ~Contexto()
    {
        if (contexto != nullptr) { wglMakeCurrent (nullptr, nullptr); wglDeleteContext (contexto); }
        if (dc != nullptr) ReleaseDC (ventana, dc);
        if (ventana != nullptr) DestroyWindow (ventana);
        if (registrada) UnregisterClassW (clase.toWideCharPointer(), modulo);
    }
    bool abrir (juce::String& falla)
    {
        // Una ventana «solo de mensajes»: no existe en la pantalla, no recibe avisos de Windows y no es hija de nadie del DAW.
        static std::atomic<int> cuenta { 0 };
        clase = "SkzGravityMar-" + juce::String::toHexString ((juce::int64) (juce::pointer_sized_int) this) + "-" + juce::String (++cuenta);
        modulo = (HMODULE) juce::Process::getCurrentModuleInstanceHandle();
        WNDCLASSEXW wc {};
        wc.cbSize = sizeof (wc);
        wc.style = CS_OWNDC;
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = modulo;
        wc.lpszClassName = clase.toWideCharPointer();
        registrada = RegisterClassExW (&wc) != 0;
        if (registrada) ventana = CreateWindowExW (0, clase.toWideCharPointer(), L"", 0, 0, 0, 8, 8, HWND_MESSAGE, nullptr, modulo, nullptr);
        if (ventana == nullptr) { falla = "ventana"; return false; }
        dc = GetDC (ventana);
        PIXELFORMATDESCRIPTOR pf {};
        pf.nSize = sizeof (pf);
        pf.nVersion = 1;
        pf.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pf.iPixelType = PFD_TYPE_RGBA;
        pf.cColorBits = 24;
        pf.cAlphaBits = 8;
        const int formato = ChoosePixelFormat (dc, &pf);
        if (formato == 0 || ! SetPixelFormat (dc, formato, &pf)) { falla = "formato"; return false; }
        DescribePixelFormat (dc, formato, sizeof (pf), &pf);
        if ((pf.dwFlags & PFD_GENERIC_FORMAT) != 0 && (pf.dwFlags & PFD_GENERIC_ACCELERATED) == 0) { falla = "sin placa de video"; return false; }
        const HGLRC viejo = wglCreateContext (dc);
        if (viejo == nullptr) { falla = "contexto"; return false; }
        if (wglMakeCurrent (dc, viejo))
        {
            using Crear = HGLRC (WINAPI*) (HDC, HGLRC, const int*);
            Crear crear = nullptr;
            void* f = (void*) wglGetProcAddress ("wglCreateContextAttribsARB");
            std::memcpy (&crear, &f, sizeof (f));
            const int pide[] = { 0x2091, 3, 0x2092, 2, 0x9126, 1, 0 };   // versión 3.2, perfil «core»
            if (crear != nullptr) contexto = crear (dc, nullptr, pide);
            wglMakeCurrent (nullptr, nullptr);
        }
        wglDeleteContext (viejo);
        if (contexto == nullptr || ! wglMakeCurrent (dc, contexto)) { falla = "la placa no tiene OpenGL 3.2"; return false; }
        return true;
    }
    void bombear()   // la ventana es de este hilo: si Windows le manda algo, que no se quede esperando
    {
        MSG m;
        while (PeekMessageW (&m, ventana, 0, 0, PM_REMOVE)) DispatchMessageW (&m);
    }
private:
    juce::String clase;
    HMODULE modulo = nullptr;
    HWND ventana = nullptr;
    HDC dc = nullptr;
    HGLRC contexto = nullptr;
    bool registrada = false;
};
#else
class Contexto
{
public:
    ~Contexto() { if (contexto != nullptr) { CGLSetCurrentContext (nullptr); CGLReleaseContext (contexto); } }
    bool abrir (juce::String& falla)
    {
        // Primero, la placa de video. Con SKZ_PLACA_LENTA=1 (pruebas en una Mac sin placa, como las de GitHub) acepta también el
        // dibujo por procesador de Apple: es lento, pero deja ver si el dibujo compila y sale bien en una Mac.
        const bool lenta = juce::SystemStats::getEnvironmentVariable ("SKZ_PLACA_LENTA", {}) == "1";
        CGLPixelFormatObj formato = nullptr;
        GLint cuantos = 0;
        for (int vuelta = 0; vuelta < (lenta ? 2 : 1) && formato == nullptr; ++vuelta)
        {
            std::vector<CGLPixelFormatAttribute> pide { kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute) kCGLOGLPVersion_3_2_Core };
            if (vuelta == 0) { pide.push_back (kCGLPFAAccelerated); pide.push_back (kCGLPFAAllowOfflineRenderers); }
            pide.push_back (kCGLPFAColorSize);
            pide.push_back ((CGLPixelFormatAttribute) 24);
            pide.push_back ((CGLPixelFormatAttribute) 0);
            if (CGLChoosePixelFormat (pide.data(), &formato, &cuantos) != kCGLNoError) formato = nullptr;
        }
        if (formato == nullptr) { falla = "sin placa de video"; return false; }
        const auto e = CGLCreateContext (formato, nullptr, &contexto);
        CGLReleasePixelFormat (formato);
        if (e != kCGLNoError || contexto == nullptr || CGLSetCurrentContext (contexto) != kCGLNoError) { falla = "contexto"; return false; }
        return true;
    }
    void bombear() {}
private:
    CGLContextObj contexto = nullptr;
};
#endif

// ───────────── el dibujo: la escena con luz de sobra y la pasada final (brillo, viñeta, tono, grano) ─────────────
juce::String glsl (const char* datos, int n)   // sin los comentarios: hay placas que se quejan de las letras con tilde
{
    juce::StringArray lineas;
    lineas.addLines (juce::String::fromUTF8 (datos, n));
    for (auto& l : lineas) l = l.upToFirstOccurrenceOf ("//", false, false);
    return lineas.joinIntoString ("\n");
}

class Dibujo
{
public:
    explicit Dibujo (Funciones& f) : gl (f) {}
    ~Dibujo()
    {
        for (GLuint p : { escena.p, final_.p }) if (p != 0) gl.DeleteProgram (p);
        for (GLuint t : { tRuido, tDato, tEscena }) if (t != 0) glDeleteTextures (1, &t);
        if (fbEscena != 0) gl.DeleteFramebuffers (1, &fbEscena);
        if (fbFinal != 0) gl.DeleteFramebuffers (1, &fbFinal);
        if (rbFinal != 0) gl.DeleteRenderbuffers (1, &rbFinal);
        if (pbo != 0) gl.DeleteBuffers (1, &pbo);
        if (vao != 0) gl.DeleteVertexArrays (1, &vao);
    }

    bool armar (juce::String& falla)
    {
        const juce::String cabeza ("#version 150\n");
        const auto comun = glsl (BinaryData::comun_glsl, BinaryData::comun_glslSize);
        if (! programa (escena, cabeza + comun + "\n" + glsl (BinaryData::escena_glsl, BinaryData::escena_glslSize), falla)) return false;
        if (! programa (final_, cabeza + glsl (BinaryData::final_glsl, BinaryData::final_glslSize), falla)) return false;
        gl.GenVertexArrays (1, &vao);
        gl.BindVertexArray (vao);
        gl.GenFramebuffers (1, &fbEscena);
        gl.GenFramebuffers (1, &fbFinal);
        gl.GenRenderbuffers (1, &rbFinal);
        gl.GenBuffers (1, &pbo);
        glDisable (GL_BLEND);
        glDisable (GL_DEPTH_TEST);
        glPixelStorei (GL_PACK_ALIGNMENT, 4);
        glPixelStorei (GL_UNPACK_ALIGNMENT, 4);
        ruido();
        tDato = textura (GL_LINEAR, GL_CLAMP_TO_EDGE);
        glTexImage2D (GL_TEXTURE_2D, 0, (GLint) GL_RGBA16F, CuadroMar::NU, 1, 0, GL_RGBA, GL_FLOAT, nullptr);
        return glGetError() == GL_NO_ERROR || (falla = "texturas", false);
    }

    // dibuja y deja la lectura andando (todavía no espera nada)
    bool dibujar (const CuadroMar& c, int w, int h, float nitidez)
    {
        if (! medir (w, h, std::max (2, juce::roundToInt ((float) w * nitidez)), std::max (2, juce::roundToInt ((float) h * nitidez)))) return false;
        gl.BindFramebuffer (GL_FRAMEBUFFER, fbEscena);
        glViewport (0, 0, we, he);
        gl.UseProgram (escena.p);
        gl.ActiveTexture (GL_TEXTURE0);
        glBindTexture (GL_TEXTURE_2D, tDato);
        glTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, CuadroMar::NU, 1, GL_RGBA, GL_FLOAT, c.dato.data());
        gl.ActiveTexture (GL_TEXTURE0 + 1);
        glBindTexture (GL_TEXTURE_2D, tRuido);
        const float re[2] { (float) we, (float) he }, uno = 1.0f;
        auto& e = escena;
        v2 (e, "R", re); f1 (e, "T", c.T); i1 (e, "D", 0); i1 (e, "N", 1); fn (e, "E", c.E); v2 (e, "M", c.M);
        f1 (e, "uShape", c.shape); f1 (e, "uBal", c.bal); f1 (e, "uGolpe", c.golpe); f1 (e, "uPeso", c.peso); f1 (e, "uApr", c.apr); f1 (e, "uFoco", c.foco);
        f1 (e, "uIntro", c.intro); f1 (e, "uPx", uno); f1 (e, "uNivel", c.nivel);
        f1 (e, "uHor", c.hor); f1 (e, "uAlto", c.alto); f1 (e, "uRadio", c.radio); f1 (e, "uBravo", c.bravo); f1 (e, "uLejos", c.lejos); v2 (e, "uLuna", c.luna);
        f1 (e, "uAv", c.av); f1 (e, "uEsc", c.esc); f1 (e, "uLinB", c.linB); f1 (e, "uDbB", c.dbB); f1 (e, "uTub", c.tub); f1 (e, "uBola", c.bola);
        if (const int l = donde (e, "uTb"); l >= 0) gl.Uniform4fv (l, 1, c.tb);
        v2 (e, "uCor", c.cor); fn (e, "uYb", c.yb); fn (e, "uBu", c.bu); fn (e, "uSpl", c.spl); fn (e, "uDf", c.df); fn (e, "uSz", c.sz);
        glDrawArrays (GL_TRIANGLES, 0, 3);

        gl.ActiveTexture (GL_TEXTURE0);
        glBindTexture (GL_TEXTURE_2D, tEscena);
        gl.GenerateMipmap (GL_TEXTURE_2D);
        gl.BindFramebuffer (GL_FRAMEBUFFER, fbFinal);
        glViewport (0, 0, wf, hf);
        gl.UseProgram (final_.p);
        const float rf[2] { (float) wf, (float) hf };
        i1 (final_, "S", 0); v2 (final_, "R", rf); f1 (final_, "T", c.T); f1 (final_, "uBrillo", 0.30f); f1 (final_, "uVin", 0.85f);
        f1 (final_, "uExp", 1.0f - juce::jlimit (0.0f, 1.0f, c.vela));
        glDrawArrays (GL_TRIANGLES, 0, 3);

        gl.BindBuffer (GL_PIXEL_PACK_BUFFER, pbo);
        glReadPixels (0, 0, wf, hf, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
        gl.BindBuffer (GL_PIXEL_PACK_BUFFER, 0);
        return true;
    }
    bool copiar (std::vector<juce::uint8>& d)
    {
        const size_t n = (size_t) wf * (size_t) hf * 4;
        d.resize (n);
        gl.BindBuffer (GL_PIXEL_PACK_BUFFER, pbo);
        const void* p = gl.MapBufferRange (GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr) n, GL_MAP_READ_BIT);
        if (p != nullptr) { std::memcpy (d.data(), p, n); gl.UnmapBuffer (GL_PIXEL_PACK_BUFFER); }
        gl.BindBuffer (GL_PIXEL_PACK_BUFFER, 0);
        return p != nullptr;
    }

private:
    struct Prog { GLuint p = 0; std::vector<std::pair<const char*, GLint>> u; };
    bool programa (Prog& q, const juce::String& fs, juce::String& falla)
    {
        // un triángulo que tapa todo, sin datos: sale del número de vértice
        const juce::String vs ("#version 150\nvoid main(){ vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)); gl_Position = vec4(p*2.-1., 0., 1.); }\n");
        q.p = gl.CreateProgram();
        for (const auto& [tipo, texto] : { std::pair<GLenum, const juce::String&> (GL_VERTEX_SHADER, vs), std::pair<GLenum, const juce::String&> (GL_FRAGMENT_SHADER, fs) })
        {
            const GLuint s = gl.CreateShader (tipo);
            const char* t = texto.toRawUTF8();
            gl.ShaderSource (s, 1, &t, nullptr);
            gl.CompileShader (s);
            GLint bien = 0;
            gl.GetShaderiv (s, GL_COMPILE_STATUS, &bien);
            if (bien == 0)
            {
                char log[1500] {};
                gl.GetShaderInfoLog (s, (GLsizei) sizeof (log) - 1, nullptr, log);
                falla = "dibujo: " + juce::String::fromUTF8 (log).trim();
                gl.DeleteShader (s);
                return false;
            }
            gl.AttachShader (q.p, s);
            gl.DeleteShader (s);
        }
        gl.LinkProgram (q.p);
        GLint bien = 0;
        gl.GetProgramiv (q.p, GL_LINK_STATUS, &bien);
        if (bien == 0)
        {
            char log[1500] {};
            gl.GetProgramInfoLog (q.p, (GLsizei) sizeof (log) - 1, nullptr, log);
            falla = "dibujo: " + juce::String::fromUTF8 (log).trim();
        }
        return bien != 0;
    }
    GLint donde (Prog& q, const char* n)
    {
        for (const auto& [k, l] : q.u) if (std::strcmp (k, n) == 0) return l;
        const GLint l = gl.GetUniformLocation (q.p, n);
        q.u.emplace_back (n, l);
        return l;
    }
    void f1 (Prog& q, const char* n, float v) { if (const GLint l = donde (q, n); l >= 0) gl.Uniform1fv (l, 1, &v); }
    void i1 (Prog& q, const char* n, int v) { if (const GLint l = donde (q, n); l >= 0) gl.Uniform1i (l, v); }
    void v2 (Prog& q, const char* n, const float* v) { if (const GLint l = donde (q, n); l >= 0) gl.Uniform2fv (l, 1, v); }
    void fn (Prog& q, const char* n, const float (&v)[7]) { if (const GLint l = donde (q, n); l >= 0) gl.Uniform1fv (l, 7, v); }

    GLuint textura (GLenum filtro, GLenum borde)
    {
        GLuint t = 0;
        glGenTextures (1, &t);
        glBindTexture (GL_TEXTURE_2D, t);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (GLint) filtro);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (GLint) GL_LINEAR);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, (GLint) borde);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, (GLint) borde);
        return t;
    }
    void ruido()   // ruido suave que se repite sin costura: cuatro tamaños, uno por canal
    {
        constexpr int NT = 256;
        std::vector<float> d ((size_t) (NT * NT * 4));
        juce::int64 s = 7;
        const int pasos[4] { 16, 24, 32, 48 };
        std::vector<float> v[4];
        for (int c = 0; c < 4; ++c)
        {
            v[c].resize ((size_t) (pasos[c] * pasos[c]));
            for (auto& x : v[c]) { s = (s * 16807) % 2147483647; x = (float) ((double) s / 2147483647.0); }
        }
        auto suave = [] (float x) { return x * x * x * (x * (x * 6.0f - 15.0f) + 10.0f); };
        for (int y = 0; y < NT; ++y)
            for (int x = 0; x < NT; ++x)
                for (int c = 0; c < 4; ++c)
                {
                    const int n = pasos[c];
                    const float fx = (float) x / NT * (float) n, fy = (float) y / NT * (float) n;
                    const int i = (int) fx, j = (int) fy;
                    const float a = suave (fx - (float) i), b = suave (fy - (float) j);
                    auto q = [&] (int ii, int jj) { return v[c][(size_t) ((jj % n) * n + (ii % n))]; };
                    d[(size_t) ((y * NT + x) * 4 + c)] = (q (i, j) * (1 - a) + q (i + 1, j) * a) * (1 - b) + (q (i, j + 1) * (1 - a) + q (i + 1, j + 1) * a) * b;
                }
        tRuido = textura (GL_LINEAR_MIPMAP_LINEAR, GL_REPEAT);
        glTexImage2D (GL_TEXTURE_2D, 0, (GLint) GL_RGBA16F, NT, NT, 0, GL_RGBA, GL_FLOAT, d.data());
        gl.GenerateMipmap (GL_TEXTURE_2D);
    }
    bool medir (int w, int h, int w2, int h2)
    {
        if (w2 != we || h2 != he)
        {
            we = w2; he = h2;
            if (tEscena != 0) glDeleteTextures (1, &tEscena);
            tEscena = textura (GL_LINEAR_MIPMAP_LINEAR, GL_CLAMP_TO_EDGE);
            glTexImage2D (GL_TEXTURE_2D, 0, (GLint) GL_RGBA16F, we, he, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
            gl.BindFramebuffer (GL_FRAMEBUFFER, fbEscena);
            gl.FramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tEscena, 0);
            if (gl.CheckFramebufferStatus (GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { we = 0; return false; }
        }
        if (w != wf || h != hf)
        {
            wf = w; hf = h;
            gl.BindRenderbuffer (GL_RENDERBUFFER, rbFinal);
            gl.RenderbufferStorage (GL_RENDERBUFFER, GL_RGBA8, wf, hf);
            gl.BindFramebuffer (GL_FRAMEBUFFER, fbFinal);
            gl.FramebufferRenderbuffer (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rbFinal);
            if (gl.CheckFramebufferStatus (GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { wf = 0; return false; }
            gl.BindBuffer (GL_PIXEL_PACK_BUFFER, pbo);
            gl.BufferData (GL_PIXEL_PACK_BUFFER, (GLsizeiptr) wf * hf * 4, nullptr, GL_STREAM_READ);
            gl.BindBuffer (GL_PIXEL_PACK_BUFFER, 0);
        }
        return true;
    }

    Funciones& gl;
    Prog escena, final_;
    GLuint vao = 0, pbo = 0, fbEscena = 0, fbFinal = 0, rbFinal = 0, tRuido = 0, tDato = 0, tEscena = 0;
    int we = 0, he = 0, wf = 0, hf = 0;
};
} // namespace

// ───────────── el hilo ─────────────
Mar::Mar() : juce::Thread ("SKZ GRAVITY mar")
{
    if (juce::SystemStats::getEnvironmentVariable ("SKZ_SIN_PLACA", {}) == "1") { est = sinPlaca; return; }   // para probar el dibujo simple
    startThread (juce::Thread::Priority::normal);
}

Mar::~Mar()
{
    signalThreadShouldExit();
    notify();
    stopThread (-1);   // nunca se lo mata: si está armando el dibujo, se espera a que termine
}

void Mar::pedir (const CuadroMar& c, int ancho, int alto)
{
    {
        std::lock_guard<std::mutex> l (llave);
        pedido = c;
        pedidoW = ancho;
        pedidoH = alto;
        hayPedido = true;
    }
    notify();
}

bool Mar::retirar (juce::Image& destino)
{
    {
        std::lock_guard<std::mutex> l (llaveLienzo);
        if (! hayListo) return false;
        std::swap (listo, leyendo);
        hayListo = false;
    }
    const auto& q = leyendo;
    if (q.w <= 0 || q.h <= 0) return false;
    if (destino.isNull() || destino.getWidth() != q.w || destino.getHeight() != q.h) destino = juce::Image (juce::Image::ARGB, q.w, q.h, false);
    const juce::Image::BitmapData b (destino, juce::Image::BitmapData::writeOnly);
    const size_t fila = (size_t) q.w * 4;
    if (b.pixelStride == 4 && b.lineStride == (int) fila) std::memcpy (b.data, q.d.data(), fila * (size_t) q.h);
    else if (b.pixelStride == 4) for (int y = 0; y < q.h; ++y) std::memcpy (b.getLinePointer (y), q.d.data() + fila * (size_t) y, fila);
    return true;
}

void Mar::run()
{
    auto fallar = [this] (const juce::String& que)
    {
        { std::lock_guard<std::mutex> l (llave); nombrePlaca = "no anda: " + que; }
        est = sinPlaca;
    };
    juce::String falla;
    Contexto contexto;
    if (! contexto.abrir (falla)) { fallar (falla); return; }
    Funciones gl;
    if (! gl.cargar()) { fallar ("faltan funciones de OpenGL"); return; }
    {
        auto texto = [] (GLenum q) { const auto* t = glGetString (q); return t != nullptr ? juce::String::fromUTF8 ((const char*) t) : juce::String(); };
        std::lock_guard<std::mutex> l (llave);
        nombrePlaca = texto (GL_RENDERER) + " · " + texto (GL_VERSION);
    }
    Dibujo dibujo (gl);
    if (! dibujo.armar (falla)) { fallar (falla); return; }
    est = andando;

    Lienzo mio;
    int lento = 0, rapido = 0, mal = 0;
    const float fija = juce::SystemStats::getEnvironmentVariable ("SKZ_NITIDEZ", {}).getFloatValue();   // pruebas: calidad fija
    if (fija > 0.1f) escala = juce::jlimit (0.2f, 1.0f, fija);
    bool eraLiviano = false;
    while (! threadShouldExit())
    {
        contexto.bombear();
        if (const bool liv = modoLiviano.load(); liv != eraLiviano)   // bajo rendimiento: al piso y quieta; al sacarlo, vuelve a acomodarse sola
        {
            eraLiviano = liv;
            lento = rapido = 0;
            if (fija <= 0.1f) escala = liv ? NITIDEZ_LIVIANA : 0.95f;
        }
        CuadroMar c;
        int w = 0, h = 0;
        {
            std::lock_guard<std::mutex> l (llave);
            if (hayPedido) { c = pedido; w = pedidoW; h = pedidoH; hayPedido = false; }
        }
        if (w < 2 || h < 2) { wait (120); continue; }

        const double t0 = juce::Time::getMillisecondCounterHiRes();
        bool bien = dibujo.dibujar (c, w, h, escala.load());
        if (bien)
        {
            const GLsync s = gl.FenceSync (GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            GLenum r = gl.ClientWaitSync (s, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
            while (r != GL_ALREADY_SIGNALED && r != GL_CONDITION_SATISFIED && r != GL_WAIT_FAILED && juce::Time::getMillisecondCounterHiRes() - t0 < 3000.0)
            {
                juce::Thread::sleep (1);   // mientras la placa trabaja, el procesador descansa
                r = gl.ClientWaitSync (s, 0, 0);
            }
            gl.DeleteSync (s);
            const float tardo = (float) (juce::Time::getMillisecondCounterHiRes() - t0);
            bien = (r == GL_ALREADY_SIGNALED || r == GL_CONDITION_SATISFIED) && dibujo.copiar (mio.d);
            if (bien)
            {
                mio.w = w; mio.h = h;
                { std::lock_guard<std::mutex> l (llaveLienzo); std::swap (mio, listo); hayListo = true; }
                const int n = ++nCuadros;
                msCuadro = n == 1 ? tardo : msCuadro.load() + (tardo - msCuadro.load()) * 0.08f;
                // La calidad se acomoda sola: baja rápido si la placa no llega, sube despacio si le sobra.
                if (n > 4 && fija <= 0.1f && ! eraLiviano)
                {
                    if (tardo > 12.5f) { ++lento; rapido = 0; } else { lento = std::max (0, lento - 1); if (tardo < 7.0f) ++rapido; else rapido = 0; }
                    const float e = escala.load();
                    if (lento > 14 && e > NITIDEZ_MINIMA) { escala = std::max (NITIDEZ_MINIMA, e * 0.86f); lento = 0; rapido = -900; }
                    else if (rapido > 300 && e < 1.0f) { escala = std::min (1.0f, e * 1.1f); rapido = 0; }
                }
            }
        }
        while (glGetError() != GL_NO_ERROR) {}
        mal = bien ? 0 : mal + 1;
        if (mal >= 5) { fallar (juce::String::fromUTF8 ("la placa dejó de contestar")); return; }   // se reinició el controlador, cambió de placa…
    }
}

juce::Point<int> Mar::tamano (float ancho, float alto, float escalaPantalla, bool liviano)
{
    // En bajo rendimiento la imagen viaja bastante más chica (62 % de la ventana, sin contar la pantalla de alta densidad): es menos
    // de la mitad de puntos para dibujar, traer de la placa y estirar en cada cuadro.
    if (liviano) return { std::max (2, juce::roundToInt (ancho * 0.62f)), std::max (2, juce::roundToInt (alto * 0.62f)) };
    // La imagen se trae un poco más chica que la ventana (86 %) y Windows la estira: en el agua no se nota, los textos van aparte
    // a tamaño real, y es un cuarto menos para copiar en cada cuadro.
    float e = 0.86f * juce::jlimit (1.0f, 2.0f, escalaPantalla);
    if (const float n = ancho * alto * e * e; n > (float) MAX_PUNTOS) e *= std::sqrt ((float) MAX_PUNTOS / n);
    return { std::max (2, juce::roundToInt (ancho * e)), std::max (2, juce::roundToInt (alto * e)) };
}

bool Mar::menosMovimiento()
{
   #if JUCE_WINDOWS
    BOOL si = TRUE;
    return SystemParametersInfoW (SPI_GETCLIENTAREAANIMATION, 0, &si, 0) && ! si;
   #else
    const auto clase = objc_getClass ("NSWorkspace");
    if (clase == nullptr) return false;
    const id w = ((id (*) (id, SEL)) objc_msgSend) ((id) clase, sel_registerName ("sharedWorkspace"));
    return w != nullptr && ((BOOL (*) (id, SEL)) objc_msgSend) (w, sel_registerName ("accessibilityDisplayShouldReduceMotion"));
   #endif
}
} // namespace grav
