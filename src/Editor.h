#pragma once
#include "Procesador.h"
#include "Paneles.h"
#include "Soporte.h"
#include "Guia.h"
#include "Marea.h"
#include "Piezas.h"
#include "Biblioteca.h"

// La ventana de SKZ GRAVITY: «La marea», la estética elegida el 16/12/2026. El mar la ocupa entera (Marea): la luna es
// SHAPE y las siete zonas se arrastran directo. SENCILLO tiene lo justo: el estilo, Aprender y Sin SHAPE. AVANZADO se hunde en el
// agua: las bolas con su imán, la cortina, comparar y A/B; lo demás (armónicos, velocidad de la medida, centro y costados,
// objetivos, la curva de cerca) está en «Más». En la app, abajo, la tira con la onda, play, abrir y guardar el WAV.
class Editor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Editor (Procesador&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    void timerCallback() override;
    void textos();                 // pone los textos en el idioma elegido
    void llenarObjetivos();
    void elegirObjetivo (const juce::String& id);
    void objetivoPropio (const juce::Array<juce::File>& temas);   // vacío = abrir el selector de archivos
    // La referencia propia de cada zona (otro tema, un stem u otro objetivo). zonas: un bit por zona.
    void refDeArchivos (unsigned zonas, const juce::Array<juce::File>& temas);   // vacío = abrir el selector de archivos
    void elegirRefZona (int zona, int cual);   // lo elegido en esa parte del menú de la zona
    void leerObjetivo();           // el objetivo cambió por la referencia de una zona: la ventana lo vuelve a leer
    // La biblioteca de referencias (las que cargó el usuario) y el tono: la referencia se pasa al tono del tema
    void abrirBiblio (bool si, int zona = -1);   // zona: se abrió para elegir la referencia de esa zona
    void menuTono();
    void elegirTono (int cual);
    struct FuenteTono { juce::String id, nombre; int tono = -1, corrido = 0; bool aMano = false, fina = false; };
    std::vector<FuenteTono> fuentesTono() const;   // el estilo elegido y las referencias de las zonas que tienen notas
    juce::String textoTono (bool corto) const;     // «En tu tono: FA → DO#» (vacío: no hay nada que pasar)
    std::vector<juce::String> tonoIds;            // las que mostró el último menú del tono
    juce::String tonoDice;
    int biblioVista = -1;
    int biblioPrueba = 0;          // pruebas (SKZ_BIBLIO_CARGAR, SKZ_BIBLIO, SKZ_MENU_TONO)
    double biblioHasta = 0.0;
    bool biblioCartel = false, biblioMenu = false;
    void ubicarBiblio();
    bool tonoPrueba = false;
    void nombresDeRef();           // pasa a la vista a quién mira cada zona
    std::vector<grav::Objetivo> refsMenu;      // las referencias guardadas que mostró el último menú de zona
    int nivelPedido = -1;          // pruebas (SKZ_REF_ZONA con |forma o |nivel): cómo poner la que se está midiendo
    int refPrueba = 0;
    double refHasta = 0.0;
    void botonFix();
    void anotarFix (const juce::String& escrito, int gravedad, const juce::String& quien, const juce::Image& captura, bool mandar);
    void mandarFix (const juce::String& id);
    void botonActualizar();
    void mostrarActualizacion (const skz::soporte::Novedad&);
    void instalarActualizacion (const skz::soporte::Novedad&);
    void pruebas();                // SKZ_CAPTURA y compañía: foto, números y cerrar
    void guardar() { proc.guardarGlobal(); }
    void abrirGuia (int paso = 0);
    void menuRedes();
    // lo que se ve: cada pieza es de un grupo, y el mar dice cuánto se ve cada grupo mientras entra o se va
    enum Grupo { arriba, sencillo, bajoLuna, oir, fila, siempre, datos };
    struct Pieza { juce::Component* c; Grupo grupo; bool va; };
    std::vector<Pieza> piezas;
    void mostrar (juce::Component&, Grupo, bool va);
    void asomar();                 // en cada cuadro: cuánto se ve cada pieza
    void ubicar();                 // dónde va cada cosa (cambia entre SENCILLO y AVANZADO)
    void ubicarMas();
    float acomodarMas (float escala);   // devuelve el alto que ocupó
    void abrirMas (bool si), abrirCerca (bool si, int zona = -1);
    bool conTira() const { return (bool) proc.ajustes.getProperty ("tira", vista.app); }   // la onda, abajo: en la app siempre arranca puesta
    // SHAPE
    void refrescarShape();         // qué botones se ven, cuáles están prendidos y qué dicen
    void leerShape();              // pasa a la vista lo que eligió el usuario y lo que calculó el plan
    void elegirMas (int cual);     // Más: M/S, drop y break, tipo de armónicos, copiar A/B, olvidar (y máximo y fineza, que van en la fila de abajo)
    void ponerPartes (bool si);    // modo normal (una sola corrección) o drop y break: se entra y se sale sin perder lo aprendido
    void ponerLiviano (bool si);   // bajo rendimiento, para compus flojas: es de esta máquina, no del proyecto
    bool lentoSugerido = false, lentoVisto = false;   // la placa bajó sola hasta el piso: se ofrece el bajo rendimiento
    void guardarWav();             // la app: el tema entero con SHAPE a un WAV nuevo
    void cortinaDeZona (int i);    // Mayús + clic en una zona
    // BOOST por zona
    void menuZona (int zona), elegirZona (int zona, int cual);   // la nota de una zona o clic derecho: su menú
    void refDeZona (int zona, bool prendido);
    void salirDelSeteo();      // lo que ponía el seteo en SUB, BOMBO y BAJO queda a mano (sin salto)                    // el botón REF de una zona
    juce::String nombreNota (int cual) const;                    // DO … SI (C … B en inglés)
    int parteDeResultados() const;                               // de qué parte se muestran las cuentas
    int huellaNotas = -1;
    juce::String textoAprender (int parte, bool corto) const;
    juce::TextButton bGuardarWav, bAprender, bAprDrop, bAprBreak, bCon, bSin, bDelta, bSoloArm, bA, bB, bAutoGain, bArm, bMas, bCortina;
    juce::TextButton bBorrar, bMSep, bPartes, bFino, bCopiarAB, bOlvidar, bCerrarMas, bCerrarCerca;
    juce::TextButton bNormal, bSalirPartes;   // «Normal» al lado de «Drop y break» (Más) · la salida, al lado de los de aprender
    juce::TextButton bLiviano, bLento;        // bajo rendimiento: en Más › Ver · arriba, cuando está puesto o cuando la placa no da abasto
    std::array<juce::TextButton, 4> bTipo;
    grav::Deslizador dAlisado, dMaximo;
    grav::Rotulo rDice { 14.0f, skz::tinta::cielo }, rVersion { 11.5f, skz::tinta::cielo }, rOir { 14.0f, skz::tinta::rotulo }, rAjuste { 14.0f, skz::tinta::rotulo },
                 rAviso { 13.0f, skz::tinta::oro }, rNota { 12.5f, skz::tinta::cielo }, rTema { 14.0f, skz::tinta::blanca };
    std::array<grav::ResultadoParte, grav::PARTES> resShape;
    int shapeVisto = -1;
    bool shapePendiente = false;   // se movió algo de SHAPE con el mouse: el plan se rehace en el próximo cuadro, no en cada movimiento
    juce::String huellaFila;
    double aprendeDesde = -1.0;
    double wavCartelHasta = 0.0;
    int wavAntes = 0;
    juce::File wavDestino;
    // pruebas automáticas: SKZ_APRENDER="segundo:parte:duración,…" hace aprender solo; SKZ_GUARDAR_WAV guarda el WAV antes de la foto
    struct PasoPrueba { double t = 0.0; int parte = 0; double dura = 0.0; int estado = 0; };
    std::vector<PasoPrueba> pasosPrueba;
    int wavPrueba = 0;
    int seteoPrueba = 0;       // pruebas: SKZ_SETEO ya puesto
    double seteoHasta = 0.0;
    bool menuPrueba = false;   // pruebas: ya sacó las fotos de los menús de las zonas (SKZ_MENU_ZONA)
    int gestosPrueba = 0;   // pruebas: los gestos del mouse (SKZ_GESTOS)
    juce::var gestosDicen;
    double gestosHasta = 0.0;
    juce::var gestos (bool olvidarAlFinal);
    int fixPrueba = 0;   // pruebas: 0 nada, 1 anotando o mandando un FIX, 2 listo
    juce::String fixPruebaDice;
    juce::DrawableButton bRedes { "redes", juce::DrawableButton::ImageFitted };   // el logo de BE SKILLZ: abre el menú con sus redes
    int objetivoVisto = 0;
    std::unique_ptr<grav::Guia> guia;

    Procesador& proc;
    skz::AspectoMarea aspecto, aspectoMas;
    grav::Vista vista;
    grav::Marea marea;
    grav::PanelOnda pOnda;
    grav::CajaMas cajaMas;
    grav::CajaCerca cajaCerca;
    grav::CajaBiblio cajaBiblio;
    grav::PanelCurva pCurva;
    grav::PanelMedidores pMed;
    juce::TooltipWindow ayuda { this, 700 };

    juce::TextButton bAbrir, bPlay, bModo, bIdioma, bFix, bActualizar, bAyuda;
    juce::ComboBox cObjetivo;
    juce::TextButton bPropio, bCopiar, bPegar, bCarpeta;
    juce::TextButton bBiblio, bTono;   // «Tus referencias» y el tono, abajo del estilo
    juce::TextButton bLenta, bRapida, bTema, bMs, bVerOnda, bVerCurva, bReiniciar;
    std::unique_ptr<juce::FileChooser> selector;

    juce::String idObjetivo;
    int objetivosVersion = -1;
    juce::Rectangle<int> zonaTira;
    juce::String nota;             // de dónde sale el objetivo (en Más; en SENCILLO solo si hay algo para avisar)
    double copiadoHasta = 0.0;
    bool buscandoActualizacion = false;
    double inicio = 0.0;
    bool capturaHecha = false;
    int cartelPrueba = 0;          // pruebas (SKZ_CARTEL)
    bool hundido = false;          // pruebas (SKZ_HUNDIR)
    bool guiaPendiente = false;    // la ayuda de la primera vez sale cuando termina la entrada
    juce::int64 cuadros = 0;
    juce::String fraseAntes;
    bool esInstalada = false;      // dice «instalada» o «copia de prueba» al lado de la versión

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};
