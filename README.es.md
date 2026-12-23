<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="Resources/logo/logo-for-dark.png">
    <img src="Resources/logo/logo-for-light.png" alt="Redwing" width="420">
  </picture>
</p>

<p align="center"><a href="README.md">English</a> · <a href="README.ru.md">Русский</a> · <a href="README.ro.md">Română</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a></p>

<p align="center"><b>Un estudio de grabación multipista para Linux, con sus propios efectos e instrumentos.</b><br>
Pistas de audio y MIDI, mezclador, piano roll, alojamiento de VST3 y un conjunto de plugins incluidos.</p>

<p align="center">
  <img alt="Status: beta" src="https://img.shields.io/badge/status-beta-orange">
  <img alt="Version 0.14.0-beta" src="https://img.shields.io/badge/version-0.14.0--beta-blue">
  <a href="LICENSE"><img alt="License: AGPL v3" src="https://img.shields.io/badge/license-AGPLv3-green"></a>
  <img alt="Platform: Linux" src="https://img.shields.io/badge/platform-Linux-lightgrey?logo=linux&logoColor=white">
  <img alt="Built with JUCE 8" src="https://img.shields.io/badge/built%20with-JUCE%208-8A2BE2">
  <img alt="Plugins: VST3" src="https://img.shields.io/badge/plugins-VST3-informational">
  <a href="docs/Redwing-Manual.pdf"><img alt="Manual" src="https://img.shields.io/badge/manual-PDF-red"></a>
</p>

<p align="center">
  <img src="docs/manual/img/main.png" alt="Redwing: la línea de tiempo con el mezclador debajo" width="900">
</p>

> **Alfa.** Redwing es todavía joven. La grabación desde una entrada de audio, un teclado MIDI en vivo y los plugins de instrumento se han probado con poco hardware. Haga copias de seguridad de las sesiones importantes y [informe de lo que falle](../../issues).

## Lo más destacado
- **Una línea de tiempo multipista completa**: clips de audio y MIDI, tomas con comping por deslizamiento, fundidos y fundidos cruzados, marcadores y regiones, cambios de tempo y compás, marcadores de estiramiento, edición ripple, congelado de pistas, carpetas, plantillas.
- **Herramientas de mezcla**: mezclador con envíos y grafo de enrutamiento, automatización (Trim / Read / Touch / Latch / Write), un **Mix doctor** que mide sonoridad, picos, fase y enmascaramiento y propone correcciones reversibles, autobalance, comparación con una referencia.
- **Alojamiento de VST3**: efectos e instrumentos en cualquier pista, ventana de cadena de FX al estilo Reaper, el estado se guarda con la sesión.
- **Inteligencia de audio, en local**: detección de acordes, audio a MIDI (Basic Pitch), separación en stems (Demucs), Smart Tempo. Nada sale de su equipo.
- **Plugins propios**: 47 efectos e instrumentos con el mismo aspecto suave, utilizables en cualquier host VST3 (véase abajo).
- **Control remoto**: `redwing --api` permite que un script o un asistente de IA controle todo mediante una API HTTP local protegida con token ([docs/API.md](docs/API.md)).
- **Temas claro y oscuro**, los atajos por defecto de Reaper (todos reasignables), sesiones que son simples carpetas.

<p align="center">
  <img src="docs/manual/img/takes.png" alt="Tomas (takes), Light" width="445">
  <img src="docs/manual/img/takes-dark.png" alt="Tomas (takes), Dark" width="445">
</p>

## Aspecto
Los aspectos se eligen en **View → Theme**. **Light** (el predeterminado) y **Dark** son el aspecto suave en negro, blanco y gris; **Classic light** y **Classic dark** conservan el anterior, azulado y de colores. Los cinco skins cambian los propios controles, no solo los colores: **Vatra** (panel gris de hardware, acento naranja, medidores LED), **Lumen** (panel claro, mandos negros brillantes, teclas que se iluminan), **Linen** (papel crema, tarjetas blancas, faders de línea fina), **Ember** (casi negro con líneas finas naranjas) y **Porcelain** (blanco y tranquilo, con líneas finas oscuras). Los plugins propios de Redwing siguen el aspecto.

<p align="center">
  <img src="docs/manual/img/skin-light.png" alt="Light" width="296">
  <img src="docs/manual/img/skin-dark.png" alt="Dark" width="296">
  <img src="docs/manual/img/skin-vatra.png" alt="Vatra" width="296">
  <img src="docs/manual/img/skin-lumen.png" alt="Lumen" width="296">
  <img src="docs/manual/img/skin-linen.png" alt="Linen" width="296">
  <img src="docs/manual/img/skin-ember.png" alt="Ember" width="296">
  <img src="docs/manual/img/skin-porcelain.png" alt="Porcelain" width="296">
  <img src="docs/manual/img/skin-classic-light.png" alt="Classic light" width="296">
  <img src="docs/manual/img/skin-classic-dark.png" alt="Classic dark" width="296">
