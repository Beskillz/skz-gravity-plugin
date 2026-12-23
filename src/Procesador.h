#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <thread>
#include "Analizador.h"
#include "Objetivos.h"
#include "Motor.h"

// SKZ GRAVITY: el audio pasa por el motor de SHAPE (que, si no hay nada que hacer, no lo toca: sale tal cual, bit a bit) y lo
// que entra y lo que sale se le pasa al analizador, que mide en su propio hilo.
// No hay parámetros para automatizar: todo el estado viaja en el proyecto y solo cambia desde la ventana.
// En la app suelta además puede reproducir un tema (Abrir tema), que reemplaza la entrada.
class Procesador final : public juce::AudioProcessor, private juce::Timer
{
public:
    Procesador();
    ~Procesador() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;
    void reset() override { motor.reiniciar(); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SKZ GRAVITY"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    grav::Analizador analizador;
    grav::Objetivos objetivos;
    // El objetivo elegido. Viaja ADENTRO del proyecto (la curva entera, no solo el nombre): en otra PC, o si se borra el
    // archivo, el proyecto sigue midiendo y sonando igual.
    // «objetivo» es el que se USA: el elegido en la lista (objetivoBase) con el pedazo de cada zona que tiene referencia propia.
    grav::Objetivo objetivo;
    grav::Objetivo objetivoBase;
    bool elegirObjetivo (const juce::String& id);   // false si no está en la lista (queda el que había)
    // ── La referencia propia de cada zona (viaja en el proyecto, como el objetivo) ──
    // zonas: un bit por zona. nivel: 1 copia también el volumen de la zona, 0 solo la forma, −1 lo decide solo (tema entero o stem).
    grav::RefsZona refZona;
    void ponerRefZona (unsigned zonas, const grav::Objetivo& referencia, int nivel = -1);
    void sacarRefZona (unsigned zonas);
    void nivelRefZona (int zona, bool nivel);       // cambia el modo de esa zona y de las que se pusieron junto con ella
    bool hayRefZona() const { for (const auto& r : refZona) if (r.hay) return true; return false; }
    // ── El tono (22/12): el estilo y las referencias se pasan al tono del tema en que se trabaja ──
    // El tono del tema: el que eligió el usuario; si no, la nota de su bajo (si la puso), lo que salga de lo aprendido, o la
    // nota del bombo. Sin ninguno, no se sabe y nada se pasa todavía.
    struct TonoTema { int nota = -1; int banda = -1; int origen = 0; };   // origen: 0 no se sabe · 1 elegido · 2 la nota del bajo · 3 lo aprendido · 4 la nota del bombo
    TonoTema tonoTema() const;
    int tonoPuesto = -1;                            // el que eligió el usuario (−1: que lo saque solo)
    bool convertirTono = true;                      // un proyecto guardado con una versión anterior lo abre apagado: suena como sonaba
    void ponerTonoTema (int nota);
    void ponerConvertir (bool);
    void ponerTonoDe (const juce::String& id, int nota);   // corrige en qué tono está el estilo o la referencia con ese id (−1: que lo saque solo)
    int corridoBase = 0;                            // cuántos semitonos se corrió el estilo elegido…
    std::array<int, grav::NZ> corridoRef {};        // …y la referencia propia de cada zona
    // Deja el objetivo en uso a mano para SKZ COSMOS: Documentos › SKZ GRAVITY › objetivo-en-uso.json (el formato «objetivo 2»
    // más «enUso»: las frecuencias de las bandas y las zonas). Lo llaman la ventana (al abrir y al elegir) y el proyecto al
    // abrirse; nunca el hilo del audio ni la búsqueda de plugins del DAW. En las pruebas, solo con SKZ_GRAVITY_CARPETA.
    void anunciarObjetivo();
    static juce::File archivoObjetivoEnUso();
    std::atomic<int> objetivoVersion { 0 };         // cambia cuando el objetivo cambió sin pasar por la ventana (al abrir un proyecto)

    // ── SHAPE ──
    grav::Motor motor;
    grav::ConfigShape ranura[2];                    // A y B, para comparar dos ajustes
    int ranuraActiva = 0;
    grav::ConfigShape& cfg() { return ranura[ranuraActiva]; }
    void cambioShape();                             // después de tocar cfg(): rehace el plan y le avisa al DAW que el proyecto cambió
    std::array<grav::ParteAprendida, grav::PARTES> aprendido;   // 0: una sola · 1: drop · 2: break
    std::array<grav::ResultadoParte, grav::PARTES> resultados() const { std::lock_guard<std::mutex> l (llaveShape); return resultado; }
    std::atomic<int> shapeVersion { 0 };            // cambia cada vez que cambia el plan (para que la ventana se entere)
    void aprender (int parte);                      // empieza a aprender ese tramo; si ya estaba aprendiendo, lo corta
    void olvidar (int parte);
    int aprendiendo() const { return etapaAprender != 0 ? parteAprendiendo : -1; }
    bool calibrando() const { return etapaAprender >= 2; }
    void pulsoAprender();                           // lo llama el reloj mientras aprende (y las pruebas, a mano)
    // la app: guarda el tema entero con SHAPE como un WAV nuevo (tarda: va en un hilo aparte)
    void guardarWav (const juce::File& destino);
    std::atomic<int> wavEstado { 0 };               // 0 nada · 1 guardando · 2 listo · 3 no se pudo
    std::atomic<float> wavAvance { 0.0f };
    std::atomic<float> wavPico { -120.0f };         // el pico (dBFS) de lo que se guardó: si pasa de 0, va en 32 bits flotante, sin recortar
    juce::File temaArchivo;

    // objetivo, avanzado, velocidad, idioma, ms (ver centro y costados), verOnda, verCurva, verMedidores
    juce::ValueTree ajustes { "Ajustes" };
    void guardarGlobal();      // los ajustes de ahora quedan como punto de partida del próximo SKZ GRAVITY que se abra
    juce::String estadoComoTexto();                    // pruebas: lo que guardaría el proyecto, para mirarlo
    void cargarEstadoDeTexto (const juce::String&);    // pruebas: abrir un proyecto desde ese texto
    bool sinGuardar = false;   // en las pruebas automáticas (SKZ_CAPTURA) no se guarda nada en la PC

    // objetivo propio: medir varios temas en un hilo aparte
    // zonas = 0: un objetivo propio nuevo (queda en la lista). Con zonas: la referencia propia de esas zonas (queda en refMedida).
    void medirPropio (const juce::Array<juce::File>& temas, const juce::String& nombre, unsigned zonas = 0);
    std::atomic<unsigned> propioZonas { 0 };
    grav::Objetivo refMedida;               // se lee después de propioEstado (2)
    std::atomic<int> propioEstado { 0 };    // 0 nada, 1 midiendo, 2 listo, 3 no se pudo
    std::atomic<float> propioAvance { 0.0f };
    std::atomic<int> propioCual { 0 }, propioTotal { 0 };
    juce::String propioId, propioError;     // se leen después de propioEstado (2 o 3)
    // ── La biblioteca (22/12): cada tema que carga el usuario queda guardado como una referencia suya, con su género ──
    // Se miden de a uno en el mismo hilo (propioEstado, propioCual, propioTotal y propioAvance cuentan cómo va).
    void medirBiblioteca (const juce::Array<juce::File>& temas, const juce::String& genero);
    void cortarMedicion() { cortarPropio = true; }   // deja de medir: lo que ya entró, queda
    std::atomic<int> propioModo { 0 };      // qué se mide: 0 un estilo propio · 1 la referencia de una zona · 2 temas para la biblioteca
    std::atomic<int> biblioVersion { 0 };   // sube con cada tema que entra a la biblioteca (la ventana la vuelve a leer)
    std::atomic<int> biblioNuevas { 0 };    // cuántos entraron en la última tanda
    void usarDeBiblioteca (const grav::Objetivo&);   // una referencia de la biblioteca, para todo el tema
    void datosDeBiblioteca (const grav::Objetivo&);  // se le corrigió el nombre, el género, el BPM o el tono: si está en uso, se entera

    // reproductor de la app suelta
    bool esApp() const { return wrapperType == wrapperType_Standalone; }
    bool abrirTema (const juce::File&);
    void alternarTema();
    void buscarTema (double segundos);
    bool hayTema() const { return lector != nullptr; }
    bool temaSonando() const { return transporte.isPlaying(); }
    double temaPosicion() const { return transporte.getCurrentPosition(); }
    double temaDuracion() const { return transporte.getLengthInSeconds(); }
    juce::String temaNombre;
    std::atomic<float> ondaAvance { 1.0f };
    juce::AudioFormatManager formatos;

private:
    std::unique_ptr<juce::AudioFormatReaderSource> lector;
    juce::AudioTransportSource transporte;
    juce::TimeSliceThread hiloLectura { "SKZ GRAVITY lectura" };
    bool mudo = false;   // SKZ_MUDO=1: la app mide pero no suena (para las pruebas automáticas)
    std::thread hiloOnda, hiloPropio, hiloCalibrar, hiloWav;
    void timerCallback() override { pulsoAprender(); }
    void recalcular();
    void recomponer();                              // arma «objetivo» otra vez y rehace el plan
    bool armarObjetivo (bool siempre);              // «objetivo» con cada cosa en el tono del tema; false si no hizo falta (nada se corrió distinto)
    mutable std::mutex llaveShape;
    std::array<grav::ResultadoParte, grav::PARTES> resultado;
    int parteAprendiendo = -1, etapaAprender = 0;   // 0 nada · 1 juntando · 2 esperando que pare la grabación · 3 calibrando los armónicos
    grav::Aprendido aprendidoNuevo;
    std::array<float, grav::NP> perfilNuevo {};
    bool hayPerfilNuevo = false;
    std::array<grav::CalibArm, grav::NG> calibNueva;
    std::atomic<bool> calibrado { false };
    std::vector<float> copiaR;                      // cuando la pista es mono
    std::atomic<bool> cortarOnda { false }, cortarPropio { false };
    static juce::File archivoGlobal();
    void cargarGlobal();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Procesador)
};
