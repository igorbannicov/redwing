<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="Resources/logo/logo-for-dark.png">
    <img src="Resources/logo/logo-for-light.png" alt="Redwing" width="420">
  </picture>
</p>

<p align="center"><a href="README.md">English</a> · <a href="README.ru.md">Русский</a> · <a href="README.ro.md">Română</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a></p>

<p align="center"><b>A multitrack recording studio for Linux, with its own effects and instruments.</b><br>
Audio and MIDI tracks, a mixer, a piano roll, VST3 hosting, and a set of plugins that come with it.</p>

<p align="center">
  <img alt="Status: beta" src="https://img.shields.io/badge/status-beta-orange">
  <img alt="Version 0.17.0-rc" src="https://img.shields.io/badge/version-0.17.0--rc-blue">
  <a href="LICENSE"><img alt="License: AGPL v3" src="https://img.shields.io/badge/license-AGPLv3-green"></a>
  <img alt="Platform: Linux" src="https://img.shields.io/badge/platform-Linux-lightgrey?logo=linux&logoColor=white">
  <img alt="Built with JUCE 8" src="https://img.shields.io/badge/built%20with-JUCE%208-8A2BE2">
  <img alt="Plugins: VST3" src="https://img.shields.io/badge/plugins-VST3-informational">
  <a href="docs/Redwing-Manual.pdf"><img alt="Manual" src="https://img.shields.io/badge/manual-PDF-red"></a>
</p>

<p align="center">
  <img src="docs/manual/img/main.png" alt="Redwing: the timeline with a mixer below" width="900">
</p>

> **Beta.** Redwing is young. Instrument plugins have not been tested on much hardware yet. Keep backups of sessions you care about, and please [report what breaks](../../issues).

## Highlights
- **A full multitrack timeline**: audio and MIDI clips, takes with swipe comping, fades and crossfades, markers and regions, tempo and time-signature changes, stretch markers, ripple editing, track freeze, folders, templates.
- **Mixing tools**: a mixer with sends and routing graph, automation (Trim / Read / Touch / Latch / Write), a **Mix doctor** that measures loudness, peaks, phase and masking and offers fixes you can undo, auto-balance, reference matching.
- **VST3 hosting**: effects and instruments on any track, a Reaper-style FX chain window, state saved with the session.
- **Pitch editor** (Melodyne style, one voice or instrument at a time): the notes of an audio clip as blocks you can move in pitch and time, snap to a key, cut, join, delete, with vibrato, tremolo, drift, glide and gain per note (Rubber Band).
- **Audio intelligence, locally**: chord detection, audio to MIDI (Basic Pitch), stem separation (Demucs), Smart Tempo. Nothing leaves your machine.
- **Its own plugins**: 47 effects and instruments, in the same soft look, usable in any VST3 host (see below).
- **Remote control**: `redwing --api` lets a script, or an AI assistant, drive everything over a local, token-protected HTTP API ([docs/API.md](docs/API.md)).
- **Light and dark themes**, Reaper's default shortcuts (all rebindable), sessions that are plain folders.

<p align="center">
  <img src="docs/manual/img/takes.png" alt="Take lanes, Light" width="445">
  <img src="docs/manual/img/takes-dark.png" alt="Take lanes, Dark" width="445">
</p>

## Look
Looks are chosen in **View → Theme**. **Light** (the default) and **Dark** are the soft look in black, white and grey; **Classic light** and **Classic dark** keep the earlier, bluish and coloured one. The five skins change the controls themselves, not only the colours: **Vatra** (grey hardware panel, orange accent, LED meters), **Lumen** (pale panel, glossy black knobs, glowing keys), **Linen** (cream paper, white cards, hairline faders), **Ember** (near-black with thin orange lines) and **Porcelain** (white and calm with thin dark lines). Redwing's own plugins follow the look.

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
Built with Redwing and installed with it, as ordinary VST3 (any other host loads them too).

<p align="center">
  <img src="docs/manual/img/synth.png" alt="Synth" width="445">
  <img src="docs/manual/img/drums-kit.png" alt="Drums" width="445">
</p>

| | |
|---|---|
| **Instruments** | Synth, Drums (multi-mic sampler with its own mixer), Bass, Guitar, Piano |
| **Amp and drive** | Amp Sim (NAM models), Tube Amp (four circuit-modelled high-gain heads), Cab Sim, Overdrive, Fuzz, Tuner |
| **Dynamics and EQ** | Noise Gate, Compressor, Multiband Comp, Clipper, Limiter, Transient Shaper, Denoiser, De-Esser, Leveler, Vocal Rider, Graphic EQ, Parametric EQ, Mid-Side EQ, Spectra EQ, High / Low / Band Pass |
| **Space and modulation** | Delay, Reverb, Shimmer, Chorus, Flanger, Doubler, Phaser, Tremolo, Ring Mod, Auto-Wah, Harmonizer, Pitch Correction |
| **Other** | Mastering (EQ, multiband, imager, limiter, loudness meters and an assistant), Saturator, Utility, Imager, Meter, Bit Crusher, Lo-Fi |

