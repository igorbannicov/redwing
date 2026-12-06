# Contributing to Redwing

Bug reports and pull requests are welcome.

- **License.** Redwing is AGPLv3 (see `LICENSE`). By sending a contribution you agree that it is released under the same license.
- **Build.** See "Build" in `CLAUDE.md`: `tools/fetch-onnxruntime.sh` once, then CMake with Ninja. `Builds/Redwing --check` must end with `ALL OK`.
- **Changes.** Keep a pull request to one subject, and touch only the lines it needs. A UI or feature change comes with an edit of `docs/manual/redwing.md`.
- **Plugins.** Never change a `PLUGIN_CODE`: saved sessions find plugins by it.
- **No secrets, no samples.** Do not commit keys, personal paths, or sample libraries and amp models (users bring their own).
- **Translations.** `README.<lang>.md` (ru, ro, de, fr, es) mirror `README.md`. If you change the README, update them, or say in the pull request that they are behind.