</p>

## Plugins
Construidos con Redwing e instalados con él, como VST3 normales (cualquier otro host los carga también).

<p align="center">
  <img src="docs/manual/img/synth.png" alt="Synth" width="445">
  <img src="docs/manual/img/drums-kit.png" alt="Drums" width="445">
</p>

| Categoría | Plugins |
|---|---|
| **Instrumentos** | Synth, Drums (sampler multimicrófono con su propio mezclador), Bass, Guitar, Piano |
| **Amplificadores y saturación** | Amp Sim (modelos NAM), Tube Amp (cuatro cabezales de alta ganancia con circuitos modelados), Cab Sim, Overdrive, Fuzz, Tuner |
| **Dinámica y ecualizadores** | Noise Gate, Compressor, Multiband Comp, Clipper, Limiter, Transient Shaper, Denoiser, De-Esser, Leveler, Vocal Rider, Graphic EQ, Parametric EQ, Spectra EQ, High / Low / Band Pass |
| **Espacio y modulación** | Delay, Reverb, Shimmer, Chorus, Flanger, Phaser, Tremolo, Ring Mod, Harmonizer, Pitch Correction |
| **Otros** | Mastering (ecualizador, multibanda, imager, limitador, medidores de volumen sonoro y un asistente), Saturator, Utility, Imager, Meter, Bit Crusher, Lo-Fi |

Las muestras de Guitar, Bass y Piano y los modelos de amplificador y pantalla no se incluyen: los plugins ofrecen descargar conjuntos gratuitos con licencias abiertas, o puede indicar su propia carpeta.

## Instalación
Descargue el `.deb` de la página [Releases](../../releases) (compilado y probado en Ubuntu 26.04; el audio pasa por JACK, en PipeWire mediante `pipewire-jack`):

```bash
sudo apt install ./redwing_0.14.0.beta_amd64.deb
redwing
```

**Windows** (experimental): GitHub Actions crea un instalador y lo adjunta a las versiones. Aún no está firmado, así que Windows puede avisar de un editor desconocido. Además de WASAPI y DirectSound, Redwing admite controladores ASIO® para audio de baja latencia.

<img src="Resources/logo/asio-compatible-logo.png" alt="ASIO compatible" width="80" align="left"> ASIO is a registered trademark of Steinberg Media Technologies GmbH.
<br clear="left">

## Compilar desde el código fuente
Se necesita un compilador C++20, CMake, Ninja y los paquetes de desarrollo habituales de JUCE para Linux (ALSA, JACK, FreeType, X11, etc.).

```bash
git clone --recurse-submodules https://github.com/igorbannicov/redwing.git
cd redwing
tools/fetch-onnxruntime.sh
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
Builds/Redwing --check      # prueba sin conexión con proyectos pequeños; debe terminar con ALL OK
```

Los detalles, la estructura del proyecto y las convenciones están en [CLAUDE.md](CLAUDE.md) (en inglés); cómo enviar un cambio, en [CONTRIBUTING.md](CONTRIBUTING.md). `tools/deb.sh` crea el paquete para Ubuntu.

## Manual
[English](docs/Redwing-Manual.pdf) · [Русский](docs/Redwing-Manual.ru.pdf) · [Română](docs/Redwing-Manual.ro.pdf) · [Deutsch](docs/Redwing-Manual.de.pdf) · [Français](docs/Redwing-Manual.fr.pdf) · [Español](docs/Redwing-Manual.es.pdf)

También como [wiki](../../wiki) (en inglés).

[Lista completa de funciones (en inglés)](README.md#all-features)

## Licencia
Redwing es software libre bajo la [GNU Affero General Public License v3.0](LICENSE) (JUCE, el framework sobre el que se construye, también es AGPLv3). Los componentes de terceros y sus licencias figuran en [THIRD-PARTY.md](THIRD-PARTY.md).

Los modelos de separación en stems (Demucs) no se incluyen con Redwing: la aplicación los descarga en el primer uso (al compilar desde el código fuente también puede traerlos `tools/fetch-onnxruntime.sh`), y la licencia de sus pesos no está clara: Demucs indica que el modelo de 6 stems probablemente cae bajo CC BY-NC. Trate la separación en stems como de uso solo no comercial (detalles en [THIRD-PARTY.md](THIRD-PARTY.md)).
