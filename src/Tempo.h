#pragma once
#include <vector>

// EL TEMPO (22/12/2026; se pidió una biblioteca de referencias para ubicarlas «por género, por BPM o por algún otro dato»).
// Al medir un tema se anota, cada 4 ms, cuánto suena en los graves y en todo. De ahí sale el tempo: cada cuánto se repiten los
// golpes. Sirve para la música con pulso parejo (la de pista); si no se repite nada, queda en 0 (no se sabe). Puede errarle por
// el doble o la mitad: por eso en la biblioteca se ve y se corrige a mano.
namespace grav
{
constexpr double TEMPO_CUADROS = 250.0;   // cuadros por segundo de esa anotación (más o menos: es un número entero de muestras)
// graves y todo: el volumen (RMS) de cada cuadro. Devuelve los BPM (entre 60 y 200), o 0 si no hay un pulso claro.
float tempoDe (const std::vector<float>& graves, const std::vector<float>& todo, double cuadrosPorSegundo);
} // namespace grav
