#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <mutex>
#include "Bandas.h"
#include "Tono.h"
#include "Tempo.h"

// Los objetivos: la curva a la que se quiere parecer la mezcla (total, centro y costados) y su franja (cuánto varía en el estilo).
//   · de fábrica: por ahora DE MUESTRA, hechos a mano (los de verdad salen de los temas que elija el autor, en otra tanda);
//   · propios: los que arma cada uno con sus temas, guardados en Documentos › SKZ GRAVITY › objetivos.
// Formato «SKZ GRAVITY objetivo 2» (06/12): las curvas van alisadas por ENERGÍA a un tercio de octava y se suma la energía de
// cada zona (z) con su franja (zsd) y el volumen de la parte fuerte. Los «objetivo 1» (el boceto y la 0.1.0) se siguen leyendo:
// sus zonas salen de la curva, pero conviene armarlos de nuevo.
namespace grav
{
struct Objetivo
{
    juce::String id, nombre, grupo;      // grupo: fabrica, academia o propio
    bool muestra = false;
    float lufs = std::numeric_limits<float>::quiet_NaN();
    float lufsFuerte = std::numeric_limits<float>::quiet_NaN();   // el volumen de la parte fuerte (lo más fuerte del corto plazo)
    int temas = 0;
    int formato = 2;                     // 1: hecho con la 0.1.0 o el boceto (zonas sacadas de la curva)
    Curva t {}, m {}, s {}, sd {};
    Zonas z {}, zsd {};                  // la energía de cada zona y cuánto varía
    // Con referencia propia en alguna zona, la mezcla se sigue alineando con la curva del objetivo ELEGIDO: así cambiarle la
    // referencia a una zona no corre la lectura de las otras. No se guarda: la pone «componer».
    Curva tAlinea {};
    bool hayAlinea = false;
    const Curva& paraAlinear() const { return hayAlinea ? tAlinea : t; }
    void zonasDeLaCurva();               // llena z y zsd con lo que dice la curva (objetivos de muestra y formato 1)

    // ── El tono (22/12): para pasarlo al tono del tema en que se trabaja ──
    // mf y sf: el centro y los costados SIN alisar (a la misma altura que m y s): ahí están las notas enteras. Lo traen los
    // medidos desde esta versión; los de antes no: de la curva alisada la nota no se puede sacar sola (sale mal), así que su tono
    // queda sin saber hasta que el usuario lo diga; con eso sí se pasan, desde la curva alisada (alcanza, pero es menos fino).
    // Las curvas de muestra no tienen notas: no hay nada que pasar.
    Curva mf {}, sf {};
    bool hayFina = false;
    int tono = -1;                       // la nota de sus graves (0 = DO … 11 = SI; −1: no tiene, o no sobresale ninguna)
    float tonoClaro = 0.0f;              // dB entre esa nota y la que le sigue (con poco, puede ser la otra)
    bool tonoAMano = false;              // la corrigió el usuario: no se vuelve a adivinar
    int corrido = 0;                     // semitonos que se corrió para usarlo (lo pone «enTono»; no se guarda)
    Curva fina() const;                  // el total sin alisar (o el alisado, si no lo trae)
    void medirTono();                    // llena tono y tonoClaro con lo que dice la curva (si no lo puso el usuario)

