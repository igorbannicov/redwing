# Redwing remote control

Redwing can be driven from outside: every call is JSON in, JSON out, and does what a person would do with the mouse and the menus
(with the same undo steps). It is off by default.

## Turn it on

    Redwing.exe --api            (port 47615, or a free one when that is taken)
    Redwing.exe --api=47700

Or in a running Redwing: Options > General > Remote control (API). It stays on until switched off or Redwing restarts.

Redwing listens on **127.0.0.1 only** and writes `api.json` (`port`, `token`, `pid`) next to its settings
(`%APPDATA%\Redwing\api.json`, or the folder in `DAW_SETTINGS_DIR`). The file is deleted when Redwing closes.

Safety: a request needs the header `Authorization: Bearer <token>` from `api.json`; a request with an `Origin` header (a web page)
or a `Host` other than 127.0.0.1 / localhost is refused, so a web page cannot drive Redwing even from the same computer.

## Call it

    POST http://127.0.0.1:<port>/call
    Authorization: Bearer <token>

    {"method": "track.add", "params": {"name": "Vocals"}}

The answer is `{"ok": true, "result": ..., "messages": [...]}` (`messages` are the texts the app showed, such as "Saved") or
`{"ok": false, "error": "..."}`. Requests are handled one at a time; a render or a stem separation answers when it is done.
`GET /ping` answers without the token.

## Conventions

- Times are **seconds** on the timeline; `time.convert` and `transport.seek` also take a bar and a beat (counted from 1).
- Levels are dB, pans -1..1, plugin parameters 0..1 (or `text` as the plugin shows it, e.g. `"-6 dB"`).
- A **track** is named by its id, its exact name, `"master"`, or its index (a number, from 0). A **clip** by its id (6 characters or
  more are enough). A plugin by its slot id, or by `track` (or `clip`, for an audio clip's own plugins) + `plugin` (name or index). A marker by id, index or name.
- MIDI notes: `{start, length, note, velocity}` in seconds from the clip's start; `note` is 0..127 or a name (`"C4"` is 60, `"F#3"`, `"Bb2"`).
- File paths must be full paths.
- Methods that act on clips take `clips` (a list of ids) or fall back to the current selection; destructive ones (`clip.delete`,
  `clip.cut`) always need the clips named.
- An edit that makes an undo step in the window makes one here too (faders and pan do not, as in the window): `edit.undo`, `edit.redo`.

## The methods

`api.methods` lists every method with its parameters; it is the reference. In groups:

| Area | Methods |
|---|---|
| App | `api.version`, `api.methods`, `api.log` (messages of background jobs), `app.quit` |
| Project | `project.get` (everything), `project.set`, `tempo.add/remove/follow/glide`, `marker.add/set/remove/goTo`, `time.convert` |
| Transport | `transport.get/play/stop/seek/record`, `meters.get` |
| Tracks | `track.add/set/remove/move/output/addOutput/setOutputSource/freeze/unfreeze/stack/bounce/addClick`, `send.add/set/remove`, `drumkit.add`, `eq.add/clear` |
| Clips | `clip.importAudio/importMidi/set/trim/split/delete/duplicate/copy/cut/paste/glue/heal/normalize/properties/stems/audioToMidi`, takes and stretch (`clip.takes/useTake/moveTake/nextTake/combineTakes/renderTake/stretchMarker/autoStretch/reverseAsTake`), `clip.detectTempo`, pitch editor (`clip.pitchNotes/editNote/noteBounds/moveNote/splitNote/joinNotes`, `ui.pitchEditor`), chords: `track.detectChords`, `clip.setChord` |
| Subprojects | `subproject.create/open/close` (tracks moved to a session of their own that plays as one clip; `create` with `dryRun` tells which connections would be cut) |
| Razor area | `razor.get/set/clear/move/delete/copy/cut/split` (a stretch of time on some tracks; `clip.paste` pastes it) |
| MIDI | `midi.addClip`, `midi.notes.get/set/add/remove`, `midi.transpose`, `midi.quantize`, `midi.cc.get/set`, `midi.send` (live) |
| Plugins | `plugin.list/scan/folders/add/remove/move/bypass/get/params/setParam/setParams/programs/setProgram/preset.save/preset.load/editor` |
| Automation | `automation.get/set/addPoint/remove` (volume, pan, mute, any plugin parameter) |
| LFO | `modulator.get/set/remove` (volume, pan, any plugin parameter; a wave in Hz or beats, or the loudness of another track) |
| Mix | `mix.analyze`, `mix.balance`, `mix.reference` (compare, match EQ), `mix.addMarkers`, `mix.troubleSpot`, `file.analyze` |
| Session | `session.info/save/saveAs/rename/new/open/package/list/backups`, `template.list/save/add`, `chain.list/save/load`, `branch.list/create/switch/rename/delete/merge`, `render` |
| Audio device | `audio.get/devices/set` |
| Window | `ui.screenshot`, `ui.dock`, `ui.zoom`, `ui.follow`, `ui.masterTrack`, `ui.spectrogram`, `ui.theme`, `ui.openPianoRoll`, `selection.get/set/clear` |

Not covered: the dialogs themselves (options, marker list, item-properties window) — each has a method that does the same thing —
and anything that needs real hardware (recording from an input, a live MIDI keyboard).

Background jobs (`clip.stems`, `clip.audioToMidi`) answer at once with `started: true`; read `api.log` and `project.get` for the result.

## From Claude: the MCP server

`tools/redwing-mcp/server.ts` (bun, no dependencies) exposes five tools: `daw_start`, `daw_methods`, `daw_call`,
`daw_screenshot`, `daw_stop`. Register it once:

    claude mcp add --scope user redwing -- bun C:\Users\<you>\Projects\Redwing\tools\redwing-mcp\server.ts

## Tests

`Builds\Redwing.exe --check` runs the API in-process on its own settings and sessions (the methods, the errors, the HTTP door and
its secret).
