# SKZ GRAVITY · balance tonal de BE SKILLZ (el hermano que procesa de SKZ COSMOS)
# Plugin (VST3 + CLAP) y app suelta con el mismo código. JUCE 8 (AGPLv3) + clap-juce-extensions (MIT).
# Compilar (fuera de esta carpeta, ruta corta):  armar.ps1
cmake_minimum_required(VERSION 3.25)

# Mac: un solo binario para las Mac con Apple Silicon y con Intel, desde macOS 10.14 como toda la familia (va antes de project)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.14" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")

file(STRINGS VERSION SKZ_VERSION LIMIT_COUNT 1)
project(SKZGravity VERSION ${SKZ_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE y clap-juce-extensions: los de libs/ (en la Mac de GitHub los baja la receta); si no están, los de SKZ COSMOS, si está al lado.
set(SKZ_LIBS "${CMAKE_CURRENT_SOURCE_DIR}/libs" CACHE PATH "Carpeta con JUCE y clap-juce-extensions")
if(NOT EXISTS "${SKZ_LIBS}/JUCE/CMakeLists.txt")
    set(SKZ_LIBS "${CMAKE_CURRENT_SOURCE_DIR}/../SKZCOSMOS/libs")
endif()
add_subdirectory(${SKZ_LIBS}/JUCE ${CMAKE_BINARY_DIR}/JUCE)
add_subdirectory(${SKZ_LIBS}/clap-juce-extensions ${CMAKE_BINARY_DIR}/clap-juce-extensions EXCLUDE_FROM_ALL)

if(APPLE)
    set(SKZ_FORMATOS AU VST3 Standalone)
else()
    set(SKZ_FORMATOS VST3 Standalone)
endif()

juce_add_plugin(SKZGravity
    PRODUCT_NAME "SKZ GRAVITY"
    COMPANY_NAME "SKZ MACHINES"
    COMPANY_WEBSITE "https://beskillzmusic.com"
    BUNDLE_ID "com.beskillz.skzgravity"
    PLUGIN_MANUFACTURER_CODE Bskz
    PLUGIN_CODE Skzg
    FORMATS ${SKZ_FORMATOS}
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "SKZ GRAVITY mide el audio que entra por la entrada de sonido."
    VERSION ${SKZ_VERSION}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx EQ Analyzer
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/recursos/icono-512.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/recursos/icono-64.png")

clap_juce_extensions_plugin(TARGET SKZGravity
    CLAP_ID "com.beskillz.skzgravity"
    CLAP_FEATURES audio-effect equalizer analyzer mastering stereo)

target_sources(SKZGravity PRIVATE
    src/Procesador.cpp
    src/Analizador.cpp
    src/Objetivos.cpp
    src/Tono.cpp
    src/Tempo.cpp
    src/Shape.cpp
    src/Motor.cpp
    src/Paneles.cpp
    src/Biblioteca.cpp
    src/Letras.cpp
    src/Mar.cpp
    src/MarSimple.cpp
    src/Marea.cpp
    src/Editor.cpp)

if(MSVC)
    target_compile_options(SKZGravity PRIVATE /utf-8)
endif()

# El dibujo del mar (recursos/mar, para la placa de video) y las letras (recursos/fuentes: Jost y Bodoni Moda, las dos con licencia
# OFL). Si las letras no están en la carpeta, el plugin se arma igual y usa las del sistema más parecidas.
set(SKZ_RECURSOS recursos/logo-beskillz.svg recursos/mar/comun.glsl recursos/mar/escena.glsl recursos/mar/final.glsl)
foreach(letra BodoniModa-Regular BodoniModa-Italic Jost-Regular Jost-Medium)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/recursos/fuentes/${letra}.ttf")
        list(APPEND SKZ_RECURSOS recursos/fuentes/${letra}.ttf)
    endif()
endforeach()
juce_add_binary_data(SKZGravityRecursos SOURCES ${SKZ_RECURSOS})

# La placa de video: OpenGL directo (src/Mar.cpp), sin bibliotecas de otros.
if(APPLE)
    set(SKZ_PLACA "-framework OpenGL" "-framework AppKit")
elseif(WIN32)
    set(SKZ_PLACA opengl32 gdi32 user32)
endif()

target_compile_definitions(SKZGravity PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    SKZ_VERSION="${SKZ_VERSION}"
    # El buzón del FIX. Con esto aparece MANDAR (09/12/2026).
    SKZ_FIX_BUZON="https://buzon-fix.ia-center.workers.dev/api/fix")

target_link_libraries(SKZGravity
    PRIVATE
        SKZGravityRecursos
        ${SKZ_PLACA}
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# El programa de pruebas (consola): pasa archivos por el MISMO procesador del plugin, sin ventana ni placa de sonido, y saca
# números (bypass idéntico, respuesta de SHAPE, AUTO GAIN, mismo resultado con otro tamaño de bloque, gasto…).
juce_add_console_app(SKZGravityPrueba PRODUCT_NAME "skzg-prueba")
target_sources(SKZGravityPrueba PRIVATE
    herramientas/prueba/principal.cpp
    src/Procesador.cpp
    src/Analizador.cpp
    src/Objetivos.cpp
    src/Tono.cpp
    src/Tempo.cpp
    src/Shape.cpp
    src/Motor.cpp
    src/Paneles.cpp
    src/Biblioteca.cpp
    src/Letras.cpp
    src/Mar.cpp
    src/MarSimple.cpp
    src/Marea.cpp
    src/Editor.cpp)
if(MSVC)
    target_compile_options(SKZGravityPrueba PRIVATE /utf-8)
    # main guarda varios plugins enteros en la pila (cada Banco es un Procesador): con 1 MB no alcanza
    target_link_options(SKZGravityPrueba PRIVATE /STACK:33554432)
elseif(APPLE)
    # lo mismo en Mac (de fábrica son 8 MB): 32 MB de pila
    target_link_options(SKZGravityPrueba PRIVATE "LINKER:-stack_size,0x2000000")
endif()
target_compile_definitions(SKZGravityPrueba PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    SKZ_VERSION="${SKZ_VERSION}")
target_link_libraries(SKZGravityPrueba
    PRIVATE
        SKZGravityRecursos
        ${SKZ_PLACA}
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
set_target_properties(SKZGravityPrueba PROPERTIES EXCLUDE_FROM_ALL TRUE)

# El DAW de prueba (consola): carga el VST3 ARMADO como lo carga un DAW (con el host de VST3 de JUCE, sin instalar nada) y
# comprueba que suena igual que el motor de la consola. Se arma con «armar.ps1 -Daw».
juce_add_console_app(SKZGravityDaw PRODUCT_NAME "skzg-daw")
target_sources(SKZGravityDaw PRIVATE herramientas/daw/daw.cpp)
if(MSVC)
    target_compile_options(SKZGravityDaw PRIVATE /utf-8)
endif()
target_compile_definitions(SKZGravityDaw PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(SKZGravityDaw
    PRIVATE
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
set_target_properties(SKZGravityDaw PROPERTIES EXCLUDE_FROM_ALL TRUE)
