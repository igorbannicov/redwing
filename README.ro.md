<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="Resources/logo/logo-for-dark.png">
    <img src="Resources/logo/logo-for-light.png" alt="Redwing" width="420">
  </picture>
</p>

<p align="center"><a href="README.md">English</a> · <a href="README.ru.md">Русский</a> · <a href="README.ro.md">Română</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a></p>

<p align="center"><b>Un studio de înregistrare multipist pentru Linux, cu efecte și instrumente proprii.</b><br>
Piste audio și MIDI, mixer, piano roll, găzduire VST3 și un set de plugin-uri incluse.</p>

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
  <img src="docs/manual/img/main.png" alt="Redwing: timeline-ul cu mixerul dedesubt" width="900">
</p>

> **Beta.** Redwing este încă tânăr. Înregistrarea de la o intrare audio, claviatura MIDI live și plugin-urile instrument au fost testate pe puțin hardware. Păstrați copii de siguranță ale sesiunilor importante și, vă rugăm, [raportați ce nu funcționează](../../issues).

## Puncte forte
- **Un timeline multipist complet**: clipuri audio și MIDI, take-uri cu comping prin glisare, fade-uri și crossfade-uri, markere și regiuni, schimbări de tempo și de măsură, markere de stretch, editare ripple, înghețarea pistelor, foldere, șabloane.
- **Unelte de mixaj**: mixer cu send-uri și graf de rutare, automatizare (Trim / Read / Touch / Latch / Write), **Mix doctor** (măsoară volumul, vârfurile, faza și mascarea și propune corecții reversibile), auto-balans, comparare cu o referință.
- **Găzduire VST3**: efecte și instrumente pe orice pistă, fereastră de lanț FX în stil Reaper, starea se salvează în sesiune.
- **Inteligență audio, local**: detectarea acordurilor, audio în MIDI (Basic Pitch), separare în stem-uri (Demucs), Smart Tempo. Nimic nu pleacă de pe calculatorul dvs.
- **Plugin-uri proprii**: 47 de efecte și instrumente cu același aspect moale, folosibile în orice gazdă VST3 (vezi mai jos).
- **Control de la distanță**: `redwing --api` permite unui script sau unui asistent AI să controleze totul printr-un API HTTP local, protejat cu token ([docs/API.md](docs/API.md)).
- **Teme deschisă și închisă**, scurtăturile implicite din Reaper (toate redefinibile), sesiuni care sunt simple foldere.

<p align="center">
  <img src="docs/manual/img/takes.png" alt="Take-uri, Light" width="445">
  <img src="docs/manual/img/takes-dark.png" alt="Take-uri, Dark" width="445">
</p>

## Aspect
Aspectele se aleg din **View → Theme**. **Light** (implicit) și **Dark** sunt aspectul blând în negru, alb și gri; **Classic light** și **Classic dark** păstrează aspectul de dinainte, albăstrui și colorat. Cele cinci skin-uri schimbă înseși controalele, nu doar culorile: **Vatra** (panou gri de hardware, accent portocaliu, indicatoare LED), **Lumen** (panou deschis, butoane negre lucioase, clape care se aprind), **Linen** (hârtie crem, carduri albe, faderi foarte subțiri), **Ember** (aproape negru, linii subțiri portocalii) și **Porcelain** (alb și calm, linii subțiri închise). Plugin-urile proprii Redwing urmează aspectul.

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

## Plugin-uri
Construite împreună cu Redwing și instalate odată cu el, ca VST3 obișnuite (le încarcă orice altă gazdă).

<p align="center">
  <img src="docs/manual/img/synth.png" alt="Synth" width="445">
  <img src="docs/manual/img/drums-kit.png" alt="Drums" width="445">
</p>

