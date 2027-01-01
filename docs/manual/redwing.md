---
title: Redwing
subtitle: A multitrack recording studio with its own effects and instruments: audio, MIDI and VST3 plugins in one soft, uncluttered window.
version: 0.17.0-rc
accent: #9a1713
cover: img/main.png
---

# Welcome to Redwing

Redwing is a multitrack recording studio. You record or import audio, play MIDI, mix everything on a mixer and use any VST3 plugin as an effect or an instrument. Its layout is flat and dense, in the spirit of Reaper, and its default keys follow Reaper's too, so they are easy to learn and all of them can be changed.

![The main window: the track list and timeline on top, the mixer below.](img/main.png)

### What you need

- A 64 bit Linux (built and tried on Ubuntu).
- An audio interface (or the built-in sound card) for recording and playback.
- Optional: a MIDI keyboard, and more VST3 plugins. Redwing brings its own instruments and effects.

### How this manual is organised

The first chapters take you from an empty project to a finished mix. Later chapters cover editing, takes, tempo, automation and the details of each window. Then come Redwing's own plugins: the effects, the Synth, Drums, Mastering and the smaller ones. The last chapters list every keyboard shortcut, the folders and the licences.

!!! tip "Learn by right-clicking"
    Almost everything in Redwing has a right-click menu: tracks, clips, takes, the ruler, markers, fades, plugin slots and automation lanes. If you wonder what you can do with something, right-click it.

## Installing

Redwing is built from its source and installed into your home folder:

```
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
cmake --install build-ninja --prefix ~/.local
```

This installs the program, its menu entry and its plugins (into `~/.vst3/Redwing`, where other VST3 hosts find them too). Start it from the menu or with `redwing`. Sessions are kept in `~/Music/Redwing`, settings in `~/Redwing`. MP3 export needs the `ffmpeg` package.

# First steps

## Starting a session

A project in Redwing is called a **session**. It is a folder holding `session.redwing` and a `Media` folder with every recording and imported file. Sessions are kept in `~/Music/Redwing` unless you save them elsewhere; once saved, a session is saved automatically while you work.

- **File → New session** (<kbd>Ctrl</kbd>+<kbd>N</kbd>) starts an empty one.
- **File → Open session** (<kbd>Ctrl</kbd>+<kbd>O</kbd>) opens a session, or a one-file package.
- **File → Open recent** lists the last ten saved sessions; click one to open it.
- A new session is not saved yet: it is kept in a temporary folder. **File → Save** (<kbd>Ctrl</kbd>+<kbd>S</kbd>) asks for a name the first time; closing it without saving asks whether to keep it.
- **File → Save as…** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>) saves a copy under another name and goes on in the copy.
- **File → Save as one file (.redwingz)** packs the session and all its media into one file you can copy or send. Opening a `.redwingz` unpacks it into a new session folder.
- **File → Rename session…** gives the session a new name and moves its folder.
- **File → Restore from a backup** brings back an earlier saved state; Redwing keeps backups of the session as you save.

## Setting up your audio device

Open **File → Options** (<kbd>Ctrl</kbd>+<kbd>P</kbd>) and choose the **Audio and MIDI** page. Pick the audio device, sample rate and buffer size, and enable your MIDI inputs. A smaller buffer means less delay when you play through effects and more load on the computer. On Windows the device type list also offers ASIO® drivers, the best choice for low delay (ASIO is a registered trademark of Steinberg Media Technologies GmbH). The top right of the main window shows the sample rate, the buffer size, the CPU load, the input and output delay, and XRUN: the number of dropouts since the device was opened. If it grows while you play, raise the buffer size. Tracks that do not feed each other are processed on different processor cores.

**Safety fuse** (on the same page, on by default at +6 dB) protects your ears. A track that gets louder than the chosen level is muted at once, before the loud sound gets out; lower it and press **M** again. If the output as a whole gets past that level, everything goes silent until you press **Turn sound on**. Rendering to a file is not affected. The level is digital (dBFS): how loud it is in the room still depends on your volume knob.

The Options window has four pages:

| Page | What it holds |
|---|---|
| **Audio and MIDI** | Device, sample rate, buffer size, MIDI inputs. |
| **Plugins** | Plugin folders, scanning for VST3 plugins. |
| **Shortcuts** | Every keyboard shortcut, rebindable. |
| **General** | The folder for new sessions, the state of MP3 export, **Remote control (API)**, the language and the theme, and **Sessions**: how often a backup of the session is made and how many are kept, how soon after a change it is saved, how many undo steps are kept (more steps use more memory), and whether the last session opens at start. |

## Your first recording

1. Add a track with the **+** button, <kbd>Ctrl</kbd>+<kbd>T</kbd> or **Edit → New track**.
2. Press the round **R** button on the track to arm it. Right-click it to choose the input channel (or a stereo pair of inputs, or MIDI in).
3. Press the red **Record** button (<kbd>Ctrl</kbd>+<kbd>R</kbd>). Play or sing.
4. Press <kbd>Space</kbd> to stop (the cursor stays where you stopped) or <kbd>Enter</kbd> to stop and return the cursor to where the recording began. The recording lands on the track as a clip. Redwing moves it earlier by the input delay of your device, so it lines up with what you heard.

Turn on the **Metronome** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>M</kbd>) for a click. Right-click the metronome button to set a count-in of some bars before recording starts, the click sound, its volume and the accent on the first beat.

## Track templates

**Edit → New track from a template** adds the track (or tracks) saved earlier with **Save as a track template…** in a track header's menu. A template keeps the plugins with their settings, volume, pan, colour and the routing between the saved tracks: outputs to another track, sends, instrument outputs and folders. What pointed to a track that was not saved, and device outputs, go back to the master. The same list is in the **+** menu and in the right-click menu below the last track.

Three voice chains come with Redwing at the top of the same menu: **Voiceover**, **Podcast** and **Vocal**. Each adds a track with our plugins already set up (high pass, denoiser, de-esser, EQ, compressor, limiter and more); treat the settings as a starting point and set the gate and the compressor by ear.

## FX chains

A template always makes a new track. To put a set of plugins on a track you already have, or on the master, save it as a chain: open the **+ plugin** menu and choose **Save chain as...**. A chain keeps only the plugins, their order, settings and bypass. **Load chain** in the same menu adds them after the plugins already there; undo takes them off.

## Project branches

A branch is another version of the arrangement inside the same session: the tracks with their clips, MIDI, automation, plugins and fader settings, the markers and the tempo. The audio files are shared, so a branch costs almost no disk space. The master channel and the routing of the master stay as they are.

![The branch button after the time signature shows the branch you are in.](img/transport.png)

Click the button after the time signature on the transport bar. The first **New branch from here...** turns what you have into **Main** and makes a copy you can try things in. Choosing another branch in the list switches to it, also while the music plays: the master goes silent for a moment and comes back, so there is no click. Plugins that two branches share stay loaded, which keeps the switch quick.

**Take a track from...** copies one track from another branch into this one: everything, or only its clips and automation, its plugin chain, or its fader, pan, EQ, mute and solo. A track that you deleted here comes back whole. Taking a track is one undo step. Switching branches clears the undo history, as opening another session would, so finish what you are doing first. **Rename this branch...** and **Delete a branch** are in the same menu; the branch you are in cannot be deleted. The remote control has `branch.*` methods.

## Importing audio and MIDI

Drag audio files (wav, flac, mp3, ogg, aiff) or MIDI files onto the timeline, or use **File → Import audio or MIDI files**. A MIDI file creates a MIDI track with its notes.

# The main window

From top to bottom the window has the menu, the **transport bar**, the **timeline** with its track headers, and a **bottom panel** that shows the mixer, the piano roll or the routing graph.

## Transport bar

Left to right: **New track**, go to start, stop, play, record, the position display (bars and beats, and minutes and seconds), the **tempo** and **time signature**, and toggle buttons for **loop**, **metronome**, **snap to grid** (with the **grid** list next to it) and **input monitoring**. At the right it shows the sample rate, the buffer size, CPU use and the device delay.

![The transport bar: play controls, the clock, tempo, time signature, the branch button and the grid.](img/transport.png)

**Play, pause and stop.** The **Play** button starts playback from the cursor and does nothing else. <kbd>Space</kbd> is pause: it stops where you pressed it, and pressing it again continues from there. <kbd>Enter</kbd> is stop: it stops and puts the cursor back where playback began, however you started it. <kbd>Ctrl</kbd>+<kbd>R</kbd> starts and stops recording. These keys work in plugin windows too, once you have clicked into a plugin of ours; in a text field they type as usual.

## Tracks and headers

Every track header shows the name, a volume slider with its value, a pan knob, **M** (mute), **S** (solo), the round **R** (arm for recording), a level meter, the **FX** button (the plugin chain) and **Env** (automation lanes). The track's number in the project (from 1, folders count) is drawn big and faint behind the controls, in the header and in the mixer strip. Drag the right edge of the header area to make it wider. Drag the **bottom edge** of a track to change its height; a taller track gets bigger controls. Double-click the edge to go back to the common height, and use <kbd>Ctrl</kbd> + wheel over the track list to change the common height. Over a header's volume or pan the mouse wheel scrolls the tracks as usual; hold <kbd>Ctrl</kbd> to change the value with the wheel (<kbd>Ctrl</kbd>+<kbd>Shift</kbd> for fine steps).

A very low track (under 40 pixels) keeps one row: the name, **M**, **S** and the volume; **R**, **FX** and the pan knob join them when the header is wide enough.

Below the last track, double-click to add a track, or right-click for the add menu (**New track**, **New drum kit**, **Import**, **Paste here**). Drag a header by the track name to reorder tracks.

**Choosing several tracks.** <kbd>Ctrl</kbd>+click on a header adds a track to the choice or takes it out, <kbd>Shift</kbd>+click chooses everything from the last chosen track to this one; a plain click chooses one track again. Chosen tracks have a frame. Then **M**, **S** and **R** of one of them switch all of them, the volume and pan sliders move all of them by the same amount, **Colour**, **Move into folder**, **Delete** and **Save as a track template…** in the right-click menu work on all of them (one undo step), and dragging a header moves them together, keeping their order.

Right-click a header for:

- **Rename**, **Colour**, **Plugins…**
- **Freeze track** and **Bounce in place** (see the chapter on freeze, bounce and stacks).
- **Save as a track template…** (the track, or all the chosen tracks, with their plugins and settings, volume, pan, colour and the routing between them, ready for any project).
- **Add track inside**, **Move into folder**, **Take out of folder** and **Make a summing stack**.
- **New track for an instrument output**, for a multi-output instrument (see Plugins and VST3).
- **Play an instrument output on this track**: this track, already there, receives one output of a multi-output instrument. Pick the ticked output again to take it away. A send from that instrument to this track is removed, because it would add the whole instrument on top.
- **Detect chords** and **Remove chords** (see Chords).
- **Duplicate track** (**Duplicate the chosen tracks** with several): copies the track with its clips, plugins, envelopes and routing right after it, named «… copy». On a folder it copies the tracks inside too. One undo step. Also **Track → Duplicate the selected tracks** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd>).
- **Delete track** (can be undone). On a folder, **Delete track with the tracks inside** removes the whole folder.

A track that is **frozen** is tinted blue and marked FROZEN in its header.

## Panels

Four views share the bottom panel; switch with the buttons below it or the **View** menu:

- **Mixer**: a strip for every track and the master.
- **Piano roll**: the editor for the selected MIDI clip.
- **Routing**: the rack, where every route of the project is a cable.
- **Keyboard**: a MIDI keyboard played with the mouse. It plays, and records, the armed MIDI tracks; with none armed, it plays the selected track.

The other two icons there close the bottom panel and move its view into a window of its own (the panel hides); a drag on the top edge of the bottom panel changes its size. <kbd>Alt</kbd>+<kbd>M</kbd> shows or hides the mixer.

**Drag a window into the bottom panel** by its header: a detached view. Drop it on the open panel, or at the bottom edge of the main window where a closed one would open (the place lights up). Redwing remembers the layout.

When the mixer is too low for everything, its strips give up controls, the least used first: the plugin list folds into one **FX** button with their number (it opens the plugin chain), then output and sends go, then the dB value (it shows while you drag the fader), the pan knob and the plugin button. The name, the fader, the meter and **R**, **M**, **S** always stay.

**The status line.** Right of the panel buttons at the bottom of the window is a line of text. It shows the hint of the control under the mouse, and otherwise the latest message (a new one is highlighted for a few seconds, then stays dim). Click it for the list of the recent messages with their times.

## Zoom, scroll and follow

<kbd>Ctrl</kbd> + mouse wheel zooms in time. <kbd>+</kbd> and <kbd>-</kbd> zoom in and out, <kbd>F</kbd> zooms to fit the whole project. The wheel scrolls up and down, <kbd>Shift</kbd> + wheel (or a sideways wheel) scrolls in time, and the bar below the lanes does too. With **Follow the playhead** on, the view scrolls by itself while playing.

**Spectrogram.** **View → Spectrogram in audio clips** draws every audio clip as a spectrogram in place of the waveform: time runs across, pitch up (logarithmic, from 30 Hz to 20 kHz), and the loudness of each pitch is the colour, from dark (quiet) through purple and orange to pale yellow (loud). It shows what a waveform hides: the notes of a chord, a hum, a hiss, a cut-off at 16 kHz in an MP3. Labels at the left edge give the pitch (1 kHz, and 100 Hz and 10 kHz when the track is tall enough; a tall track adds 200 Hz, 500 Hz, 2 kHz and 5 kHz). It follows the clip's gain, loops and stretch like the waveform. The picture is made once for each file in the background, and the choice is saved with the project.

# Editing clips

## Selecting, moving and trimming

Click a clip to select it, <kbd>Shift</kbd>-click or <kbd>Ctrl</kbd>-click to add to the selection, <kbd>Ctrl</kbd>+<kbd>A</kbd> selects all. Drag a clip to move it in time or onto another track; several selected clips move up and down together. Drag its left or right edge to trim. Hold <kbd>Alt</kbd> while dragging to bypass the grid snap.

**Looping.** As in Reaper's *loop source*, drag the right edge of a clip out past what it holds and it repeats: an audio clip (without stretch markers or pitch change) plays its file again from the start, a MIDI clip repeats its notes and controllers every length it had when you first dragged its edge. A thin line marks where each repeat begins. In the piano roll the repeats are shown dimmed; edit the first one. Drawing a note after the pattern, or splitting the clip, turns the repeats into ordinary notes.

