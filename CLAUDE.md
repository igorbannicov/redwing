# Redwing

Multitrack DAW (audio + MIDI + VST3 hosting), JUCE 8 (libs/JUCE, a submodule pinned to 8.0.17-security), Linux (Ubuntu), the soft look of
our plugins. Windows (MSVC, Ninja) is built by GitHub Actions (`.github/workflows/build.yml`, installer `tools/windows/redwing.iss`, `tools/fetch-onnxruntime.ps1 -NoModels`); it has not been run by hand yet, so treat it as untested. See README.md for what it does.

- `Source/Core`: model (`Model.*`, JSON session), audio engine (`Engine.*`: device, AudioProcessorGraph of track players, plugins
  and strips, record, offline render), audio-thread nodes (`Nodes.*`), media in memory (`Media.*`), `GraphRunner.*` (processes the graph's nodes on several cores in place of `AudioProcessorGraph::processBlock`), `RtSnapshot.h` (hands clip
  lists to the audio thread without locks or frees there). Positions are in seconds everywhere; the engine converts to samples.
- `Source/Ui`: `AppState` (project + engine + selection + editing commands), `Timeline`, `Mixer`, `PianoRoll`, `TransportBar`,
  `PluginWindows`, `MainComponent`, `Theme` (look and feel, from `plugins/Shared/Ui/Soft.h`).
- Build: `tools/fetch-onnxruntime.sh` once, then
  `cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-ninja --parallel 24` → `Builds/Redwing`.
  If it crashes right after a header edit, delete `build-ninja/CMakeFiles/Redwing.dir/Source` and rebuild (stale objects once
  gave a wrong struct layout). Ubuntu package: `tools/deb.sh`.
  CPU-only ONNX Runtime, no ASIO, ALSA and JACK (headers: `libjack-jackd2-dev`;
  on PipeWire the `pipewire-jack` package, the installed `redwing` script starts through `pw-jack`); settings and `api.json` are in `~/Redwing`.
  The audio input is open only while an audio track is armed (`Engine::applyInputGate`), because an open
  microphone switches a Bluetooth headset to its phone profile.
  Install with the menu entry: `cmake --install build-ninja --prefix ~/.local` (or `sudo ... --prefix /usr/local`).
- Self-check: `Builds/Redwing --check` bounces small projects offline (gain, pan, mute, solo, resampling, undo, save/load,
  one of our VST3 from `Builds/VST3`) and writes `check.log` in the current folder; it must end with `ALL OK`.
- `plugins/`: Redwing's own VST3 plugins (VST3 only, no standalone apps), named by what they do; built into `Builds/VST3`,
  installed to `~/.vst3/Redwing` (`~/.local` prefix) or `<prefix>/lib/vst3/Redwing`. One-knob-row effects: `plugins/<Name>`
  with `plugins/Shared` (`daw_fx`); Bass, Guitar, Piano, LoFi, TransientShaper: `daw_simple` with `Shared/Simple/Soft.h`;
  Synth and Drums have their own CMakeLists and drawing code. Offline checks land in `Builds/checks` (FxRender,
  DenoiserCheck, SynthRender --selftest, DrumsRender --selftest, <Name>Check, SynthShot/DrumsShot for UI pictures).
  Every plugin header and the About dialogs show the Redwing mark (`Resources/logo/mark-light.png` and `mark-dark.png`, embedded as `mark-light.png` / `mark-dark.png`; icons and logos come from `Resources/logo`).
  Never change a PLUGIN_CODE without being asked: sessions and projects find plugins by it. Inner names are neutral (no product names; the old ones, Hydra, Cerberos and Talos, are gone: plugin state roots are `FxState`, `SynthState`, `DrumsState`, drum packs `.drumpack`, synth presets `.synthpreset`).
  Downloaded and user libraries live in `~/Documents/Redwing/<Name>` (`AmpSim`, `CabSim`, `DrumKits`, `DrumMidi`, `Synth`, `Guitar`, `Piano`...). `git submodule update --init --recursive` brings NAM.
- `redwing <file.redwing>` opens a session. A session is a folder (`session.redwing` + `Media/`), by default under `~/Music/Redwing`; until the first Save it lives in `/tmp/redwing-<uid>/` (mode 0700).
- Screenshot: the `ui.screenshot` method of the remote control.
- Manual: `docs/manual/redwing.md` (pictures in `docs/manual/img`). After a UI or feature change edit it, then
  `python3 docs/manual/build.py` (→ `docs/Redwing-Manual.pdf`) and `python3 docs/manual/wiki.py` (→ the GitHub wiki; never edit the wiki by hand).
  The Russian manual is `docs/manual/redwing.ru.md` (UI names stay in English): keep it in step with `redwing.md`, build with `python3 docs/manual/build.py ru` (→ `docs/Redwing-Manual.ru.pdf`); the wiki is English only.
- ML (ONNX Runtime): `libs/onnxruntime` is not in git, `tools/fetch-onnxruntime.sh` fills it. `Core/AudioToMidi.*` is
  Basic Pitch (model in `Resources/models`, installed with the app); `Core/StemSeparation.*` is Demucs (HTDemucs 4 and 6 stems, models are
  not shipped: the app downloads them once into `~/Documents/Redwing/Models` with the system curl, SHA-256 checked; `tools/fetch-onnxruntime.sh` puts them in `Resources/models` for builds from source). The STFT is ours, the graph has none.
  `--check` tests both; with `DAW_STEM_TEST_FILE` (a 44.1 kHz wav) the stem check runs on real music.
- Remote control: `Source/Api` (`Api.*` registry and helpers, `ApiServer.*` HTTP on 127.0.0.1, `ApiState/Edit/Plugins/Mix.cpp` the methods),
  started by `redwing --api`; docs/API.md, MCP server in `tools/redwing-mcp` (bun). A new feature in AppState usually wants a method:
  add it in the right `Api*.cpp` with a one-line doc (`api.methods` is the reference) and a check in `Check.cpp`. To try it by hand
  without touching the real settings or sessions, start with `DAW_SETTINGS_DIR` set to an empty folder, call `session.new` first.
- Not verified on real hardware yet: recording from an input, live MIDI keyboard, instrument plugins.