| Categorie | Plugin-uri |
|---|---|
| **Instrumente** | Synth, Drums (sampler cu mai multe microfoane și mixer propriu), Bass, Guitar, Piano |
| **Amplificatoare și distorsiune** | Amp Sim (modele NAM), Tube Amp (patru amplificatoare high-gain cu circuite modelate), Cab Sim, Overdrive, Fuzz, Tuner |
| **Dinamică și egalizare** | Noise Gate, Compressor, Multiband Comp, Clipper, Limiter, Transient Shaper, Denoiser, De-Esser, Leveler, Vocal Rider, Graphic EQ, Parametric EQ, Spectra EQ, High / Low / Band Pass |
| **Spațiu și modulație** | Delay, Reverb, Shimmer, Chorus, Flanger, Phaser, Tremolo, Ring Mod, Harmonizer, Pitch Correction |
| **Altele** | Mastering (egalizor, multiband, imager, limiter, măsurători de sonoritate și un asistent), Saturator, Utility, Imager, Meter, Bit Crusher, Lo-Fi |

Sample-urile Guitar, Bass și Piano și modelele de amplificator și boxă nu sunt incluse: plugin-urile se oferă să descarce seturi gratuite cu licențe deschise, sau indicați propriul dosar.

## Instalare
Descărcați `.deb` de pe pagina [Releases](../../releases) (construit și testat pe Ubuntu 26.04; sunetul trece prin JACK, pe PipeWire prin `pipewire-jack`):

```bash
sudo apt install ./redwing_0.16.0.beta_amd64.deb
redwing
```

**Windows** (experimental): GitHub Actions construiește un instalator și îl atașează la versiuni. Nu este încă semnat digital, așa că Windows poate avertiza despre un editor necunoscut. Pe lângă WASAPI și DirectSound, Redwing acceptă drivere ASIO® pentru audio cu latență mică.

<img src="Resources/logo/asio-compatible-logo.png" alt="ASIO compatible" width="80" align="left"> ASIO is a registered trademark of Steinberg Media Technologies GmbH.
<br clear="left">

## Compilare din sursă
Aveți nevoie de un compilator C++20, CMake, Ninja și pachetele de dezvoltare JUCE obișnuite pentru Linux (ALSA, JACK, FreeType, X11 etc.).

```bash
git clone --recurse-submodules https://github.com/igorbannicov/redwing.git
cd redwing
tools/fetch-onnxruntime.sh
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
Builds/Redwing --check      # verificare offline pe proiecte mici; trebuie să se termine cu ALL OK
```

Detalii, structura proiectului și convențiile sunt în [CLAUDE.md](CLAUDE.md) (în engleză); cum trimiteți o modificare, în [CONTRIBUTING.md](CONTRIBUTING.md). `tools/deb.sh` face pachetul pentru Ubuntu.

## Manual
[English](docs/Redwing-Manual.pdf) · [Русский](docs/Redwing-Manual.ru.pdf) · [Română](docs/Redwing-Manual.ro.pdf) · [Deutsch](docs/Redwing-Manual.de.pdf) · [Français](docs/Redwing-Manual.fr.pdf) · [Español](docs/Redwing-Manual.es.pdf)

Și ca [wiki](../../wiki) (în engleză).

[Lista completă de funcții (în engleză)](README.md#all-features)

## Licență
Redwing este software liber sub [GNU Affero General Public License v3.0](LICENSE) (JUCE, framework-ul pe care este construit, este tot AGPLv3). Componentele terțe și licențele lor sunt listate în [THIRD-PARTY.md](THIRD-PARTY.md).

Modelele de separare în stem-uri (Demucs) nu sunt incluse în Redwing: aplicația le descarcă la prima folosire (la compilarea din sursă le poate aduce și `tools/fetch-onnxruntime.sh`), iar licența ponderilor lor este neclară: Demucs spune că modelul cu 6 stem-uri cade probabil sub CC BY-NC. Considerați separarea în stem-uri doar pentru uz necomercial (detalii în [THIRD-PARTY.md](THIRD-PARTY.md)).