The Guitar, Bass and Piano samples and the amp and cabinet models are not bundled: the plugins offer to download free, openly licensed sets, or you point them at your own folder.

## Install
Download the `.deb` from the [Releases](../../releases) page (built and tested on Ubuntu 26.04; audio goes through JACK, on PipeWire via `pipewire-jack`):

```bash
sudo apt install ./redwing_0.17.0.rc_amd64.deb
redwing
```

**Windows** (experimental): GitHub Actions builds an installer and attaches it to the releases. It is not code-signed yet, so Windows may warn about an unknown publisher. Besides WASAPI and DirectSound, Redwing supports ASIO® drivers for low-latency audio.

<img src="Resources/logo/asio-compatible-logo.png" alt="ASIO compatible" width="80" align="left"> ASIO is a registered trademark of Steinberg Media Technologies GmbH.
<br clear="left">

## Build from source
Needs a C++20 compiler, CMake, Ninja and the usual JUCE development packages for Linux (ALSA, JACK, FreeType, X11 and so on).

```bash
git clone --recurse-submodules https://github.com/igorbannicov/redwing.git
cd redwing
tools/fetch-onnxruntime.sh
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
Builds/Redwing --check      # bounces small projects offline; must end with ALL OK
```

Details, the project layout and conventions are in [CLAUDE.md](CLAUDE.md); [CONTRIBUTING.md](CONTRIBUTING.md) says how to send a change. `tools/deb.sh` makes the Ubuntu package.

## Manual
[English](docs/Redwing-Manual.pdf) · [Русский](docs/Redwing-Manual.ru.pdf) · [Română](docs/Redwing-Manual.ro.pdf) · [Deutsch](docs/Redwing-Manual.de.pdf) · [Français](docs/Redwing-Manual.fr.pdf) · [Español](docs/Redwing-Manual.es.pdf)

Also as the [wiki](../../wiki) (English).

<a id="all-features"></a>
<details>
<summary><b>Full feature list</b></summary>

- **Timeline**: audio and MIDI clips on tracks; move, trim, split (S), duplicate (Ctrl+D), copy/paste, delete, undo/redo; below the last track, double-click adds a track and right-click opens the add menu.
  snap to a tempo grid, loop region (Shift-drag on the ruler), zoom (Ctrl+wheel).
