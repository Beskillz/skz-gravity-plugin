#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include "Analizador.h"
#include "Objetivos.h"

// SHAPE: las cuentas (nada de esto corre en el hilo del audio).
// De lo que se aprendió de un tramo, del objetivo y de lo que eligió el usuario sale un PLAN: cuánto mueve cada campana del
// ecualizador, cuánto corrige el AUTO GAIN y cuánto agregan los armónicos. El hilo del audio (Motor) solo aplica el plan.
namespace grav
{
constexpr int NC = 60;                 // campanas del ecualizador: una cada 1/6 de octava, de 20 Hz a 18 kHz
constexpr double Q_CAMPANA = 5.4;
constexpr int PARTES = 3;              // 0: una sola corrección · 1: el drop · 2: el break
constexpr int NP = 25;                 // tercios de octava (40 Hz a 10 kHz) con que se reconoce si suena el drop o el break
constexpr int NG = 6;                  // generadores de armónicos: uno por zona de destino (BOMBO … PLATOS; al SUB no le llega nada de abajo)
inline double fCampana (int i) { return 20.0 * std::pow (2.0, i / 6.0); }
// Los coeficientes de una campana (receta de siempre, Audio EQ Cookbook): cosw y alfa dependen de la frecuencia y del ancho,
// que no cambian; solo se mueve la ganancia. Con 0 dB es exactamente «no hacer nada».
inline std::array<double, 5> coefCampana (double cosw, double alfa, double gDb)
{
    const double A = std::pow (10.0, gDb / 40.0), a0 = 1.0 + alfa / A;
    return { (1.0 + alfa * A) / a0, -2.0 * cosw / a0, (1.0 - alfa * A) / a0, -2.0 * cosw / a0, (1.0 - alfa / A) / a0 };
}
inline void baseCampana (int i, double sr, double& cosw, double& alfa, bool& vale)
{
    const double f = fCampana (i), w = 2.0 * 3.14159265358979323846 * f / sr;
    vale = f < 0.45 * sr;
    cosw = std::cos (w);
    alfa = std::sin (w) / (2.0 * Q_CAMPANA);
}

// Lo que elige el usuario (hay dos juegos, A y B, para comparar).
struct ConfigShape
{
    float cantidad = 0.4f;                         // la perilla de SHAPE, de 0 a 1
    float cortina[2] { 15.0f, 20500.0f };          // SHAPE solo toca entre estas dos frecuencias
    float alisado = 0.5f;                          // octavas (de 1/6 a 1): qué tan fino corrige
    float maximo = 6.0f;                           // dB como mucho (6, o 12 en Avanzado)
    bool ms = false;                               // centro y costados por separado
    bool partes = false;                           // una corrección para el drop y otra para el break
    bool autoGain = true;
    bool armonicos = false;
    int armTipo = 0;                               // 0: el de cada zona · 1: pares (cálido) · 2: impares (filoso) · 3: mezcla
    std::array<bool, NZ> armZona { false, true, true, true, true, true, true };   // la ✦ de cada zona
    std::array<float, NZ> armMezcla { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f }; // el DRY/WET de cada zona
    // ── BOOST por zona (se arrastra en las columnas) ──
    // Va en dB de ENERGÍA de la zona: lo que se pone es lo que la columna se mueve. No depende de la perilla ni de la cortina.
    std::array<float, NZ> zonaDb {};               // a mano, de −12 a +12
    std::array<bool, NZ> zonaRef {};               // REF: esa zona va sola a la referencia (lo de a mano se suma encima)
    bool zonaFina = true;                          // boost inteligente: adentro de la zona sube más donde más falta contra la referencia
    int notaBombo = -1, notaBajo = -1;             // en qué nota están el bombo y el bajo (0 = DO … 11 = SI; −1: sin afinar)
    int subDe = 0;                                 // el SUB sigue a: 0 el bombo · 1 el bajo · 2 los dos
    int seteo = 0;                                 // el seteo de graves (0: ninguno): SUB, BOMBO y BAJO siguen su receta; lo de a mano se suma
    bool hayBoost() const
    {
        if (seteo > 0) return true;
        for (int i = 0; i < NZ; ++i) if (zonaRef[(size_t) i] || std::abs (zonaDb[(size_t) i]) > 0.005f) return true;
        return false;
    }
};
constexpr float BOOST_MAX = 12.0f;                 // dB: hasta dónde se arrastra el boost de una zona

// Cómo responde un generador de armónicos con el tramo aprendido (se mide una vez, al aprender).
struct CalibArm
{
    bool hay = false;
    float rms = 0.0f;                  // el nivel de lo que alimenta al generador
    float eDest = 0.0f;                // la energía que ya había en la zona de destino
    float c[3] {}, eGen[3] {};         // por tipo (pares, impares, mezcla): cuánto de lo que sale es «lo mismo que entró» (se resta) y cuánta energía nueva deja en el destino
    float cruz[3] {};                  // por tipo: cuánto se parece lo nuevo a lo que ya había (si se parecen, se suman más que dos cosas sueltas; si va al revés, se restan)
};

struct ParteAprendida
{
    Aprendido a;
    bool hayPerfil = false;
    std::array<float, NP> perfil {};   // la huella del tramo para reconocerlo después (dB)
    std::array<CalibArm, NG> arm {};
};

// Lo que aplica el hilo del audio.
struct PlanParte
{
    bool hay = false;
    std::array<float, NC> gM {}, gS {};            // dB de cada campana: centro y costados
    float autoGain = 0.0f;                         // dB
    std::array<float, NG> armGan {}, armC {}, armNorm {};
    bool hayPerfil = false;
    std::array<float, NP> perfil {};
};
struct PlanShape
{
    PlanParte parte[PARTES];
    bool partes = false;
    std::array<int, NG> armTipo { 2, 2, 0, 0, 2, 1 };   // 0 pares · 1 impares · 2 mezcla
    std::array<float, NG> armFuerza { 3.0f, 3.0f, 2.5f, 2.5f, 3.0f, 4.0f };
};

// Lo que se muestra de cada parte.
struct ResultadoParte
{
    bool hay = false;                              // ya aprendió
    bool activo = false;                           // hay algo que aplicar: lo aprendido, o un boost a mano sin haber aprendido
    Curva pedM {}, pedS {}, respM {}, respS {};    // lo que se le pidió al ecualizador y lo que hace de verdad (dB)
    Curva pedBoost {};                             // del pedido, la parte que es de los boosts por zona (dB)
    float autoGain = 0.0f, errorAjuste = 0.0f;     // dB
    Zonas shape {}, armSube {};                    // por zona: cuánto mueve el ecualizador (todo junto) y cuánto suman los armónicos (dB)
    Zonas boost {};                                // por zona: de eso, cuánto es del BOOST (lo que se movió de verdad)
    Zonas automatico {};                           // por zona con REF: cuánto puso solo para llegar a la referencia (dB)
};

// ── las notas (para afinar el boost de los graves) ──
double hzDeNota (int midi);
// Las frecuencias de una nota (0 = DO … 11 = SI) que caen adentro de una zona (puede no haber ninguna, o dos en el BAJO).
std::vector<double> notasEnZona (int nota, int zona);
// A qué frecuencias apunta el boost de una zona con lo que eligió el usuario (vacío: parejo, sin afinar).
std::vector<double> afinacionDeZona (const ConfigShape&, int zona);
// La nota que más suena en una zona de lo aprendido (−1 si ninguna sobresale). Es una pista: abajo de 60 Hz el oído mide mejor.
int notaQueSuena (const Aprendido&, int zona, double* hz = nullptr);

float pesoCortina (double f, const float* cortina);
// De dónde saca cada generador lo que deforma, y a qué zona va lo que agrega.
struct BandaArm { double fuenteDe, fuenteA, destinoDe, destinoA; bool mono; int zona; };
BandaArm bandaArm (int g);

// El plan entero. sr: las muestras por segundo con que va a sonar.
// ── seteos de graves: recetas para SUB, BOMBO y BAJO armadas con la nota del bombo y la del bajo (las otras zonas no se tocan) ──
// 1 BOMBO ADELANTE: el SUB va con el bombo; el bombo sube en su nota (a +1,5 de la referencia) y el bajo se corre un poco (a −1).
// 2 BAJO ADELANTE: el SUB va con el bajo; el bajo sube en su nota (a +1,5) y el bombo se corre un poco (a −1).
// 3 CADA UNO EN SU NOTA: SUB, BOMBO y BAJO justo en la referencia (como REF), cada uno en su nota; el SUB tiene las dos.
// Con lo aprendido, los dB salen en cada cuenta de lo que le falta a cada zona contra la referencia (siguen a la perilla, al
// break y a lo que se aprenda de nuevo); sin aprender, son fijos. Sin nota puesta, esa zona va pareja.
constexpr int SETEOS = 3;
constexpr float SETEO_MAX = 6.0f;                 // dB: el que va adelante y el que se corre, nunca más que esto
// Lo que pone la receta en una zona de los graves (0 SUB, 1 BOMBO, 2 BAJO). falta: lo que pondría REF (sin el freno del break).
float recetaSeteo (int seteo, int zona, float falta, bool aprendida);
// Pone un seteo: el modo y a quién sigue el SUB; SUB, BOMBO y BAJO quedan sin nada a mano y sin REF (el seteo manda ahí).
void ponerSeteo (ConfigShape&, int seteo);
// Quién lleva el SUB en lo aprendido: 0 el bombo · 1 el bajo · −1 no se distingue (misma nota, muy pegadas o casi iguales).
// Se compara cuánto sobresale cada nota contra la forma del objetivo (los graves caen solos: a lo crudo, siempre ganaría la
// más aguda). dif: cuántos dB más sobresale la nota del bombo que la del bajo.
int quienLlevaElSub (const Aprendido&, const Objetivo&, int notaBombo, int notaBajo, float* dif = nullptr);

void calcularPlan (const std::array<ParteAprendida, PARTES>&, const Objetivo&, const ConfigShape&, double sr,
                   PlanShape&, std::array<ResultadoParte, PARTES>&);
// La respuesta (dB) de un juego de campanas en una frecuencia (para dibujar y para las pruebas).
double respuestaCampanas (const std::array<float, NC>& gananciasDb, double sr, double f);
// Para guardar en el proyecto.
juce::ValueTree aArbol (const ConfigShape&);
void deArbol (const juce::ValueTree&, ConfigShape&);
juce::ValueTree aArbol (const ParteAprendida&);
void deArbol (const juce::ValueTree&, ParteAprendida&);
} // namespace grav