Dropping a clip below the last track puts it on a new track.

## Split, duplicate, copy, delete

| Action | Keys |
|---|---|
| Split at the playhead (or the time selection) | <kbd>S</kbd> |
| Duplicate | <kbd>Ctrl</kbd>+<kbd>D</kbd> |
| Copy / cut / paste at the playhead | <kbd>Ctrl</kbd>+<kbd>C</kbd> / <kbd>X</kbd> / <kbd>V</kbd> |
| Delete | <kbd>Delete</kbd> |
| Undo / redo | <kbd>Ctrl</kbd>+<kbd>Z</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> |
| Normalize | <kbd>Shift</kbd>+<kbd>N</kbd> |

**Split at transients** (right-click an audio clip) cuts the selected audio clips just before each beginning of a sound: drum hits, plucked notes. Only clear beginnings count (a quarter of the strongest one), and none closer than 50 ms. With a time selection, only that part is cut. One undo step. Handy for moving a single hit, or for turning a drum loop into separate hits.

## Time selection and repeat

Drag on the ruler to make a **time selection**; a click on the ruler clears it. Split, auto stretch and tempo changes then work on that part only. The **Repeat** button (<kbd>R</kbd>) turns repeat on and off: it plays the time selection over and over, follows the selection when you change or clear it, and with no selection repeats the whole project.

## Glue and heal

**Glue** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>G</kbd>) renders the selected clips into one clip, keeping gain, fades and crossfades. MIDI clips are merged instead. **Heal splits** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd>) joins neighbouring pieces of one recording again without rendering anything.

## Fades and crossfades

Every audio clip has round **fade handles** at its top corners; drag them to set the fade in and fade out. Right-click a fade to pick one of seven curve shapes or a low-pass fade, or to use the preset lengths of 3 ms, 50 ms, 250 ms or 1 s. Where two clips overlap on a track they **crossfade** automatically with equal power, and the crossfade is drawn as an X.

## Clip gain, rate and pitch

The right-click menu of a clip has **Clip gain** (−3 dB, +3 dB, reset) and **Normalize**. **Item properties** (<kbd>F2</kbd>) sets the playback **rate** (2 is twice as fast, 0.5 half speed; the clip becomes shorter or longer) and the **pitch** in semitones (the length stays).

## Razor edits

A razor area is a stretch of time on one or several neighbouring tracks. Edits then take only that part: the clips are cut at its edges for you.

Press the **Razor** button on the toolbar and drag over the tracks, or hold <kbd>Alt</kbd> and drag with the right mouse button, which works without the button. The edges follow the grid when snap is on.

| To do | How |
|---|---|
| Move the part, in time or to other tracks | Drag inside the area |
| Copy it | Hold <kbd>Ctrl</kbd> when you let go |
| Delete, cut, copy | <kbd>Delete</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd>, <kbd>Ctrl</kbd>+<kbd>C</kbd> |
| Paste at the playhead, with the gaps of the area | <kbd>Ctrl</kbd>+<kbd>V</kbd> |
| Only cut the clips at the edges | <kbd>S</kbd> |
| Take the area away | <kbd>Esc</kbd>, or click outside it |

What lies where you move or paste the part is replaced. Deleting follows ripple editing, moving does not. An area on one track of an edit group covers the whole group; frozen tracks are left out. Automation stays where it is.

## Ripple editing

With ripple on, deleting or shortening a clip pulls the later clips back. <kbd>Alt</kbd>+<kbd>P</kbd> cycles the mode: off, this track, all tracks. The current mode is shown in the Edit menu.

## Stretch markers

Select a clip and press <kbd>W</kbd> to add a stretch marker where the mouse (or playhead) is. Drag the marker's handle: the audio between markers is stretched or squeezed, and the pitch stays. **Auto stretch markers** (Edit menu) detects the beats of a clip and puts them on the grid; with a time selection it works only on that part. Right-click a clip to delete one marker or remove all of them.

# Takes and comping

A clip can hold several **takes**: alternative recordings of the same part. Redwing keeps them inside the clip and shows them in **take lanes** under the track, so you can audition them and build the best performance from the pieces.

![Take lanes under the Guitar track. The clip plays the top take; the lanes below hold the others.](img/takes.png)

## Where takes come from

- **Recording over a clip.** If you record on a track where a clip already starts inside the new recording, the new pass becomes a take of that clip. It is the one that plays; the older sound moves to a take lane.
- **Loop recording.** Turn the loop on, start recording inside it and keep playing. Every lap becomes a take of one clip; the last lap plays and the earlier ones are in the lanes. (MIDI tracks do not make laps.)
- **Punch in/out.** Select a stretch of time on the ruler and press **Punch** on the transport bar (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>R</kbd>). Record from before the stretch: the project plays up to the punch-in, only the stretch is recorded, and the recording stops at the punch-out while the music goes on. The new piece replaces what was under it; the rest of the old take stays on both sides. The punch follows the time selection, like Repeat.
- **Combine clips as takes.** Select several clips on a track, right-click → **Combine the selected clips as takes**. The first clip keeps the others as its takes.
- **Reverse as a new take** and **Render as a new take** (below).

## Showing the lanes and choosing

Right-click the track → **Show take lanes**. Then:

- **Click** a take lane to play that whole take.
- **Drag** across a take lane to use only that part of the take (swipe comping). Redwing splits the clip at the edges and crossfades.
- Drag a take **up or down** to swap it with another lane or to move it to a track.
- <kbd>T</kbd> switches to the next take, <kbd>Shift</kbd>+<kbd>T</kbd> to the previous one.
- Right-click a take lane for **Play this take**, **Use this take for the time selection**, **Render as a new take** and **Delete this take**.

## Render as a new take

**Render as a new take** bakes a take together with its stretch markers and pitch into a new audio file and adds it as another take. On a clip, the item menu has **Render item as a new take**: the rendered take becomes the one that plays. Clip gain and fades are not baked in, so they are never applied twice.

## Edit groups

A drum kit recorded with several microphones has to be edited as one. Right-click each of its tracks and choose the same number under **Edit group**. Clips on these tracks that begin and end together are then selected, moved, trimmed, faded, split and stretched together, and choosing a take, or a part of one, chooses it on all of them. **Split at transients** and **Auto stretch** find the hits on all the tracks of the group and use the same places on each.

Cuts keep the microphones exactly in phase. Stretching treats each file on its own, so listen to the overheads after a strong stretch. Adding or removing a single stretch marker by hand works on one clip only.

# Freeze, bounce and stacks

## Freeze

**Freeze track** renders the track as it sounds before its fader (clips and plugins) to a file. The track then plays that file and its plugins are bypassed, which saves CPU. A frozen track is tinted blue, marked FROZEN in its header and in the lane, and its clips cannot be edited until you unfreeze it (right-click the header → **Unfreeze track**). The clips and plugins are kept.

## Bounce in place

**Bounce in place** (right-click the track header) renders the track, with its plugins, before the fader, to a new audio track next to it. If you have a time selection it bounces that part; otherwise all the clips. The original track is muted, not deleted, so nothing is lost. MIDI tracks bounce to audio the same way.

## Subprojects

Move a group of tracks, say all the backing vocals, into a session of their own. In the song they become one track with one clip, which costs no plugin power.

1. Save the song. Choose the tracks, right-click a header and take **Move the chosen tracks to a subproject...**
2. Give it a name. If the tracks are connected to others (sends, sidechains, outputs), the window lists what will be cut.
3. Double-click the clip marked **SUB** to open the subproject. The bars are the same as in the song.
4. Press the song's name at the left end of the ruler (or **File > Back to the song**). What you changed is rendered, and every clip of this subproject in the song plays the new sound.

If you cancel the render, the song keeps the old sound. A whole clip grows with the subproject; an edge you trimmed stays.

Good to know: the undo history starts afresh when you go in or out, a later tempo change in the song does not reach the subproject, the sound is stereo, and a subproject cannot hold another one. They are kept in the song's folder, so **Save as** and the one-file package take them along.

## Folders and summing stacks

A **folder** is a track with other tracks inside it. The tracks inside play through the folder: its fader, plugins, mute and solo act on all of them, and you can fold it away. The chevron folds in two steps: first the tracks inside are shown at half height (name, volume, pan, FX), then they are hidden; and back the same way. Drag a track header onto another one to put it inside; drop it between two tracks to move it there.

![A folder: the tracks inside are indented and play through it.](img/folders.png)

**Make a summing stack with this track** creates a folder where the track is and puts the track in it. Drag more tracks onto it. This is the quick way to make a drum bus or a vocal group. **New drum kit** (Edit menu) creates a "Drums" folder with a track for every drum of a multitrack kit.

# Tempo, grid and Smart Tempo

## Tempo and time signature

Set the project tempo and the time signature next to the position display. Any signature works (4/4, 3/4, 6/8, 7/8, 12/8…); bars, the grid, the metronome accent and the piano roll follow it. When you type into the tempo field, only the number is edited. The **TAP** button next to it sets the tempo from your clicks: tap in time with the music (a pause of two seconds starts over); it averages the last eight taps.

Changing the tempo there moves everything with it: clips keep their bars, audio and takes are stretched (the pitch stays), and MIDI controllers, automation and markers move too. Undo brings it all back.

**Accents and the click's output.** Right-click the **Metronome** button. **Accents inside the bar...** takes the grouping of the beats, for example `2+2+3` for 7/8: the first beat of each group sounds higher than the others, the first beat of the bar highest. Give several with commas (`2+2+3, 3+2`) and each time signature takes the one that fills its bar. **Click output** sends the click to a pair of hardware outputs of its own, for the drummer's headphones, so that it is not in the main mix.

**Accents that change along the song.** When the verse in 7/8 goes `2+2+3` and the chorus `3+2+2`, give the accents with the tempo change: right-click the ruler, choose **Tempo / time signature change here...** and fill in **Accents**. They hold up to the next change; left empty, the bars there follow the metronome's setting. The second time signature has a field of its own under **Accents inside the bar...**.

**Two time signatures.** With a **2nd time signature** on, the metronome plays the first one only. Right-click the **Metronome** button and switch on **Click the 2nd time signature too**: its beats sound lower, the first beat of its bar a little higher than the rest, and where beats of both fall together you hear both. The count-in keeps to the first.

**A click track.** The **+** button, or a right-click below the last track, has **Click track**: a new track with the metronome's clicks as an ordinary audio clip, over the time selection or the whole project (five minutes when the project is empty). It follows the tempo changes and the accents, and includes the second time signature if one is on. Send it to any output, change its level, render it for the drummer. It is made for the tempo of the moment: after changing the tempo, delete it and make a new one.

## Tempo changes

Right-click the ruler, or press <kbd>Shift</kbd>+<kbd>C</kbd>, to change the tempo and the time signature from any point. Clips can stay in time (they keep their place), move with the tempo, or move and stretch to fit. A time selection limits the change to that part.

**A gradual change** (accelerando, ritardando): make a time selection over the bars, right-click the ruler and choose **Gradual tempo change over the selected range...**. The tempo moves a little on every beat from the one at the start to the one you type, and stays there. In a MIDI clip that runs across such a change the grid of the piano roll keeps the tempo of the clip's start. To take the change away, delete it at its end.

## Smart Tempo

**Edit → Smart Tempo** analyses the selected audio clip, finds its tempo (between 60 and 200 BPM) and the position of every beat, and tells you how clear the beat is. You then choose:

- **Set the project tempo**: the project gets the detected tempo and the first beat found becomes the first beat of a bar.
- **Follow the performance (tempo map)**: for a live player whose tempo drifts. Redwing makes one tempo per bar from where the beats really are, smoothed over three bars, and adds a tempo change only where it moved.

If the detector picked half or double of the tempo you feel, use the choice **Twice as fast** or **Half as fast** in the same window. Audio is never changed by Smart Tempo; the grid adapts to the audio. To bring the audio onto an existing grid, use **Auto stretch markers**.

!!! note "It needs clear hits"
    Smart Tempo works best on drums, plucked or strummed instruments and anything with distinct attacks. For a smooth pad or a long sustained vocal it will say that no steady beat was found.

# Markers and regions

Markers label places in the project; a **region** is a marker with an end. Press <kbd>M</kbd> to add a marker at the playhead, drag on the ruler and press <kbd>Shift</kbd>+<kbd>R</kbd> to make a region from the time selection. Drag a marker to move it (a region moves as a whole, or drag its end), double-click to rename, right-click for a menu. A region can be selected as the time selection, repeated (it becomes the time selection and Repeat turns on), or **rendered** on its own.

<kbd>Ctrl</kbd>+<kbd>→</kbd> and <kbd>Ctrl</kbd>+<kbd>←</kbd> jump to the next and previous marker.

**Transport → Markers and regions list** opens a window with every marker and region and its time. A click on a row moves the playhead there, a double-click renames. The buttons add a marker at the cursor, a region from the selection, go to, rename, loop the region and delete.

# The mixer

![The mixer: a strip per track and the master on the right.](img/mixer.png)

Each track has a strip: a **+ plugin** slot list, a pan knob, an output selector (**Master**, another track, or a pair of hardware outputs), **Sends**, the fader with its level meter and the **R**, **M**, **S** buttons. The **Master** strip is at the right. Plugins in a strip can be bypassed and dragged to another place or another track.

## Plugins and VST3

Click **+ plugin** (or the **FX** button on a track header) to add an effect or an instrument. The menu is in groups: instruments, our effects by what they do (guitar, dynamics, EQ and so on), other makers' effects by the maker. Open **File → Options → Plugins** and scan the folders first; Redwing finds the VST3 plugins in the standard folders and in the ones you add. The FX window shows the track's chain on the left and the editor of the picked plugin on the right; **double-click a plugin name** to open its editor in a window of its own. The plugin state is saved with the session.

**Dragging plugins.** Drag a row of the FX window or a slot in the mixer onto another track or another place in a chain. Dragging a track's **FX** button carries the whole chain. Hold <kbd>Ctrl</kbd> to copy instead of moving. Undo and redo work.

**On and off.** Bypass in Redwing and the **POWER** switch of Redwing's own plugins are one switch: green when on, red when off. A plugin that fails to load is marked and does not stop the project.

