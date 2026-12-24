# Third-party components

Redwing itself is under the AGPLv3 (see `LICENSE`). It builds on, bundles or downloads the following.

## In the repository or its submodules
| Component | Where | License |
|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) 8 (includes the VST3 SDK headers) | `libs/JUCE` (submodule) | AGPLv3 (JUCE also offers a commercial license; Redwing uses the AGPLv3 one) |
| [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) and its dependencies (Eigen and others, see their own license files) | `plugins/NAM` (submodule) | MIT |
| [Rubber Band](https://breakfastquay.com/rubberband/) 4.0 (Breakfast Quay), built from its single-file unit | `libs/rubberband` (submodule) | GPL-2.0-or-later (used here under the AGPLv3) |
| [pugixml](https://pugixml.org) | `plugins/libs/pugixml` | MIT |
| [Noto Sans](https://github.com/notofonts) | `Resources/fonts` | SIL Open Font License 1.1 |
| [Basic Pitch](https://github.com/spotify/basic-pitch) model (Spotify), ONNX form | `Resources/models/basic-pitch.onnx` | Apache License 2.0 |

## Fetched by the build scripts (not in git)
| Component | Fetched by | License |
|---|---|---|
| [ONNX Runtime](https://github.com/microsoft/onnxruntime) | `tools/fetch-onnxruntime.sh` | MIT |
| [HTDemucs](https://github.com/facebookresearch/demucs) (Meta), ONNX export by [HRSadeghi/demucs-onnx](https://huggingface.co/HRSadeghi/demucs-onnx) | downloaded by the app on first use (not shipped), or `tools/fetch-onnxruntime.sh` | Code MIT. **Weights: license unclear.** Demucs says it is "not clear" (MusDB has research-only data) and that the 6-stem model, trained on Meta internal data, "likely" falls under CC BY-NC. The model card of the ONNX export says the v3/v4 weights are non-commercial (CC BY-NC 4.0). Treat the stem models as non-commercial use only. |
| Steinberg ASIO interface headers (Windows only) | bundled with JUCE (`libs/JUCE/modules/juce_audio_devices/native/asio`) | GPLv3 option of the Steinberg ASIO SDK licence (the other option is proprietary). ASIO is a registered trademark of Steinberg Media Technologies GmbH. |

## Downloaded by the plugins at the user's request (not distributed with Redwing)
- Drums: DrumGizmo kits (CrocellKit, DRSKit, MuldjordKit, The Aasimonster), see `plugins/Drums/CREDITS.txt`.
- Bass, Guitar, Piano: CC0 SFZ libraries, see their `CREDITS.txt`.

Amp models (`.nam`) and cabinet impulse responses are not included: users bring their own.
