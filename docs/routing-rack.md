# Routing rack (as built)

The **Routing** panel is a rack: a module for every track, the master, the sound card's inputs and outputs and the MIDI input;
sockets on the modules; a cable from an output socket (right) to an input socket (left). `Source/Ui/RoutingView.cpp`.

## Model (Source/Core/Model.h)

Routing stayed in the track, extended so that any combination can be expressed:

- The master can also play on a track (`masterSends` with `to` = track: its input, or `toChannel` 2 its sidechain). The master is then a node of the loop test (`Project::canRoute` with `masterTrackId()`): `Project::feedFromMaster` takes the track off the master first, and a track that reaches the master another way is refused. If a track falls back to the master later (its bus is deleted), the cable stays, is drawn muted and is not wired. Under solo the fed track stays audible. It does not record the master, and an offline render (the master mix) does not include it.
- `Track::out` (`Output`): the main output: master, a track's input, a device output pair, or `none`.
- `Send` (`Track::sends`, and `Project::masterSends` for the master): a copy of the sound going to `to` = a track (`dest`;
  `toChannel` 0 its input, 2 its sidechain input), the master, or device outputs (`toChannel`, first channel). `srcBus` 0 is the
  track's own sound, b >= 1 an extra output of its instrument. `mono` 0 stereo, 1 left, 2 right (to a device: one channel; to a track
  or the master: both sides). `preFader`, `db`, `pan`, `mute`. Old sessions load as before (new fields default to the old meaning).
- `Track::fedBy/fedBus` stays (an instrument output played by another track; the rack draws it as a cable from `Aux`).
- Inputs stay track fields (`input`, `inputChannel`, `inputStereo`, `armed`); the rack draws them as cables for armed tracks.
  `Track::moreInputs` (up to `maxInputTaps - 1`, `InputTap` = channel + stereo flag) are further device inputs of the same track: a second cable from the sound card to an audio track adds one, a cable to a MIDI input or the record button's menu sets the one input again. All of them are summed into the take (a mono one plays on both sides; the take is stereo when any of them is a pair); an armed track monitors the sum. Saved as `moreInputs` ("2m 4s"), part of the routing undo, API: `track.set` `moreInputs`. Taking the first cable away promotes the next one.

Places the user gave the modules (dragged in the rack) are `Project::routingLayout` (module key -> x, y), saved in the session as `routingLayout`.

## Engine (Source/Core/Engine.cpp `rebuildGraph`, `wireSend`)

Every send is a `SendGain` node (level, pan, mute; mono sources feed both its sides) between its source and its destination.
Sources: the track's strip (post) or the last plugin (pre), or an extra output bus of the instrument (such a bus is then taken
away from the instrument's own track, as with `fedBy`). Destinations: the track's first plugin, the sidechain input bus of the
track's plugins (switched on when a plugin is loaded; ours are mono, both sides are summed into it), the master's head, device
output channels. The master's own sends start at the master strip. `Engine::connectionsInto` lets the self-check count wires.

## Rack (Source/Ui/RoutingView.cpp)

Cable kinds: main (a track's first `Out` cable), send, fed (instrument output), input (armed track), master out (the main pair of
the master) and master send. Patching (`connect`): from `Out` pair to a track / master / device pair while the track's main output
is `none` sets the main output; every other cable is a send. Removing the main cable sets `none`; removing an input cable disarms
the track; removing the master's main cable promotes another stereo master send (the master must play somewhere).
Drag the end of a cable (the only one that arrives at that socket) to another socket to move it: one undo step; dropped on its own socket or on nothing it stays. Output of an instrument (Aux) and the master's main pair cannot be moved this way.
Double click a send's cable (or right click, Level, pan, mute) for its box; the wheel over a cable changes the level.

## Undo

Every routing change makes a checkpoint with `withRouting` (`Project::checkpoint (false, false, false, true)`): the snapshot then keeps the tracks' outputs, sends, instrument feeds and recording inputs and the master's sends, and undo/redo put them back. The module places (`routingLayout`) are not part of it. One step for a cable, one for a turn of the wheel over a cable (a pause of 0.6 s starts a new one) and one for everything done in a cable's box.

## API

`track.output` (`to`: `"none"` too), `send.add` (`to`, `hardware`, `mono`, `srcBus`, `sidechain`, `db`, `pan`, `preFader`, `mute`),
`send.set`, `send.remove`, `masterSend.add`, `masterSend.remove`; `track.get` / `project.get` list the sends and `masterSends`.

## Not done

- Tracks stay stereo: no wider channel counts, no per-channel cable gain beyond the send's own.
- The recording of several inputs on one track is checked by the self-check with made-up input signals, not yet on a real sound card.
- Sidechain of plugins other than ours is wired the same way but only tried with ours.
