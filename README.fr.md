<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="Resources/logo/logo-for-dark.png">
    <img src="Resources/logo/logo-for-light.png" alt="Redwing" width="420">
  </picture>
</p>

<p align="center"><a href="README.md">English</a> · <a href="README.ru.md">Русский</a> · <a href="README.ro.md">Română</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a></p>

<p align="center"><b>Un studio d'enregistrement multipiste pour Linux, avec ses propres effets et instruments.</b><br>
Pistes audio et MIDI, console de mixage, piano roll, hébergement VST3 et un ensemble de plugins fournis.</p>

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
  <img src="docs/manual/img/main.png" alt="Redwing : la timeline avec la console en dessous" width="900">
</p>

> **Beta.** Redwing est encore jeune. L'enregistrement depuis une entrée audio, un clavier MIDI en direct et les plugins instruments ont été peu testés sur du matériel réel. Gardez des sauvegardes de vos sessions importantes et [signalez ce qui ne va pas](../../issues).

## Points forts
- **Une timeline multipiste complète** : clips audio et MIDI, prises avec comping par balayage, fondus et fondus enchaînés, marqueurs et régions, changements de tempo et de mesure, marqueurs d'étirement, édition ripple, gel de pistes, dossiers, modèles.
- **Outils de mixage** : console avec envois et graphe de routage, automation (Trim / Read / Touch / Latch / Write), un **Mix doctor** qui mesure le volume, les crêtes, la phase et le masquage et propose des corrections réversibles, équilibrage automatique, comparaison avec une référence.
- **Hébergement VST3** : effets et instruments sur n'importe quelle piste, fenêtre de chaîne FX à la Reaper, état enregistré avec la session.
- **Intelligence audio, en local** : détection d'accords, audio vers MIDI (Basic Pitch), séparation en stems (Demucs), Smart Tempo. Rien ne quitte votre machine.
- **Ses propres plugins** : 47 effets et instruments dans le même style doux, utilisables dans n'importe quel hôte VST3 (voir ci-dessous).
- **Contrôle à distance** : `redwing --api` permet à un script ou à un assistant IA de tout piloter via une API HTTP locale protégée par jeton ([docs/API.md](docs/API.md)).
- **Thèmes clair et sombre**, les raccourcis par défaut de Reaper (tous reconfigurables), des sessions qui sont de simples dossiers.

<p align="center">
  <img src="docs/manual/img/takes.png" alt="Prises (takes), Light" width="445">
  <img src="docs/manual/img/takes-dark.png" alt="Prises (takes), Dark" width="445">
</p>

## Apparence
Les apparences se choisissent dans **View → Theme**. **Light** (par défaut) et **Dark** forment l'apparence douce en noir, blanc et gris ; **Classic light** et **Classic dark** gardent l'ancienne, bleutée et colorée. Les cinq skins changent les commandes elles-mêmes, pas seulement les couleurs : **Vatra** (panneau gris façon matériel, accent orange, vumètres à LED), **Lumen** (panneau clair, boutons noirs brillants, touches qui s'allument), **Linen** (papier crème, cartes blanches, faders très fins), **Ember** (presque noir, fines lignes orange) et **Porcelain** (blanc et calme, fines lignes sombres). Les plugins de Redwing suivent l'apparence.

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
Construits avec Redwing et installés avec lui, comme des VST3 ordinaires (tout autre hôte les charge aussi).

<p align="center">
  <img src="docs/manual/img/synth.png" alt="Synth" width="445">
  <img src="docs/manual/img/drums-kit.png" alt="Drums" width="445">
</p>

| Catégorie | Plugins |
|---|---|
| **Instruments** | Synth, Drums (sampler multi-micros avec sa propre console), Bass, Guitar, Piano |
| **Amplis et saturation** | Amp Sim (modèles NAM), Tube Amp (quatre têtes high-gain à circuits modélisés), Cab Sim, Overdrive, Fuzz, Tuner |
| **Dynamique et égaliseurs** | Noise Gate, Compressor, Multiband Comp, Clipper, Limiter, Transient Shaper, Denoiser, De-Esser, Leveler, Vocal Rider, Graphic EQ, Parametric EQ, Spectra EQ, High / Low / Band Pass |
| **Espace et modulation** | Delay, Reverb, Shimmer, Chorus, Flanger, Phaser, Tremolo, Ring Mod, Harmonizer, Pitch Correction |
| **Autres** | Mastering (égaliseur, multibande, imageur, limiteur, mesures de sonie et un assistant), Saturator, Utility, Imager, Meter, Bit Crusher, Lo-Fi |

Les échantillons Guitar, Bass et Piano ainsi que les modèles d'ampli et de baffle ne sont pas inclus : les plugins proposent de télécharger des jeux gratuits sous licence ouverte, ou vous indiquez votre propre dossier.

## Installation
Téléchargez le `.deb` depuis la page [Releases](../../releases) (construit et testé sur Ubuntu 26.04 ; le son passe par JACK, sous PipeWire par `pipewire-jack`) :

```bash
sudo apt install ./redwing_0.16.0.beta_amd64.deb
redwing
```

**Windows** (expérimental) : GitHub Actions construit un installateur et le joint aux versions. Il n'est pas encore signé, Windows peut donc signaler un éditeur inconnu. En plus de WASAPI et DirectSound, Redwing prend en charge les pilotes ASIO® pour un audio à faible latence.

<img src="Resources/logo/asio-compatible-logo.png" alt="ASIO compatible" width="80" align="left"> ASIO is a registered trademark of Steinberg Media Technologies GmbH.
<br clear="left">

## Compiler depuis les sources
Il faut un compilateur C++20, CMake, Ninja et les paquets de développement JUCE habituels pour Linux (ALSA, JACK, FreeType, X11, etc.).

```bash
git clone --recurse-submodules https://github.com/igorbannicov/redwing.git
cd redwing
tools/fetch-onnxruntime.sh
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
Builds/Redwing --check      # test hors ligne sur de petits projets ; doit se terminer par ALL OK
```

Les détails, l'organisation du projet et les conventions sont dans [CLAUDE.md](CLAUDE.md) (en anglais) ; comment proposer une modification, dans [CONTRIBUTING.md](CONTRIBUTING.md). `tools/deb.sh` fabrique le paquet Ubuntu.

## Manuel
[English](docs/Redwing-Manual.pdf) · [Русский](docs/Redwing-Manual.ru.pdf) · [Română](docs/Redwing-Manual.ro.pdf) · [Deutsch](docs/Redwing-Manual.de.pdf) · [Français](docs/Redwing-Manual.fr.pdf) · [Español](docs/Redwing-Manual.es.pdf)

Aussi sous forme de [wiki](../../wiki) (en anglais).

[Liste complète des fonctions (en anglais)](README.md#all-features)

## Licence
Redwing est un logiciel libre sous [GNU Affero General Public License v3.0](LICENSE) (JUCE, le framework sur lequel il repose, est lui aussi AGPLv3). Les composants tiers et leurs licences sont listés dans [THIRD-PARTY.md](THIRD-PARTY.md).

Les modèles de séparation en stems (Demucs) ne sont pas fournis avec Redwing : l'application les télécharge à la première utilisation (en compilant depuis les sources, `tools/fetch-onnxruntime.sh` peut aussi les récupérer), et la licence de leurs poids n'est pas claire : Demucs indique que le modèle à 6 stems relève probablement de CC BY-NC. Considérez la séparation en stems comme réservée à un usage non commercial (détails dans [THIRD-PARTY.md](THIRD-PARTY.md)).
