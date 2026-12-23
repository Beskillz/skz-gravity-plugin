#pragma once
#include "Piezas.h"

// LA BIBLIOTECA DE REFERENCIAS (22/12/2026: «una biblioteca de referencias bien ordenada. Las referencias las carga cada
// productor. […] Que se puedan ver todas las referencias cargadas y ubicarlas por género, por BPM o por algún otro dato que sirva
// para encontrarlas. La idea es ir y laburar directamente con las referencias que cada uno haya cargado»).
// Una caja que tapa la ventana con la lista de todo lo que cargó el usuario: sus referencias (Documentos › SKZ GRAVITY ›
// referencias, una por tema) y sus estilos propios (› objetivos). Cada una con su nombre, su género (lo pone el usuario), su BPM y
// su tono (salen al medir y se corrigen), su volumen y cuándo se cargó. Se busca, se filtra por género y se ordena por cualquier
// columna; con doble clic se usa para todo el tema (o para la zona desde la que se abrió).
namespace grav
{
class CajaBiblio final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit CajaBiblio (Vista&);
    ~CajaBiblio() override;
    float u = 1.0f;
    void abrir (int zona);                 // −1: para todo el tema; de 0 a 6: se abrió desde esa zona
    void leer();                           // lee las carpetas otra vez (lo elegido se conserva)
    void textos();                         // el idioma
    void acomodar();
    void cargar (const juce::Array<juce::File>& temas);   // vacío: abre el selector de archivos; después pregunta el género
    void ponerMidiendo (const juce::String&, bool cortable);   // «Cargando 2 de 5 · 40 %» (vacío: no se está midiendo); cortable: son temas para la biblioteca
    int paraZona = -1;
    juce::String enUso;                    // el id de la que está puesta para todo el tema
    std::array<juce::String, NZ> enZonas;  // y el de la que mira cada zona
    int cantidad() const { return (int) todas.size(); }
    // lo que le pide a la ventana
    std::function<void (const Objetivo&)> alUsar;                       // para todo el tema
    std::function<void (const Objetivo&, unsigned)> alUsarEnZonas;      // para esas zonas (un bit por zona)
    std::function<void (const juce::Array<juce::File>&, const juce::String&)> alCargar;   // medir esos temas, con ese género
    std::function<void (const Objetivo&)> alCambiar;                    // se le corrigió un dato a esa
    std::function<void()> alCerrar, alCortar;
    void paint (juce::Graphics&) override;
    void resized() override { acomodar(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    // pruebas
    juce::var estado() const;              // lo que se ve: cuántas, el orden, los renglones
    void elegirFila (int fila) { lista.selectRow (fila); }
    void usarElegida() { usar(); }
    void menuPrueba() { menuDatos (true); }
    void ordenarPor (int columna);
    void filtrar (const juce::String& texto, const juce::String& genero);

private:
    enum Columna { colNombre, colGenero, colBpm, colTono, colLufs, colFecha, COLUMNAS };
    struct Tramo { float x, w; };
    std::array<Tramo, COLUMNAS> columnas() const;
    juce::String titulo (int columna) const;
    juce::String celda (const Objetivo&, int columna) const;
    void armar();                          // filtra y ordena lo que se ve
    void llenarGeneros();                  // la lista de géneros del filtro
    juce::StringArray archivosElegidos() const;
    void elegirArchivos (const juce::StringArray&);
    void botones();                        // cuáles se pueden tocar
    std::vector<int> elegidas() const;     // índices en «todas»
    void usar();
    void menuZonas();
    void menuDatos (bool conUsar);
    void hacer (int r);
    void pedirTexto (const juce::String& tituloCartel, const juce::String& mensaje, const juce::String& inicial, std::function<void (juce::String)>);
    void cambiar (const std::function<void (Objetivo&)>&);   // a todas las elegidas, y lo guarda
    void borrar();
    void preguntarGenero (const juce::Array<juce::File>& temas);
    juce::Rectangle<float> cabecera() const;
    // ListBoxModel
    int getNumRows() override { return (int) vistas.size(); }
    void paintListBoxItem (int fila, juce::Graphics&, int w, int h, bool elegida) override;
    void listBoxItemClicked (int fila, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { usar(); }
    void selectedRowsChanged (int) override { botones(); }
    void returnKeyPressed (int) override { usar(); }
    void deleteKeyPressed (int) override { borrar(); }

    Vista& vista;
    std::vector<Objetivo> todas;
    std::vector<int> vistas;
    int orden = colFecha;
    bool alReves = true;                   // lo último que se cargó, arriba
    int encima = -1;                       // la columna con el mouse encima (en la cabecera)
    juce::String midiendo, ultimoGenero;
    bool sePuedeCortar = false;
    juce::String filtroGenero;             // vacío: todos; «-»: las que no tienen
    juce::StringArray generos;
    juce::ListBox lista;
    juce::TextEditor buscar;
    juce::ComboBox cGenero;
    juce::TextButton bCargar, bUsar, bZona, bDatos, bBorrar, bCerrar;
    std::unique_ptr<juce::FileChooser> selector;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CajaBiblio)
};
} // namespace grav
