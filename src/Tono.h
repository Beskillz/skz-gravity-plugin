#pragma once
#include "Bandas.h"

// EL TONO (22/12/2026: «cuando cargo una referencia, quiero que se convierta al tono en el que estoy trabajando. Hoy
// trabaja sobre la referencia en su propio tono y por eso no me suena igual en mi tema»).
// Lo que se mide de un tema trae sus notas —sobre todo las de los graves: el bajo, el bombo afinado— en SU tono. Si la
// referencia está en FA y el tema en LA, la joroba de los graves del objetivo cae en 43 Hz y la del tema en 55: SHAPE infla
// donde no hay nada y baja la nota que sí está, y parte de esa energía cae en otra columna (SUB en vez de BOMBO).
// Acá están las tres cuentas que lo arreglan, todas sobre la curva de 125 bandas (que van de a semitono y caen sobre las notas):
//   · partir una curva en lo que NO depende del tono (el piso: golpes, ruido, platos) y lo que sí (las notas, que sobresalen);
//   · encontrar la nota de los graves (la que más pesa contando sus armónicos);
//   · correr las notas tantos semitonos, dejando el piso donde está.
namespace grav
{
constexpr int TONO_MAX = 7;                    // semitonos: lo más que se corre una referencia (hasta una quinta)
constexpr double NOTAS_HASTA = 2500.0;         // de acá a una octava más arriba las notas dejan de correrse (ahí ya no hay tono: son platos y aire)
constexpr double GRAVES_DE = 27.0, GRAVES_A = 135.0;   // dónde se busca la nota de los graves (de LA0 a DO3)

// El piso de una curva medida (dB): lo que queda sin las notas. Para cada banda, el valor que deja al 30 % de sus vecinas (8
// semitonos a cada lado) por debajo, suavizado; nunca pasa de la curva.
Curva pisoSinNotas (const Curva& db);
// Parte una curva (dB) en potencia: lo que queda fijo y las notas (lo que sobresale del piso, hasta NOTAS_HASTA). fijo + notas = la curva.
void partirNotas (const Curva& db, std::array<double, NB>& fijo, std::array<double, NB>& notas);
// La misma curva con las notas corridas «semitonos» (positivo: más agudo). La energía de las notas se conserva.
Curva correrNotas (const Curva& db, int semitonos);

struct Tono
{
    int nota = -1;            // 0 = DO … 11 = SI; −1: no sobresale ninguna (una curva de muestra, un stem de platos, silencio)
    float claridad = 0.0f;    // dB entre esa nota y la que le sigue: con poco, puede ser la otra (suele ser la quinta)
    int banda = -1;           // la banda más fuerte de esa nota entre GRAVES_DE y GRAVES_A
};
// La nota de los graves de una curva (dB): la que más pesa entre GRAVES_DE y GRAVES_A contando sus armónicos (un bajo los tiene;
// un bombo, que es casi un seno, pesa menos). Acierta unas 8 de cada 10 veces: por eso se muestra y se puede corregir.
Tono tonoDe (const Curva& totalDb);
// La banda más fuerte de una nota en los graves de esa curva (−1 si esa nota no sobresale ahí).
int bandaDeNota (const Curva& totalDb, int nota);
// Cuántos semitonos hay que correr algo que está en «de» para dejarlo en «a»: el camino más corto. Cuando hay dos caminos casi
// iguales (una cuarta para un lado o una quinta para el otro, o el tritono) y se sabe en qué banda está la nota de cada uno,
// gana el que deja la nota de la referencia más cerca de la del tema. Nunca más de TONO_MAX.
int semitonosAlTono (int de, int a, int bandaDe = -1, int bandaA = -1);
} // namespace grav