For an instrument with several outputs (such as Drums), right-click its track → **New track for an instrument output**: one MIDI track plays the instrument, and every output gets a track with its own fader and plugins.

**Missing plugins.** A session loads only plugins that Redwing has found in a scan, from the place where the scan found them. A session from someone else therefore cannot start a file of its own. A plugin that is not in the list is shown as missing, keeps its settings and lets the sound through; scan for plugins in the options and it loads.

**Plugins on one clip.** An echo on the last word or an EQ on one bad take does not need a track of its own: point at an audio clip and press the **FX** button in its upper left corner (or right-click the clip → **Clip plugins...**), then add them in the window that opens. The button stays on a clip that has plugins. Its sound goes through its gain and fades, its own plugins, then the track's plugins and fader. Echoes and reverb ring on after the clip ends.

Each piece of a split or copied clip has its own copies of the plugins, set the same. They run only while the clip plays and until its tail has been silent for 3 seconds (10 seconds at most), so the others cost memory but no CPU. **Glue clips** puts the plugins and the tail into the new file, up to the next clip on the track. MIDI clips, hardware inserts, automation and LFOs are not available here: use the track's chain.

## Hardware inserts

**Hardware Insert**, in the **+ plugin** menu, puts an outboard compressor, a pedal or a guitar amp into the chain. Set **Send to output** and **Return from input** to the channels your gear is plugged into (a pair, or a single channel for mono), and the levels both ways.

The sound needs time to go out and come back. Redwing starts with what the audio device reports; for the exact number switch on **Measure the latency**: it sends one click through the gear and listens for it. Turn the monitors down first. The other tracks are then delayed to match.

A render, a freeze or a bounce through a hardware insert runs in real time, at the sample rate of the audio device. Freeze the track when you are happy with the sound, and the gear is free for the next one.

## Routing and sends

A track's output goes to the master by default; choose another track to make a **bus** or a **group**, or **None** to let the track play only through its sends. A **send** copies the sound of a track to another place with its own level and pan: another track, the **sidechain** input of another track (the plugins there that have one hear it), the master, or device outputs, as a stereo pair or one channel. A send can start before or after the fader, or at an extra output of an instrument plugin (**Aux**). The master can play on more than one pair of outputs. It can also play on a track, for example to reach the headphone outputs through plugins of their own: that track is taken off the master (a loop cannot be made), and it still records only its own inputs. Changes to outputs, sends and cables go into Undo and Redo. In the **Routing** panel drag the end of a cable to another socket to move it. A second cable from **In** to a track that already records from the sound card adds one more input: the inputs of a track are mixed together into its take (a mono input plays on both sides of a stereo take). Up to 8 inputs per track.

![The Routing panel: tracks, the master and the outputs, joined by cables.](img/routing.png)

The **Routing** panel is a rack. Every track, the master, the sound card's **Inputs** and **Outputs** and the **MIDI** input are modules with sockets; a cable joins an output socket (right side) to an input one (left side). An output has a big socket for the stereo pair and two small ones for its left and right channels: from the pair you draw a stereo cable, from a channel a mono one. Drag from an output socket to an input socket (or to the body of a track or the master) to patch. A track's first cable from **Out** is its main output, the next ones are sends. Cables from **Inputs** or **MIDI** to a track's **In** set what the track records and arm it; removing the cable disarms it. Double click a send's cable (or right click, *Level, pan, mute...*) to set its level, pan, mute and pre fader; the wheel over a cable changes its level. Click a cable to select it (Delete removes it), right-click it for its menu, or cut several cables with a right-button drag across them. Drag the modules to arrange them, pan with the middle button and zoom with the wheel.

# Automation

Click **Env** on a track to open envelope lanes for its **volume**, **pan**, **mute** or **any parameter of any VST3 plugin on the track**. Click a lane to add points, drag them to shape the curve, and choose the shape of each segment (straight, square or smooth) from the right-click menu. Drag the bottom edge of a lane to change its height.

![An automation lane under a track: the volume of the Guitar track.](img/automation.png)

Each track has an automation **mode**:

| Mode | What it does |
|---|---|
| **Trim/Read** | Envelopes are added on top of the fader and the pan knob. |
| **Read** | Envelopes drive the volume and pan. The fader is overridden. |
| **Touch** | A control you hold writes its envelope while it is held. |
| **Latch** | Writing starts at the first touch and lasts until the stop. |
| **Write** | Every shown envelope writes all the time. |

Moves of the fader, the pan knob and the plugin controls are recorded in Touch, Latch and Write.

**LFO.** An LFO moves the volume, the pan or one parameter of a plugin on its own, all the time the project plays, without an envelope. Click **Env** on a track and choose the thing under **LFO**: a box opens where you set the **shape** (sine, triangle, saw, square, random steps), the **rate** (in Hz, or in beats when **Follow the tempo** is on), the **depth**, the **phase** and, for a plugin parameter, the **centre** it moves around. Changes are heard at once; **Remove** deletes the LFO. The volume LFO is added to the fader in dB, the pan LFO to the pan knob; an LFO on a parameter that also has an envelope takes over from the envelope. The controls are set every 32 samples while the project plays, so the wave follows the music to within a millisecond; a plugin that smooths its own controls still smooths the steps. While the project is stopped nothing moves, so a control you touch by hand stays where you put it, but while it plays the LFO overrides your hand.

**Following another track.** With more than one track, the first list in the box offers **Loudness of …** besides **Wave**. The loudness of that track (after its fader, from -60 dB to 0 dB) then moves the control in place of the wave: the louder the track, the further the control goes from its centre, up to **Depth**. **Louder lowers it** turns that round, which ducks a pad under a voice. **Attack** and **Release** set how fast the level is followed. The level is read a block late, about 5 to 10 ms, so use this for ducking and swells, not for gating. A track cannot follow itself.

# MIDI and the piano roll

A MIDI track holds MIDI clips and an instrument plugin. Arm it and record from a connected keyboard, or double-click an empty place on a MIDI track to create a clip. **Double-click a MIDI clip** to open it in the piano roll.

![The piano roll in the bottom panel: notes on top, velocities below.](img/piano-roll.png)

In the piano roll:

- **Double-click** on an empty place to draw a note, **double-click on a note** to delete it, drag to move it, drag its edge to resize it. **Drag over an empty place** to select the notes inside the rectangle (hold <kbd>Shift</kbd> to add to the selection); the selected notes then move, resize and change velocity together.
- The **velocity lane** edits how hard each note is played.
- **Controller and pitch-bend lanes** draw and erase control changes.
- **Quantize** moves the notes toward the grid and opens a small box: **Strength** (100 % snaps onto the grid, less moves the notes only part of the way, so the playing keeps some of its life) and **Swing** (50 % is straight; 67 % delays the second note of each pair of grid steps to a triplet feel, up to 75 %). **Apply** acts on the chosen notes, or on all. With a second time signature on, the swing is not used.
- **Score** (button at the right of the toolbar) shows the same notes as a score: a treble and a bass staff, bars in the time signature of the project (also 5/4, 7/8 and the like, counted in groups, and a change of signature or tempo inside the clip), the key signature found from the notes, note values and rests worked out for you (dotted notes, ties over bar lines, triplets, beamed eighths and sixteenths, accidentals once per bar). It is read only; a click moves the playhead, and the playhead follows while playing. Press **Score** again to go back to the roll. The rhythm is rounded to sixteenths, thirty-seconds and eighth-note triplets (each beat on its own), so a very loose performance may want Quantize first.
- **Tab** (next to **Score**) shows the notes as a guitar tab: the strings of the track as lines, the fret numbers on them, the rhythm under them. The strings and frets are found for you, so that the hand moves as little as it can and a chord lies within a few frets; a note that no string reaches shows a **?**. The list over the button is the tuning of the track (standard guitar, drop D, half a step down, D standard, open G, DADGAD, 7 strings, 4 and 5 string bass, ukulele). A note that came from a Guitar Pro file keeps the string and fret it had.
- The **grid** list above the notes has triplets too (**1/4T**, **1/8T**, **1/16T**, **1/32T**, and **1/2T**): notes are drawn, snapped and quantized to them.
- Three **shape** buttons (rectangle, triangle, diamond) change how the selected notes are drawn, or how the next new notes will be: on a drum track they tell, say, an open hi-hat from a closed one. It is a look only (saved with the session), the sound does not change. The **velocity lane** is coloured by velocity, from blue (soft) through green and amber to red (hard).
- **2nd time signature** (next to **grid**, and also in the transport bar) lays a second time signature over the first, at the same tempo: 4/4 over 7/8, for instance. Its bar lines are drawn in teal (its beats lighter), counted from the start of the song or tempo change, so the two meters drift apart and meet again. It is a project setting, saved with the session, and works on the timeline too. While it is on, notes and clips snap to the nearest line of either grid, and **Quantize** does too.
- **Humanize** loosens the selected notes (all when none is selected): a random shift of each start (up to the **Timing** value, in ms, either way) and of each velocity (up to **Velocity**), then **Apply**. <kbd>Ctrl</kbd>+<kbd>Z</kbd> takes it back.
- MIDI clips lying on each other on one track play every note twice or more: the shared part is hatched in red with a **×N** badge, and in the piano roll a note written twice in the same place has a red outline and **×N**.
- <kbd>Ctrl</kbd>+<kbd>C</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd> and <kbd>Ctrl</kbd>+<kbd>V</kbd> copy, cut and paste the selected notes, also into another clip. They are pasted at the playhead (at the left edge of the view when the playhead is outside the clip), on the grid.
- A keyboard on the left plays the track's instrument so you can hear what you draw.
- When the instrument names its notes (Drums does), the keyboard shows the names: kick, snare and so on.
- <kbd>Shift</kbd> + wheel (or a sideways wheel) and the bar at the bottom scroll in time, the wheel scrolls up and down, <kbd>Ctrl</kbd> + wheel zooms.

![The same notes as a tab.](img/piano-roll-tab.png)

![The same notes as a score.](img/piano-roll-score.png)

**Export to a .mid file** is in the right-click menu of a MIDI clip. Several clips are written as one track each, placed as in the project, with the tempo map.

**Export the MIDI clips as a score (MusicXML)**, **Save the score as a PDF** and **Print the score** are in the same menu. MusicXML opens in MuseScore, Sibelius, Finale, Dorico and the like, one part for each clip, with the staves, key, ties, triplets and tempo as in the score view. The PDF has A4 pages of black notes on white (the first selected clip); **Print the score** sends the same pages to the default printer (it needs the `lp` command of CUPS). To bring a score in, drop a **.musicxml**, **.xml** or **.mxl** file on the timeline or use **Import**: each part becomes a MIDI track, laid on the project's bars from the place you chose (the tempo of the file is not taken over; a note is told when it differs from the project's).

**Export the MIDI clips as a tab (Guitar Pro)**, **Save the tab as a PDF** and **Print the tab** are in the same menu. The file is a Guitar Pro 7/8 file (**.gp**): one track for each clip, with the tuning, strings and frets, ties, triplets, key, time signatures and tempo. Guitar Pro 7 and 8 and TuxGuitar read it; the effects are written too (bends, slides, hammer-ons and pull-offs, vibrato, palm mute, muted and ghost notes, harmonics, let ring, trills, accents, strokes); grace notes, tremolo picking and staccato are not (a grace note becomes a short note). A **.gp** file dropped on the timeline, or opened with **Import**, becomes a MIDI track for each track of the file, with the strings, frets and the tuning kept; A drum track of the file gets the **Drums** plugin and its sounds become General MIDI drum notes, so it plays at once; sounds that our kits do not have (most percussion) are left out. A tuning that is not on the list is shown by its notes. The older **.gp5**, **.gp4**, **.gp3** (also **.gtp** of those versions) and **.gpx** (Guitar Pro 6) are read too, found by what the file starts with; Guitar Pro 1 and 2 are not. Repeats and alternative endings are played out, bar by bar, as they sound; bends, slides, hammer-ons, vibrato, palm mute, muted and ghost notes, harmonics and the rest are kept; **Tab** draws their signs, and playing the track turns them into what MIDI can say: bends and slides as pitch bend (the instrument must bend two semitones, as ours do; a bend moves a whole chord with it), hammer-ons, pull-offs and legato slides as notes that overlap (the **Guitar** plugin plays its hammer-on then), muted notes short and soft, harmonics an octave or more up, tremolo picking and trills as repeated notes, strokes as notes a little apart. The MIDI export plays the same way. If the project is empty, it takes the tempo of the file; otherwise it keeps its own and a message names the tempo of the file.

# Chords

Redwing can write chord names over the clips of a track.

![Chord names found on a guitar track.](img/chords.png)

- Right-click a track header → **Detect chords**. Audio is read through Basic Pitch, MIDI from its notes; chords are looked for beat by beat at the project tempo, so set the tempo first.
- **Remove chords** takes them away.
- Double-click a name to change it (an empty name removes it).
- Right-click a clip → **Add a chord here...** adds one by hand.

!!! note "Check them by ear"
    The names are an estimate. Clean, steady playing gives the best result.

# Rendering

**File → Render mix to WAV, FLAC or MP3** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd>) writes the result to disk. You choose:

- the **part**: the whole project, the time selection or a region (a region can also be rendered from its own menu);
- the **format**, by the name of the file: WAV at 16, 24 or 32 bit (float), FLAC at 16 or 24 bit (lossless and smaller; 32 bit becomes 24), or MP3;
- the **sample rate**: the device's, or any rate you pick;
- **stems**: one file per track instead of the mix.

A progress window appears; you can cancel it.

!!! note "MP3 needs ffmpeg"
    MP3 export uses ffmpeg, which is installed separately (on Ubuntu: `sudo apt install ffmpeg`). **Options → General** shows whether Redwing found it. WAV export works without it.

# Trouble Spot

Something booms or hurts in the mix? While the project plays, hold **H** as long as you hear it (a short tap means "just now"). Playback stops and a window opens: the spectrum of that piece with up to three spots that stick out, and a card for each with a musician's name for it (Boom, Mud, Boxy, Honk, Harsh, Sizzle), its frequency and the tracks it comes from, with their part. With the project stopped, select a piece of time and choose **File → Trouble Spot (the time selection)**.

![Trouble Spot: the spectrum with three spots, and a card for each.](img/trouble-spot.png)