- **Glue and heal**: select clips and glue them into one rendered clip (gain, fades and crossfades included; MIDI clips merge), or heal splits to join neighbouring pieces of one recording without rendering.
- **Fades and crossfades**: drag the round handles on a clip to set its fade in and out, right-click a fade for seven curve shapes and a low-pass fade; where two takes overlap on a track they crossfade automatically (equal power) and the crossfade is drawn as an X.
- **Time signature**: 4/4, 3/4, 6/8, 7/8, 12/8 and any other (set it next to the tempo); bars, the grid, the metronome accent and the piano roll follow it.
- **Tempo changes**: right-click the ruler (or Shift+C) to change the tempo and time signature anywhere; clips can stay in time, move with the tempo, or move and stretch to fit.
- **Gradual tempo change**: select bars and right-click the ruler: the tempo moves a little on every beat (accelerando, ritardando).
- **Metronome**: accents inside the bar (2+2+3 for 7/8) and, if you like, outputs of its own for the drummer's headphones; it can play a second time signature too (4/4 over 7/8), and **Click track** in the + menu puts the clicks on a track.
- **Stretch markers**: W adds one, drag its handle to stretch the audio between markers (pitch kept); Auto stretch puts the beats of a clip on the grid.
- **Time selection**: drag on the ruler (a click there clears it); Auto stretch, Split (S) and a tempo change (Shift+C) then work on that part only.
- **Takes and items**: right-click a clip for cut, copy, normalize, reverse as a new take (T switches takes).
- **Project package**: File → Save as one file (.redwingz) keeps the session and all its media in one file; Open session reads it back.
- **Routing panel**: a graph of the tracks and outputs; wheel zooms, a right-button drag across wires cuts them.
- **Automation**: the Env button on a track opens envelope lanes (volume, pan, mute, any VST3 parameter); modes Trim/Read, Read, Touch, Latch and Write record fader, knob and plugin moves.
- **Markers and regions**: M, Shift+R, Ctrl+Left/Right, a list window (Transport menu); render a region from its menu. **Render** to WAV (16/24/32 bit, any rate), FLAC or MP3: the project, the time selection, the loop, a region, or one file per track.
- **Takes**: take lanes, click one to play it or drag over it to use that part (swipe comping), drag it up or down to swap lanes or to move it to a track, combine clips as takes, "Render as a new take". Recording over a clip adds a take, and recording inside the loop makes every lap a take. **Items**: rate and pitch (F2), ripple editing (Alt+P), track freeze, bounce in place, summing stacks, track templates. **Smart Tempo** (Edit menu): finds the tempo and beats of a clip and sets the project tempo or a tempo map from it. **Instrument outputs**: right click a track with a multi-output instrument (Drums) → "New track for an instrument output": one MIDI track, a separate track with its own fader and FX for every output.
- **Edit groups**: the tracks of a drum kit recorded with several microphones are cut, stretched and comped as one.
- **MIDI**: controller and pitch-bend lanes in the piano roll, export to .mid. **Recording** has a count-in and a metronome with sound and volume settings.
- **Mix doctor** (File menu): renders the master and each track and measures loudness (LUFS), peaks, clipping, phase, DC and spectrum, then lists what looks wrong with fixes you can apply and undo: fader changes, EQ cuts for masking tracks, markers on the clipped places. **Auto-balance** sets sensible faders at about -14 LUFS. **Compare with a reference** song, and **Match master EQ** fits master bell filters to the reference's spectrum (graph included).
- **Master FX**: plugin slots on the master strip (before its fader); built-in bell EQ cuts on tracks and on the master.
- **Hardware inserts**: outboard gear in a plugin chain, with its latency measured and compensated.
- **Folders**: the chevron folds in two steps: the tracks inside at half height (name, volume, pan, FX), then hidden; and back the same way.
- **Track height**: drag the bottom edge of a track; double-click the edge for the common height (Ctrl + wheel over the track list changes that one).
- **Chords**: right-click a track header, "Detect chords": chord names appear over its clips (audio through Basic Pitch, MIDI from its notes), found beat by beat with the project tempo; "Remove chords" takes them away. By hand: double-click a name to change it (empty removes it), right-click a clip for "Add a chord here...".
- **Stems and audio to MIDI**: right-click a clip to separate it into drums, bass, vocals and other (or 6 stems with guitar and piano; Demucs) or to turn it into MIDI notes (Basic Pitch). Everything runs locally with ONNX Runtime: the Basic Pitch model is part of the package, the Demucs stem models are downloaded the first time you separate stems.
- **FX window**: the FX button of a track opens a Reaper-style chain window (list, editor, bypass, add, remove, reorder); a double click on a plugin name opens its editor in a window of its own.
- **Look**: a flat, dense layout like Reaper, a dark theme (View menu), a toolbar you can trim.
- **Recording**: arm a track (R), pick its input channel, press record; the take lands as a clip, compensated for the device latency.
  MIDI tracks record notes from a connected keyboard.
- **Mixer**: volume, balance, mute, solo and a meter per track, a master strip, plugin slots with bypass and reordering.
- **VST3 hosting**: scan, add effects and instruments to any track, open their editors, state saved with the session.
- **Piano roll**: draw (double-click), move, resize, velocity lane, quantize, keyboard preview through the track's instrument.
- **Shortcuts**: Reaper's default keys, all rebindable in Options → Shortcuts (set, add a second key, remove, back to default, reset all). Space pauses, Enter stops and returns the cursor; Space and Ctrl+R also work from plugin windows.
- **Files**: drop audio (wav, flac, mp3, ogg, aiff) and MIDI files on the timeline; render the mix to a 24-bit WAV.
- Sessions are folders (`session.redwing` + `Media`), saved automatically.
- **Remote control**: `redwing --api` lets a script or Claude drive everything above over a local, token-protected HTTP API; see docs/API.md.

</details>

## License
Redwing is free software under the [GNU Affero General Public License v3.0](LICENSE) (JUCE, the framework it is built on, is
AGPLv3 as well). Third-party components and their licenses are listed in [THIRD-PARTY.md](THIRD-PARTY.md).

The stem separation models (Demucs) are not shipped with Redwing: the app downloads them on first use (builds from source can also get them with `tools/fetch-onnxruntime.sh`). The license of their weights is unclear: Demucs says the 6-stem model likely falls under CC BY-NC. Treat stem separation as non-commercial use only (details in [THIRD-PARTY.md](THIRD-PARTY.md)).