    // ── La biblioteca (22/12): los datos para encontrar una referencia entre muchas ──
    juce::String genero;                 // lo pone el usuario
    float bpm = 0.0f;                    // sale al medir el tema (0: no se sabe); se puede corregir
    bool bpmAMano = false;
    float bpmMedido = 0.0f;              // el que encontró solo (queda aunque el usuario ponga otro, para poder volver)
    double segundos = 0.0;               // cuánto duran los temas medidos
    juce::int64 fecha = 0;               // cuándo se midió (milisegundos)
    juce::String archivo;                // de qué archivo de la biblioteca salió (no se guarda adentro)
    bool esEstilo = false;               // está en «objetivos» (un estilo propio), no en «referencias» (no se guarda adentro)
};
// El mismo objetivo con sus notas corridas «semitonos»: las curvas, y la energía de cada zona (una nota que cruza los 60 Hz
// cambia de columna). Con 0, o si no tiene notas, vuelve tal cual.
Objetivo enTono (const Objetivo&, int semitonos);

// Lo que se mide de un tema entero para armar un objetivo propio.
struct MedidaTema
{
    Curva m {}, s {};
    float lufsI = std::numeric_limits<float>::quiet_NaN(), lufsFuerte = std::numeric_limits<float>::quiet_NaN();
    double duracion = 0.0;
    int cuadros = 0;
    float bpm = 0.0f;                    // 0: no se le encontró un pulso
};

juce::File carpetaDatos();                    // Documentos › SKZ GRAVITY (o SKZ_GRAVITY_CARPETA, para las pruebas)
juce::File carpetaObjetivos();
juce::File carpetaReferencias();              // Documentos › SKZ GRAVITY › referencias: lo medido para la referencia propia de una zona

// ── La referencia propia de una zona (09/12: «que pueda poner referencias de platos, vocales, low, hi») ──
// Cada zona puede mirar a otra referencia que el resto: los PLATOS de un tema, la VOZ de otro, los graves de un stem.
// «o» es lo medido de ese tema o stem (la curva entera, en el formato de siempre) o un objetivo de la lista: la zona toma su pedazo.
//   nivel = true:  la forma adentro de la zona Y su volumen (un tema entero: se alinea al objetivo como si fuera una mezcla);
//   nivel = false: solo la forma; el volumen de la zona queda el del objetivo (un stem suelto no dice cuánto pesa en la mezcla).
// Las zonas puestas juntas (GRAVES, MEDIOS, AGUDOS) llevan el mismo «grupo»: entre ellas conservan el balance de la referencia.
struct RefZona
{
    bool hay = false;
    Objetivo o;
    bool nivel = true;
    int grupo = 0;
};
using RefsZona = std::array<RefZona, NZ>;
constexpr float REF_FORMA_MAX = 12.0f, REF_NIVEL_MAX = 18.0f;   // dB: lo más que la referencia de una zona se aparta del objetivo
constexpr float STEM_DB = 24.0f;                                // si contra el objetivo sus zonas difieren más que esto entre sí, es un stem
// El objetivo que se usa de verdad: el elegido, con el pedazo de cada zona que tiene referencia propia (sin ninguna, el mismo).
Objetivo componer (const Objetivo& base, const RefsZona&);
// ¿Es un stem suelto (un instrumento solo) y no un tema entero? Contra el objetivo le faltan zonas enteras.
bool pareceStem (const Objetivo& ref, const Objetivo& base);

class Objetivos
{
public:
    Objetivos();
    int cantidad() const;
    Objetivo copia (int i) const;
    int buscar (const juce::String& id) const;   // −1 si no está
    void recargarPropios();                      // lee la carpeta otra vez

    // Arma un objetivo propio con esas medidas y lo guarda; devuelve su id (vacío si no se pudo guardar).
    juce::String agregarDeTemas (const juce::String& nombre, const std::vector<MedidaTema>& temas);
    // Pegado o abierto desde un .json: lo guarda como propio (con id nuevo). Devuelve el id, o vacío si el texto no es un objetivo.
    juce::String agregarDeTexto (const juce::String& json);
    static juce::String aTexto (const Objetivo&);
    static bool deTexto (const juce::String& json, Objetivo&);
    // El objetivo que trae guardado un proyecto y no está en esta PC: queda en la lista (sin escribir nada en el disco).
    void agregarDeProyecto (const Objetivo&);

    // Mide un tema entero (tarda: desde un hilo aparte). avance va de 0 a 1.
    static bool medirTema (juce::AudioFormatReader&, MedidaTema&, const std::atomic<bool>& cortar, std::atomic<float>& avance);
    static Objetivo deTemas (const juce::String& nombre, const std::vector<MedidaTema>&);

    // La referencia propia de una zona: lo mismo que se mide para un objetivo propio, pero no entra en la lista de objetivos.
    static Objetivo referenciaDeTemas (const juce::String& nombre, const std::vector<MedidaTema>&);
    static bool guardarReferencia (const Objetivo&);               // en carpetaReferencias(), con su nombre (pisa la del mismo nombre)
    // El usuario corrigió en qué tono está: queda anotado en su archivo (estilo propio o referencia), para la próxima vez.
    bool guardarTono (const Objetivo&);
    // ── La biblioteca: todo lo que cargó el usuario, junto ──
    // Las referencias (Documentos › SKZ GRAVITY › referencias) y los estilos propios (› objetivos), cada uno con su archivo.
    static std::vector<Objetivo> biblioteca();
    // Reescribe el archivo de esa entrada con el nombre, el género, el BPM y el tono que trae (las curvas no se tocan).
    static bool guardarDatos (const Objetivo&);
    // La manda a la papelera (el archivo de la biblioteca; los temas del usuario no se tocan nunca).
    static bool borrarDeBiblioteca (const Objetivo&);
    void agregarDeBiblioteca (const Objetivo&);   // para elegirla como estilo de todo el tema: queda en la lista de este proyecto
    static std::vector<Objetivo> referenciasGuardadas();           // las más nuevas primero

private:
    mutable std::mutex llave;
    std::vector<Objetivo> lista, deProyecto;
    int fabricados = 0;
    static bool leer (const juce::var&, Objetivo&);
};
} // namespace grav
