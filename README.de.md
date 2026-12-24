<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="Resources/logo/logo-for-dark.png">
    <img src="Resources/logo/logo-for-light.png" alt="Redwing" width="420">
  </picture>
</p>

<p align="center"><a href="README.md">English</a> · <a href="README.ru.md">Русский</a> · <a href="README.ro.md">Română</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a></p>

<p align="center"><b>Ein Mehrspur-Aufnahmestudio für Linux mit eigenen Effekten und Instrumenten.</b><br>
Audio- und MIDI-Spuren, Mixer, Piano Roll, VST3-Hosting und eine Reihe mitgelieferter Plugins.</p>

<p align="center">
  <img alt="Status: beta" src="https://img.shields.io/badge/status-beta-orange">
  <img alt="Version 0.16.0-beta" src="https://img.shields.io/badge/version-0.16.0--beta-blue">
  <a href="LICENSE"><img alt="License: AGPL v3" src="https://img.shields.io/badge/license-AGPLv3-green"></a>
  <img alt="Platform: Linux" src="https://img.shields.io/badge/platform-Linux-lightgrey?logo=linux&logoColor=white">
  <img alt="Built with JUCE 8" src="https://img.shields.io/badge/built%20with-JUCE%208-8A2BE2">
  <img alt="Plugins: VST3" src="https://img.shields.io/badge/plugins-VST3-informational">
  <a href="docs/Redwing-Manual.pdf"><img alt="Manual" src="https://img.shields.io/badge/manual-PDF-red"></a>
</p>

<p align="center">
  <img src="docs/manual/img/main.png" alt="Redwing: die Timeline mit dem Mixer darunter" width="900">
</p>

> **Beta.** Redwing ist noch jung. Aufnahme von einem Audioeingang, eine MIDI-Tastatur live und Instrument-Plugins wurden bisher auf wenig Hardware getestet. Sichern Sie wichtige Sessions und [melden Sie bitte, was kaputtgeht](../../issues).

## Highlights
- **Eine vollständige Mehrspur-Timeline**: Audio- und MIDI-Clips, Takes mit Swipe-Comping, Fades und Crossfades, Marker und Regionen, Tempo- und Taktwechsel, Stretch-Marker, Ripple-Editing, Spur-Freeze, Ordner, Vorlagen.
- **Mixing-Werkzeuge**: Mixer mit Sends und Routing-Graph, Automation (Trim / Read / Touch / Latch / Write), ein **Mix Doctor**, der Lautheit, Spitzen, Phase und Maskierung misst und umkehrbare Korrekturen vorschlägt, Auto-Balance, Vergleich mit einer Referenz.
- **VST3-Hosting**: Effekte und Instrumente auf jeder Spur, ein FX-Kettenfenster im Reaper-Stil, der Zustand wird mit der Session gespeichert.
- **Audio-Intelligenz, lokal**: Akkorderkennung, Audio zu MIDI (Basic Pitch), Stem-Trennung (Demucs), Smart Tempo. Nichts verlässt Ihren Rechner.
- **Eigene Plugins**: 47 Effekte und Instrumente im gleichen weichen Look, in jedem VST3-Host nutzbar (siehe unten).
- **Fernsteuerung**: `redwing --api` lässt ein Skript oder einen KI-Assistenten alles über eine lokale, per Token geschützte HTTP-API steuern ([docs/API.md](docs/API.md)).
- **Helles und dunkles Design**, die Standard-Tastenkürzel von Reaper (alle belegbar), Sessions sind einfache Ordner.

<p align="center">
  <img src="docs/manual/img/takes.png" alt="Takes, Light" width="445">
  <img src="docs/manual/img/takes-dark.png" alt="Takes, Dark" width="445">
</p>

## Aussehen
Die Looks werden unter **View → Theme** gewählt. **Light** (Standard) und **Dark** sind der sanfte Look in Schwarz, Weiß und Grau; **Classic light** und **Classic dark** behalten den früheren, bläulichen und farbigen. Die fünf Skins ändern die Bedienelemente selbst, nicht nur die Farben: **Vatra** (graues Hardware-Panel, oranger Akzent, LED-Pegelanzeigen), **Lumen** (helles Panel, glänzende schwarze Regler, leuchtende Tasten), **Linen** (cremefarbenes Papier, weiße Karten, haarfeine Fader), **Ember** (fast schwarz mit dünnen orangen Linien) und **Porcelain** (weiß und ruhig, mit dünnen dunklen Linien). Die eigenen Plugins von Redwing folgen dem Look.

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
Mit Redwing gebaut und zusammen mit ihm installiert, als gewöhnliche VST3 (jeder andere Host lädt sie ebenfalls).