- The **play** button of a card (or its dot on the spectrum) loops only that band of the mix; the small one under a track, only that track's part of it. The big one above the cards loops the whole piece. Press again to stop.
- **✂ -4 dB** puts a bell cut at that frequency on the track's EQ. The piece is measured again, and **Before** plays it as it was. **Ctrl+Z** undoes the cut.

The frequencies are candidates, not a verdict: a plain loud note sticks out too, so let your ear decide.

# Mix doctor and reference

**File → Mix doctor** renders the master and every track and measures loudness (LUFS), peaks, clipping, phase, DC offset and spectrum, then lists what looks wrong.

- Pick a finding and press **Apply** to fix it: a fader change, an EQ cut for a masking track, or markers on the clipped places. Fixes can be undone.
- **Auto-balance** sets the faders of all tracks to a sensible balance at about −14 LUFS and keeps the peaks under −1 dB.
- **Compare with a reference…** (also **File → Compare the mix with a reference song**) measures your mix against a song you like and draws both spectra.
- **Match master EQ** adds bell cuts and boosts to the master EQ until the spectrum of your mix is close to the reference's.
- **Analyse again** measures after your changes.

EQ cuts made on a track can be removed with **Clear the EQ cuts** in its header menu.

# Stems and audio to MIDI

Right-click an audio clip:

- **Separate stems: drums, bass, vocals, other** splits the recording into four parts. **Separate stems: 6, with guitar and piano** gives six. The parts appear as new tracks inside a folder named after the clip.
- **Audio to MIDI** writes the notes of the clip to a new MIDI track.

Both run on your own computer; none of your audio is sent anywhere. Long files take a while.

!!! note "The stem model is downloaded"
    The stem model is not part of Redwing. The first time you separate stems, Redwing downloads it once (110 or 170 MB, into `Documents/Redwing/Models`) and checks it. This needs the `curl` program, which Windows 10 and later include and Ubuntu has as a package. The weights of this model come from Meta's Demucs, whose licence for them is not clear, so use stem separation for non-commercial work only.

# Pitch editor

For a recording of **one voice or one instrument at a time** (a vocal, a solo line, a bass), Redwing finds the notes and lets you edit each of them, like Melodyne. Double-click an audio clip, or right-click it and choose **Pitch editor (move single notes)...**. The bottom panel switches to the pitch editor (it has its own tab and a View menu entry, and can be detached into a window like the other panels). It shows a pitch grid; every note found is a block, and the thin line over them is the pitch as it was sung. The horizontal axis is the clip's own time. It works on one voice at a time: chords and noisy mixes are not read correctly.

![The pitch editor: notes as blocks on a pitch grid, edits shown with an outline where the note was.](img/pitch-editor.png)

**Select tool** (<kbd>V</kbd>)

- Click a note to select it, <kbd>Shift</kbd> or <kbd>Ctrl</kbd> adds to the selection, drag a rectangle over empty ground to select what it touches. <kbd>Ctrl</kbd>+<kbd>A</kbd> selects all, <kbd>Esc</kbd> clears. A click on empty ground puts the playhead there.
- **Drag a note up or down** to move its pitch; every selected note moves together. It lands on a note of the keyboard, hold <kbd>Alt</kbd> for a free move. The arrow keys move the selection by a semitone (<kbd>Shift</kbd>: an octave). The outline shows where the note was.
- **Double-click** a note: it is moved to the nearest note of the keyboard; double-click again to put it back (also brings a deleted note back).
- **Drag the left or right edge** of a note to change where it begins or ends. A neighbour that touches it follows.
- **Snap** moves the selected notes (all, when none is selected) toward the nearest note of the key. **Key** and **Strength** (second toolbar row) set what Snap and double-click pull toward: a tonic and a scale (chromatic, major, minor, major or minor pentatonic) and how far, from 0 to 100 %; rows outside the key are shaded and dragged notes land on notes of the key. With **Audition** on, clicking a note plays it.

**Split tool** (<kbd>S</kbd>) cuts the note under the pointer in two where you click. **Join** (<kbd>J</kbd>) makes the selected notes one. **Delete** (<kbd>Delete</kbd>) silences the selected notes (they stay as a dashed block; delete again to bring them back).

**Time tool** (<kbd>T</kbd>): drag a note to move it in time, or drag its edge to stretch it. The sound around the note is stretched to make room; this is done with stretch markers, so you can fine-tune them in the timeline afterwards.

**Sliders** work on the selected notes: **Vibrato** (100 % as sung, 0 % flat, 200 % twice as deep), **Tremolo** (the same for the loudness wobble), **Drift** (how much of the slow pitch drift inside a note is taken out), **Glide** (how long the note takes to slide into its pitch from the note before, so a moved note does not jump) and **Gain**. Double-click a slider to reset it. **Reset all** throws away every edit of the clip's notes.

Move the view with the mouse wheel (pitch), <kbd>Shift</kbd>+wheel (time), <kbd>Ctrl</kbd>+wheel (zoom time), <kbd>Alt</kbd>+wheel (zoom pitch), or drag with the middle button. Every edit is one undo step (<kbd>Ctrl</kbd>+<kbd>Z</kbd>). The result is rendered in the background, like stretching, and plays with the clip. Moved notes keep their length and their vowel (formants are preserved); very large moves sound less natural.

# Remote control

Scripts and AI assistants can drive Redwing through a local API. Switch it on in **Options → General → Remote control (API)**, or start Redwing with `--api`. It listens on this computer only, needs the secret written to `api.json`, and is off by default. The methods are described in `docs/API.md` of the source code.

# Look and options

- **Theme** is in the View menu and in Options → General: **Light** (the default, a soft theme), **Dark**, or **Follow the system theme**, which switches with the desktop's light/dark setting while Redwing runs (on GNOME and Ubuntu: Settings → Appearance → Style).
- **Classic light** and **Classic dark** (View → Theme, and Options → General) are the earlier Light and Dark looks: bluish greys, round light knobs with a coloured arc, a colour per track and per module. The default Light and Dark are black, white and grey only, with one set of controls for the host and every plugin. The colour hints in this manual (a frozen track tinted blue, green and red power switches, teal bar lines) show in Classic and in the skins; in the default look they are shades of grey.
- **Skins** change the look of the controls, not just the colours: **View → Theme → Vatra** (grey hardware panel, dark grey knobs and keys, one orange accent, LED meters), **Lumen** (pale panel, glossy black knobs with a pastel cap, a small black fader cap, glowing keys), **Linen** (cream paper, white cards, light knobs with a thin amber arc, hairline faders, pill-shaped keys, thin line meters), **Ember** (near-black with thin orange lines, matte dark knobs with a hairline accent arc) and **Porcelain** (white and calm, white knobs with a fine ring of dots, thin dark lines). Skins have their own look (Ember is dark, the others are light), so Dark does not apply to them; picking Light, Dark or the system theme brings back the soft look. In a skin the mixer gets a dB scale beside the fader, a **PAN** label and track names in capitals, and the virtual MIDI keyboard stretches over the full window width. Redwing's own plugins follow the skin as well. The choice is remembered between runs.

![The eight looks: Light, Dark, Vatra, Lumen, Linen, Ember, Porcelain and Classic light.](img/skins.png)

- The **toolbar** can be trimmed: choose which buttons show.
- **Snap to grid** is in the View menu; hold <kbd>Alt</kbd> while dragging to bypass it for one move. The **grid** list in the transport bar sets the step of the timeline: **1/2**, **1/4**, **1/8**, **1/16**, **1/32** or **1/64** of a whole note, or **Auto**, which follows the zoom. Its fine lines appear when you zoom in far enough. The piano roll has its own grid list with the same steps.
- **Shortcuts**: the Reaper defaults, all rebindable in **Options → Shortcuts**. You can set a key, add a second key, remove a key, go back to the default of one command or reset them all.

# Effects

Redwing's effects are ordinary VST3 plugins: add them to a track like any other plugin. Each has a **POWER** switch. Together they make a guitar rig: put a gate, a drive, **Amp Sim**, **Cab Sim** and the time effects on one track.

![Amp Sim.](img/amp-sim.png)


## Tuner

A tuner with two modes, chosen with **MODE**: **Chromatic** shows the nearest note, **Guitar** shows the nearest string of the tuning picked with **TUNING** (Standard, Drop D, Drop C, Half Step Down, Open G, Open D, Open E, Open A, DADGAD). The guitar passes through, or is muted with **MUTE**.

![Tuner.](img/fx-tuner.png)

## Noise Gate

Silences the guitar between notes. The threshold is drawn on the signal graph so you can set it by eye.

![Noise Gate.](img/fx-noisegate.png)

| Control | Range | Default |
|---|---|---|
| **Threshold** | -90 to 0 dB | -60 dB |
| **Attack** | 0.1 to 50 ms | 1 ms |
| **Release** | 5 to 1000 ms | 100 ms |

## Denoiser

Removes background noise from a voice: hiss, fans, computer hum and room tone.

![Denoiser.](img/fx-denoiser.png)

| Control | Range | Default |
|---|---|---|
| **Amount** | 0 to 100 % | 70 % |
| **Mode** | AI or Classic | AI |

