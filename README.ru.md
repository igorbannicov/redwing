<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="Resources/logo/logo-for-dark.png">
    <img src="Resources/logo/logo-for-light.png" alt="Redwing" width="420">
  </picture>
</p>

<p align="center"><a href="README.md">English</a> · <a href="README.ru.md">Русский</a> · <a href="README.ro.md">Română</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a></p>

<p align="center"><b>Студия многодорожечной записи для Linux со своими эффектами и инструментами.</b><br>
Аудио- и MIDI-дорожки, микшер, piano roll, хостинг VST3 и набор плагинов в комплекте.</p>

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
  <img src="docs/manual/img/main.png" alt="Redwing: таймлайн и микшер" width="900">
</p>

> **Бета-версия.** Redwing ещё молод. Запись с аудиовхода, живая MIDI-клавиатура и плагины-инструменты пока проверены на малом числе оборудования. Делайте резервные копии важных сессий и, пожалуйста, [сообщайте о проблемах](../../issues).

## Главное
- **Полноценный многодорожечный таймлайн**: аудио- и MIDI-клипы, дубли со свайп-комплингом, фейды и кроссфейды, маркеры и регионы, смена темпа и размера, stretch-маркеры, ripple-редактирование, заморозка дорожек, папки, шаблоны.
- **Инструменты сведения**: микшер с посылами и граф маршрутизации, автоматизация (Trim / Read / Touch / Latch / Write), **Mix doctor** (измеряет громкость, пики, фазу и маскировку и предлагает обратимые исправления), авто-баланс, сравнение с референсом.
- **Хостинг VST3**: эффекты и инструменты на любой дорожке, окно цепочки FX в стиле Reaper, состояние сохраняется в сессии.
- **Аудио-интеллект, локально**: распознавание аккордов, аудио в MIDI (Basic Pitch), разделение на стемы (Demucs), Smart Tempo. Ничего не уходит с вашего компьютера.
- **Собственные плагины**: 47 эффектов и инструментов в едином мягком стиле, работают в любом хосте VST3 (см. ниже).
- **Удалённое управление**: `redwing --api` позволяет скрипту или ИИ-ассистенту управлять всем через локальный HTTP API с токеном ([docs/API.md](docs/API.md)).
- **Светлая и тёмная темы**, стандартные сочетания клавиш Reaper (все переназначаются), сессии — обычные папки.

<p align="center">
  <img src="docs/manual/img/takes.png" alt="Дубли (takes), Light" width="445">
  <img src="docs/manual/img/takes-dark.png" alt="Дубли (takes), Dark" width="445">
</p>

## Вид
Виды выбираются в **View → Theme**. **Light** (по умолчанию) и **Dark** — мягкий чёрно-бело-серый вид; **Classic light** и **Classic dark** сохраняют прежний, голубоватый и цветной. Пять скинов меняют сами элементы управления, а не только цвета: **Vatra** (серая «железная» панель, оранжевый акцент, светодиодные индикаторы), **Lumen** (светлая панель, глянцевые чёрные ручки, светящиеся клавиши), **Linen** (кремовая бумага, белые карточки, тонкие фейдеры), **Ember** (почти чёрный с тонкими оранжевыми линиями) и **Porcelain** (белый и спокойный, с тонкими тёмными линиями). Собственные плагины Redwing следуют выбранному виду.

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

## Плагины
Собираются вместе с Redwing и устанавливаются с ним как обычные VST3 (любой другой хост их тоже загрузит).

<p align="center">
  <img src="docs/manual/img/synth.png" alt="Synth" width="445">
  <img src="docs/manual/img/drums-kit.png" alt="Drums" width="445">
</p>

| Группа | Плагины |
|---|---|
| **Инструменты** | Synth, Drums (многомикрофонный сэмплер со своим микшером), Bass, Guitar, Piano |
| **Усилители и драйв** | Amp Sim (модели NAM), Tube Amp (четыре ламповые «головы» с моделированием схем), Cab Sim, Overdrive, Fuzz, Tuner |
| **Динамика и эквалайзеры** | Noise Gate, Compressor, Multiband Comp, Clipper, Limiter, Transient Shaper, Denoiser, De-Esser, Leveler, Vocal Rider, Graphic EQ, Parametric EQ, Spectra EQ, High / Low / Band Pass |
| **Пространство и модуляция** | Delay, Reverb, Shimmer, Chorus, Flanger, Phaser, Tremolo, Ring Mod, Harmonizer, Pitch Correction |
| **Прочее** | Mastering (эквалайзер, мультибенд, имиджер, лимитер, измерители громкости и ассистент), Saturator, Utility, Imager, Meter, Bit Crusher, Lo-Fi |

Сэмплы Guitar, Bass и Piano и модели усилителей и кабинетов в комплект не входят: плагины предложат скачать бесплатные наборы с открытыми лицензиями, либо укажите свою папку.

## Установка
Скачайте `.deb` на странице [Releases](../../releases) (собрано и проверено на Ubuntu 26.04; звук идёт через JACK, на PipeWire — через `pipewire-jack`):

```bash
sudo apt install ./redwing_0.14.0.beta_amd64.deb
redwing
```

**Windows** (экспериментально): установщик собирает GitHub Actions и прикладывает к релизам. Он пока не подписан сертификатом, поэтому Windows может предупредить о неизвестном издателе. Кроме WASAPI и DirectSound Redwing поддерживает драйверы ASIO® для звука с малой задержкой.

<img src="Resources/logo/asio-compatible-logo.png" alt="ASIO compatible" width="80" align="left"> ASIO is a registered trademark of Steinberg Media Technologies GmbH.
<br clear="left">

## Сборка из исходников
Нужны компилятор C++20, CMake, Ninja и обычные пакеты разработки JUCE для Linux (ALSA, JACK, FreeType, X11 и т. д.).

```bash
git clone --recurse-submodules https://github.com/igorbannicov/redwing.git
cd redwing
tools/fetch-onnxruntime.sh
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
Builds/Redwing --check      # # офлайн-проверка на небольших проектах; должна закончиться ALL OK
```

Подробности, устройство проекта и соглашения — в [CLAUDE.md](CLAUDE.md) (на английском); как предложить изменение — в [CONTRIBUTING.md](CONTRIBUTING.md). `tools/deb.sh` собирает пакет для Ubuntu.

## Руководство
[English](docs/Redwing-Manual.pdf) · [Русский](docs/Redwing-Manual.ru.pdf) · [Română](docs/Redwing-Manual.ro.pdf) · [Deutsch](docs/Redwing-Manual.de.pdf) · [Français](docs/Redwing-Manual.fr.pdf) · [Español](docs/Redwing-Manual.es.pdf)

Также в виде [wiki](../../wiki) (на английском).

[Полный список возможностей (на английском)](README.md#all-features)

## Лицензия
Redwing — свободное ПО под [GNU Affero General Public License v3.0](LICENSE) (JUCE, фреймворк, на котором он построен, тоже AGPLv3). Сторонние компоненты и их лицензии перечислены в [THIRD-PARTY.md](THIRD-PARTY.md).

Модели разделения на стемы (Demucs) не входят в поставку: приложение скачивает их при первом использовании (при сборке из исходников их можно взять и через `tools/fetch-onnxruntime.sh`), и лицензия на их веса неясна: авторы Demucs пишут, что 6-стемовая модель, вероятно, подпадает под CC BY-NC. Считайте разделение на стемы пригодным только для некоммерческого использования (подробности в [THIRD-PARTY.md](THIRD-PARTY.md)).