<p align="center">
  <img src="docs/manual/img/synth.png" alt="Synth" width="445">
  <img src="docs/manual/img/drums-kit.png" alt="Drums" width="445">
</p>

| Gruppe | Plugins |
|---|---|
| **Instrumente** | Synth, Drums (Multi-Mikrofon-Sampler mit eigenem Mixer), Bass, Guitar, Piano |
| **Verstärker und Drive** | Amp Sim (NAM-Modelle), Tube Amp (vier schaltungsmodellierte High-Gain-Köpfe), Cab Sim, Overdrive, Fuzz, Tuner |
| **Dynamik und EQ** | Noise Gate, Compressor, Multiband Comp, Clipper, Limiter, Transient Shaper, Denoiser, De-Esser, Leveler, Vocal Rider, Graphic EQ, Parametric EQ, Spectra EQ, High / Low / Band Pass |
| **Raum und Modulation** | Delay, Reverb, Shimmer, Chorus, Flanger, Phaser, Tremolo, Ring Mod, Harmonizer, Pitch Correction |
| **Sonstiges** | Mastering (EQ, Multiband, Imager, Limiter, Lautheitsmesser und ein Assistent), Saturator, Utility, Imager, Meter, Bit Crusher, Lo-Fi |

Die Samples für Guitar, Bass und Piano sowie die Amp- und Boxenmodelle sind nicht enthalten: Die Plugins bieten an, freie, offen lizenzierte Sets herunterzuladen, oder Sie geben Ihren eigenen Ordner an.

## Installation
Laden Sie die `.deb` von der Seite [Releases](../../releases) herunter (gebaut und getestet unter Ubuntu 26.04; der Ton läuft über JACK, unter PipeWire über `pipewire-jack`):

```bash
sudo apt install ./redwing_0.16.0.beta_amd64.deb
redwing
```

**Windows** (experimentell): GitHub Actions baut einen Installer und hängt ihn an die Releases. Er ist noch nicht code-signiert, daher kann Windows vor einem unbekannten Herausgeber warnen. Neben WASAPI und DirectSound unterstützt Redwing ASIO®-Treiber für Audio mit niedriger Latenz.

<img src="Resources/logo/asio-compatible-logo.png" alt="ASIO compatible" width="80" align="left"> ASIO is a registered trademark of Steinberg Media Technologies GmbH.
<br clear="left">

## Aus dem Quellcode bauen
Benötigt werden ein C++20-Compiler, CMake, Ninja und die üblichen JUCE-Entwicklungspakete für Linux (ALSA, JACK, FreeType, X11 usw.).

```bash
git clone --recurse-submodules https://github.com/igorbannicov/redwing.git
cd redwing
tools/fetch-onnxruntime.sh
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
Builds/Redwing --check      # Offline-Test mit kleinen Projekten; muss mit ALL OK enden
```

Details, Projektaufbau und Konventionen stehen in [CLAUDE.md](CLAUDE.md) (englisch); wie Sie eine Änderung einreichen, in [CONTRIBUTING.md](CONTRIBUTING.md). `tools/deb.sh` baut das Ubuntu-Paket.

## Handbuch
[English](docs/Redwing-Manual.pdf) · [Русский](docs/Redwing-Manual.ru.pdf) · [Română](docs/Redwing-Manual.ro.pdf) · [Deutsch](docs/Redwing-Manual.de.pdf) · [Français](docs/Redwing-Manual.fr.pdf) · [Español](docs/Redwing-Manual.es.pdf)

Auch als [Wiki](../../wiki) (englisch).

[Vollständige Funktionsliste (englisch)](README.md#all-features)

## Lizenz
Redwing ist freie Software unter der [GNU Affero General Public License v3.0](LICENSE) (JUCE, das Framework, auf dem es aufbaut, ist ebenfalls AGPLv3). Komponenten von Drittanbietern und ihre Lizenzen sind in [THIRD-PARTY.md](THIRD-PARTY.md) aufgeführt.

Die Modelle zur Stem-Trennung (Demucs) werden nicht mitgeliefert: Die App lädt sie bei der ersten Nutzung herunter (beim Bauen aus dem Quellcode kann sie auch `tools/fetch-onnxruntime.sh` holen), und die Lizenz ihrer Gewichte ist unklar: Demucs schreibt, das 6-Stem-Modell falle wahrscheinlich unter CC BY-NC. Betrachten Sie die Stem-Trennung als nur für nichtkommerzielle Nutzung (Details in [THIRD-PARTY.md](THIRD-PARTY.md)).