**AI** uses [RNNoise](https://gitlab.xiph.org/xiph/rnnoise), a neural network trained on speech and noise. **Classic** is a spectral gate that follows the noise floor by itself and works best on steady noise. The **Mode** button switches between them. More **Amount** is cleaner but can make the voice thin or watery; for singing 25 to 30 % is usually enough.

!!! warning "Monitoring while you sing"
    The Denoiser adds a delay of about 30 ms in both modes. Redwing lines the track up automatically, but the delay is too long for monitoring yourself through it: switch it on after recording.

## Compressor

A compressor with two modes; the **Simple** and **Full** buttons in the header switch between them. Simple is a Dyna Comp style compressor with four knobs. Full has every control, linked stereo channels and a sidechain input. A new Compressor, and one from an older session, opens in Simple.

### Simple

**Sustain** lowers the threshold and raises the ratio together, with automatic makeup gain. **Blend** mixes in the dry sound for parallel compression.

![Compressor, Simple mode.](img/fx-compressor.png)

| Control | Range | Default |
|---|---|---|
| **Sustain** | 0 to 10 | 5 |
| **Attack** | 1 to 50 ms | 1 ms |
| **Level** | -12 to 12 dB | 0 dB |
| **Blend** | 0 to 100 % | 100 % |

### Full

The left graph is the curve: the output level against the input level. The right graph shows the last three seconds: the input, the output, and the reduction hanging from the top, with its largest value in dB.

![Compressor, Full mode.](img/fx-compressor-full.png)

| Control | Range | Default | What it does |
|---|---|---|---|
| **Threshold** | -60 to 0 dB | -24 dB | The level where compression starts. |
| **Ratio** | 1:1 to ∞:1 | 4:1 | How much of the level above the threshold is taken away. ∞:1 does not let it past the threshold once **Attack** has passed. |
| **Attack** | 0.1 to 200 ms | 5 ms | How fast the level goes down. |
| **Hold** | 0 to 500 ms | 20 ms | How long the reduction stays before the release. |
| **Release** | 10 to 2000 ms | 150 ms | How fast the level comes back. |
| **Knee** | 0 to 24 dB | 6 dB | How gradually compression sets in around the threshold. |
| **Range** | 0 to 60 dB | No limit | The most the level may go down. At 6 dB it never drops by more than 6 dB. |
| **Makeup** | -12 to 24 dB | 0 dB | Gain after the compression. |
| **Auto Makeup** | On/Off | Off | Sets the makeup from the threshold, ratio, knee and range. With **External** it is 0 dB. |
| **Auto Release** | On/Off | Off | Makes the release follow the signal: short peaks come back in about 30 ms, a reduction that has lasted a while (about 12 dB for 400 ms) in a second. **Release** is not used then. |
| **Mix** | 0 to 100 % | 100 % | How much of the compressed sound is mixed with the dry one. |
| **Stereo Link** | 0 to 100 % | 100 % | At 100 % both channels go down together and the stereo picture stays in place. At 0 % each works on its own. |
| **Detector** | Peak, RMS | Peak | Peak catches single hits, RMS follows the average loudness. |
| **Sidechain** | Internal, External | Internal | What the detector listens to: the track itself or the sidechain input. |
| **High-pass** | Off, 21 to 1000 Hz | Off | Takes the lows out of what the detector hears, so that they do not drive the compression. The sound itself is not filtered. |
| **Low-pass** | 1000 to 20000 Hz | Off | Takes the highs out of what the detector hears, together with **High-pass** it leaves a band. The sound itself is not filtered. |
| **Lookahead** | 0 to 10 ms | Off | Delays the sound by this much, so that the reduction can start before a peak arrives and the attack does not let its first part through. The plugin reports the delay to the host, which lines the other tracks up with it. Off: no delay. Simple has no lookahead. |
| **Listen** | On/Off | Off | Plays what the detector hears. |

!!! tip "To duck a bass under a kick"
    Put the Compressor on the bass track, switch it on and choose **Full** and **External**. On the kick track add a send to the **sidechain** input of the bass track. Lower **Threshold** until the bass goes down with every kick, set how deep with **Range** and how fast it comes back with **Release**.

## De-Esser

Tames harsh *s* and *sh* sounds by lowering a band around the chosen frequency, only while it is loud.

![De-Esser.](img/fx-deesser.png)

| Control | Range | Default |
|---|---|---|
| **Freq** | 3 to 10 kHz | 6.5 kHz |
| **Thresh** | -50 to 0 dB | -28 dB |
| **Range** | 0 to 20 dB (the most it reduces) | 6 dB |

Set **Freq** lower for male voices and higher for female ones.

## Leveler

Slowly raises quiet passages and lowers loud ones towards a target loudness, the way you would ride the fader by hand. It stands still in the pauses, and it does not change the character of single words the way a compressor does.

![Leveler.](img/fx-leveler.png)

| Control | Range | Default |
|---|---|---|
| **Amount** | 0 to 100 % (up to ±12 dB) | 50 % |

!!! tip "A voice chain"
    For speech or singing put these on one track, in this order: **High Pass**, **Denoiser**, **Noise Gate**, **De-Esser**, an EQ, **Leveler**, **Compressor**, **Saturator**, **Reverb** or **Delay**, **Limiter**.

## Vocal Rider

Rides the vocal fader for you: brings the voice to a target level, and no further than the range you allow. Below **Floor** (pauses, breaths) the fader stands still. **Leveler** does this with one knob; here you set each part yourself. The **RIDE** bar shows where the fader is now.

![Vocal Rider.](img/fx-vocalrider.png)

| Control | Range | Default |
|---|---|---|
| **Target** | -40 to -6 dB | -18 dB |
| **Above Music** | -12 to 12 dB | 0 dB |
| **Range** | 0 to 12 dB | 6 dB |
| **Speed** | 0 to 100 % | 50 % |
| **Floor** | -70 to -20 dB | -45 dB |
| **Output** | -12 to 12 dB | 0 dB |

**Follow music** holds the voice not at a fixed level but **Above Music** from the level of the music, so it rises with a loud chorus. Send the music without the voice to the **sidechain** input of the vocal track. With nothing on the sidechain, **Target** applies.

Put it before the compressor: the compressor then gets an even voice and works less.

## Overdrive

A TS808 style overdrive, with the clipping in the feedback loop.

![Overdrive.](img/fx-overdrive.png)

| Control | Range | Default |
|---|---|---|
| **Drive** | 0 to 10 | 5 |
| **Tone** | 0 to 10 | 5 |
| **Level** | 0 to 10 | 5 |

## Amp Sim

Runs Neural Amp Modeler (NAM) captures of real amplifiers. **AMP MODEL** chooses the capture. **Input**, **Bass**, **Low Mid**, **High Mid** and **High** shape the sound before the model, **Presence** after it, and **Output** sets the level. Every `.nam` file in `~/Documents/Redwing/AmpSim` appears in the list (subfolders as submenus); any other file can be loaded with **Choose file…**.

| Control | Range | Default |
|---|---|---|
| **Input** | -20 to 20 dB | 0 dB |
| **Bass** | -12 to 12 dB | 0 dB |
| **Low Mid** | -12 to 12 dB | 0 dB |
| **High Mid** | -12 to 12 dB | 0 dB |
| **High** | -12 to 12 dB | 0 dB |
| **Presence** | -12 to 12 dB | 0 dB |
| **Output** | -40 to 12 dB | 0 dB |

## Tube Amp

A guitar amplifier built from its circuit, not from a recording: 12AX7 gain stages (one of them cold-biased, so it clips on one side first), the gain control with its bright capacitor, a treble/middle/bass tone stack, the master volume, and a push-pull power stage with an output transformer, a speaker load and negative feedback that sags under load. Every part is calculated sample by sample at four times the sample rate. It has no speaker, so put **Cab Sim** after it.

![Tube Amp.](img/fx-tubeamp.png)

**Model** switches between four amps, each with the part values of a classic high-gain head (taken from published schematics; a few values that could not be read are the usual ones for that stage):

| Model | Character |
|---|---|
| **Brit Lead** | A 100 W British master-volume lead head: three stages, the cold clipper with an unbypassed 10k cathode, the 33k-slope tone stack. Reacts to how hard you play. |
| **Cascade** | A cascaded American lead head: four stages, 220k plate loads, a very cold 39k clipper, the slope resistor at 47k. The power stage stays clean, all the distortion is in the preamp. |
| **Rectified** | A three-channel rectifier head (the red channel): four stages, big attenuators and a 2 nF bright capacitor, a 680 pF Fender-style stack. Tight, high gain, the most sag. |
| **Euro Lead** | A German high-gain head (the lead channel): four stages with fully bypassed cathodes, a 220 nF bass capacitor and a 100k slope resistor in the stack, a linear treble pot. The most gain. |

**Gain** is the preamp volume: the higher it is, the earlier the stages clip, and at low settings the amp follows how hard you play. **Master** drives the power stage: low is clean headroom, high is power-amp saturation. **Presence** shunts the highs of the power stage's negative feedback, so the highs and the speaker's resonance come through more. **Input** is a trim for the level your interface delivers (a quiet signal makes the amp sound as if Gain was lower). Switching the model while playing restarts the circuit, so it clicks.

| Control | Range | Default |
|---|---|---|
| **Model** | Brit Lead, Cascade, Rectified, Euro Lead | Brit Lead |
| **Input** | -20 to 20 dB | 0 dB |
| **Gain** | 0 to 10 | 5 |
| **Bass** | 0 to 10 | 5 |
| **Middle** | 0 to 10 | 6 |
| **Treble** | 0 to 10 | 6 |
| **Presence** | 0 to 10 | 5 |
| **Master** | 0 to 10 | 5 |
| **Output** | -40 to 12 dB | 0 dB |

## Cab Sim

Plays up to two cabinet impulse responses at once, each with its own level. **CABINET IR** and **CABINET IR 2** choose the impulses; every WAV, AIFF or FLAC file in `~/Documents/Redwing/CabSim` is listed (subfolders as submenus), and **Choose file…** takes any other. Use two different cabinets or microphones and blend them with the levels.

![Cab Sim.](img/fx-cabsim.png)

| Control | Range | Default |
|---|---|---|
| **Level A** | -24 to 12 dB | 0 dB |
| **Level B** | -24 to 12 dB | 0 dB |

## Graphic EQ

A GE-7 style graphic EQ with seven octave bands from 100 Hz to 6.4 kHz and a **Level** control, with a live spectrum. Every band goes ±15 dB, and every band and the level are 0 dB by default.

![Graphic EQ.](img/fx-graphiceq.png)

| Band | Range |
|---|---|
| **100 Hz**, **200 Hz**, **400 Hz**, **800 Hz**, **1.6 kHz**, **3.2 kHz**, **6.4 kHz** | −15 to +15 dB |
| **Level** | −15 to +15 dB |

## High Pass, Low Pass and Band Pass

Three filters with a drawn response curve.

![High Pass.](img/fx-highpass.png)

![Band Pass.](img/fx-bandpass.png)

| Filter | Frequency range | Default |
|---|---|---|
| **High Pass** | 20 Hz to 2 kHz | 80 Hz |
| **Low Pass** | 500 Hz to 20 kHz | 6 kHz |
| **Band Pass** | 100 Hz to 5 kHz | 800 Hz |

**Resonance** goes from 0.5 to 10 (default 0.707, and 2 on the Band Pass). **Slope** on the High Pass and Low Pass is 6, 12, 18, 24, 36 or 48 dB per octave. They have sidechain ducking.

## Bit Crusher

A lo-fi effect that reduces the bit depth and the sample rate.

![Bit Crusher.](img/fx-bitcrusher.png)

| Control | Range | Default |
|---|---|---|
| **Drive** | 0 to 24 dB | 0 dB |
| **Bits** | 1 to 16 | 8 |
| **Rate** | 1000 to 48000 Hz | 12000 Hz |
| **Mix** | 0 to 100 % | 100 % |
| **Level** | -12 to 12 dB | 0 dB |

## Fuzz

A Big Muff style fuzz with two clipping stages (oversampled four times).

![Fuzz.](img/fx-fuzz.png)

| Control | Range | Default |
|---|---|---|
| **Fuzz** | 0 to 10 | 7 |
| **Tone** | 0 to 10 | 5 |
| **Level** | 0 to 10 | 5 |
| **Bias** | 0 to 10 | 5 |

## Saturator

Saturation that adds warmth and harmonic density, mixed in parallel. **Type** picks the character: **Tube** (asymmetric, warm), **Tape** (soft, duller as it is driven) or **Transistor** (clean until a hard edge). **Tone** tilts the saturated sound darker or brighter. The level stays matched as you turn **Drive**, so what you hear is the character, not the volume.

![Saturator.](img/fx-saturator.png)

| Control | Range | Default |
|---|---|---|
| **Type** | Tube, Tape, Transistor | Tube |
| **Drive** | 0 to 100 % | 25 % |
| **Tone** | -100 to 100 % | 0 % |
| **Mix** | 0 to 100 % | 50 % |
| **Output** | -12 to 12 dB | 0 dB |

## Parametric EQ

Four bands: a low shelf, two peaking bands and a high shelf, with a response curve.

![Parametric EQ.](img/fx-parametriceq.png)

| Band | Frequency range | Default | Q default |
|---|---|---|---|
| **Low** | 30 to 400 Hz | 100 Hz | 0.7 |
| **Low Mid** | 100 Hz to 2 kHz | 400 Hz | 1.0 |
| **High Mid** | 500 Hz to 8 kHz | 2 kHz | 1.0 |
| **High** | 2 to 16 kHz | 6 kHz | 0.7 |

Each band has **Gain** (−15 to +15 dB), **Freq** and **Q** (0.2 to 8). **Level** (−12 to +12 dB) sets the output.

## Mid-Side EQ

Splits a stereo sound into the **mid** (what both channels share: vocals, kick, bass) and the **side** (what sets them apart: the width of guitars, reverb, cymbals), equalises each on its own and puts them back together. Cut the lows of the side to keep the bass in the middle, lift the highs of the side to open a guitar wall, or dip the mid where the vocal needs room. A mono input has no side and comes out as the mid.

![Mid-Side EQ.](img/fx-midsideeq.png)

Each of the two paths, **Mid** and **Side**, has a low shelf, a peak and a high shelf, each with **Gain** (−15 to +15 dB) and **Freq**, the peak with **Q** (0.2 to 8) too, and a **Level** (−12 to +12 dB). **Side Level** at the bottom narrows the sound, at the top widens it. **Mono Below** (20 to 400 Hz, off at 20) takes everything under that frequency out of the side, so the bass stays in the middle; the side's own low shelf then works above it.

## Spectra EQ

A 24-band dynamic EQ on an interactive curve, with a spectrum behind it. Add bands on the curve, drag them, and choose their type.

![Spectra EQ.](img/fx-spectraeq.png)

| Control (per band) | Range | What it does |
|---|---|---|
| **On** | | Switches the band on. |
| **Type** | Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass, Tilt Shelf | The shape of the band. |
| **Freq** | 20 Hz to 20 kHz | The centre or edge frequency. |
| **Gain** | −30 to +30 dB | How much it boosts or cuts. |
| **Q** | 0.1 to 30 | The width of the band. |
| **Slope** | 6, 12, 18, 24, 36, 48, 72, 96 dB/oct | The steepness of the cuts. |
| **Dynamic** | | Makes the band react to the level of the sound. |
| **Threshold** | −60 to 0 dB | The level where the dynamic action starts. |
| **Range** | 1 to 30 dB | How far the dynamics move the band's gain. |
| **Attack** | 1 to 500 ms | How fast it reacts. |
| **Release** | 10 to 2000 ms | How fast it lets go. |
| **Band Sidechain** | | The band listens to the sidechain input instead of the main signal. |

**Output** (−24 to +24 dB) sets the final level. The Spectra EQ also has sidechain ducking.

## Chorus and Flanger

A swaying delay line with a stereo wet signal. The Flanger has a short delay and feedback; the Chorus a longer delay and none by default.

![Chorus.](img/fx-chorus.png)

![Flanger.](img/fx-flanger.png)

| Control | Chorus | Flanger |
|---|---|---|
| **Rate** | 0.05 to 10 Hz (0.8 Hz) | 0.05 to 10 Hz (0.25 Hz) |
| **Depth** | 0 to 100 % (50 %) | 0 to 100 % (70 %) |
| **Delay** | 5 to 30 ms (12 ms) | 0.3 to 8 ms (2 ms) |
| **Feedback** | −90 to +90 % (0 %) | −90 to +90 % (50 %) |
| **Mix** | 0 to 100 % (50 %) | 0 to 100 % (50 %) |

## Doubler

A double of the take for vocals and guitars: two copies of the sound, one to each side, each a little late and with its timing wandering the way a second performance would. They sit under the original, which stays in the middle. Both copies are always late, so there is no latency.

![Doubler.](img/fx-doubler.png)

| Control | Range | Default |
|---|---|---|
| **Delay** | 10 to 60 ms | 25 ms |
| **Variation** | 0 to 100 % | 50 % |
| **Speed** | 0.1 to 3 Hz | 0.6 Hz |
| **Width** | 0 to 100 % | 100 % |
| **Mix** | 0 to 100 % | 50 % |

**Variation** is how far each copy's timing wanders, **Speed** how fast; at 0 the copies are plain echoes. **Width** 0 puts both copies in the middle.

## Phaser

Four to twelve all-pass stages.

![Phaser.](img/fx-phaser.png)

| Control | Range | Default |
|---|---|---|
| **Rate** | 0.05 to 5 Hz | 0.5 Hz |
| **Depth** | 0 to 100 % | 70 % |
| **Feedback** | -90 to 90 % | 50 % |
| **Stages** | 4, 6, 8, 12 | |
| **Mix** | 0 to 100 % | 100 % |

## Tremolo

Volume modulation with a sine, triangle or square wave.

![Tremolo.](img/fx-tremolo.png)

| Control | Range | Default |
|---|---|---|
| **Rate** | 0.5 to 30 Hz | 5 Hz |
| **Depth** | 0 to 100 % | 60 % |
| **Shape** | Sine, Triangle, Square | |

## Ring Mod

Multiplies the guitar with a carrier for metallic, bell-like sounds.

![Ring Mod.](img/fx-ringmod.png)

| Control | Range | Default |
|---|---|---|
| **Freq** | 20 to 5000 Hz | 300 Hz |
| **Wave** | Sine, Square, Saw | |
| **Mix** | 0 to 100 % | 100 % |
| **Level** | -12 to 12 dB | 0 dB |

## Auto-Wah

A resonant band-pass filter that follows your playing: the harder the pick attack, the further it moves, from **Bottom** towards **Top** (**Down** goes the other way). **Sensitivity** matches it to the level of your guitar.

![Auto-Wah.](img/fx-autowah.png)

| Control | Range | Default |
|---|---|---|
| **Sensitivity** | 0 to 100 % | 50 % |
| **Attack** | 1 to 100 ms | 10 ms |
| **Release** | 10 to 1000 ms | 150 ms |
| **Bottom** | 100 to 800 Hz | 300 Hz |
| **Top** | 800 to 5000 Hz | 2200 Hz |
| **Resonance** | 1 to 12 | 4 |
| **Direction** | Up, Down | Up |
| **Mix** | 0 to 100 % | 100 % |

## Clipper

Cuts the peaks off at a ceiling, instantly, with no attack or release. On a drum bus it takes the tips off the hits, so the drums get louder without the pumping of a limiter. **Softness** bends the curve in below the ceiling: at 0 % it is a hard clip, higher is rounder and starts earlier.

![Clipper.](img/fx-clipper.png)

| Control | Range | Default |
|---|---|---|
| **Drive** | 0 to 24 dB | 0 dB |
| **Ceiling** | -24 to 0 dB | -1 dB |
| **Softness** | 0 to 100 % | 25 % |
| **Output** | -12 to 12 dB | 0 dB |

The clipper runs at four times the sample rate to keep it clean. **CUT** shows how much comes off the peaks. **Match level** takes the drive back off the output, so you compare the sound and not the loudness.

## Limiter

A brick-wall limiter with a 1 ms lookahead.

![Limiter.](img/fx-limiter.png)

| Control | Range | Default |
|---|---|---|
| **Input** | 0 to 24 dB | 0 dB |
| **Ceiling** | -12 to 0 dB | -1 dB |
| **Release** | 10 to 1000 ms | 100 ms |

## Multiband Comp

Three bands, split with Linkwitz-Riley crossovers. Each band has its own **Threshold** (−60 to 0 dB, default −24), **Ratio** (1 to 20, default 4:1) and **Gain** (−12 to +12 dB).

![Multiband Comp.](img/fx-multiband.png)

| Control | Range | Default |
|---|---|---|
| **Low / Mid** crossover | 60 to 800 Hz | 200 Hz |
| **Mid / High** crossover | 800 Hz to 8 kHz | 2.5 kHz |
| **Attack** | 0.5 to 100 ms | 10 ms |
| **Release** | 20 to 1000 ms | 150 ms |
| **Output** | −12 to +12 dB | 0 dB |

## Harmonizer

Adds a copy of the guitar shifted in pitch (with a phase vocoder) and mixes it with the dry guitar.

![Harmonizer.](img/fx-harmonizer.png)

| Control | Range | Default |
|---|---|---|
| **Shift** | −12 to +12 semitones | +12 |
| **Level** | 0 to 100 % | 50 % |
| **Dry** | 0 to 100 % | 100 % |

## Delay

An analog-style delay: the **Tone** control darkens the repeats in the feedback loop. Changing **Time** while playing bends the pitch, like tape.

![Delay.](img/fx-delay.png)

| Control | Range | Default |
|---|---|---|
| **Time** | 20 to 2000 ms | 400 ms |
| **Feedback** | 0 to 95 % | 35 % |
| **Tone** | 0 to 10 | 6 |
| **Mix** | 0 to 100 % | 35 % |
| **Ping-Pong** | Off / On | Off |
| **Sync** | Off / On | Off |
| **Note** | 1/1, 1/2, 1/2., 1/4, 1/4., 1/4T, 1/8, 1/8., 1/8T, 1/16, 1/16., 1/16T | 1/4. |

With **Sync** on, the time follows the tempo (the project tempo in Redwing) in the chosen note value. There is also a tap tempo.

## Reverb

A stereo reverb.

![Reverb.](img/fx-reverb.png)

| Control | Range | Default |
|---|---|---|
| **Decay** | 0 to 10 | 5 |
| **Tone** | 0 to 10 | 5 |
| **Mix** | 0 to 10 | 3 |

## Shimmer

A reverb whose tail is shifted up an octave and fed back in, for glassy, rising pads.

![Shimmer.](img/fx-shimmer.png)

| Control | Range | Default |
|---|---|---|
| **Decay** | 0 to 10 | 6 |
| **Shimmer** | 0 to 10 | 5 |
| **Tone** | 0 to 10 | 6 |
| **Mix** | 0 to 10 | 4 |

## Pitch Correction

Pulls a sung note to the nearest note of the key. For **one voice at a time**: chords and several singers on one track are not corrected.

![Pitch Correction.](img/fx-pitchcorrection.png)

| Control | Range | Default |
|---|---|---|
| **Key** | C to B | C |
| **Scale** | Chromatic (every semitone), Major, Minor (natural) | Chromatic |
| **Speed** | 0 to 400 ms: how fast the pitch is pulled | 40 ms |
| **Amount** | 0 to 100 %: how far it is pulled | 100 % |
| **Voice** | Bass, Baritone, Tenor, Alto, Soprano: who is singing | Bass |

**Voice** sets the lowest note the plugin hears: the higher the voice, the shorter the delay. A note below that passes uncorrected.

| Voice | Lowest note heard | Delay |
|---|---|---|
| **Bass** | 75 Hz (about D2) | 29 ms |
| **Baritone** | 95 Hz (F#2) | 23 ms |
| **Tenor** | 125 Hz (B2) | 18 ms |
| **Alto** | 170 Hz (F3) | 13 ms |
| **Soprano** | 240 Hz (B3) | 9 ms |

The big readout shows the note the voice is pulled to and how far it was from it, in cents.

- For a natural result keep **Speed** at 40 to 150 ms: vibrato and slides between notes survive.
- **Speed** 0 gives the hard, robotic effect.
- If you know the key of the song, set it with **Major** or **Minor**: notes outside it are then never chosen.

It hears pitches up to 1000 Hz. Consonants, breaths and silence pass as they are. Redwing lines the delay up on playback. To monitor yourself through it while you sing, pick the highest **Voice** that still covers your lowest note and keep the sound card's buffer small.

## Utility

The small jobs on any track or bus.

![Utility.](img/fx-utility.png)

| Control | Range | Default |
|---|---|---|
| **Gain** | -24 to +24 dB | 0 dB |
| **Width** | 0 to 200 % (0 is mono, 100 leaves it as it is) | 100 % |
| **Balance** | -100 (left only) to 100 (right only) | 0 |
| **Mono** | on or off | off |
| **Invert L**, **Invert R** | flip the phase of one side | off |

The phase is inverted before the width and mono, so you can mend an out-of-phase recording and then fold it to mono.

## Imager

The stereo width of the lows, mids and highs, each on its own. 0 % is mono, 100 % leaves the band as it is, 200 % doubles the sides. A usual start: lows narrow, highs wider. The mono sum does not change at any width.

![Imager.](img/fx-imager.png)

| Control | Range | Default |
|---|---|---|
| **Low Width** | 0 to 200 % | 100 % |
| **Mid Width** | 0 to 200 % | 100 % |
| **High Width** | 0 to 200 % | 100 % |
| **Low / Mid** | 40 to 800 Hz | 150 Hz |
| **Mid / High** | 1000 to 12000 Hz | 4000 Hz |

**Solo** under a width knob plays that band alone, which helps to set the crossovers. A second click brings the others back.

**CORRELATION** near +1 is close to mono, 0 is very wide; below 0 much of the sound disappears when played in mono. On a mono recording the plugin has nothing to widen: use **Doubler** first.

## Meter

Shows how loud a track, a bus or the master is, without changing the sound.

![Meter.](img/fx-meter.png)

- **Momentary** (the last 400 ms), **Short term** (the last 3 s) and **Integrated** (everything since the last reset, pauses left out) loudness in LUFS, as in ITU-R BS.1770.
- **True peak** in dBTP: the highest peak since the last reset, including peaks between samples.
- **Spectrum**: the frequencies from 20 Hz to 20 kHz.

**Reset** starts the integrated loudness and the true peak again: press it, then play the part you want to measure. Put the Meter last in the chain to measure what comes out of it.

## Sidechain ducking

Some effects have a **ducking** section for use with a sidechain input (when the host provides one). While the sidechain signal is loud, the effect fades towards the dry sound.

| Control | Range | What it does |
|---|---|---|
| **Duck** | 0 to 100 % | How strongly the effect is taken away. 0 is off. |
| **Duck Threshold** | −60 to 0 dB | The sidechain level where ducking starts. |
| **Duck Attack** | 1 to 200 ms | How fast it ducks. |
| **Duck Release** | 10 to 1000 ms | How fast it comes back. |

The High Pass, Low Pass and Band Pass filters and the Graphic, Parametric and Spectra EQs have ducking.

The **Compressor** in Full mode has a sidechain input too: there the sidechain turns the sound down instead of fading an effect. See [Compressor](#compressor).

## Stereo

The EQs and the filters work in stereo. The dynamics plugins (gate, compressor, limiter, multiband compressor), the Denoiser, De-Esser, Leveler and Saturator process each channel. Utility and Meter work in stereo too. The other effects sum their input to mono and give a stereo result.

Amp models (`.nam`) and cabinet impulse responses are not included: put your own into `~/Documents/Redwing/AmpSim` and `~/Documents/Redwing/CabSim`. Subfolders become submenus.

# Synth

Synth is a hybrid software synthesizer. It has a seven-voice supersaw, a wavetable oscillator, two filters, a modulation matrix you set up simply by dragging, a step arpeggiator and a trance gate. Add it to a MIDI track, arm the track and play.

![The SYNTH page: two oscillators, two filters, the envelope, the voice and master sections.](img/synth.png)

### Highlights

- **133 factory presets**, including 23 Industrial and 45 Metal, Metalcore and Punk: leads, pads, basses, keys, plucks and effects. Open the preset browser and find a sound in a minute.
- **Sound you move with your hands.** Take a source (an LFO, an envelope, velocity, a macro) and drag it onto a knob. A ring of the source's colour appears around the knob and shows the depth.
- **Wavetables without compromise.** 29 ready tables; your own WAV files in the Serum / Vital format are just dragged into the window. Every frame is prepared for each octave, so high notes do not alias.
- **An arpeggiator for unusual meters.** 16 steps, each with rest, accent, tie and transposition: 7/8 and 13/16 take a minute to program.
- **Modern features.** MPE, Scala microtuning, up to 32 voices, a High quality mode with oversampling, undo and redo, A/B comparison and MIDI learn on every knob.
- **You can see what happens.** The shape of the oscillators, the envelopes, the moving LFOs, an oscilloscope and a spectrum.

## Working the window

The window has four pages, chosen at the top left: **SYNTH** (the sound source), **MOD** (modulation), **ARP** (arpeggiator and gate) and **FX** (effects). The strip at the top has:

- the **preset bar**: arrows to step through presets, the name (click it to open the browser) and **Save**;
- **Undo** and **Redo**;
- the **A** and **B** slots, and **A → B** to copy the current sound to the other slot, so you can compare two variants;
- the **Tempo** (used when there is no host tempo).

At the bottom there is the **mod source strip** and a **keyboard**.

**Knobs:**

- **Drag** a knob up or down to change it, or use the **wheel**.
- Hold <kbd>Shift</kbd> for ten times finer control.
- **Click a knob** (or the value under it) to type an exact value.
- **Double-click** to reset the knob to its default.
- **Right-click** a knob for **MIDI learn**: choose it, then move a knob on your controller. The learned controller number is shown in the label.
- Window size: drag the window corner, from 70 % to 300 %.

Steps and arrow boxes (like *Octave*, *Semi*, *Unison*) change by clicking their left or right half, dragging, or using the wheel. Everything changes smoothly, with no clicks, also under automation.

## Presets

133 factory presets: **Industrial** (23), **Metal** (15), **Metalcore** (15), **Punk** (15), **Lead** (13), **Pad** (12), **Bass** (12), **Keys** (10), **Pluck** (9), **FX** (8) and **Init**.

![The preset browser: search, categories and favourites.](img/synth-browser.png)

Click the preset name to open the **browser**. Type in the search field to find a preset by name or category, mark favourites with the star and show only them with **Favourites**. Click a preset to load it; **Close** returns to the page you were on.

**Save** stores your own preset. Choose a name and a category; it is written to `~/Documents/Redwing/Synth/Presets/<Category>/` and appears in the browser. A preset remembers every knob, the modulation, the arpeggiator and the effects (but not the tempo, MPE or tuning, which belong to the project).

!!! tip "Compare with A/B"
    Make a change you are not sure about, copy the sound with **A → B**, keep tweaking in B, and switch between A and B while a chord is held to hear which one is better.

## The SYNTH page

### Oscillators

There are two oscillators. Each can be a **saw**, **square**, **triangle** or **sine** wave (PolyBLEP, with no aliasing) or a **wavetable**.

| Control | What it does |
|---|---|
| **Octave**, **Semi** | The pitch of the oscillator in octaves and semitones. |
| **Unison** | Up to 7 voices per oscillator, played together and slightly detuned. |
| **Detune** | How far the unison voices are spread apart. |
| **Level** | The level of the oscillator. |
| **Position** | For wavetables: where in the table the oscillator plays. Also works as a plain control for the other shapes. |
| **Table** | Chooses the wavetable (see below). |
| **Free / Sync** (osc 2) | **Sync** hard-syncs oscillator 2 to oscillator 1, with the jump smoothed to reduce aliasing. |
| **FM** (osc 2) | Phase modulation of oscillator 2 by oscillator 1. |

The display next to each oscillator shows its waveform, or the current frame of the wavetable.

### Sub and noise

**Sub** is a sine wave one octave below, and **Noise** is white noise. Both are mixed in with their own level.

### Wavetables

Seven tables are built into the program (Classic, Pulse, Sync, Vocal, Fold, Drawbar, Steps). Twenty-two more are factory tables made from single-cycle waves of the [AKWF](https://github.com/KristofferKarlAxelEkstrand/AKWF-FREE) collection (CC0): Bowed, Choir, FM Spectra, Tonewheel, Tines, Pickup, Low Wire, Chip, Overdrive, Reeds and others.

The **Position** knob moves smoothly through the frames of the table. Each frame is prepared for every octave, so high notes do not alias. The big display shows the frames stacked in depth with the current one highlighted; you can also drag the position with the mouse right on the display.

**Your own tables.** Use WAV files in the Serum / Vital layout (frames of 2048 samples). Put them in `~/Documents/Redwing/Synth/Wavetables/` and they appear in the list, or choose **Load file…** to open any WAV, or simply drag a WAV from your file manager onto the **Table** list. Presets and projects remember the file.

### Filters

**Filter 1** has the types **LP**, **HP**, **BP** (12 dB per octave), **LP24** (a 24 dB ladder), **HP24** and **Notch**, with **Cutoff**, **Resonance**, **Env** (how much the filter envelope opens the cutoff) and **Drive** before the filter. **Filter 2** has the same types plus **Off**, with its own cutoff and resonance, and works **Serial** (after filter 1) or **Parallel** (next to it). The orange ring around the cutoff shows the envelope's amount.

### Envelope

One ADSR section with three tabs: **AMP** (the volume), **FILTER** and **MOD** (a spare envelope for the mod matrix). **Attack**, **Decay**, **Sustain** and **Release** are the usual four; **Curve** bends the segments from straight lines to an exponential shape (a fast attack and a long tail). The display on the right draws the envelope.

### Voice

- **Poly**, **Mono** and **Leg** (legato) play modes; **Glide** slides between notes.
- **Bend Range** sets the pitch bend wheel range, 0–24 semitones.
- **Voices** sets the polyphony, up to 32. A stolen voice does not cut off: it glides to the new note.

### Master

- **Velocity** controls how much the key velocity affects the sound.
- **Width** sets the stereo width, **Volume** the output level.
- **Normal / High** quality: High runs the voices at twice the sample rate, with less aliasing from FM, sync and resonance, for about twice the CPU load.
- **MPE** (lower zone): every note has its own pitch bend (48 semitones), pressure and timbre (CC 74, a source in the matrix).
- **Tuning**: 12-TET or a Scala scale. Put `.scl` files (with a `.kbm` of the same name, if you have one) in `~/Documents/Redwing/Synth/Tunings/`. MPE and tuning belong to the project, not to presets.

## The MOD page

![The MOD page: two LFOs, four macros and the 8-slot matrix.](img/synth-mod.png)

### LFOs

There are two LFOs with the shapes sine, triangle, saw, square and sample-and-hold.

| Control | What it does |
|---|---|
| **Rate** | The speed in hertz, or in note values when synced. |
| **Amount** (LFO 1) | A direct amount to the **Cutoff** or the **Pitch**, chosen with the buttons under the shapes. LFO 2 works through the matrix only. |
| **Phase** | Where in its cycle the LFO starts. |
| **Delay** | The LFO fades in this long after the note starts. |
| **Free / Sync** | Sync follows the host tempo, with note values from 4 bars to 1/32, including dotted and triplets. |
| **Retrig / Free** | **Retrig** restarts the cycle on every note; **Free** runs one cycle for all voices (on the beat when synced). |

### Macros

Four **macro** knobs are sources for the matrix: one knob can move several parameters at once.

### Modulation by dragging

The strip above the keyboard lists the **mod sources**: LFO 1, LFO 2, Filter Env, Amp Env, Velocity, Wheel, Pressure, Key, Random, Macro 1–4, Mod Env and Timbre. **Drag a source with the mouse onto any knob.** A ring in the colour of the source appears around the knob and shows the depth and direction; a small dot next to it lets you drag up or down to change the depth, and a double-click removes the connection.

### The mod matrix

The same connections are listed in the **mod matrix**: eight slots, each with a source, a target and an amount slider from −1 to +1. Sources include aftertouch, the pitch of the note and a random number per note. Targets include pitch, levels, wavetable position, detune, FM, sub, noise, cutoff and resonance of both filters, drive, volume, pan and LFO speed.

!!! note "A fast way to learn"
    Load a preset you like and look at the matrix on this page: it shows exactly how the sound moves.

## The ARP page

![The ARP page: arpeggiator, step grid and the trance gate.](img/synth-arp.png)

### Arpeggiator

Switch the arpeggiator **On** and hold a chord. The direction can be **Up**, **Down**, **U/D** (up and down) or **Rnd**; **Octaves** extends the pattern over 1 to 3 octaves; **Rate** sets the note value, locked to the host tempo; **Length** sets how long each note sounds. **Latch** keeps playing after you let go of the keys, and a new chord replaces the old one.

### Step grid

The 16 **steps** are the pattern. Click a step to cycle it through **rest**, **note**, **accent** and **tie** (a tie joins it to the previous step). The number below each step is its **transposition** in semitones, from −12 to +12. **Steps** sets the pattern length, from 1 to 16, so odd meters like 7/8 or 13/16 are easy to program.

### Trance gate

The **gate** chops the sound rhythmically. Choose a **Pattern** (**Straight**, **Gallop**, **Offbeat**, **3-3-2**, **Stutter**) and a **Rate**; **Depth** sets how deeply the gate closes (0 is off).

The **output level** graph below shows the last three seconds of the output, so you can see how the arpeggiator, gate and envelopes shape the sound.

## The FX page

![The FX page: the effects chain, an oscilloscope and a spectrum.](img/synth-fx.png)

The effects run in this order: **DIST → GATE → MOD FX → DELAY → REVERB → EQ → COMP → LIMITER**.

| Effect | What it does |
|---|---|
| **DIST** | **Off**, **Drive**, **Clip** (with 4× oversampling) or **Crush**. **Amount** and **Tone**. |
| **MOD FX** | **Chorus**, **Flanger** or **Phaser** with **Rate**, **Depth** and **Mix**. |
| **LIMITER** | A safety limiter on the output, **On** by default. |
| **DELAY** | **Sync** (note values from the host tempo) or **Time** (milliseconds). **Feedback**, **Tone** (darkens the repeats), the amount (**Delay**), and **Stereo** or **Ping-Pong**. Changing the time slides, like a tape delay. |
| **REVERB** | A reverb on a feedback delay network: **Pre-Delay**, **Size**, **Decay**, **Damping**, **Width** and the amount (**Reverb**). |
| **EQ** | Three bands: **Low**, a **Mid** band with its **Mid Freq**, and **High**. |
| **COMPRESSOR** | **Off/On**, **Threshold**, **Ratio**, **Attack**, **Release** and **Gain**. |

The **oscilloscope** and **spectrum** at the bottom show the output as you play.

## Sound tips

- **Fat leads.** Use unison 7 on oscillator 1 with a moderate detune, a second oscillator one octave down, and a little **Sub**.
- **Movement on a pad.** Drag LFO 2 (slow) onto the wavetable **Position** and the **Cutoff**, and keep its **Delay** long so the movement arrives after the chord starts.
- **Expression.** Drag **Wheel** or **Pressure** onto the cutoff for performance control; **Velocity** onto the volume for dynamics.
- **Rhythm.** Turn the arpeggiator on, set **Latch**, and change **Steps** to 7 or 13 for an odd meter.
- **Save CPU.** Lower **Voices**, keep **Quality** on Normal, and use fewer unison voices.

# Drums

Drums is a multi-mic drum sampler. It is made for what a guitarist needs at home: a believable kit, a groove that already sounds like a band, and a mixer you do not have to leave the plugin to use. Load a kit, drag a groove onto a track, record your guitar over it.

![The KIT page. Click any drum to play it.](img/drums-kit.png)

### What makes it sound real

- **A kit being played, not samples being triggered.** Every hit was recorded on all the microphones at once. Drums picks the hit by velocity with a little randomness and never plays the same one twice in a row, and the hi-hat chokes itself.
- **150 grooves in 9 styles**, with tom fills every 4 or 8 bars. Drag one onto a track as MIDI and write your riff around it.
- **A full mixer inside**: EQ, compressor, pan, mute, solo and polarity for every mic, a separate output for each, and a Glue bus compressor.
- **Build your own kit.** Replace any drum with one from another installed kit; the mixer and routing stay as they were.
- **Plays the MIDI you already have**, with drum maps for Superior Drummer 3, Steven Slate Drums 5 and MT Power Drum Kit 2.

The kits are large: the main one, CrocellKit, uses several gigabytes of memory (less at 16 bits, see *Settings*). A computer with 16 GB of memory is recommended.

## Getting kits

Kits are not part of Redwing because they are gigabytes in size. **MENU → Download kits…** fetches these free DrumGizmo kits into your kits folder; a stopped download goes on next time.

| Kit | Size | Notes |
|---|---|---|
| **CrocellKit** | 5.6 GB | A full, versatile rock kit with 27 instruments. |
| **DRSKit** | 2.8 GB | |
| **MuldjordKit** | 2.5 GB | |
| **The Aasimonster** | 2.4 GB | |

You can also unpack a kit there by hand: each kit goes in its own folder with its drumkit XML file, or its SFZ files. Drums reads the DrumGizmo kit format and SFZ kits (velocity layers, round robin, velocity gain). Some kits have "trigger" channels; they start muted.

## The Drums window

Drums has four pages, chosen with the buttons at the top: **KIT**, **MIXER**, **GROOVES** and **MAP**. The header also holds:

- **MENU**: *Settings…*, *Download kits…*, *Export .drumpack pack…*, *Open kits folder…* and *Window size…*.
- The **kit list**: every kit found in your kits folder. The line next to it shows what is loaded (for example "CrocellKit, 27 instruments, 6.18 GB").
- **SAVE**: saves what is playing as a kit of its own, with its swapped drums, mixer and feel. It then appears in the kit list under *My Kits*.

The window can be scaled from 60 % to 300 %: drag its corner, or use **MENU → Window size…**. Knobs behave the same everywhere: **drag** up or down, hold <kbd>Shift</kbd> for ten times finer control, use the **wheel**, **double-click** to reset, and click a knob to type its value.

## The KIT page

The KIT page shows the kit drawn as a real drum set. **Click a drum or cymbal to play it** (hold <kbd>Shift</kbd> to play it softly). Hits that arrive by MIDI light up the pieces, so you can see what is being played.

### The PIECE panel

Click a piece and the **PIECE** panel on the right shows its name and its articulations: for the snare they are *Hit*, *Rest*, *Rim* and *Rim Shot*, each with its MIDI note (38 D1, 39 D#1, 37 C#1, 40 E1). Click one to hear it.

The list at the top of the panel lets you **swap the drum**: choose another snare, tom, kick or cymbal from the same kit or from any other installed kit. Drums keeps the old drum's notes, microphones and peak level, so your mixer and your DAW routing do not change. The choice is saved with the session. A drum brought in from another kit brings only its close sound. Choose *As in the kit* to put the original back.

!!! tip "Build a kit from the best parts"
    Take the snare from one kit, the cymbals from another and keep the room sound of the first. When you like it, press **SAVE** to keep it as one of your own kits.

### The FEEL panel

| Knob | What it does |
|---|---|
| **VEL CURVE** | How hard playing translates into loudness (default 0.60). Lower values make soft notes louder. |
| **HUMAN VEL** | Random variation of the velocity, to avoid a mechanical feel. |
| **HUMAN TIME** | Random variation of the timing, in milliseconds. |
| **BLEED** | How loudly the microphones that are not aimed at the drum pick it up. 1.00 is the natural amount; 0 gives dry, isolated close mics. |
| **MASTER** | The output level (default −6 dB). |

## The MIXER page

![The MIXER page: a strip for every microphone and the output section at the right.](img/drums-mixer.png)

Every microphone of the kit has a channel strip, from the left: ambient and overhead mics, hi-hat, ride, snare top and bottom, toms, floors and the kick mics.

| Control | What it does |
|---|---|
| **LOW** | Low shelf at 100 Hz, ±12 dB. |
| **MID** | Bell at 800 Hz, ±12 dB. |
| **HIGH** | High shelf at 6 kHz, ±12 dB. |
| **COMP** | A one-knob compressor: it sets threshold and ratio together and adds makeup gain. |
| **PAN** | Position of the microphone in the stereo image. The defaults follow the drummer's point of view. |
| **Fader** | The level of the microphone, in dB. |
| **M / S / Ø** | Mute, solo and polarity (phase) invert. |
| **Output** | Where the channel goes: **Main**, or **Out 2** to **Out 9** for mixing in your project. |

On the right, the **OUT** section has the **MASTER** fader, **BLEED** and **GLUE**, a bus compressor that holds the whole kit together.

A new kit resets the mixer to its defaults. A saved session restores its mixer exactly.

### Using separate outputs

In Redwing, set the output of a mic channel to *Out 2* (or higher) and give the output its own track in Redwing (right-click the Drums track → **New track for an instrument output**). The channel then arrives on that track, ready for your own EQ, compression and effects. If an output is not enabled in the host, its channel plays on **Main** instead, so nothing goes silent. To use a track you already have, right-click it → **Play an instrument output on this track**.

## The GROOVES page

![The GROOVES page: styles and patterns on the left, the pattern grid on the right.](img/drums-grooves.png)

Drums has 150 built-in grooves in nine styles: **Rock**, **Metal**, **Metalcore**, **Punk**, **Industrial**, **Shuffle**, **Funk**, **Odd** (odd meters) and **Ballad**. Pick a style at the top left, then a groove from the list below it. The grid shows the pattern, one row per drum and one column per step. The light blue part is the **fill bar**, a tom run that replaces the last bar of a cycle, followed by a crash. Odd meters show their own bar length (for example 7/8).

### Playing a groove

- Press **PLAY** and the groove plays at the project tempo. While the transport runs it stays in sync with the bars; while it is stopped the groove keeps playing on its own, until you press **STOP** in Drums.
- The list next to PLAY chooses how often a fill is played (for example *Fill every 4 bars*).
- **HUMAN VEL** and **HUMAN TIME** work here too.

### Getting a groove onto a track

The area marked **DRAG MIDI TO DAW** holds one cycle of the groove as MIDI in the current drum map. Drag it onto a track, and the drums are now an ordinary MIDI clip that you can edit, copy and arrange. **SAVE MIDI…** writes the same cycle to a standard MIDI file instead.

## The MAP page

![The MAP page: every incoming note and the drum it plays.](img/drums-map.png)

A drum map tells Drums which incoming MIDI note plays which drum. This is how you play MIDI that was written for another drum plugin.

- The **Drum map** list at the top right chooses a ready-made map: **Drums / General MIDI** (the default), and maps that follow the published note maps of **MT Power Drum Kit 2**, **Steven Slate Drums 5** and **Superior Drummer 3**.
- Each row shows an incoming note on the left and the Drums drum it plays on the right. Change a row with its list, or press **X** to make the note silent.
- **Last note in** shows the last note Drums received. Play your controller or a track with MIDI, then press **+ ADD LAST NOTE** to make a row for it.
- Editing any row turns the map into **Custom**. It is saved with the session.

MIDI dragged out of the GROOVES page is written in the current map, so it also drives other plugins that use the same map.

## Settings and packs

Open **MENU → Settings…**:

- **Language**: English, Russian or Romanian.
- **Kits folder**: where Drums looks for kits (default `~/Documents/Redwing/DrumKits`).
- **Samples in memory**: 16 or 24 bits. 16 bits needs less memory; 24 bits keeps every detail of the recordings.

When you use several Drums plugins in one project, they share one copy of the kit in memory.

**Packs.**

**MENU → Export .drumpack pack…** writes the current kit, with its samples at 24 bits, its mics, swaps and mixer, into a single `.drumpack` file. It is one encrypted file, which is convenient to copy to another computer.

## Drum tips

- **Mixing in the plugin.** Start with the kit's own balance. Raise the overheads and ambient mics for space, the close mics for punch. Lower **BLEED** for a tighter, drier kit.
- **A tighter kick.** Mute the outside kick mic or lower its fader, and add a little **COMP** to the inside mic.
- **Louder or softer feel.** Use **VEL CURVE**: lowering it lifts the quiet hits, raising it makes the playing more dynamic.
- **Programming by hand.** Click the drums on the KIT page while your project records, or play a MIDI keyboard or pads.
- **Your own MIDI from other plugins.** Pick the right drum map first. If a drum plays the wrong piece, change that row.
- **Several outputs.** Send the kick and snare to their own outputs for parallel compression in your project.

# Bass, Guitar and Piano

**Bass**, **Guitar** and **Piano** are sample players. Their samples are free (CC0 and similar) and are not part of Redwing: add the plugin to a MIDI track and press **GET SAMPLES**, choose a library and wait for the download. **FOLDER** points the plugin at samples you already have. On Linux the download needs `curl`, and the piano libraries packed as 7z need `7zip`; both are Ubuntu packages.

![Guitar with a sample library loaded.](img/guitar.png)

## Bass

Electric and double basses by Karoryfer Lecolds and D. Smolken: Growlybass, Fashionbass, Pastabass, Swagbass, Black And Blue Basses, Big Little Bass, Sneakybass, Meatbass and the D. Smolken double bass (137 to 961 MB each). The first list picks the library, the second its preset. **DRIVE**, **TONE** and **LEVEL** shape the sound. Libraries live in `~/Documents/Redwing/Bass/Libraries`.

## Guitar

Two electric guitars by Karoryfer, a Gretsch (green) and a Hofner (black), with **Sustain**, **Staccato** and **Hammer-on** articulations.

| Control | What it does |
|---|---|
| **Legato hammer-on** | Notes played legato are hammered on. |
| **String noise** | How loud the noises of the strings are. |
| **Cabinet** | A speaker cabinet after the amp. |
| **Crunch** | Amp drive. |
| **Tone** | Darker or brighter. |
| **Level** | The output level (−24 to +6 dB). |

Samples live in `~/Documents/Redwing/Guitar/Library`.

## Piano

Upright Piano KW (full and small), Old Piano FB (honky-tonk), two FM electric pianos and Scarypiano. The window works like Bass: library, preset, **DRIVE**, **TONE**, **LEVEL**. Libraries live in `~/Documents/Redwing/Piano/Libraries`.

# Lo-Fi and Transient Shaper

## Lo-Fi

A worn record and a broken tape.

![Lo-Fi.](img/lo-fi.png)

| Control | What it does |
|---|---|
| **Vinyl**, **Crackle** | Record noise and clicks. |
| **Wow**, **Warp** | Unsteady pitch. |
| **Tone** | Darker or brighter. |
| **Glitch** | How often something breaks. |
| **Chaos** | How wild the glitches are. |
| **Mix**, **Level** | Dry/wet balance and output level. |

The buttons **Stutter**, **Reverse**, **Bit crush**, **Tape stop** and **Gate** choose which glitches may happen. Glitches are decided once per beat from the **seed**, so the same seed gives the same glitches at the same places of the song; **Reroll** picks another seed. **Sync** follows the project tempo.

## Transient Shaper

Makes hits sharper or softer and tails longer or shorter, with no threshold to set: the level of the signal does not matter.

![Transient Shaper.](img/transient-shaper.png)

| Control | What it does |
|---|---|
| **Attack** | Raises or lowers the start of each hit. |
| **Sustain** | Raises or lowers what follows it. |
| **Fast**, **Normal**, **Slow** | How quickly it reacts. |
| **Soft clip** | Rounds off the peaks at the output. |
| **Output**, **Mix** | Output level and dry/wet balance. |

It adds no delay.

# Keyboard shortcuts

These are the defaults. Every one can be changed in **File → Options → Shortcuts**.

### Transport

| Action | Key |
|---|---|
| Play / stop | <kbd>Enter</kbd> |
| Play / pause | <kbd>Space</kbd> |
| Record | <kbd>Ctrl</kbd>+<kbd>R</kbd> |
| Repeat (loop) | <kbd>R</kbd> |
| Punch in/out | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>R</kbd> |
| Metronome | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>M</kbd> |
| Insert a marker | <kbd>M</kbd> |
| Insert a region from the time selection | <kbd>Shift</kbd>+<kbd>R</kbd> |
| Next / previous marker | <kbd>Ctrl</kbd>+<kbd>→</kbd> / <kbd>Ctrl</kbd>+<kbd>←</kbd> |
| Go to start / end | <kbd>Home</kbd> / <kbd>End</kbd> |

### Edit

| Action | Key |
|---|---|
| Undo / redo | <kbd>Ctrl</kbd>+<kbd>Z</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> or <kbd>Ctrl</kbd>+<kbd>Y</kbd> |
| Cut / copy / paste | <kbd>Ctrl</kbd>+<kbd>X</kbd> / <kbd>C</kbd> / <kbd>V</kbd> |
| Duplicate | <kbd>Ctrl</kbd>+<kbd>D</kbd> |
| Delete | <kbd>Delete</kbd> or <kbd>Backspace</kbd> |
| Split at the cursor | <kbd>S</kbd> |
| Glue / heal splits | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>G</kbd> / <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd> |
| Select all | <kbd>Ctrl</kbd>+<kbd>A</kbd> |
| Item properties (rate, pitch) | <kbd>F2</kbd> |
| Cycle ripple editing | <kbd>Alt</kbd>+<kbd>P</kbd> |
| Add a stretch marker | <kbd>W</kbd> |
| Next / previous take | <kbd>T</kbd> / <kbd>Shift</kbd>+<kbd>T</kbd> |
| Normalize | <kbd>Shift</kbd>+<kbd>N</kbd> |
| Tempo / time signature change | <kbd>Shift</kbd>+<kbd>C</kbd> |

### Track, file and view

| Action | Key |
|---|---|
| New track | <kbd>Ctrl</kbd>+<kbd>T</kbd> |
| Remove the selected track | <kbd>Ctrl</kbd>+<kbd>Delete</kbd> |
| Duplicate the selected tracks | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd> |
| New / open / save session | <kbd>Ctrl</kbd>+<kbd>N</kbd> / <kbd>O</kbd> / <kbd>S</kbd> |
| Render the mix | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd> |
| Options | <kbd>Ctrl</kbd>+<kbd>P</kbd> or <kbd>Ctrl</kbd>+<kbd>,</kbd> |
| Show / hide the mixer | <kbd>Alt</kbd>+<kbd>M</kbd> |
| Zoom in / out | <kbd>+</kbd> / <kbd>-</kbd> |
| Zoom to fit | <kbd>F</kbd> or <kbd>Ctrl</kbd>+<kbd>0</kbd> |

Commands without a default key (Smart Tempo, Auto stretch markers, Reverse as a new take, the markers list and others) can be given one in the Shortcuts page.

## MIDI controllers

A MIDI controller (knobs, faders, pads, a foot pedal) can drive Redwing. Enable the device on **File → Options → Audio and MIDI** first.

- **Any action.** Open **Options → Shortcuts**, select the action, press **MIDI learn** and move a knob or press a key or pad. The action now shows a second cap, for example *CC 64* or *Note 36*. A key or pad runs it when pressed; a knob or pedal runs it once each time it crosses the middle. **Remove MIDI** takes the binding away.
- **Faders, pan, mute and solo.** Right-click a mixer strip (its name or the empty space) and choose **MIDI learn: volume**, **pan**, **mute** or **solo**, then move the control. A knob sets the value (the fader runs from −∞ to +12 dB, pan from left to right); a key or pad toggles mute and solo. The master strip has volume.
- **Any parameter of any plugin.** Move the control in the plugin's window, then right-click the plugin in the mixer strip or in the plugin list: the parameter you moved last is at the top as **MIDI learn: …**. The **MIDI learn** submenu has all the parameters, also of plugins that do not report their moves. Then move the knob. A knob covers the whole range of the parameter; a key or pad toggles it between the ends. In Touch, Latch and Write the moves are written to the envelope. **Remove the MIDI controls of this plugin** takes the bindings away.
- A control is tied to one thing: binding it again moves it. A binding made on one MIDI channel hears only that channel; learning from the controller ties it to the channel it sent on.
- The bindings are saved with the program settings, not with the session. The remote control has `midi.control.*` methods for them.

# Folders and files

| Location | What is in it |
|---|---|
| `~/Music/Redwing` | Sessions and track templates. |
| `~/Redwing` | Redwing's settings and `api.json`. |
| `~/.vst3/Redwing` | Redwing's plugins. |
| `~/Documents/Redwing/AmpSim`, `CabSim` | Your amp models and cabinet impulses. |
| `~/Documents/Redwing/Synth` | Synth presets, wavetables and tunings. |
| `~/Documents/Redwing/DrumKits`, `DrumMidi` | Drums kits and saved MIDI (the kits folder can be changed in Settings). |
| `~/.config/Redwing/Drums` | Drums settings. |
| `~/Documents/Redwing/Bass`, `Guitar`, `Piano` | Sample libraries. |

# Troubleshooting

| Problem | What to try |
|---|---|
| No sound | Check the device in **Options → Audio and MIDI**; check mute, solo and the plugins' POWER switches. |
| Clicks or crackles | Raise the buffer size. |
| Redwing's plugins are not in the list | Scan in **Options → Plugins**; they are in `~/.vst3/Redwing`. |
| No kits in Drums | Use **MENU → Download kits…**, or check the kits folder in **MENU → Settings…**. |
| A kit takes long to load or memory runs out | Choose 16 bit samples, or a smaller kit such as MuldjordKit. |
| MIDI plays the wrong drums | Choose the matching drum map on the **MAP** page. |
| The voice sounds thin or watery | Lower **Amount** in the Denoiser, or try **Classic** mode. |
| No Synth, Bass, Guitar or Piano sound | The track must be armed or hold a MIDI clip; Bass, Guitar and Piano also need their samples. |

# Mastering

Mastering is the last plugin on the master: it shapes the tone, the dynamics and the width of the finished mix, and brings it to the loudness you want without going over the ceiling. Put it at the end of the master's plugin chain, after everything else.

The signal flows through the stages in this order: **Input trim → EQ → Multiband compressor → Imager → Limiter gain → Saturator → True-peak limiter → Dither**. Every stage has its own switch. The plugin is stereo in, stereo out.

## The Mastering window

The tabs along the top open one stage each:

- **EQ**: six bands. Band 1 is a low shelf and band 6 a high shelf; each can be turned into a cut (12 or 24 dB per octave). Bands 2 to 5 are bells. Each band has **Frequency**, **Gain** (−12 to +12 dB), **Q** and a **Placement**: the whole stereo signal, only the **Mid** or only the **Side**. Drag the dots on the spectrum; the wheel over a dot changes its **Q**.
- **MULTIBAND**: four bands with three crossovers. Each band has **Threshold**, **Ratio**, **Attack**, **Release** and **Gain**, with **Solo** and **Bypass** to listen to one band.
- **IMAGER**: the stereo width of three bands (low, mid, high), 0 to 200 %. 100 % leaves the width as it is; 0 % makes that band mono.
- **SATURATOR**: warm saturation with **Drive** (0 to 18 dB) and **Mix**, run at four times oversampling.
- **ASSISTANT**: see below.

The **limiter** section: **Gain** (0 to 24 dB) pushes the level into the limiter, **Ceiling** (−6 to 0 dBTP, default −1) is the true-peak level the sound never goes over, **Release** sets how fast it lets go, and **Dither** (off, 16 or 24 bit) is added last. **TRIM** sets the input level.

The meters show the loudness as in EBU R128 and ITU BS.1770: momentary, short-term and integrated LUFS, and the true peak. The spectrum behind the EQ shows the input.

## Listening and comparing

- **A** and **B** are two sets of settings; **A > B** copies one to the other. **UNDO** and **REDO** step through your changes.
- **BYPASS** plays the sound without the processing. **MATCH** lowers the processed sound to the loudness of the original, so a louder version does not fool you. **DELTA** plays only what the plugin changes (without the limiter's **Gain**).
- **LOAD...** and **REF**: load a finished song, then switch between it and your mix at the same loudness. A slider moves through the song.

These switches only change what you hear. They are skipped when Redwing renders a file.

## The assistant

**ASSISTANT** listens to a part of your mix (up to 20 seconds, as it plays) and sets the whole chain for you: the EQ against a target curve, the compression of each band, the width (a mono bass, wider highs), a mild saturation if it eases the limiter, and the limiter gain that reaches the loudness you picked. Choose a **Style** (**Balanced**, **Warm** or **Bright**) and a loudness target (**Streaming** −14 LUFS, **Loud** −11 LUFS or **Club** −8 LUFS), start it, then press play. **SOUND LIKE A TRACK...** does the same with a reference song: it matches that song's tone, dynamics, width and loudness instead. **REVERT** takes the result back.

Mastering adds a delay of a few milliseconds (the limiter's lookahead and the saturator), which it reports to Redwing, so the tracks stay lined up.

# Licences

- **JUCE 8** (AGPLv3 or a commercial licence), which includes the **VST3 SDK** (MIT).
- **ONNX Runtime** (MIT), with the **Basic Pitch** (Apache 2.0) and **Demucs** (MIT) models.
- **NeuralAmpModelerCore** (MIT), Eigen (MPL2), nlohmann/json (MIT).
- **RNNoise** (BSD 3-clause), by the Xiph.Org Foundation and contributors.
- **pugixml** (MIT), **dr_flac** (public domain / MIT-0).
- Synth's factory wavetables are made from the **AKWF** single-cycle waves (CC0).
- Drum kits by the **DrumGizmo** team (Creative Commons Attribution 4.0); MuldjordKit asks for "Drum samples provided by DrumGizmo.org" in album credits. CrocellKit: kit setup by Andreas (Crocell), mic setup by Jacob Olsen of JBOSound, prepared by Lars Muldjord.
