# Instalación

## Opción A: compilar en la nube (sin instalar Visual Studio)
1. Crea un repositorio en GitHub y sube TODO el contenido de esta carpeta, incluida `.github` (con GitHub Desktop es lo más fácil).
2. Abre la pestaña **Actions** → **Windows VST3** y espera a que termine en verde.
3. Descarga el artefacto **AdrianMusicVox-Windows** y ejecuta `AdrianMusicVox-Setup-1.0.0.exe`.

## Opción B: en tu PC
Requisitos: Visual Studio 2022 ("Desarrollo para el escritorio con C++"), CMake 3.22+ y Git.

    cmake -S . -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release

Copia `build\AdrianMusicVox_artefacts\Release\VST3\AdrianMusicVox.vst3` a `C:\Program Files\Common Files\VST3\`.
Para el instalador, abre `installer\AdrianMusicVox.iss` con Inno Setup 6 y compila.

## FL Studio
Options → Manage plugins → Find installed plugins. Inserta AdrianMusicVox en un canal del mixer con la voz.

## Licencia
JUCE se usa bajo AGPLv3 o licencia comercial de JUCE. Revisa sus condiciones antes de distribuir o vender.
