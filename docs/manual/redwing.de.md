---
title: Redwing
subtitle: Ein Mehrspur-Aufnahmestudio mit eigenen Effekten und Instrumenten: Audio, MIDI und VST3-Plugins in einem ruhigen, aufgeräumten Fenster.
version: 0.17.0-rc
accent: #9a1713
cover: img/main.png
kind: Benutzerhandbuch
contents: Inhalt
manual: Handbuch
version_label: Version
---

# Willkommen bei Redwing

Redwing ist ein Mehrspur-Aufnahmestudio. Sie nehmen Audio auf oder importieren es, spielen MIDI, mischen alles im Mixer und nutzen jedes VST3-Plugin als Effekt oder als Instrument. Die Oberfläche ist flach und dicht, im Geist von Reaper, und die Standardtasten folgen ebenfalls Reaper, sodass sie leicht zu lernen sind; alle lassen sich ändern.

![Das Hauptfenster: oben die Spurliste und die Zeitleiste, unten der Mixer.](img/main.png)

### Was Sie brauchen

- Ein 64-Bit-Linux (gebaut und getestet unter Ubuntu).
- Ein Audio-Interface (oder die eingebaute Soundkarte) zum Aufnehmen und Abspielen.
- Optional: ein MIDI-Keyboard und weitere VST3-Plugins. Redwing bringt eigene Instrumente und Effekte mit.

### Wie dieses Handbuch aufgebaut ist

Die ersten Kapitel führen von einem leeren Projekt bis zum fertigen Mix. Spätere Kapitel behandeln Schnitt, Takes, Tempo, Automation und die Einzelheiten jedes Fensters. Danach kommen die eigenen Plugins von Redwing: die Effekte, Synth, Drums, Mastering und die kleineren. Die letzten Kapitel listen alle Tastenkürzel, die Ordner und die Lizenzen auf.

In diesem Handbuch stehen die Namen von Schaltflächen, Menüs und Reglern so, wie sie im Programm geschrieben sind (auf Englisch); die Erklärungen sind auf Deutsch.

!!! tip "Lernen Sie per Rechtsklick"
    Fast alles in Redwing hat ein Kontextmenü auf der rechten Maustaste: Spuren, Clips, Takes, das Lineal, Marker, Fades, Plugin-Slots und Automationsspuren. Wenn Sie nicht wissen, was Sie mit etwas tun können, klicken Sie es mit der rechten Maustaste an.

## Installation

Redwing wird aus dem Quellcode gebaut und in Ihren Home-Ordner installiert:

```
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
cmake --install build-ninja --prefix ~/.local
```

Das installiert das Programm, seinen Menüeintrag und seine Plugins (nach `~/.vst3/Redwing`, wo auch andere VST3-Hosts sie finden). Starten Sie es über das Menü oder mit `redwing`. Sessions liegen in `~/Music/Redwing`, die Einstellungen in `~/Redwing`. Der MP3-Export braucht das Paket `ffmpeg`.

# Erste Schritte

## Eine Session starten

Ein Projekt in Redwing heißt **Session**. Das ist ein Ordner mit `session.redwing` und einem Ordner `Media` mit jeder Aufnahme und jeder importierten Datei. Sessions liegen in `~/Music/Redwing`, wenn Sie sie nicht woanders speichern; einmal gespeichert, wird eine Session während der Arbeit automatisch gesichert.

- **File → New session** (<kbd>Ctrl</kbd>+<kbd>N</kbd>) startet eine leere.
- **File → Open session** (<kbd>Ctrl</kbd>+<kbd>O</kbd>) öffnet eine Session oder ein Ein-Datei-Paket.
- **File → Open recent** listet die letzten zehn gespeicherten Sessions auf; ein Klick öffnet eine.
- Eine neue Session ist noch nicht gespeichert: Sie liegt in einem temporären Ordner. **File → Save** (<kbd>Ctrl</kbd>+<kbd>S</kbd>) fragt beim ersten Mal nach einem Namen; beim Schließen ohne Speichern wird gefragt, ob sie behalten werden soll.
- **File → Save as…** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>) speichert eine Kopie unter einem anderen Namen und Sie arbeiten in der Kopie weiter.
- **File → Save as one file (.redwingz)** packt die Session samt aller Medien in eine einzige Datei, die Sie kopieren oder verschicken können. Beim Öffnen einer `.redwingz` wird sie in einen neuen Session-Ordner entpackt.
- **File → Rename session…** gibt der Session einen neuen Namen und verschiebt ihren Ordner.
- **File → Restore from a backup** holt einen früheren gespeicherten Stand zurück; Redwing legt beim Speichern Backups der Session an.

## Das Audiogerät einrichten

Öffnen Sie **File → Options** (<kbd>Ctrl</kbd>+<kbd>P</kbd>) und wählen Sie die Seite **Audio and MIDI**. Wählen Sie das Audiogerät, die Abtastrate und die Puffergröße und aktivieren Sie Ihre MIDI-Eingänge. Ein kleinerer Puffer bedeutet weniger Verzögerung, wenn Sie über Effekte spielen, und mehr Last für den Rechner. Unter Windows bietet die Liste der Gerätetypen auch ASIO®-Treiber an, die beste Wahl für geringe Verzögerung (ASIO ist eine eingetragene Marke der Steinberg Media Technologies GmbH). Oben rechts im Hauptfenster stehen die Abtastrate, die Puffergröße, die CPU-Last, die Ein- und Ausgabeverzögerung und XRUN: die Anzahl der Aussetzer seit dem Öffnen des Geräts. Wenn sie beim Spielen wächst, erhöhen Sie die Puffergröße. Spuren, die sich nicht gegenseitig speisen, werden auf verschiedenen Prozessorkernen berechnet.

Die **Safety fuse** (Sicherung, auf derselben Seite, standardmäßig bei +6 dB eingeschaltet) schützt Ihre Ohren. Eine Spur, die lauter wird als der gewählte Pegel, wird sofort stummgeschaltet, noch bevor der laute Ton herauskommt; senken Sie sie und drücken Sie noch einmal **M**. Wenn der Ausgang insgesamt über diesen Pegel kommt, wird alles still, bis Sie **Turn sound on** drücken. Das Rendern in eine Datei bleibt davon unberührt. Der Pegel ist digital (dBFS): Wie laut es im Raum ist, hängt weiterhin von Ihrem Lautstärkeregler ab.

Das Fenster Options hat vier Seiten:

| Seite | Was sie enthält |
|---|---|
| **Audio and MIDI** | Gerät, Abtastrate, Puffergröße, MIDI-Eingänge. |
| **Plugins** | Plugin-Ordner, Suche nach VST3-Plugins. |
| **Shortcuts** | Jedes Tastenkürzel, frei belegbar. |
| **General** | Der Ordner für neue Sessions, der Zustand des MP3-Exports, **Remote control (API)**, die Sprache und das Farbschema sowie **Sessions**: wie oft ein Backup der Session angelegt wird und wie viele behalten werden, wie bald nach einer Änderung gespeichert wird, wie viele Undo-Schritte aufbewahrt werden (mehr Schritte brauchen mehr Speicher) und ob beim Start die letzte Session geöffnet wird. |

## Ihre erste Aufnahme

1. Fügen Sie mit der Schaltfläche **+**, <kbd>Ctrl</kbd>+<kbd>T</kbd> oder **Edit → New track** eine Spur hinzu.
2. Drücken Sie die runde Schaltfläche **R** auf der Spur, um sie scharfzuschalten. Mit Rechtsklick wählen Sie den Eingangskanal (oder ein Stereopaar von Eingängen oder MIDI in).
3. Drücken Sie die rote Schaltfläche **Record** (<kbd>Ctrl</kbd>+<kbd>R</kbd>). Spielen oder singen Sie.
4. Drücken Sie <kbd>Space</kbd> zum Anhalten (der Cursor bleibt, wo Sie angehalten haben) oder <kbd>Enter</kbd>, um anzuhalten und den Cursor an den Anfang der Aufnahme zurückzusetzen. Die Aufnahme landet als Clip auf der Spur. Redwing verschiebt sie um die Eingangsverzögerung Ihres Geräts nach vorn, damit sie zu dem passt, was Sie gehört haben.

Schalten Sie das **Metronome** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>M</kbd>) für einen Klick ein. Mit Rechtsklick auf die Metronom-Schaltfläche stellen Sie einen Vorzähler von einigen Takten vor Aufnahmebeginn, den Klangcharakter des Klicks, seine Lautstärke und die Betonung der ersten Zählzeit ein.

## Spurvorlagen

**Edit → New track from a template** fügt die Spur (oder Spuren) hinzu, die Sie zuvor mit **Save as a track template…** im Menü eines Spurkopfs gespeichert haben. Eine Vorlage behält die Plugins mit ihren Einstellungen, Lautstärke, Panorama, Farbe und das Routing zwischen den gespeicherten Spuren: Ausgänge zu einer anderen Spur, Sends, Instrumentenausgänge und Ordner. Was auf eine nicht gespeicherte Spur zeigte, und Geräteausgänge gehen zurück zum Master. Dieselbe Liste steht im Menü der Schaltfläche **+** und im Rechtsklickmenü unter der letzten Spur.

Drei Stimmketten werden mit Redwing ausgeliefert, ganz oben im selben Menü: **Voiceover**, **Podcast** und **Vocal**. Jede fügt eine Spur mit unseren bereits eingestellten Plugins hinzu (High Pass, Denoiser, De-Esser, EQ, Kompressor, Limiter und mehr); verstehen Sie die Einstellungen als Ausgangspunkt und stellen Sie Gate und Kompressor nach Gehör ein.

## FX-Ketten

Eine Vorlage erzeugt immer eine neue Spur. Um einen Satz Plugins auf eine vorhandene Spur oder auf den Master zu legen, speichern Sie ihn als Kette: Öffnen Sie das Menü **+ plugin** und wählen Sie **Save chain as...**. Eine Kette behält nur die Plugins, ihre Reihenfolge, Einstellungen und das Bypass. **Load chain** im selben Menü fügt sie hinter den bereits vorhandenen Plugins ein; Undo nimmt sie wieder weg.

## Projektzweige

Ein Zweig (Branch) ist eine andere Version des Arrangements innerhalb derselben Session: die Spuren mit ihren Clips, MIDI, Automation, Plugins und Fader-Einstellungen, die Marker und das Tempo. Die Audiodateien werden gemeinsam genutzt, ein Zweig kostet also fast keinen Speicherplatz. Der Master-Kanal und das Routing des Masters bleiben, wie sie sind.

![Die Schaltfläche hinter der Taktart zeigt den Zweig, in dem Sie sich befinden.](img/transport.png)

Klicken Sie in der Transportleiste auf die Schaltfläche hinter der Taktart. Das erste **New branch from here...** macht aus dem, was Sie haben, **Main** und erstellt eine Kopie, in der Sie ausprobieren können. Wenn Sie in der Liste einen anderen Zweig wählen, wechseln Sie dorthin, auch während die Musik spielt: Der Master wird einen Moment lang still und kommt zurück, es gibt also kein Knacken. Plugins, die sich zwei Zweige teilen, bleiben geladen, das macht den Wechsel schnell.

**Take a track from...** kopiert eine Spur aus einem anderen Zweig in diesen: alles, oder nur ihre Clips und Automation, ihre Plugin-Kette oder ihren Fader, Pan, EQ, Mute und Solo. Eine Spur, die Sie hier gelöscht haben, kommt vollständig zurück. Eine Spur zu übernehmen ist ein Undo-Schritt. Beim Wechsel des Zweigs wird die Undo-Historie gelöscht, wie beim Öffnen einer anderen Session; beenden Sie also zuerst, was Sie gerade tun. **Rename this branch...** und **Delete a branch** sind im selben Menü; den Zweig, in dem Sie sich befinden, können Sie nicht löschen. Die Fernsteuerung hat `branch.*`-Methoden.

## Audio und MIDI importieren

Ziehen Sie Audiodateien (wav, flac, mp3, ogg, aiff) oder MIDI-Dateien auf die Zeitleiste, oder nutzen Sie **File → Import audio or MIDI files**. Eine MIDI-Datei erzeugt eine MIDI-Spur mit ihren Noten.

# Das Hauptfenster

Von oben nach unten hat das Fenster das Menü, die **Transportleiste**, die **Zeitleiste** mit den Spurköpfen und ein **unteres Panel**, das den Mixer, die Piano Roll oder den Routing-Graphen zeigt.

## Transportleiste

Von links nach rechts: **New track**, Sprung zum Anfang, Stopp, Wiedergabe, Aufnahme, die Positionsanzeige (Takte und Zählzeiten sowie Minuten und Sekunden), das **Tempo** und die **Taktart** sowie Schalter für **Loop**, **Metronome**, **Snap to grid** (mit der Liste **grid** daneben) und **Input monitoring**. Rechts stehen die Abtastrate, die Puffergröße, die CPU-Auslastung und die Geräteverzögerung.

![Die Transportleiste: Wiedergabesteuerung, die Uhr, Tempo, Taktart, die Zweig-Schaltfläche und das Raster.](img/transport.png)

**Wiedergabe, Pause und Stopp.** Die Schaltfläche **Play** startet die Wiedergabe ab dem Cursor und tut sonst nichts. <kbd>Space</kbd> ist Pause: Sie hält dort an, wo Sie gedrückt haben, und ein erneuter Druck setzt von dort fort. <kbd>Enter</kbd> ist Stopp: Es hält an und setzt den Cursor dorthin zurück, wo die Wiedergabe begann, egal wie Sie sie gestartet haben. <kbd>Ctrl</kbd>+<kbd>R</kbd> startet und beendet die Aufnahme. Diese Tasten funktionieren auch in Plugin-Fenstern, sobald Sie in eines unserer Plugins geklickt haben; in einem Textfeld tippen sie wie gewohnt.

## Spuren und Spurköpfe

Jeder Spurkopf zeigt den Namen, einen Lautstärkeregler mit seinem Wert, einen Pan-Regler, **M** (Mute), **S** (Solo), das runde **R** (für die Aufnahme scharfschalten), einen Pegelmesser, die Schaltfläche **FX** (die Plugin-Kette) und **Env** (Automationsspuren). Die Nummer der Spur im Projekt (ab 1, Ordner zählen mit) steht groß und blass hinter den Bedienelementen, im Spurkopf und im Mixer-Kanalzug. Ziehen Sie den rechten Rand des Kopfbereichs, um ihn breiter zu machen. Ziehen Sie den **unteren Rand** einer Spur, um ihre Höhe zu ändern; eine höhere Spur bekommt größere Bedienelemente. Ein Doppelklick auf den Rand stellt die gemeinsame Höhe wieder her, und <kbd>Ctrl</kbd> + Mausrad über der Spurliste ändert die gemeinsame Höhe. Über Lautstärke oder Pan eines Spurkopfs scrollt das Mausrad wie gewohnt die Spuren; halten Sie <kbd>Ctrl</kbd>, um den Wert mit dem Rad zu ändern (<kbd>Ctrl</kbd>+<kbd>Shift</kbd> für feine Schritte).

Eine sehr niedrige Spur (unter 40 Pixel) behält eine Zeile: den Namen, **M**, **S** und die Lautstärke; **R**, **FX** und der Pan-Regler kommen dazu, wenn der Spurkopf breit genug ist.

Unter der letzten Spur fügt ein Doppelklick eine Spur hinzu, ein Rechtsklick öffnet das Menü zum Hinzufügen (**New track**, **New drum kit**, **Import**, **Paste here**). Ziehen Sie einen Spurkopf am Spurnamen, um die Spuren umzuordnen.

**Mehrere Spuren wählen.** <kbd>Ctrl</kbd>+Klick auf einen Spurkopf fügt eine Spur zur Auswahl hinzu oder nimmt sie heraus, <kbd>Shift</kbd>+Klick wählt alles von der zuletzt gewählten Spur bis zu dieser; ein einfacher Klick wählt wieder nur eine Spur. Gewählte Spuren haben einen Rahmen. Dann schalten **M**, **S** und **R** einer von ihnen alle um, die Regler für Lautstärke und Pan bewegen alle um denselben Betrag, **Colour**, **Move into folder**, **Delete** und **Save as a track template…** im Rechtsklick-Menü wirken auf alle (ein Undo-Schritt), und das Ziehen eines Spurkopfs bewegt sie zusammen, unter Beibehaltung ihrer Reihenfolge.

Rechtsklick auf einen Spurkopf bietet:

- **Rename**, **Colour**, **Plugins…**
- **Freeze track** und **Bounce in place** (siehe das Kapitel über Freeze, Bounce und Stacks).
- **Save as a track template…** (die Spur oder alle gewählten Spuren, mit ihren Plugins und Einstellungen, Lautstärke, Pan, Farbe und dem Routing zwischen ihnen, bereit für jedes Projekt).
- **Add track inside**, **Move into folder**, **Take out of folder** und **Make a summing stack**.
- **New track for an instrument output**, für ein Instrument mit mehreren Ausgängen (siehe Plugins und VST3).
- **Play an instrument output on this track**: Diese Spur, die schon existiert, erhält einen Ausgang eines Instruments mit mehreren Ausgängen. Wählen Sie den abgehakten Ausgang noch einmal, um ihn zu entfernen. Ein Send von diesem Instrument zu dieser Spur wird entfernt, weil er das ganze Instrument obendrauf legen würde.
- **Detect chords** und **Remove chords** (siehe Akkorde).
- **Duplicate track** (bei mehreren gewählten **Duplicate the chosen tracks**): kopiert die Spur mit Clips, Plugins, Hüllkurven und Routing direkt hinter sich, Name «… Kopie». Bei einem Ordner werden die Spuren darin mitkopiert. Ein Schritt zum Rückgängigmachen. Auch im Menü **Track → Duplicate the selected tracks** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd>).
- **Delete track** (lässt sich rückgängig machen). Bei einem Ordner entfernt **Delete track with the tracks inside** den ganzen Ordner.

Eine **eingefrorene** Spur ist blau getönt und in ihrem Spurkopf mit FROZEN markiert.

## Panels

Vier Ansichten teilen sich das untere Panel; Sie wechseln mit den Schaltflächen darunter oder im Menü **View**:

- **Mixer**: ein Kanalzug für jede Spur und den Master.
- **Piano roll**: der Editor für den gewählten MIDI-Clip.
- **Routing**: das Rack, in dem jede Verbindung des Projekts ein Kabel ist.
- **Keyboard**: ein MIDI-Keyboard, das mit der Maus gespielt wird. Es spielt und nimmt die scharfgeschalteten MIDI-Spuren auf; ist keine scharfgeschaltet, spielt es die gewählte Spur.

Die beiden anderen Symbole dort schließen das untere Panel und verschieben seine Ansicht in ein eigenes Fenster (das Panel wird dann ausgeblendet); ein Ziehen am oberen Rand des unteren Panels ändert seine Größe. <kbd>Alt</kbd>+<kbd>M</kbd> zeigt oder verbirgt den Mixer.

**Ziehen Sie ein Fenster am Kopf in das untere Panel**: eine abgelöste Ansicht. Lassen Sie es auf dem offenen Panel los oder am unteren Rand des Hauptfensters, wo sich ein geschlossenes öffnen würde (die Stelle leuchtet auf). Redwing merkt sich das Layout.

Wenn der Mixer für alles zu niedrig ist, geben seine Kanalzüge Bedienelemente ab, die am wenigsten benutzten zuerst: Die Plugin-Liste faltet sich zu einer einzigen **FX**-Schaltfläche mit ihrer Anzahl zusammen (sie öffnet die Plugin-Kette), dann verschwinden Ausgang und Sends, dann der dB-Wert (er erscheint beim Ziehen des Faders), der Pan-Regler und die Plugin-Schaltfläche. Der Name, der Fader, der Pegelmesser und **R**, **M**, **S** bleiben immer.

**Die Statuszeile.** Rechts neben den Panel-Knöpfen unten im Fenster steht eine Textzeile. Sie zeigt den Hinweis des Elements unter der Maus, sonst die letzte Meldung (eine neue ist einige Sekunden hervorgehoben, danach gedämpft). Ein Klick darauf zeigt die Liste der letzten Meldungen mit Uhrzeit.

## Zoom, Scrollen und Folgen

<kbd>Ctrl</kbd> + Mausrad zoomt in der Zeit. <kbd>+</kbd> und <kbd>-</kbd> zoomen hinein und heraus, <kbd>F</kbd> zoomt auf das ganze Projekt. Das Rad scrollt nach oben und unten, <kbd>Shift</kbd> + Rad (oder ein seitliches Rad) scrollt in der Zeit, ebenso die Leiste unter den Spuren. Bei eingeschaltetem **Follow the playhead** scrollt die Ansicht während der Wiedergabe von selbst.

**Spektrogramm.** **Ansicht → Spektrogramm in Audioclips** zeichnet jeden Audioclip als Spektrogramm statt als Wellenform: die Zeit läuft nach rechts, die Tonhöhe nach oben (logarithmisch, von 30 Hz bis 20 kHz), und die Lautstärke jeder Tonhöhe ist die Farbe, von dunkel (leise) über Violett und Orange bis zu blassem Gelb (laut). Es zeigt, was eine Wellenform verbirgt: die Töne eines Akkords, ein Brummen, ein Rauschen, einen Abschnitt bei 16 kHz in einer MP3. Beschriftungen am linken Rand geben die Tonhöhe an (1 kHz, bei höherer Spur auch 100 Hz und 10 kHz, bei sehr hoher zusätzlich 200 Hz, 500 Hz, 2 kHz und 5 kHz). Gain, Schleifen und Dehnung des Clips werden wie bei der Wellenform berücksichtigt. Das Bild wird pro Datei einmal im Hintergrund berechnet, die Wahl wird im Projekt gespeichert.

# Clips bearbeiten

## Wählen, verschieben und trimmen

Klicken Sie einen Clip an, um ihn zu wählen, <kbd>Shift</kbd>-Klick oder <kbd>Ctrl</kbd>-Klick fügt zur Auswahl hinzu, <kbd>Ctrl</kbd>+<kbd>A</kbd> wählt alles. Ziehen Sie einen Clip, um ihn in der Zeit oder auf eine andere Spur zu verschieben; mehrere gewählte Clips bewegen sich zusammen nach oben und unten. Ziehen Sie seinen linken oder rechten Rand zum Trimmen. Halten Sie beim Ziehen <kbd>Alt</kbd>, um das Einrasten am Raster zu umgehen.

**Loopen.** Wie bei Reapers *loop source*: Ziehen Sie den rechten Rand eines Clips über das hinaus, was er enthält, dann wiederholt er sich: Ein Audioclip (ohne Stretch-Marker oder Tonhöhenänderung) spielt seine Datei wieder von vorn, ein MIDI-Clip wiederholt seine Noten und Controller in der Länge, die er hatte, als Sie zum ersten Mal an seinem Rand zogen. Eine dünne Linie markiert, wo jede Wiederholung beginnt. In der Piano Roll werden die Wiederholungen abgedunkelt gezeigt; bearbeiten Sie die erste. Wenn Sie nach dem Muster eine Note zeichnen oder den Clip teilen, werden aus den Wiederholungen gewöhnliche Noten.

Wenn Sie einen Clip unter der letzten Spur ablegen, landet er auf einer neuen Spur.

## Teilen, duplizieren, kopieren, löschen

| Aktion | Tasten |
|---|---|
| Am Playhead (oder an der Zeitauswahl) teilen | <kbd>S</kbd> |
| Duplizieren | <kbd>Ctrl</kbd>+<kbd>D</kbd> |
| Kopieren / ausschneiden / einfügen am Playhead | <kbd>Ctrl</kbd>+<kbd>C</kbd> / <kbd>X</kbd> / <kbd>V</kbd> |
| Löschen | <kbd>Delete</kbd> |
| Rückgängig / wiederholen | <kbd>Ctrl</kbd>+<kbd>Z</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> |
| Normalisieren | <kbd>Shift</kbd>+<kbd>N</kbd> |

**Split at transients** (Rechtsklick auf einen Audioclip) schneidet die gewählten Audioclips kurz vor jedem Klangbeginn: Schlagzeugschläge, gezupfte Noten. Es zählen nur deutliche Einsätze (ein Viertel des stärksten) und keine näher als 50 ms beieinander. Mit einer Zeitauswahl wird nur dieser Teil geschnitten. Ein Schritt zum Rückgängigmachen. Praktisch, um einen einzelnen Schlag zu verschieben oder einen Drumloop in einzelne Schläge zu zerlegen.

## Zeitauswahl und Wiederholen

Ziehen Sie auf dem Lineal, um eine **Zeitauswahl** zu erzeugen; ein Klick auf das Lineal hebt sie auf. Teilen, Auto stretch und Tempoänderungen wirken dann nur auf diesen Teil. Die Schaltfläche **Repeat** (<kbd>R</kbd>) schaltet die Wiederholung ein und aus: Sie spielt die Zeitauswahl immer wieder, folgt der Auswahl, wenn Sie sie ändern oder aufheben, und wiederholt ohne Auswahl das ganze Projekt.

## Verkleben und Heilen

**Glue** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>G</kbd>) rendert die gewählten Clips zu einem Clip und behält Gain, Fades und Crossfades. MIDI-Clips werden stattdessen zusammengeführt. **Heal splits** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd>) fügt benachbarte Stücke einer Aufnahme wieder zusammen, ohne etwas zu rendern.

## Fades und Crossfades

Jeder Audioclip hat runde **Fade-Griffe** an seinen oberen Ecken; ziehen Sie sie, um Fade-in und Fade-out einzustellen. Mit Rechtsklick auf einen Fade wählen Sie eine von sieben Kurvenformen oder einen Tiefpass-Fade oder nutzen die voreingestellten Längen von 3 ms, 50 ms, 250 ms oder 1 s. Wo sich zwei Clips auf einer Spur überlappen, **überblenden** sie automatisch mit gleicher Leistung, und die Überblendung wird als X gezeichnet.

## Clip-Gain, Rate und Tonhöhe

Das Rechtsklick-Menü eines Clips hat **Clip gain** (−3 dB, +3 dB, zurücksetzen) und **Normalize**. **Item properties** (<kbd>F2</kbd>) stellt die Wiedergabe-**Rate** ein (2 ist doppelt so schnell, 0,5 halbe Geschwindigkeit; der Clip wird kürzer oder länger) und die **Tonhöhe** in Halbtönen (die Länge bleibt).

## Bearbeiten mit der Rasierklinge (Razor)

Ein Razor-Bereich ist ein Zeitabschnitt auf einer oder mehreren benachbarten Spuren. Die Bearbeitung nimmt nur diesen Teil: Die Clips werden an seinen Rändern von selbst geschnitten.

Drücken Sie **Razor** in der Werkzeugleiste und ziehen Sie über die Spuren, oder ziehen Sie mit <kbd>Alt</kbd> und der rechten Maustaste; das geht auch ohne die Taste. Bei eingeschaltetem Raster rasten die Ränder ein.

| Aufgabe | So geht es |
|---|---|
| Den Teil verschieben, in der Zeit oder auf andere Spuren | Im Bereich ziehen |
| Ihn kopieren | Beim Loslassen <kbd>Ctrl</kbd> halten |
| Löschen, ausschneiden, kopieren | <kbd>Entf</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd>, <kbd>Ctrl</kbd>+<kbd>C</kbd> |
| Am Playhead einfügen, mit den Pausen des Bereichs | <kbd>Ctrl</kbd>+<kbd>V</kbd> |
| Die Clips nur an den Rändern teilen | <kbd>S</kbd> |
| Den Bereich aufheben | <kbd>Esc</kbd> oder ein Klick außerhalb |

Was am Ziel liegt, wird ersetzt. Löschen beachtet Ripple, Verschieben nicht. Ein Bereich auf einer Spur einer Bearbeitungsgruppe umfasst die ganze Gruppe; eingefrorene Spuren werden ausgelassen. Die Automation bleibt, wo sie ist.

## Ripple-Bearbeitung

Bei eingeschaltetem Ripple zieht das Löschen oder Kürzen eines Clips die späteren Clips zurück. <kbd>Alt</kbd>+<kbd>P</kbd> schaltet den Modus durch: aus, diese Spur, alle Spuren. Der aktuelle Modus steht im Menü Edit.

## Stretch-Marker

Wählen Sie einen Clip und drücken Sie <kbd>W</kbd>, um einen Stretch-Marker dort zu setzen, wo die Maus (oder der Playhead) steht. Ziehen Sie den Griff des Markers: Das Audio zwischen Markern wird gedehnt oder gestaucht, die Tonhöhe bleibt. **Auto stretch markers** (Menü Edit) erkennt die Schläge eines Clips und legt sie aufs Raster; bei einer Zeitauswahl wirkt es nur auf diesen Teil. Mit Rechtsklick auf einen Clip löschen Sie einen Marker oder entfernen alle.

# Takes und Comping

Ein Clip kann mehrere **Takes** enthalten: alternative Aufnahmen desselben Parts. Redwing hält sie im Clip und zeigt sie in **Take-Spuren** unter der Spur, sodass Sie sie anhören und aus den Stücken die beste Darbietung zusammensetzen können.

![Take-Spuren unter der Spur Guitar. Der Clip spielt den obersten Take; die Spuren darunter enthalten die anderen.](img/takes.png)

## Woher Takes kommen

- **Über einen Clip aufnehmen.** Wenn Sie auf einer Spur aufnehmen, auf der innerhalb der neuen Aufnahme bereits ein Clip beginnt, wird der neue Durchgang zu einem Take dieses Clips. Er ist der, der spielt; der ältere Klang wandert in eine Take-Spur.
- **Loop-Aufnahme.** Schalten Sie den Loop ein, starten Sie die Aufnahme innerhalb davon und spielen Sie weiter. Jede Runde wird zu einem Take eines Clips; die letzte Runde spielt, die früheren liegen in den Spuren. (MIDI-Spuren erzeugen keine Runden.)
- **Punch in/out.** Wählen Sie auf dem Lineal einen Zeitabschnitt und drücken Sie **Punch** in der Transportleiste (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>R</kbd>). Starten Sie die Aufnahme vor dem Abschnitt: Das Projekt spielt bis zum Punch-in, nur der Abschnitt wird aufgenommen, am Punch-out endet die Aufnahme, und die Musik läuft weiter. Das neue Stück ersetzt, was darunter lag; der Rest des alten Takes bleibt auf beiden Seiten stehen. Punch folgt der Zeitauswahl, wie Repeat.
- **Clips als Takes kombinieren.** Wählen Sie mehrere Clips auf einer Spur, Rechtsklick → **Combine the selected clips as takes**. Der erste Clip behält die anderen als seine Takes.
- **Reverse as a new take** und **Render as a new take** (siehe unten).

## Die Spuren zeigen und wählen

Rechtsklick auf die Spur → **Show take lanes**. Dann:

- **Klicken** Sie auf eine Take-Spur, um diesen ganzen Take zu spielen.
- **Ziehen** Sie über eine Take-Spur, um nur diesen Teil des Takes zu verwenden (Swipe-Comping). Redwing teilt den Clip an den Rändern und überblendet.
- Ziehen Sie einen Take **nach oben oder unten**, um ihn mit einer anderen Spur zu tauschen oder auf eine Spur zu verschieben.
- <kbd>T</kbd> wechselt zum nächsten Take, <kbd>Shift</kbd>+<kbd>T</kbd> zum vorigen.
- Rechtsklick auf eine Take-Spur bietet **Play this take**, **Use this take for the time selection**, **Render as a new take** und **Delete this take**.

## Als neuen Take rendern

**Render as a new take** backt einen Take samt seinen Stretch-Markern und seiner Tonhöhe in eine neue Audiodatei und fügt sie als weiteren Take hinzu. Bei einem Clip hat das Item-Menü **Render item as a new take**: Der gerenderte Take wird zu dem, der spielt. Clip-Gain und Fades werden nicht eingebacken, damit sie nie doppelt angewendet werden.

## Bearbeitungsgruppen

Ein mit mehreren Mikrofonen aufgenommenes Schlagzeug muss als Ganzes bearbeitet werden. Klicken Sie mit der rechten Maustaste auf jede seiner Spuren und wählen Sie unter **Edit group** dieselbe Nummer. Clips auf diesen Spuren, die zusammen beginnen und enden, werden dann gemeinsam ausgewählt, verschoben, getrimmt, geblendet, geteilt und gedehnt, und die Wahl eines Takes oder eines Teils davon gilt für alle. **Split at transients** und **Auto stretch** finden die Schläge auf allen Spuren der Gruppe und verwenden auf jeder dieselben Stellen.

Schnitte halten die Mikrofone genau in Phase. Das Dehnen behandelt jede Datei für sich; hören Sie sich deshalb nach einer starken Dehnung die Overheads an. Das Setzen oder Entfernen eines einzelnen Stretch-Markers von Hand wirkt nur auf einen Clip.

# Freeze, Bounce und Stacks

## Freeze

**Freeze track** rendert die Spur so, wie sie vor ihrem Fader klingt (Clips und Plugins), in eine Datei. Die Spur spielt dann diese Datei und ihre Plugins sind im Bypass, was CPU spart. Eine eingefrorene Spur ist blau getönt, in ihrem Spurkopf und in der Spur mit FROZEN markiert, und ihre Clips lassen sich nicht bearbeiten, bis Sie sie auftauen (Rechtsklick auf den Spurkopf → **Unfreeze track**). Die Clips und Plugins bleiben erhalten.

## Bounce in place

**Bounce in place** (Rechtsklick auf den Spurkopf) rendert die Spur mit ihren Plugins vor dem Fader auf eine neue Audiospur neben ihr. Mit einer Zeitauswahl wird dieser Teil gebounct, sonst alle Clips. Die ursprüngliche Spur wird stummgeschaltet, nicht gelöscht, es geht also nichts verloren. MIDI-Spuren werden auf dieselbe Weise zu Audio gebounct.

## Unterprojekte

Eine Gruppe von Spuren, etwa alle Backing Vocals, lässt sich in eine eigene Session verschieben. Im Song bleibt eine Spur mit einem Clip, der keine Plugin-Leistung kostet.

1. Den Song speichern. Die Spuren wählen, rechts auf einen Spurkopf klicken und **Move the chosen tracks to a subproject...** nehmen.
2. Einen Namen geben. Sind die Spuren mit anderen verbunden (Sends, Sidechains, Ausgänge), zeigt das Fenster, was getrennt wird.
3. Ein Doppelklick auf den Clip mit der Marke **SUB** öffnet das Unterprojekt. Die Takte sind dieselben wie im Song.
4. Auf den Namen des Songs links im Lineal klicken (oder **File > Back to the song**). Änderungen werden gerendert, und jeder Clip dieses Unterprojekts im Song spielt den neuen Klang.

Wird das Rendern abgebrochen, behält der Song den alten Klang. Ein ganzer Clip wächst mit dem Unterprojekt; eine gekürzte Kante bleibt.

Gut zu wissen: Der Undo-Verlauf beginnt beim Hinein- und Herausgehen neu, ein späterer Tempowechsel im Song erreicht das Unterprojekt nicht, der Klang ist stereo, und ein Unterprojekt kann kein weiteres enthalten. Sie liegen im Ordner des Songs, darum nehmen **Save as** und das Ein-Datei-Paket sie mit.

## Ordner und Summen-Stacks

Ein **Ordner** ist eine Spur mit anderen Spuren darin. Die Spuren darin spielen durch den Ordner: Sein Fader, seine Plugins, Mute und Solo wirken auf alle, und Sie können ihn zuklappen. Der Pfeil klappt in zwei Schritten: zuerst werden die Spuren darin in halber Höhe gezeigt (Name, Lautstärke, Pan, FX), dann werden sie verborgen; und auf demselben Weg wieder zurück. Ziehen Sie einen Spurkopf auf einen anderen, um ihn hineinzulegen; legen Sie ihn zwischen zwei Spuren ab, um ihn dorthin zu verschieben.

![Ein Ordner: die Spuren darin sind eingerückt und spielen durch ihn.](img/folders.png)

**Make a summing stack with this track** erzeugt dort, wo die Spur ist, einen Ordner und legt die Spur hinein. Ziehen Sie weitere Spuren darauf. So bauen Sie schnell einen Drum-Bus oder eine Vocal-Gruppe. **New drum kit** (Menü Edit) erzeugt einen Ordner „Drums“ mit einer Spur für jede Trommel eines Multitrack-Kits.

# Tempo, Raster und Smart Tempo

## Tempo und Taktart

Stellen Sie das Projekttempo und die Taktart neben der Positionsanzeige ein. Jede Taktart funktioniert (4/4, 3/4, 6/8, 7/8, 12/8…); Takte, das Raster, die Betonung des Metronoms und die Piano Roll folgen ihr. Wenn Sie in das Tempofeld tippen, wird nur die Zahl bearbeitet. Die Schaltfläche **TAP** daneben setzt das Tempo aus Ihren Klicks: Tippen Sie im Takt der Musik (eine Pause von zwei Sekunden beginnt von vorn); es bildet den Durchschnitt der letzten acht Taps.

Wenn Sie das Tempo dort ändern, bewegt sich alles mit: Clips behalten ihre Takte, Audio und Takes werden gedehnt (die Tonhöhe bleibt), und MIDI-Controller, Automation und Marker wandern ebenfalls mit. Undo bringt alles zurück.

**Betonungen und der Ausgang des Klicks.** Rechtsklick auf die Schaltfläche **Metronome**. **Accents inside the bar...** nimmt die Gruppierung der Schläge, zum Beispiel `2+2+3` für 7/8: Der erste Schlag jeder Gruppe klingt höher als die anderen, der erste Schlag des Taktes am höchsten. Geben Sie mehrere mit Kommas an (`2+2+3, 3+2`), dann nimmt jede Taktart die, die ihren Takt füllt. **Click output** schickt den Klick auf ein eigenes Paar von Hardware-Ausgängen, etwa für den Kopfhörer am Schlagzeug, sodass er nicht im Hauptmix ist.

**Betonungen, die sich im Lauf des Stücks ändern.** Wenn die Strophe in 7/8 als `2+2+3` läuft und der Refrain als `3+2+2`, geben Sie die Betonungen mit dem Tempowechsel an: Rechtsklick auf das Lineal, **Tempo / time signature change here...** wählen und **Accents** ausfüllen. Sie gelten bis zum nächsten Wechsel; bleibt das Feld leer, folgen die Takte dort der Einstellung des Metronoms. Die zweite Taktart hat ein eigenes Feld unter **Accents inside the bar...**.

**Zwei Taktarten.** Ist eine **2nd time signature** eingeschaltet, spielt das Metronom nur die erste. Klicken Sie mit der rechten Maustaste auf **Metronome** und schalten Sie **Click the 2nd time signature too** ein: Ihre Schläge klingen tiefer, der erste Schlag ihres Taktes etwas höher als die übrigen, und wo Schläge beider zusammenfallen, hören Sie beide. Der Einzähler bleibt bei der ersten.

**Eine Klickspur.** Die Schaltfläche **+** und ein Rechtsklick unter der letzten Spur bieten **Click track**: eine neue Spur mit den Klicks des Metronoms als gewöhnlichem Audioclip, über die Zeitauswahl oder das ganze Projekt (fünf Minuten, wenn es leer ist). Sie folgt den Tempowechseln und Betonungen und enthält die zweite Taktart, wenn eine eingeschaltet ist. Schicken Sie sie auf jeden Ausgang, ändern Sie ihren Pegel, rendern Sie sie für den Schlagzeuger. Sie gilt für das Tempo des Augenblicks: Löschen Sie sie nach einer Tempoänderung und erstellen Sie eine neue.

## Tempoänderungen

Rechtsklick auf das Lineal oder <kbd>Shift</kbd>+<kbd>C</kbd> ändern Tempo und Taktart ab einem beliebigen Punkt. Clips können im Takt bleiben (sie behalten ihren Platz), sich mit dem Tempo bewegen oder sich bewegen und dehnen, um zu passen. Eine Zeitauswahl begrenzt die Änderung auf diesen Teil.

**Ein allmählicher Wechsel** (Accelerando, Ritardando): Wählen Sie die Zeit über den Takten aus, klicken Sie mit der rechten Maustaste auf das Lineal und wählen Sie **Gradual tempo change over the selected range...**. Das Tempo ändert sich auf jedem Schlag ein wenig, vom Tempo am Anfang bis zum eingegebenen, und bleibt dort. In einem MIDI-Clip, der über einen solchen Wechsel läuft, behält das Raster der Piano Roll das Tempo vom Anfang des Clips. Um den Wechsel zu entfernen, löschen Sie ihn an seinem Ende.

## Smart Tempo

**Edit → Smart Tempo** analysiert den gewählten Audioclip, findet sein Tempo (zwischen 60 und 200 BPM) und die Position jedes Schlags und sagt Ihnen, wie deutlich der Beat ist. Dann wählen Sie:

- **Set the project tempo**: Das Projekt bekommt das erkannte Tempo, und der erste gefundene Schlag wird zur ersten Zählzeit eines Takts.
- **Follow the performance (tempo map)**: für einen Live-Spieler, dessen Tempo schwankt. Redwing erzeugt ein Tempo pro Takt aus den Stellen, an denen die Schläge wirklich liegen, über drei Takte geglättet, und fügt eine Tempoänderung nur dort ein, wo es sich bewegt hat.

Wenn der Detektor die Hälfte oder das Doppelte des Tempos gewählt hat, das Sie empfinden, nutzen Sie im selben Fenster die Auswahl **Twice as fast** oder **Half as fast**. Smart Tempo verändert nie das Audio; das Raster passt sich dem Audio an. Um das Audio auf ein vorhandenes Raster zu bringen, nutzen Sie **Auto stretch markers**.

!!! note "Es braucht deutliche Anschläge"
    Smart Tempo funktioniert am besten bei Schlagzeug, gezupften oder geschlagenen Instrumenten und allem mit deutlichen Anschlägen. Bei einem weichen Pad oder einem langen, gehaltenen Gesang meldet es, dass kein gleichmäßiger Beat gefunden wurde.

# Marker und Regionen

Marker beschriften Stellen im Projekt; eine **Region** ist ein Marker mit einem Ende. Drücken Sie <kbd>M</kbd>, um am Playhead einen Marker zu setzen; ziehen Sie auf dem Lineal und drücken Sie <kbd>Shift</kbd>+<kbd>R</kbd>, um aus der Zeitauswahl eine Region zu machen. Ziehen Sie einen Marker, um ihn zu verschieben (eine Region bewegt sich als Ganzes, oder ziehen Sie ihr Ende), Doppelklick benennt um, Rechtsklick öffnet ein Menü. Eine Region lässt sich als Zeitauswahl wählen, wiederholen (sie wird zur Zeitauswahl und Repeat schaltet sich ein) oder für sich allein **rendern**.

<kbd>Ctrl</kbd>+<kbd>→</kbd> und <kbd>Ctrl</kbd>+<kbd>←</kbd> springen zum nächsten und vorigen Marker.

**Transport → Markers and regions list** öffnet ein Fenster mit jedem Marker und jeder Region und ihrer Zeit. Ein Klick auf eine Zeile bewegt den Playhead dorthin, ein Doppelklick benennt um. Die Schaltflächen fügen einen Marker am Cursor hinzu, eine Region aus der Auswahl, springen hin, benennen um, loopen die Region und löschen.

# Der Mixer

![Der Mixer: ein Kanalzug pro Spur und der Master rechts.](img/mixer.png)

Jede Spur hat einen Kanalzug: eine Slot-Liste **+ plugin**, einen Pan-Regler, eine Ausgangswahl (**Master**, eine andere Spur oder ein Paar Hardware-Ausgänge), **Sends**, den Fader mit seinem Pegelmesser und die Schaltflächen **R**, **M**, **S**. Der Kanalzug **Master** steht rechts. Plugins in einem Kanalzug lassen sich in den Bypass schalten und an eine andere Stelle oder auf eine andere Spur ziehen.

## Plugins und VST3

Klicken Sie auf **+ plugin** (oder auf die Schaltfläche **FX** im Spurkopf), um einen Effekt oder ein Instrument hinzuzufügen. Das Menü ist gruppiert: Instrumente, unsere Effekte nach ihrer Funktion (Gitarre, Dynamik, EQ und so weiter), Effekte anderer Hersteller nach Hersteller. Öffnen Sie **File → Options → Plugins** und durchsuchen Sie zuerst die Ordner; Redwing findet die VST3-Plugins in den Standardordnern und in denen, die Sie hinzufügen. Das FX-Fenster zeigt links die Kette der Spur und rechts den Editor des gewählten Plugins; **ein Doppelklick auf einen Plugin-Namen** öffnet seinen Editor in einem eigenen Fenster. Der Zustand des Plugins wird mit der Session gespeichert.

**Plugins ziehen.** Ziehen Sie eine Zeile des FX-Fensters oder einen Slot im Mixer auf eine andere Spur oder an eine andere Stelle einer Kette. Das Ziehen der Schaltfläche **FX** einer Spur nimmt die ganze Kette mit. Halten Sie <kbd>Ctrl</kbd>, um zu kopieren statt zu verschieben. Undo und Redo funktionieren.

**Ein und aus.** Der Bypass in Redwing und der Schalter **POWER** der eigenen Plugins von Redwing sind ein und derselbe Schalter: grün, wenn ein, rot, wenn aus. Ein Plugin, das nicht lädt, wird markiert und hält das Projekt nicht auf.

Bei einem Instrument mit mehreren Ausgängen (wie Drums) wählen Sie per Rechtsklick auf seine Spur → **New track for an instrument output**: Eine MIDI-Spur spielt das Instrument, und jeder Ausgang bekommt eine Spur mit eigenem Fader und eigenen Plugins.

**Fehlende Plugins.** Eine Session lädt nur Plugins, die Redwing beim Scannen gefunden hat, und zwar von dort, wo sie gefunden wurden. Eine fremde Session kann also keine eigene Datei starten. Ein Plugin, das nicht in der Liste steht, wird als fehlend angezeigt, behält seine Einstellungen und lässt den Klang unverändert durch; nach einem Plugin-Scan in den Optionen wird es geladen.

**Plugins auf einem einzelnen Clip.** Ein Echo auf dem letzten Wort oder ein EQ auf einer misslungenen Aufnahme braucht keine eigene Spur: Zeigen Sie auf einen Audio-Clip und klicken Sie auf **FX** in seiner linken oberen Ecke (oder Rechtsklick auf den Clip → **Clip plugins...**), und fügen Sie die Plugins dann im neuen Fenster hinzu. Auf einem Clip mit Plugins bleibt die Schaltfläche sichtbar. Sein Klang geht durch Pegel und Fades des Clips, seine Plugins, dann durch die Plugins und den Fader der Spur. Echos und Hall klingen nach dem Ende des Clips aus.

Jedes Stück eines geteilten oder kopierten Clips hat eigene Kopien der Plugins mit denselben Einstellungen. Sie laufen nur, solange der Clip spielt und bis sein Ausklang 3 Sekunden still war (höchstens 10 Sekunden); die übrigen kosten Speicher, aber keine CPU. **Glue clips** schreibt Plugins und Ausklang in die neue Datei, bis zum nächsten Clip der Spur. MIDI-Clips, Hardware-Inserts, Automation und LFOs gibt es hier nicht: Dafür ist die Kette der Spur da.

## Hardware-Inserts

**Hardware Insert** im Menü **+ plugin** setzt einen externen Kompressor, ein Pedal oder einen Gitarrenverstärker in die Kette. Stellen Sie **Send to output** und **Return from input** auf die Kanäle, an denen das Gerät angeschlossen ist (ein Paar oder ein einzelner Kanal für Mono), und die Pegel in beide Richtungen.

Der Klang braucht Zeit für den Weg hinaus und zurück. Redwing beginnt mit dem Wert, den das Audiogerät meldet; für die genaue Zahl schalten Sie **Measure the latency** ein: Ein Klick geht durch das Gerät, und Redwing wartet auf seine Rückkehr. Drehen Sie vorher die Monitore leiser. Die anderen Spuren werden dann passend verzögert.

Rendern, Freeze und Bounce durch ein Hardware-Insert laufen in Echtzeit, mit der Abtastrate des Audiogeräts. Frieren Sie die Spur ein, wenn der Klang stimmt, und das Gerät ist frei für die nächste.

## Routing und Sends

Der Ausgang einer Spur geht standardmäßig zum Master; wählen Sie eine andere Spur, um einen **Bus** oder eine **Gruppe** zu bilden, oder **None**, damit die Spur nur über ihre Sends spielt. Ein **Send** kopiert den Klang einer Spur mit eigenem Pegel und Pan an eine andere Stelle: eine andere Spur, den **Sidechain**-Eingang einer anderen Spur (die Plugins dort, die einen haben, hören ihn), den Master oder Geräteausgänge, als Stereopaar oder als einzelner Kanal. Ein Send kann vor oder nach dem Fader beginnen oder an einem zusätzlichen Ausgang eines Instrument-Plugins (**Aux**). Der Master kann auch auf mehr als einem Ausgangspaar spielen. Er kann auch auf einer Spur spielen, zum Beispiel um die Kopfhörerausgänge über eigene Plugins zu erreichen: Diese Spur wird vom Master genommen (eine Schleife lässt sich nicht bilden) und nimmt weiterhin nur ihre eigenen Eingänge auf. Änderungen an Ausgängen, Sends und Kabeln gehen in Undo und Redo. Ziehen Sie im Panel **Routing** das Ende eines Kabels auf eine andere Buchse, um es zu verlegen. Ein zweites Kabel von **In** zu einer Spur, die bereits von der Soundkarte aufnimmt, fügt einen weiteren Eingang hinzu: Die Eingänge einer Spur werden in ihrem Take zusammengemischt (ein Mono-Eingang spielt auf beiden Seiten eines Stereo-Takes). Bis zu 8 Eingänge pro Spur.

![Das Panel Routing: Spuren, der Master und die Ausgänge, durch Kabel verbunden.](img/routing.png)

Das Panel **Routing** ist ein Rack. Jede Spur, der Master, die **Inputs** und **Outputs** der Soundkarte und der **MIDI**-Eingang sind Module mit Buchsen; ein Kabel verbindet eine Ausgangsbuchse (rechte Seite) mit einer Eingangsbuchse (linke Seite). Ein Ausgang hat eine große Buchse für das Stereopaar und zwei kleine für seinen linken und rechten Kanal: Vom Paar ziehen Sie ein Stereokabel, von einem Kanal ein Monokabel. Ziehen Sie von einer Ausgangsbuchse zu einer Eingangsbuchse (oder auf den Körper einer Spur oder des Masters), um zu verbinden. Das erste Kabel einer Spur von **Out** ist ihr Hauptausgang, die weiteren sind Sends. Kabel von **Inputs** oder **MIDI** zum **In** einer Spur bestimmen, was die Spur aufnimmt, und schalten sie scharf; wird das Kabel entfernt, wird sie wieder unscharf. Doppelklicken Sie auf das Kabel eines Sends (oder Rechtsklick, *Level, pan, mute...*), um Pegel, Pan, Mute und Pre-Fader einzustellen; das Rad über einem Kabel ändert seinen Pegel. Klicken Sie ein Kabel an, um es zu wählen (Delete entfernt es), klicken Sie es mit rechts an für sein Menü, oder durchtrennen Sie mehrere Kabel mit einem Ziehen der rechten Taste quer über sie. Ziehen Sie die Module, um sie anzuordnen, schwenken Sie mit der mittleren Taste und zoomen Sie mit dem Rad.

# Automation

Klicken Sie auf **Env** einer Spur, um Hüllkurvenspuren für ihre **Lautstärke**, ihr **Pan**, ihr **Mute** oder **jeden Parameter jedes VST3-Plugins auf der Spur** zu öffnen. Klicken Sie in eine Spur, um Punkte zu setzen, ziehen Sie sie, um die Kurve zu formen, und wählen Sie die Form jedes Abschnitts (gerade, rechteckig oder weich) im Rechtsklick-Menü. Ziehen Sie den unteren Rand einer Spur, um ihre Höhe zu ändern.

![Eine Automationsspur unter einer Spur: die Lautstärke der Spur Guitar.](img/automation.png)

Jede Spur hat einen Automations-**Modus**:

| Modus | Was er tut |
|---|---|
| **Trim/Read** | Hüllkurven werden zusätzlich zu Fader und Pan-Regler angewendet. |
| **Read** | Hüllkurven steuern Lautstärke und Pan. Der Fader wird überstimmt. |
| **Touch** | Ein Regler, den Sie halten, schreibt seine Hüllkurve, solange Sie ihn halten. |
| **Latch** | Das Schreiben beginnt bei der ersten Berührung und dauert bis zum Stopp. |
| **Write** | Jede gezeigte Hüllkurve schreibt die ganze Zeit. |

Bewegungen des Faders, des Pan-Reglers und der Plugin-Regler werden in Touch, Latch und Write aufgezeichnet.

**LFO.** Ein LFO bewegt die Lautstärke, das Panorama oder einen Parameter eines Plugins von selbst, solange das Projekt spielt, ohne Hüllkurve. Klicken Sie auf einer Spur auf **Env** und wählen Sie das Ziel unter **LFO**: Es öffnet sich ein Fenster mit **Form** (Sinus, Dreieck, Sägezahn, Rechteck, Zufallsstufen), **Rate** (in Hz oder in Schlägen, wenn **Dem Tempo folgen** an ist), **Tiefe**, **Phase** und bei einem Plugin-Parameter der **Mitte**, um die er sich bewegt. Änderungen sind sofort zu hören; **Remove** löscht den LFO. Der Lautstärke-LFO wird in dB zum Fader addiert, der Panorama-LFO zum Pan-Regler; ein LFO auf einem Parameter mit Hüllkurve übernimmt die Steuerung. Solange das Projekt spielt, werden die Regler alle 32 Samples gesetzt, die Welle folgt der Musik also auf eine Millisekunde genau; ein Plugin, das seine Regler selbst glättet, glättet auch diese Stufen. Steht das Projekt, bewegt sich nichts, ein von Hand berührter Regler bleibt dort, beim Spielen überschreibt der LFO die Hand.

**Einer anderen Spur folgen.** Gibt es mehr als eine Spur, bietet die erste Liste im Fenster neben **Welle** auch **Lautstärke von …**. Dann bewegt die Lautstärke dieser Spur (nach ihrem Fader, von -60 dB bis 0 dB) den Regler statt der Welle: je lauter die Spur, desto weiter geht der Regler von seiner Mitte weg, bis zur **Tiefe**. **Lauter senkt es** dreht das um und senkt zum Beispiel ein Pad unter einer Stimme ab. **Attack** und **Release** bestimmen, wie schnell dem Pegel gefolgt wird. Der Pegel wird einen Block spät gelesen, etwa 5 bis 10 ms; das taugt für Ducking und Swells, nicht für ein Gate. Eine Spur kann sich nicht selbst folgen.

# MIDI und die Piano Roll

Eine MIDI-Spur enthält MIDI-Clips und ein Instrument-Plugin. Schalten Sie sie scharf und nehmen Sie von einem angeschlossenen Keyboard auf, oder doppelklicken Sie auf eine leere Stelle einer MIDI-Spur, um einen Clip zu erzeugen. **Doppelklicken Sie auf einen MIDI-Clip**, um ihn in der Piano Roll zu öffnen.

![Die Piano Roll im unteren Panel: oben die Noten, darunter die Velocities.](img/piano-roll.png)

In der Piano Roll:

- **Doppelklick** auf eine leere Stelle zeichnet eine Note, **Doppelklick auf eine Note** löscht sie, Ziehen verschiebt sie, Ziehen an ihrem Rand ändert die Größe. **Ziehen über eine leere Stelle** wählt die Noten im Rechteck (halten Sie <kbd>Shift</kbd>, um zur Auswahl hinzuzufügen); die gewählten Noten bewegen sich, ändern ihre Größe und ihre Velocity dann gemeinsam.
- Die **Velocity-Spur** bearbeitet, wie hart jede Note gespielt wird.
- **Controller- und Pitch-Bend-Spuren** zeichnen und löschen Control Changes.
- **Quantize** bewegt die Noten zum Raster und öffnet ein kleines Fenster: **Strength** (100 % rastet exakt ein, weniger bewegt die Noten nur ein Stück, das Spiel bleibt lebendig) und **Swing** (50 % ist gerade; 67 % verschiebt die zweite Note jedes Rasterschritt-Paares auf ein Triolengefühl, bis 75 %). **Apply** wirkt auf die gewählten Noten oder auf alle. Bei eingeschalteter zweiter Taktart wird der Swing nicht verwendet.
- **Score** (Knopf rechts in der Werkzeugleiste) zeigt dieselben Noten als Partitur: Violin- und Bassschlüssel, Takte in der Taktart des Projekts (auch 5/4, 7/8 und ähnliche, in Gruppen gezählt, und ein Wechsel von Taktart oder Tempo im Clip), die Tonart aus den Noten, Notenwerte und Pausen werden für Sie berechnet (Punktierungen, Haltebögen über Taktstriche, Triolen, gebalkte Achtel und Sechzehntel, Vorzeichen einmal pro Takt). Nur zum Ansehen; ein Klick bewegt den Abspielkopf, beim Spielen folgt er den Noten. **Score** noch einmal drücken führt zur Pianorolle zurück. Der Rhythmus wird auf Sechzehntel, Zweiunddreißigstel und Achteltriolen gerundet (jeder Schlag für sich), ein sehr freies Spiel sollte daher zuerst durch Quantize.
- **Tab** (neben **Score**) zeigt die Noten als Gitarrentabulatur: die Saiten der Spur als Linien, die Bundnummern darauf, der Rhythmus darunter. Saite und Bund werden für Sie gefunden, so dass die Hand sich möglichst wenig bewegt und ein Akkord in wenigen Bünden liegt; eine Note, die keine Saite erreicht, zeigt ein **?**. Die Liste über dem Knopf ist die Stimmung der Spur (Standard, Drop D, einen Halbton tiefer, D Standard, Open G, DADGAD, 7 Saiten, Bass mit 4 und 5 Saiten, Ukulele). Eine Note aus einer Guitar-Pro-Datei behält ihre Saite und ihren Bund.
- Die Liste **grid** über den Noten hat auch Triolen (**1/4T**, **1/8T**, **1/16T**, **1/32T** und **1/2T**): Noten werden danach gezeichnet, eingerastet und quantisiert.
- Drei Schaltflächen für die **Form** (Rechteck, Dreieck, Raute) ändern, wie die gewählten Noten gezeichnet werden oder wie die nächsten neuen Noten gezeichnet werden: Auf einer Drum-Spur unterscheiden sie zum Beispiel eine offene von einer geschlossenen Hi-Hat. Das ist nur eine Darstellung (mit der Session gespeichert), der Klang ändert sich nicht. Die **Velocity-Spur** ist nach Velocity eingefärbt, von Blau (leise) über Grün und Bernstein bis Rot (hart).
- **2nd time signature** (neben **grid** und auch in der Transportleiste) legt eine zweite Taktart über die erste, im selben Tempo: zum Beispiel 4/4 über 7/8. Ihre Taktstriche werden in Türkis gezeichnet (ihre Zählzeiten heller), gezählt vom Anfang des Stücks oder der Tempoänderung, sodass die beiden Metren auseinanderdriften und sich wieder treffen. Es ist eine Projekteinstellung, mit der Session gespeichert, und funktioniert auch auf der Zeitleiste. Solange sie an ist, rasten Noten und Clips an der nächsten Linie eines der beiden Raster ein, und **Quantize** tut das auch.
- **Humanize** lockert die gewählten Noten (alle, wenn keine gewählt ist): eine zufällige Verschiebung jedes Anfangs (bis zum Wert **Timing**, in ms, in beide Richtungen) und jeder Velocity (bis zu **Velocity**), dann **Apply**. <kbd>Ctrl</kbd>+<kbd>Z</kbd> nimmt es zurück.
- MIDI-Clips, die auf einer Spur übereinanderliegen, spielen jede Note zwei- oder mehrfach: Der gemeinsame Teil wird rot schraffiert mit einem Abzeichen **×N** gezeigt, und in der Piano Roll hat eine an derselben Stelle doppelt geschriebene Note einen roten Rand und **×N**.
- <kbd>Ctrl</kbd>+<kbd>C</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd> und <kbd>Ctrl</kbd>+<kbd>V</kbd> kopieren, schneiden aus und fügen die gewählten Noten ein, auch in einen anderen Clip. Sie werden am Playhead eingefügt (am linken Rand der Ansicht, wenn der Playhead außerhalb des Clips liegt), auf dem Raster.
- Ein Keyboard links spielt das Instrument der Spur, damit Sie hören, was Sie zeichnen.
- Wenn das Instrument seine Noten benennt (Drums tut das), zeigt das Keyboard die Namen: Kick, Snare und so weiter.
- <kbd>Shift</kbd> + Rad (oder ein seitliches Rad) und die Leiste unten scrollen in der Zeit, das Rad scrollt nach oben und unten, <kbd>Ctrl</kbd> + Rad zoomt.

![Dieselben Noten als Tabulatur.](img/piano-roll-tab.png)

![Dieselben Noten als Partitur.](img/piano-roll-score.png)

**Export to a .mid file** steht im Rechtsklick-Menü eines MIDI-Clips. Mehrere Clips werden als je eine Spur geschrieben, platziert wie im Projekt, mit der Tempo-Map.

**Export the MIDI clips as a score (MusicXML)**, **Save the score as a PDF** und **Print the score** stehen im selben Menü. MusicXML öffnet sich in MuseScore, Sibelius, Finale, Dorico und ähnlichen: ein Part je Clip, mit Systemen, Tonart, Haltebögen, Triolen und Tempo wie in der Notenansicht. Das PDF hat A4-Seiten mit schwarzen Noten auf Weiß (der erste gewählte Clip); **Print the score** schickt dieselben Seiten an den Standarddrucker (dazu braucht es den Befehl `lp` von CUPS). Zum Einlesen eine Datei **.musicxml**, **.xml** oder **.mxl** auf die Timeline ziehen oder **Import** benutzen: jeder Part wird eine MIDI-Spur, auf die Takte des Projekts gelegt, ab der gewählten Stelle (das Tempo der Datei wird nicht übernommen; weicht es ab, wird das gemeldet).

**Export the MIDI clips as a tab (Guitar Pro)**, **Save the tab as a PDF** und **Print the tab** stehen im selben Menü. Die Datei ist eine Guitar-Pro-7/8-Datei (**.gp**): je Clip eine Spur, mit Stimmung, Saiten und Bünden, Haltebögen, Triolen, Tonart, Taktarten und Tempo. Guitar Pro 7 und 8 sowie TuxGuitar lesen sie; Effekte werden mitgeschrieben (Bendings, Slides, Hammer-ons und Pull-offs, Vibrato, Palm Mute, tote und Geisternoten, Flageoletts, Let Ring, Triller, Akzente, Anschläge); Vorschlagsnoten, Tremolo-Picking und Staccato nicht (eine Vorschlagsnote wird zur kurzen Note). Eine **.gp**-Datei, die auf die Timeline gezogen oder mit **Import** geöffnet wird, wird je Spur der Datei zu einer MIDI-Spur, Saiten, Bünde und Stimmung bleiben erhalten; Eine Schlagzeugspur der Datei bekommt das Plugin **Drums**, und ihre Klänge werden zu General-MIDI-Schlagzeugnoten, sie spielt also sofort; Klänge, die unsere Kits nicht haben (meist Percussion), entfallen. Eine Stimmung, die nicht in der Liste steht, wird mit ihren Noten angezeigt. Die älteren **.gp5**, **.gp4**, **.gp3** (auch **.gtp** dieser Versionen) und **.gpx** (Guitar Pro 6) werden ebenfalls gelesen, erkannt am Dateianfang; Guitar Pro 1 und 2 nicht. Wiederholungen und Alternativ-Enden werden ausgespielt, wie sie klingen; Bendings, Slides, Hammer-ons, Vibrato, Palm Mute, tote und Geisternoten, Flageoletts und der Rest bleiben erhalten; **Tab** zeichnet ihre Zeichen, und beim Abspielen werden sie zu dem, was MIDI sagen kann: Bendings und Slides als Pitch Bend (das Instrument muss zwei Halbtöne biegen, wie unsere; ein Bend bewegt den ganzen Akkord mit), Hammer-ons, Pull-offs und Legato-Slides als überlappende Noten (das **Guitar**-Plugin spielt dann sein Hammer-on), tote Noten kurz und leise, Flageoletts eine Oktave und mehr höher, Tremolo-Picking und Triller als wiederholte Noten, Anschläge als leicht versetzte Noten. Der MIDI-Export klingt genauso. Ist das Projekt leer, übernimmt es das Tempo der Datei; sonst behält es sein eigenes und eine Meldung nennt das Tempo der Datei.

# Akkorde

Redwing kann Akkordnamen über die Clips einer Spur schreiben.

![Auf einer Gitarrenspur gefundene Akkordnamen.](img/chords.png)

- Rechtsklick auf einen Spurkopf → **Detect chords**. Audio wird über Basic Pitch gelesen, MIDI aus seinen Noten; Akkorde werden Schlag für Schlag im Projekttempo gesucht, stellen Sie also zuerst das Tempo ein.
- **Remove chords** nimmt sie weg.
- Doppelklicken Sie auf einen Namen, um ihn zu ändern (ein leerer Name entfernt ihn).
- Rechtsklick auf einen Clip → **Add a chord here...** fügt einen von Hand hinzu.

!!! note "Prüfen Sie sie nach Gehör"
    Die Namen sind eine Schätzung. Sauberes, gleichmäßiges Spiel ergibt das beste Ergebnis.

# Rendern

**File → Render mix to WAV, FLAC or MP3** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd>) schreibt das Ergebnis auf die Festplatte. Sie wählen:

- den **Teil**: das ganze Projekt, die Zeitauswahl oder eine Region (eine Region lässt sich auch aus ihrem eigenen Menü rendern);
- das **Format**, nach der Dateiendung: WAV mit 16, 24 oder 32 Bit (Float), FLAC mit 16 oder 24 Bit (verlustfrei und kleiner; aus 32 Bit werden 24) oder MP3;
- die **Abtastrate**: die des Geräts oder eine beliebige gewählte;
- **Stems**: eine Datei pro Spur statt des Mixes.

Ein Fortschrittsfenster erscheint; Sie können abbrechen.

!!! note "MP3 braucht ffmpeg"
    Der MP3-Export nutzt ffmpeg, das separat installiert wird (unter Ubuntu: `sudo apt install ffmpeg`). **Options → General** zeigt, ob Redwing es gefunden hat. Der WAV-Export funktioniert ohne.

# Trouble Spot (Problemstelle)

Dröhnt oder schmerzt etwas im Mix? Halten Sie während der Wiedergabe **H**, so lange Sie es hören (ein kurzes Antippen bedeutet „gerade eben“). Die Wiedergabe stoppt und ein Fenster öffnet sich: das Spektrum dieses Stücks mit bis zu drei hervorstehenden Stellen und für jede eine Karte mit einem Musikernamen dafür (Boom, Mud, Boxy, Honk, Harsh, Sizzle), ihrer Frequenz und den Spuren, aus denen sie stammt, mit ihrem Anteil. Bei gestopptem Projekt wählen Sie ein Stück Zeit und dann **File → Trouble Spot (the time selection)**.

![Trouble Spot: das Spektrum mit drei Stellen und eine Karte für jede.](img/trouble-spot.png)

- Die Schaltfläche **Play** einer Karte (oder ihr Punkt im Spektrum) loopt nur dieses Band des Mixes; die kleine unter einer Spur nur den Anteil dieser Spur daran. Die große über den Karten loopt das ganze Stück. Drücken Sie erneut, um zu stoppen.
- **✂ -4 dB** legt einen glockenförmigen Cut bei dieser Frequenz auf den EQ der Spur. Das Stück wird neu gemessen, und **Before** spielt es, wie es war. **Ctrl+Z** macht den Cut rückgängig.

Die Frequenzen sind Kandidaten, kein Urteil: Auch ein einfacher lauter Ton ragt hervor, lassen Sie also Ihr Ohr entscheiden.

# Mix Doctor und Referenz

**File → Mix doctor** rendert den Master und jede Spur und misst Lautheit (LUFS), Spitzen, Übersteuerung, Phase, DC-Offset und Spektrum und listet dann auf, was falsch aussieht.

- Wählen Sie einen Befund und drücken Sie **Apply**, um ihn zu beheben: eine Fader-Änderung, ein EQ-Cut für eine maskierende Spur oder Marker an den übersteuerten Stellen. Korrekturen lassen sich rückgängig machen.
- **Auto-balance** stellt die Fader aller Spuren auf eine vernünftige Balance bei etwa −14 LUFS und hält die Spitzen unter −1 dB.
- **Compare with a reference…** (auch **File → Compare the mix with a reference song**) misst Ihren Mix gegen einen Song, der Ihnen gefällt, und zeichnet beide Spektren.
- **Match master EQ** fügt dem Master-EQ Glocken-Cuts und -Boosts hinzu, bis das Spektrum Ihres Mixes dem der Referenz nahekommt.
- **Analyse again** misst nach Ihren Änderungen neu.

EQ-Cuts auf einer Spur lassen sich mit **Clear the EQ cuts** in ihrem Spurkopf-Menü entfernen.

# Stems und Audio zu MIDI

Rechtsklick auf einen Audioclip:

- **Separate stems: drums, bass, vocals, other** teilt die Aufnahme in vier Teile. **Separate stems: 6, with guitar and piano** ergibt sechs. Die Teile erscheinen als neue Spuren in einem Ordner, der nach dem Clip benannt ist.
- **Audio to MIDI** schreibt die Noten des Clips auf eine neue MIDI-Spur.

Beides läuft auf Ihrem eigenen Rechner; nichts von Ihrem Audio wird irgendwohin gesendet. Lange Dateien brauchen eine Weile.

!!! note "Das Stem-Modell wird heruntergeladen"
    Das Stem-Modell ist nicht Teil von Redwing. Beim ersten Trennen von Stems lädt Redwing es einmal herunter (110 oder 170 MB, nach `Documents/Redwing/Models`) und prüft es. Dafür wird das Programm `curl` gebraucht, das Windows 10 und neuer mitbringen und das es unter Ubuntu als Paket gibt. Die Gewichte dieses Modells stammen von Metas Demucs, dessen Lizenz dafür nicht klar ist; nutzen Sie die Stem-Trennung daher nur für nicht kommerzielle Arbeit.

# Tonhöheneditor

Für eine Aufnahme von **einer Stimme oder einem Instrument zur Zeit** (Gesang, Solo, Bass) findet Redwing die Noten und lässt jede einzeln bearbeiten, ähnlich wie Melodyne. Doppelklicken Sie auf einen Audioclip oder wählen Sie in seinem Menü **Pitch editor (move single notes)...**. Das untere Panel wechselt zum Tonhöheneditor (er hat einen eigenen Tab und einen Eintrag im Menü View und lässt sich wie die anderen Panels in ein Fenster lösen). Er zeigt ein Tonhöhenraster: Jede gefundene Note ist ein Block, die dünne Linie darüber ist die Tonhöhe, wie sie gesungen wurde. Die waagerechte Achse ist die Zeit des Clips. Der Editor arbeitet mit einer Stimme zur Zeit: Akkorde und dichte Mixe liest er nicht richtig.

![Der Tonhöheneditor: Noten als Blöcke auf einem Tonhöhenraster, Änderungen mit einem Umriss dort, wo die Note war.](img/pitch-editor.png)

**Werkzeug Select** (<kbd>V</kbd>)

- Ein Klick wählt eine Note, <kbd>Umschalt</kbd> oder <kbd>Strg</kbd> erweitern die Auswahl, ein Rechteck über leerem Grund wählt alles, was es berührt. <kbd>Strg</kbd>+<kbd>A</kbd> wählt alles, <kbd>Esc</kbd> hebt die Auswahl auf. Ein Klick auf leeren Grund setzt den Abspielkopf dorthin.
- **Eine Note nach oben oder unten ziehen** verschiebt ihre Tonhöhe; alle gewählten Noten bewegen sich zusammen. Sie rastet auf einer Note der Tonart ein, mit <kbd>Alt</kbd> bewegt sie sich frei. Die Pfeiltasten verschieben die Auswahl um einen Halbton (<kbd>Umschalt</kbd>: eine Oktave). Der Umriss zeigt, wo die Note war.
- **Doppelklick** auf eine Note zieht sie zur nächsten Note der Tonart; ein weiterer Doppelklick setzt sie zurück (und holt auch eine gelöschte Note zurück).
- **Den linken oder rechten Rand** einer Note ziehen, um Anfang oder Ende zu ändern. Eine angrenzende Note folgt dem Rand.
- **Snap** zieht die gewählten Noten (alle, wenn keine gewählt ist) zur nächsten Note der Tonart.

**Key** und **Strength** (zweite Zeile der Leiste) legen fest, wohin Snap und Doppelklick ziehen: einen Grundton und eine Skala (chromatisch, Dur, Moll, Dur- oder Moll-Pentatonik) und wie stark, von 0 bis 100 %. Zeilen außerhalb der Tonart sind abgedunkelt, gezogene Noten rasten auf Noten der Tonart ein. Ist **Audition** an, spielt ein Klick auf eine Note sie ab.

**Werkzeug Split** (<kbd>S</kbd>) schneidet die Note unter dem Zeiger an der Klickstelle in zwei. **Join** (<kbd>J</kbd>) macht aus den gewählten Noten eine. **Delete** (<kbd>Entf</kbd>) schaltet die gewählten Noten stumm (sie bleiben als gestrichelter Block; nochmals löschen holt sie zurück).

**Werkzeug Time** (<kbd>T</kbd>): Ziehen Sie eine Note, um sie zeitlich zu verschieben, oder ihren Rand, um sie zu dehnen. Der Klang um die Note wird gedehnt, damit Platz entsteht; das geschieht mit Stretch-Markern, die Sie danach in der Timeline feinjustieren können. Sind mehrere Noten gewählt, bewegt das Ziehen alle zusammen.

**Regler** wirken auf die gewählten Noten: **Vibrato** (100 % wie gesungen, 0 % gerade, 200 % doppelt so tief), **Tremolo** (dasselbe für die Lautstärkeschwankung), **Drift** (wie viel des langsamen Tonhöhendrifts innerhalb einer Note entfernt wird), **Glide** (wie lange die Note braucht, um von der vorigen Note in ihre Tonhöhe zu gleiten, damit eine verschobene Note nicht springt) und **Gain**. Ein Doppelklick auf einen Regler setzt ihn zurück. **Reset all** verwirft alle Änderungen an den Noten des Clips.

Die Ansicht bewegen Sie mit dem Mausrad (Tonhöhe), <kbd>Umschalt</kbd>+Rad (Zeit), <kbd>Strg</kbd>+Rad (Zeit zoomen), <kbd>Alt</kbd>+Rad (Tonhöhe zoomen) oder durch Ziehen mit der mittleren Taste. Jede Änderung ist ein Rückgängig-Schritt (<kbd>Strg</kbd>+<kbd>Z</kbd>). Das Ergebnis wird im Hintergrund gerechnet, wie beim Dehnen, und spielt mit dem Clip. Verschobene Noten behalten Länge und Vokal (Formanten bleiben erhalten); sehr große Verschiebungen klingen weniger natürlich.

# Fernsteuerung

Skripte und KI-Assistenten können Redwing über eine lokale API steuern. Schalten Sie sie unter **Options → General → Remote control (API)** ein oder starten Sie Redwing mit `--api`. Sie hört nur auf diesem Rechner, braucht das in `api.json` geschriebene Geheimnis und ist standardmäßig aus. Die Methoden sind in `docs/API.md` im Quellcode beschrieben.

# Aussehen und Optionen

- **Theme** steht im Menü View und unter Options → General: **Light** (der Standard, ein sanftes Thema), **Dark** oder **Follow the system theme**, das mit der Hell/Dunkel-Einstellung des Desktops umschaltet, solange Redwing läuft (unter GNOME und Ubuntu: Einstellungen → Erscheinungsbild → Stil).
- **Classic light** und **Classic dark** (View → Theme und Options → General) sind die früheren Light- und Dark-Looks: bläuliche Grautöne, runde helle Regler mit farbigem Bogen, eine Farbe pro Spur und Modul. Das normale Light und Dark sind nur Schwarz, Weiß und Grau, mit einem Satz Bedienelemente für den Host und alle Plugins. Die Farbhinweise in diesem Handbuch (eine eingefrorene Spur in Blau, grüne und rote Power-Schalter, türkise Taktlinien) zeigen sich in Classic und in den Skins; im Standard-Look sind es Graustufen.
- **Skins** ändern nicht nur die Farben, sondern die Bedienelemente selbst: **View → Theme → Vatra** (graues Hardware-Panel, dunkelgraue Regler und Tasten, ein orangefarbener Akzent, LED-Pegelanzeigen), **Lumen** (helles Panel, glänzende schwarze Regler mit Pastellkappe, kleine schwarze Fader-Kappe, leuchtende Tasten), **Linen** (cremefarbenes Papier, weiße Karten, helle Regler mit dünnem bernsteinfarbenem Bogen, haarfeine Fader, pillenförmige Tasten, dünne Linien-Pegelanzeigen), **Ember** (fast schwarz mit dünnen orangen Linien, matte dunkle Regler mit feinem Akzentbogen) und **Porcelain** (weiß und ruhig, weiße Regler mit feinem Punktering, dünne dunkle Linien). Skins haben ihr eigenes Aussehen (Ember ist dunkel, die anderen hell), Dark gilt für sie nicht; Light, Dark oder das Systemthema bringen das sanfte Aussehen zurück. In einem Skin zeigt der Mixer eine dB-Skala neben dem Fader, die Beschriftung **PAN** und Spurnamen in Großbuchstaben, und die virtuelle MIDI-Tastatur füllt die ganze Fensterbreite. Auch die eigenen Plugins von Redwing folgen dem Skin. Die Wahl bleibt zwischen den Starts erhalten.

![Die acht Looks: Light, Dark, Vatra, Lumen, Linen, Ember, Porcelain und Classic light.](img/skins.png)

- Die **Werkzeugleiste** lässt sich kürzen: Sie wählen, welche Schaltflächen erscheinen.
- **Snap to grid** steht im Menü View; halten Sie <kbd>Alt</kbd> beim Ziehen, um es für eine Bewegung zu umgehen. Die Liste **grid** in der Transportleiste legt die Schrittweite der Zeitleiste fest: **1/2**, **1/4**, **1/8**, **1/16**, **1/32** oder **1/64** einer ganzen Note, oder **Auto**, das dem Zoom folgt. Die feinen Linien erscheinen, wenn Sie weit genug hineinzoomen. Die Piano Roll hat eine eigene Liste **grid** mit denselben Schritten.
- **Shortcuts**: die Reaper-Standardwerte, alle frei belegbar unter **Options → Shortcuts**. Sie können eine Taste setzen, eine zweite hinzufügen, eine entfernen, bei einem Befehl zum Standard zurückkehren oder alle zurücksetzen.

# Effekte

Die Effekte von Redwing sind gewöhnliche VST3-Plugins: Fügen Sie sie einer Spur hinzu wie jedes andere Plugin. Jeder hat einen Schalter **POWER**. Zusammen bilden sie ein Gitarren-Rig: Legen Sie ein Gate, einen Drive, **Amp Sim**, **Cab Sim** und die Zeiteffekte auf eine Spur.

![Amp Sim.](img/amp-sim.png)

## Tuner

Ein Stimmgerät mit zwei Modi, gewählt mit **MODE**: **Chromatic** zeigt die nächste Note, **Guitar** zeigt die nächste Saite der mit **TUNING** gewählten Stimmung (Standard, Drop D, Drop C, Half Step Down, Open G, Open D, Open E, Open A, DADGAD). Die Gitarre läuft durch oder wird mit **MUTE** stummgeschaltet.

![Tuner.](img/fx-tuner.png)

## Noise Gate

Macht die Gitarre zwischen den Noten still. Der Schwellwert ist im Signalgraphen eingezeichnet, sodass Sie ihn nach Augenmaß einstellen können.

![Noise Gate.](img/fx-noisegate.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Threshold** | -90 bis 0 dB | -60 dB |
| **Attack** | 0,1 bis 50 ms | 1 ms |
| **Release** | 5 bis 1000 ms | 100 ms |

## Denoiser

Entfernt Hintergrundgeräusche aus einer Stimme: Rauschen, Lüfter, Rechnerbrummen und Raumton.

![Denoiser.](img/fx-denoiser.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Amount** | 0 bis 100 % | 70 % |
| **Mode** | AI oder Classic | AI |

**AI** nutzt [RNNoise](https://gitlab.xiph.org/xiph/rnnoise), ein neuronales Netz, trainiert auf Sprache und Rauschen. **Classic** ist ein spektrales Gate, das dem Rauschteppich von selbst folgt und bei gleichmäßigem Rauschen am besten funktioniert. Die Schaltfläche **Mode** wechselt zwischen beiden. Mehr **Amount** ist sauberer, kann aber die Stimme dünn oder wässrig machen; für Gesang genügen meist 25 bis 30 %.

!!! warning "Monitoring beim Singen"
    Der Denoiser fügt in beiden Modi eine Verzögerung von etwa 30 ms hinzu. Redwing richtet die Spur automatisch aus, aber die Verzögerung ist zu lang, um sich selbst darüber abzuhören: Schalten Sie ihn nach der Aufnahme ein.

## Compressor

Ein Kompressor mit zwei Modi, umgeschaltet mit den Tasten **Simple** und **Full** in der Kopfzeile. Simple ist ein Kompressor im Stil des Dyna Comp mit vier Reglern. Full hat alle Regler, gekoppelte Stereokanäle und einen Sidechain-Eingang. Ein neuer Compressor und einer aus einer älteren Session öffnen in Simple.

### Simple

**Sustain** senkt den Schwellwert und hebt das Verhältnis gleichzeitig, mit automatischem Makeup-Gain. **Blend** mischt den trockenen Klang für parallele Kompression dazu.

![Compressor, Modus Simple.](img/fx-compressor.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Sustain** | 0 bis 10 | 5 |
| **Attack** | 1 bis 50 ms | 1 ms |
| **Level** | -12 bis 12 dB | 0 dB |
| **Blend** | 0 bis 100 % | 100 % |

### Full

Der linke Graph ist die Kennlinie: der Ausgangspegel über dem Eingangspegel. Der rechte zeigt die letzten drei Sekunden: Eingang, Ausgang und die von oben hängende Reduktion mit ihrem größten Wert in dB.

![Compressor, Modus Full.](img/fx-compressor-full.png)

| Regler | Bereich | Standard | Was er tut |
|---|---|---|---|
| **Threshold** | -60 bis 0 dB | -24 dB | Der Pegel, ab dem komprimiert wird. |
| **Ratio** | 1:1 bis ∞:1 | 4:1 | Wie viel vom Pegel über dem Schwellwert weggenommen wird. ∞:1 lässt ihn nach Ablauf von **Attack** nicht darüber. |
| **Attack** | 0,1 bis 200 ms | 5 ms | Wie schnell der Pegel sinkt. |
| **Hold** | 0 bis 500 ms | 20 ms | Wie lange die Reduktion vor dem Release bleibt. |
| **Release** | 10 bis 2000 ms | 150 ms | Wie schnell der Pegel zurückkommt. |
| **Knee** | 0 bis 24 dB | 6 dB | Wie allmählich die Kompression um den Schwellwert einsetzt. |
| **Range** | 0 bis 60 dB | Kein Limit | Wie weit der Pegel höchstens sinkt. Bei 6 dB nie um mehr als 6 dB. |
| **Makeup** | -12 bis 24 dB | 0 dB | Verstärkung nach der Kompression. |
| **Auto Makeup** | Ein/Aus | Aus | Bestimmt das Makeup aus Threshold, Ratio, Knee und Range. Bei **External** ist es 0 dB. |
| **Auto Release** | Ein/Aus | Aus | Der Release folgt dem Signal: kurze Spitzen kommen in etwa 30 ms zurück, eine länger anhaltende Reduktion (etwa 12 dB über 400 ms) in einer Sekunde. **Release** wird dann nicht benutzt. |
| **Mix** | 0 bis 100 % | 100 % | Wie viel komprimierter Klang mit dem trockenen gemischt wird. |
| **Stereo Link** | 0 bis 100 % | 100 % | Bei 100 % sinken beide Kanäle gemeinsam, und das Stereobild bleibt stehen. Bei 0 % arbeitet jeder für sich. |
| **Detector** | Peak, RMS | Peak | Peak erfasst einzelne Schläge, RMS folgt der mittleren Lautheit. |
| **Sidechain** | Internal, External | Internal | Worauf der Detektor hört: auf die Spur selbst oder den Sidechain-Eingang. |
| **High-pass** | Aus, 21 bis 1000 Hz | Aus | Nimmt die Tiefen aus dem, was der Detektor hört, damit sie die Kompression nicht steuern. Der Klang selbst wird nicht gefiltert. |
| **Low-pass** | 1000 bis 20000 Hz | Aus | Nimmt die Höhen aus dem, was der Detektor hört; zusammen mit **High-pass** bleibt ein Band. Der Klang selbst wird nicht gefiltert. |
| **Lookahead** | 0 bis 10 ms | Aus | Verzögert den Klang um so viel, damit die Reduktion vor einer Spitze beginnen kann und der Attack deren Anfang nicht durchlässt. Das Plugin meldet die Verzögerung dem Host, der die anderen Spuren daran ausrichtet. Aus: keine Verzögerung. Simple hat kein Lookahead. |
| **Listen** | Ein/Aus | Aus | Spielt, was der Detektor hört. |

!!! tip "Einen Bass unter der Kick absenken"
    Setzen Sie den Compressor auf die Bassspur, schalten Sie ihn ein und wählen Sie **Full** und **External**. Fügen Sie auf der Kickspur einen Send zum **Sidechain**-Eingang der Bassspur hinzu. Senken Sie **Threshold**, bis der Bass mit jeder Kick leiser wird; die Tiefe bestimmt **Range**, die Rückkehr **Release**.

## De-Esser

Zähmt scharfe *S*- und *Sch*-Laute, indem er ein Band um die gewählte Frequenz absenkt, nur solange es laut ist.

![De-Esser.](img/fx-deesser.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Freq** | 3 bis 10 kHz | 6,5 kHz |
| **Thresh** | -50 bis 0 dB | -28 dB |
| **Range** | 0 bis 20 dB (die größte Absenkung) | 6 dB |

Stellen Sie **Freq** bei Männerstimmen tiefer und bei Frauenstimmen höher ein.

## Leveler

Hebt leise Passagen langsam an und senkt laute auf eine Ziellautheit ab, so wie Sie den Fader von Hand führen würden. In den Pausen steht er still, und er verändert den Charakter einzelner Wörter nicht so wie ein Kompressor.

![Leveler.](img/fx-leveler.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Amount** | 0 bis 100 % (bis zu ±12 dB) | 50 % |

!!! tip "Eine Stimmkette"
    Für Sprache oder Gesang legen Sie diese auf eine Spur, in dieser Reihenfolge: **High Pass**, **Denoiser**, **Noise Gate**, **De-Esser**, ein EQ, **Leveler**, **Compressor**, **Saturator**, **Reverb** oder **Delay**, **Limiter**.

## Vocal Rider

Führt den Gesangsfader für Sie: bringt die Stimme auf einen Zielpegel, aber nicht weiter als der erlaubte Bereich. Unter **Floor** (Pausen, Atmer) steht der Fader still. **Leveler** macht das mit einem Regler; hier stellen Sie jeden Teil selbst ein. Der Balken **RIDE** zeigt, wo der Fader gerade steht.

![Vocal Rider.](img/fx-vocalrider.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Target** | -40 bis -6 dB | -18 dB |
| **Above Music** | -12 bis 12 dB | 0 dB |
| **Range** | 0 bis 12 dB | 6 dB |
| **Speed** | 0 bis 100 % | 50 % |
| **Floor** | -70 bis -20 dB | -45 dB |
| **Output** | -12 bis 12 dB | 0 dB |

**Follow music** hält die Stimme nicht auf einem festen Pegel, sondern um **Above Music** über der Musik; in einem lauten Refrain steigt sie also mit. Senden Sie die Musik ohne die Stimme an den **Sidechain**-Eingang der Gesangsspur. Liegt am Sidechain nichts an, gilt **Target**.

Setzen Sie ihn vor den Kompressor: Der bekommt dann eine gleichmäßige Stimme und muss weniger arbeiten.

## Overdrive

Ein Overdrive im Stil des TS808, mit der Begrenzung in der Rückkopplungsschleife.

![Overdrive.](img/fx-overdrive.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Drive** | 0 bis 10 | 5 |
| **Tone** | 0 bis 10 | 5 |
| **Level** | 0 bis 10 | 5 |

## Amp Sim

Spielt Neural-Amp-Modeler-Captures (NAM) echter Verstärker. **AMP MODEL** wählt den Capture. **Input**, **Bass**, **Low Mid**, **High Mid** und **High** formen den Klang vor dem Modell, **Presence** danach, und **Output** stellt den Pegel ein. Jede `.nam`-Datei in `~/Documents/Redwing/AmpSim` erscheint in der Liste (Unterordner als Untermenüs); jede andere Datei lässt sich mit **Choose file…** laden.

| Regler | Bereich | Standard |
|---|---|---|
| **Input** | -20 bis 20 dB | 0 dB |
| **Bass** | -12 bis 12 dB | 0 dB |
| **Low Mid** | -12 bis 12 dB | 0 dB |
| **High Mid** | -12 bis 12 dB | 0 dB |
| **High** | -12 bis 12 dB | 0 dB |
| **Presence** | -12 bis 12 dB | 0 dB |
| **Output** | -40 bis 12 dB | 0 dB |

## Tube Amp

Ein Gitarrenverstärker, aufgebaut aus seiner Schaltung, nicht aus einer Aufnahme: 12AX7-Verstärkerstufen (eine davon kalt vorgespannt, sodass sie zuerst auf einer Seite begrenzt), der Gain-Regler mit seinem Bright-Kondensator, eine Klangregelung aus Treble/Middle/Bass, die Master-Lautstärke und eine Gegentakt-Endstufe mit Ausgangsübertrager, Lautsprecherlast und Gegenkopplung, die unter Last einbricht. Jedes Bauteil wird Sample für Sample mit der vierfachen Abtastrate berechnet. Er hat keinen Lautsprecher, legen Sie also **Cab Sim** dahinter.

![Tube Amp.](img/fx-tubeamp.png)

**Model** schaltet zwischen vier Verstärkern um, jeder mit den Bauteilwerten eines klassischen High-Gain-Topteils (aus veröffentlichten Schaltplänen übernommen; einige Werte, die sich nicht lesen ließen, sind die üblichen für diese Stufe):

| Modell | Charakter |
|---|---|
| **Brit Lead** | Ein britisches 100-W-Lead-Topteil mit Master-Volume: drei Stufen, der kalte Begrenzer mit unüberbrücktem 10k-Kathodenwiderstand, die Klangregelung mit 33k-Steigung. Reagiert darauf, wie hart Sie spielen. |
| **Cascade** | Ein kaskadiertes amerikanisches Lead-Topteil: vier Stufen, 220k-Anodenlasten, ein sehr kalter 39k-Begrenzer, der Steigungswiderstand bei 47k. Die Endstufe bleibt sauber, die ganze Verzerrung sitzt in der Vorstufe. |
| **Rectified** | Ein Dreikanal-Rectifier-Topteil (der rote Kanal): vier Stufen, große Abschwächer und ein 2-nF-Bright-Kondensator, eine 680-pF-Klangregelung im Fender-Stil. Straff, hoher Gain, am meisten Sag. |
| **Euro Lead** | Ein deutsches High-Gain-Topteil (der Lead-Kanal): vier Stufen mit vollständig überbrückten Kathoden, ein 220-nF-Bass-Kondensator und ein 100k-Steigungswiderstand in der Klangregelung, ein linearer Treble-Poti. Der meiste Gain. |

**Gain** ist die Lautstärke der Vorstufe: Je höher sie ist, desto früher begrenzen die Stufen, und bei niedrigen Einstellungen folgt der Verstärker dem, wie hart Sie spielen. **Master** steuert die Endstufe aus: niedrig ist sauberer Headroom, hoch ist Endstufensättigung. **Presence** leitet die Höhen der Gegenkopplung der Endstufe ab, sodass die Höhen und die Resonanz des Lautsprechers stärker durchkommen. **Input** ist ein Trim für den Pegel, den Ihr Interface liefert (ein leises Signal lässt den Verstärker klingen, als wäre Gain niedriger). Das Umschalten des Modells während des Spielens startet die Schaltung neu, es knackt also.

| Regler | Bereich | Standard |
|---|---|---|
| **Model** | Brit Lead, Cascade, Rectified, Euro Lead | Brit Lead |
| **Input** | -20 bis 20 dB | 0 dB |
| **Gain** | 0 bis 10 | 5 |
| **Bass** | 0 bis 10 | 5 |
| **Middle** | 0 bis 10 | 6 |
| **Treble** | 0 bis 10 | 6 |
| **Presence** | 0 bis 10 | 5 |
| **Master** | 0 bis 10 | 5 |
| **Output** | -40 bis 12 dB | 0 dB |

## Cab Sim

Spielt bis zu zwei Boxen-Impulsantworten gleichzeitig, jede mit eigenem Pegel. **CABINET IR** und **CABINET IR 2** wählen die Impulse; jede WAV-, AIFF- oder FLAC-Datei in `~/Documents/Redwing/CabSim` wird aufgelistet (Unterordner als Untermenüs), und **Choose file…** nimmt jede andere. Nutzen Sie zwei verschiedene Boxen oder Mikrofone und mischen Sie sie mit den Pegeln.

![Cab Sim.](img/fx-cabsim.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Level A** | -24 bis 12 dB | 0 dB |
| **Level B** | -24 bis 12 dB | 0 dB |

## Graphic EQ

Ein grafischer EQ im Stil des GE-7 mit sieben Oktavbändern von 100 Hz bis 6,4 kHz und einem Regler **Level**, mit Live-Spektrum. Jedes Band geht ±15 dB, und jedes Band und der Pegel stehen standardmäßig auf 0 dB.

![Graphic EQ.](img/fx-graphiceq.png)

| Band | Bereich |
|---|---|
| **100 Hz**, **200 Hz**, **400 Hz**, **800 Hz**, **1.6 kHz**, **3.2 kHz**, **6.4 kHz** | −15 bis +15 dB |
| **Level** | −15 bis +15 dB |

## High Pass, Low Pass und Band Pass

Drei Filter mit gezeichneter Frequenzgangkurve.

![High Pass.](img/fx-highpass.png)

![Band Pass.](img/fx-bandpass.png)

| Filter | Frequenzbereich | Standard |
|---|---|---|
| **High Pass** | 20 Hz bis 2 kHz | 80 Hz |
| **Low Pass** | 500 Hz bis 20 kHz | 6 kHz |
| **Band Pass** | 100 Hz bis 5 kHz | 800 Hz |

**Resonance** geht von 0,5 bis 10 (Standard 0,707 und 2 beim Band Pass). **Slope** bei High Pass und Low Pass beträgt 6, 12, 18, 24, 36 oder 48 dB pro Oktave. Sie haben Sidechain-Ducking.

## Bit Crusher

Ein Lo-Fi-Effekt, der die Bittiefe und die Abtastrate verringert.

![Bit Crusher.](img/fx-bitcrusher.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Drive** | 0 bis 24 dB | 0 dB |
| **Bits** | 1 bis 16 | 8 |
| **Rate** | 1000 bis 48000 Hz | 12000 Hz |
| **Mix** | 0 bis 100 % | 100 % |
| **Level** | -12 bis 12 dB | 0 dB |

## Fuzz

Ein Fuzz im Stil des Big Muff mit zwei Begrenzerstufen (vierfach oversampelt).

![Fuzz.](img/fx-fuzz.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Fuzz** | 0 bis 10 | 7 |
| **Tone** | 0 bis 10 | 5 |
| **Level** | 0 bis 10 | 5 |
| **Bias** | 0 bis 10 | 5 |

## Saturator

Sättigung für Wärme und dichtere Obertöne, parallel beigemischt. **Type** wählt den Charakter: **Tube** (asymmetrisch, warm), **Tape** (weich, mit mehr Drive dumpfer) oder **Transistor** (sauber bis zu einer harten Kante). **Tone** kippt den gesättigten Klang dunkler oder heller. Der Pegel bleibt beim Drehen an **Drive** angeglichen, man hört also den Charakter und nicht die Lautstärke.

![Saturator.](img/fx-saturator.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Type** | Tube, Tape, Transistor | Tube |
| **Drive** | 0 bis 100 % | 25 % |
| **Tone** | -100 bis 100 % | 0 % |
| **Mix** | 0 bis 100 % | 50 % |
| **Output** | -12 bis 12 dB | 0 dB |

## Parametric EQ

Vier Bänder: ein Low Shelf, zwei Glockenbänder und ein High Shelf, mit Frequenzgangkurve.

![Parametric EQ.](img/fx-parametriceq.png)

| Band | Frequenzbereich | Standard | Standard-Q |
|---|---|---|---|
| **Low** | 30 bis 400 Hz | 100 Hz | 0,7 |
| **Low Mid** | 100 Hz bis 2 kHz | 400 Hz | 1,0 |
| **High Mid** | 500 Hz bis 8 kHz | 2 kHz | 1,0 |
| **High** | 2 bis 16 kHz | 6 kHz | 0,7 |

Jedes Band hat **Gain** (−15 bis +15 dB), **Freq** und **Q** (0,2 bis 8). **Level** (−12 bis +12 dB) stellt den Ausgang ein.

## Mid-Side EQ

Teilt einen Stereoklang in **Mid** (was beide Kanäle gemeinsam haben: Gesang, Bassdrum, Bass) und **Side** (was sie unterscheidet: Breite von Gitarren, Hall, Becken), entzerrt jeden Teil für sich und setzt sie wieder zusammen. Die Tiefen der Side absenken hält den Bass in der Mitte, die Höhen der Side anheben öffnet eine Gitarrenwand, die Mid dort absenken schafft dem Gesang Platz. Ein Mono-Eingang hat keine Side und kommt als Mid heraus.

![Mid-Side EQ.](img/fx-midsideeq.png)

Jeder der beiden Pfade, **Mid** und **Side**, hat ein Low-Shelf, ein Peak und ein High-Shelf, jeweils mit **Gain** (−15 bis +15 dB) und **Freq**, der Peak zusätzlich mit **Q** (0,2 bis 8), und einen **Level** (−12 bis +12 dB). **Side Level** nach unten macht den Klang schmaler, nach oben breiter. **Mono Below** (20 bis 400 Hz, bei 20 aus) nimmt alles unterhalb dieser Frequenz aus der Side, sodass der Bass in der Mitte bleibt; das Low-Shelf der Side wirkt darüber.

## Spectra EQ

Ein dynamischer 24-Band-EQ auf einer interaktiven Kurve, mit einem Spektrum dahinter. Fügen Sie Bänder auf der Kurve hinzu, ziehen Sie sie und wählen Sie ihren Typ.

![Spectra EQ.](img/fx-spectraeq.png)

| Regler (pro Band) | Bereich | Was er tut |
|---|---|---|
| **On** | | Schaltet das Band ein. |
| **Type** | Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass, Tilt Shelf | Die Form des Bands. |
| **Freq** | 20 Hz bis 20 kHz | Die Mitten- oder Eckfrequenz. |
| **Gain** | −30 bis +30 dB | Wie stark es anhebt oder absenkt. |
| **Q** | 0,1 bis 30 | Die Breite des Bands. |
| **Slope** | 6, 12, 18, 24, 36, 48, 72, 96 dB/Okt. | Die Steilheit der Cuts. |
| **Dynamic** | | Lässt das Band auf den Pegel des Klangs reagieren. |
| **Threshold** | −60 bis 0 dB | Der Pegel, bei dem die dynamische Wirkung beginnt. |
| **Range** | 1 bis 30 dB | Wie weit die Dynamik die Verstärkung des Bands verschiebt. |
| **Attack** | 1 bis 500 ms | Wie schnell es reagiert. |
| **Release** | 10 bis 2000 ms | Wie schnell es loslässt. |
| **Band Sidechain** | | Das Band hört auf den Sidechain-Eingang statt auf das Hauptsignal. |

**Output** (−24 bis +24 dB) stellt den Endpegel ein. Der Spectra EQ hat auch Sidechain-Ducking.

## Chorus und Flanger

Eine schwankende Verzögerungsleitung mit Stereo-Wet-Signal. Der Flanger hat eine kurze Verzögerung und Feedback; der Chorus eine längere Verzögerung und standardmäßig keines.

![Chorus.](img/fx-chorus.png)

![Flanger.](img/fx-flanger.png)

| Regler | Chorus | Flanger |
|---|---|---|
| **Rate** | 0,05 bis 10 Hz (0,8 Hz) | 0,05 bis 10 Hz (0,25 Hz) |
| **Depth** | 0 bis 100 % (50 %) | 0 bis 100 % (70 %) |
| **Delay** | 5 bis 30 ms (12 ms) | 0,3 bis 8 ms (2 ms) |
| **Feedback** | −90 bis +90 % (0 %) | −90 bis +90 % (50 %) |
| **Mix** | 0 bis 100 % (50 %) | 0 bis 100 % (50 %) |

## Doubler

Ein Doppel der Aufnahme für Gesang und Gitarren: zwei Kopien des Klangs, eine nach jeder Seite, jede ein wenig verspätet und mit schwankendem Timing, wie bei einem zweiten Einspielen. Sie liegen unter dem Original, das in der Mitte bleibt. Beide Kopien sind immer verspätet, daher entsteht keine Latenz.

![Doubler.](img/fx-doubler.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Delay** | 10 bis 60 ms | 25 ms |
| **Variation** | 0 bis 100 % | 50 % |
| **Speed** | 0.1 bis 3 Hz | 0.6 Hz |
| **Width** | 0 bis 100 % | 100 % |
| **Mix** | 0 bis 100 % | 50 % |

**Variation** bestimmt, wie weit das Timing jeder Kopie schwankt, **Speed**, wie schnell; bei 0 sind die Kopien einfache Echos. **Width** 0 setzt beide Kopien in die Mitte.

## Phaser

Vier bis zwölf Allpass-Stufen.

![Phaser.](img/fx-phaser.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Rate** | 0,05 bis 5 Hz | 0,5 Hz |
| **Depth** | 0 bis 100 % | 70 % |
| **Feedback** | -90 bis 90 % | 50 % |
| **Stages** | 4, 6, 8, 12 | |
| **Mix** | 0 bis 100 % | 100 % |

## Tremolo

Lautstärkemodulation mit Sinus-, Dreieck- oder Rechteckwelle.

![Tremolo.](img/fx-tremolo.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Rate** | 0,5 bis 30 Hz | 5 Hz |
| **Depth** | 0 bis 100 % | 60 % |
| **Shape** | Sine, Triangle, Square | |

## Ring Mod

Multipliziert die Gitarre mit einem Träger für metallische, glockenartige Klänge.

![Ring Mod.](img/fx-ringmod.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Freq** | 20 bis 5000 Hz | 300 Hz |
| **Wave** | Sine, Square, Saw | |
| **Mix** | 0 bis 100 % | 100 % |
| **Level** | -12 bis 12 dB | 0 dB |

## Auto-Wah

Ein resonanter Bandpass, der dem Spiel folgt: Je härter der Anschlag, desto weiter wandert er von **Bottom** in Richtung **Top** (mit **Down** umgekehrt). **Sensitivity** passt ihn an den Pegel der Gitarre an.

![Auto-Wah.](img/fx-autowah.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Sensitivity** | 0 bis 100 % | 50 % |
| **Attack** | 1 bis 100 ms | 10 ms |
| **Release** | 10 bis 1000 ms | 150 ms |
| **Bottom** | 100 bis 800 Hz | 300 Hz |
| **Top** | 800 bis 5000 Hz | 2200 Hz |
| **Resonance** | 1 bis 12 | 4 |
| **Direction** | Up, Down | Up |
| **Mix** | 0 bis 100 % | 100 % |

## Clipper

Schneidet die Spitzen sofort an einer Obergrenze ab, ohne Attack und Release. Auf einem Drum-Bus nimmt er die Spitzen der Schläge weg, so werden die Drums lauter, ohne wie bei einem Limiter zu pumpen. **Softness** biegt die Kurve schon unter der Obergrenze: 0 % ist hartes Clipping, höhere Werte sind runder und setzen früher ein.

![Clipper.](img/fx-clipper.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Drive** | 0 bis 24 dB | 0 dB |
| **Ceiling** | -24 bis 0 dB | -1 dB |
| **Softness** | 0 bis 100 % | 25 % |
| **Output** | -12 bis 12 dB | 0 dB |

Der Clipper arbeitet mit vierfacher Abtastrate, damit er sauber bleibt. **CUT** zeigt, wie viel von den Spitzen abgeschnitten wird. **Match level** nimmt den Drive am Ausgang wieder zurück, damit Sie den Klang und nicht die Lautstärke vergleichen.

## Limiter

Ein Brickwall-Limiter mit 1 ms Lookahead.

![Limiter.](img/fx-limiter.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Input** | 0 bis 24 dB | 0 dB |
| **Ceiling** | -12 bis 0 dB | -1 dB |
| **Release** | 10 bis 1000 ms | 100 ms |

## Multiband Comp

Drei Bänder, getrennt mit Linkwitz-Riley-Weichen. Jedes Band hat sein eigenes **Threshold** (−60 bis 0 dB, Standard −24), **Ratio** (1 bis 20, Standard 4:1) und **Gain** (−12 bis +12 dB).

![Multiband Comp.](img/fx-multiband.png)

| Regler | Bereich | Standard |
|---|---|---|
| Weiche **Low / Mid** | 60 bis 800 Hz | 200 Hz |
| Weiche **Mid / High** | 800 Hz bis 8 kHz | 2,5 kHz |
| **Attack** | 0,5 bis 100 ms | 10 ms |
| **Release** | 20 bis 1000 ms | 150 ms |
| **Output** | −12 bis +12 dB | 0 dB |

## Harmonizer

Fügt eine in der Tonhöhe verschobene Kopie der Gitarre hinzu (mit einem Phasenvocoder) und mischt sie mit der trockenen Gitarre.

![Harmonizer.](img/fx-harmonizer.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Shift** | −12 bis +12 Halbtöne | +12 |
| **Level** | 0 bis 100 % | 50 % |
| **Dry** | 0 bis 100 % | 100 % |

## Delay

Ein Delay im analogen Stil: Der Regler **Tone** dunkelt die Wiederholungen in der Rückkopplungsschleife ab. Wenn Sie **Time** beim Spielen ändern, wandert die Tonhöhe, wie bei einem Band.

![Delay.](img/fx-delay.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Time** | 20 bis 2000 ms | 400 ms |
| **Feedback** | 0 bis 95 % | 35 % |
| **Tone** | 0 bis 10 | 6 |
| **Mix** | 0 bis 100 % | 35 % |
| **Ping-Pong** | Off / On | Off |
| **Sync** | Off / On | Off |
| **Note** | 1/1, 1/2, 1/2., 1/4, 1/4., 1/4T, 1/8, 1/8., 1/8T, 1/16, 1/16., 1/16T | 1/4. |

Bei eingeschaltetem **Sync** folgt die Zeit dem Tempo (in Redwing dem Projekttempo) im gewählten Notenwert. Es gibt auch ein Tap-Tempo.

## Reverb

Ein Stereo-Hall.

![Reverb.](img/fx-reverb.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Decay** | 0 bis 10 | 5 |
| **Tone** | 0 bis 10 | 5 |
| **Mix** | 0 bis 10 | 3 |

## Shimmer

Ein Hall, dessen Ausklang eine Oktave nach oben verschoben und zurückgespeist wird, für gläserne, aufsteigende Pads.

![Shimmer.](img/fx-shimmer.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Decay** | 0 bis 10 | 6 |
| **Shimmer** | 0 bis 10 | 5 |
| **Tone** | 0 bis 10 | 6 |
| **Mix** | 0 bis 10 | 4 |

## Pitch Correction

Zieht einen gesungenen Ton auf die nächste Note der Tonart. Für **jeweils eine Stimme**: Akkorde und mehrere Sänger auf einer Spur werden nicht korrigiert.

![Pitch Correction.](img/fx-pitchcorrection.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Key** | C bis B | C |
| **Scale** | Chromatic (jeder Halbton), Major, Minor (natürlich) | Chromatic |
| **Speed** | 0 bis 400 ms: wie schnell die Tonhöhe gezogen wird | 40 ms |
| **Amount** | 0 bis 100 %: wie weit sie gezogen wird | 100 % |
| **Voice** | Bass, Baritone, Tenor, Alto, Soprano: wer singt | Bass |

**Voice** legt den tiefsten Ton fest, den das Plugin hört: Je höher die Stimme, desto kürzer die Verzögerung. Ein tieferer Ton läuft unkorrigiert durch.

| Stimme | Tiefster gehörter Ton | Verzögerung |
|---|---|---|
| **Bass** | 75 Hz (etwa D2) | 29 ms |
| **Baritone** | 95 Hz (F#2) | 23 ms |
| **Tenor** | 125 Hz (B2) | 18 ms |
| **Alto** | 170 Hz (F3) | 13 ms |
| **Soprano** | 240 Hz (B3) | 9 ms |

Die große Anzeige zeigt die Note, auf die die Stimme gezogen wird, und wie weit sie davon entfernt war, in Cent.

- Für ein natürliches Ergebnis lassen Sie **Speed** bei 40 bis 150 ms: Vibrato und Glissandi zwischen Noten bleiben erhalten.
- **Speed** 0 ergibt den harten, robotischen Effekt.
- Wenn Sie die Tonart des Songs kennen, stellen Sie sie mit **Major** oder **Minor** ein: Noten außerhalb davon werden dann nie gewählt.

Es hört Tonhöhen bis 1000 Hz. Konsonanten, Atemgeräusche und Stille laufen unverändert durch. Redwing richtet die Verzögerung bei der Wiedergabe aus. Um sich beim Singen selbst darüber abzuhören, wählen Sie die höchste **Voice**, die Ihren tiefsten Ton noch abdeckt, und halten Sie den Puffer der Soundkarte klein.

## Utility

Die kleinen Aufgaben auf jeder Spur oder jedem Bus.

![Utility.](img/fx-utility.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Gain** | -24 bis +24 dB | 0 dB |
| **Width** | 0 bis 200 % (0 ist Mono, 100 lässt es, wie es ist) | 100 % |
| **Balance** | -100 (nur links) bis 100 (nur rechts) | 0 |
| **Mono** | an oder aus | aus |
| **Invert L**, **Invert R** | kehren die Phase einer Seite um | aus |

Die Phase wird vor Width und Mono invertiert, sodass Sie eine gegenphasige Aufnahme reparieren und dann auf Mono zusammenfalten können.

## Imager

Die Stereobreite von Bässen, Mitten und Höhen, jede für sich. 0 % ist mono, 100 % lässt das Band unverändert, 200 % verdoppelt das Seitensignal. Ein üblicher Anfang: Bässe schmal, Höhen breiter. Die Monosumme ändert sich bei keiner Breite.

![Imager.](img/fx-imager.png)

| Regler | Bereich | Standard |
|---|---|---|
| **Low Width** | 0 bis 200 % | 100 % |
| **Mid Width** | 0 bis 200 % | 100 % |
| **High Width** | 0 bis 200 % | 100 % |
| **Low / Mid** | 40 bis 800 Hz | 150 Hz |
| **Mid / High** | 1000 bis 12000 Hz | 4000 Hz |

**Solo** unter einem Breitenregler spielt nur dieses Band; das hilft beim Einstellen der Übergangsfrequenzen. Ein zweiter Klick holt die anderen zurück.

**CORRELATION** nahe +1 ist fast mono, 0 ist sehr breit; unter 0 verschwindet ein großer Teil des Klangs bei Mono-Wiedergabe. Bei einer Mono-Aufnahme gibt es nichts zu verbreitern: Setzen Sie zuerst **Doubler** ein.

## Meter

Zeigt, wie laut eine Spur, ein Bus oder der Master ist, ohne den Klang zu verändern.

![Meter.](img/fx-meter.png)

- **Momentary** (die letzten 400 ms), **Short term** (die letzten 3 s) und **Integrated** (alles seit dem letzten Reset, Pausen ausgenommen) Lautheit in LUFS, wie in ITU-R BS.1770.
- **True peak** in dBTP: die höchste Spitze seit dem letzten Reset, einschließlich Spitzen zwischen den Samples.
- **Spectrum**: die Frequenzen von 20 Hz bis 20 kHz.

**Reset** startet die integrierte Lautheit und den True Peak neu: Drücken Sie es und spielen Sie dann den Teil ab, den Sie messen wollen. Legen Sie den Meter ans Ende der Kette, um zu messen, was aus ihr herauskommt.

## Sidechain-Ducking

Manche Effekte haben einen Bereich **Ducking** zur Verwendung mit einem Sidechain-Eingang (wenn der Host einen bereitstellt). Solange das Sidechain-Signal laut ist, blendet der Effekt zum trockenen Klang über.

| Regler | Bereich | Was er tut |
|---|---|---|
| **Duck** | 0 bis 100 % | Wie stark der Effekt weggenommen wird. 0 ist aus. |
| **Duck Threshold** | −60 bis 0 dB | Der Sidechain-Pegel, bei dem das Ducking beginnt. |
| **Duck Attack** | 1 bis 200 ms | Wie schnell es abgesenkt wird. |
| **Duck Release** | 10 bis 1000 ms | Wie schnell es zurückkommt. |

Die Filter High Pass, Low Pass und Band Pass und die EQs Graphic, Parametric und Spectra haben Ducking.

Auch der **Compressor** im Modus Full hat einen Sidechain-Eingang: Dort macht der Sidechain den Klang leiser, statt einen Effekt auszublenden. Siehe [Compressor](#compressor).

## Stereo

Die EQs und die Filter arbeiten in Stereo. Die Dynamik-Plugins (Gate, Kompressor, Limiter, Multiband-Kompressor), der Denoiser, De-Esser, Leveler und Saturator bearbeiten jeden Kanal. Utility und Meter arbeiten ebenfalls in Stereo. Die anderen Effekte summieren ihren Eingang zu Mono und liefern ein Stereo-Ergebnis.

Amp-Modelle (`.nam`) und Boxen-Impulsantworten sind nicht enthalten: Legen Sie Ihre eigenen in `~/Documents/Redwing/AmpSim` und `~/Documents/Redwing/CabSim` ab. Unterordner werden zu Untermenüs.

# Synth

Synth ist ein hybrider Software-Synthesizer. Er hat einen siebenstimmigen Supersaw, einen Wavetable-Oszillator, zwei Filter, eine Modulationsmatrix, die Sie einfach durch Ziehen einrichten, einen Step-Arpeggiator und ein Trance-Gate. Fügen Sie ihn einer MIDI-Spur hinzu, schalten Sie die Spur scharf und spielen Sie.

![Die Seite SYNTH: zwei Oszillatoren, zwei Filter, die Hüllkurve, die Bereiche Voice und Master.](img/synth.png)

### Die Highlights

- **133 Werkspresets**, darunter 23 Industrial und 45 Metal, Metalcore und Punk: Leads, Pads, Bässe, Keys, Plucks und Effekte. Öffnen Sie den Preset-Browser und finden Sie in einer Minute einen Klang.
- **Ein Klang, den Sie mit den Händen bewegen.** Nehmen Sie eine Quelle (einen LFO, eine Hüllkurve, Velocity, ein Makro) und ziehen Sie sie auf einen Regler. Um den Regler erscheint ein Ring in der Farbe der Quelle und zeigt die Tiefe.
- **Wavetables ohne Kompromisse.** 29 fertige Tabellen; Ihre eigenen WAV-Dateien im Serum-/Vital-Format ziehen Sie einfach in das Fenster. Jeder Frame wird für jede Oktave aufbereitet, sodass hohe Töne kein Aliasing haben.
- **Ein Arpeggiator für ungewöhnliche Metren.** 16 Schritte, jeder mit Pause, Akzent, Bindung und Transposition: 7/8 und 13/16 sind in einer Minute programmiert.
- **Moderne Funktionen.** MPE, Scala-Mikrostimmung, bis zu 32 Stimmen, ein Modus High quality mit Oversampling, Undo und Redo, A/B-Vergleich und MIDI Learn an jedem Regler.
- **Sie sehen, was geschieht.** Die Form der Oszillatoren, die Hüllkurven, die bewegten LFOs, ein Oszilloskop und ein Spektrum.

## Das Fenster bedienen

Das Fenster hat vier Seiten, oben links gewählt: **SYNTH** (die Klangquelle), **MOD** (Modulation), **ARP** (Arpeggiator und Gate) und **FX** (Effekte). Die Leiste oben enthält:

- die **Preset-Leiste**: Pfeile zum Durchschalten der Presets, den Namen (ein Klick darauf öffnet den Browser) und **Save**;
- **Undo** und **Redo**;
- die Speicher **A** und **B** und **A → B**, um den aktuellen Klang in den anderen Speicher zu kopieren, sodass Sie zwei Varianten vergleichen können;
- das **Tempo** (wird genutzt, wenn es kein Host-Tempo gibt).

Unten befinden sich die **Leiste der Modulationsquellen** und ein **Keyboard**.

**Regler:**

- **Ziehen** Sie einen Regler nach oben oder unten, um ihn zu ändern, oder nutzen Sie das **Mausrad**.
- Halten Sie <kbd>Shift</kbd> für zehnmal feinere Kontrolle.
- **Klicken Sie auf einen Regler** (oder auf den Wert darunter), um einen genauen Wert einzutippen.
- **Doppelklick** setzt den Regler auf seinen Standardwert zurück.
- **Rechtsklick** auf einen Regler bietet **MIDI learn**: Wählen Sie es und bewegen Sie dann einen Regler an Ihrem Controller. Die gelernte Controller-Nummer steht im Label.
- Fenstergröße: Ziehen Sie die Fensterecke, von 70 % bis 300 %.

Schritt- und Pfeilfelder (wie *Octave*, *Semi*, *Unison*) ändern sich durch Klick auf ihre linke oder rechte Hälfte, durch Ziehen oder mit dem Rad. Alles ändert sich weich, ohne Knacken, auch unter Automation.

## Presets

133 Werkspresets: **Industrial** (23), **Metal** (15), **Metalcore** (15), **Punk** (15), **Lead** (13), **Pad** (12), **Bass** (12), **Keys** (10), **Pluck** (9), **FX** (8) und **Init**.

![Der Preset-Browser: Suche, Kategorien und Favoriten.](img/synth-browser.png)

Klicken Sie auf den Preset-Namen, um den **Browser** zu öffnen. Tippen Sie in das Suchfeld, um ein Preset nach Name oder Kategorie zu finden, markieren Sie Favoriten mit dem Stern und zeigen Sie nur diese mit **Favourites**. Klicken Sie ein Preset an, um es zu laden; **Close** führt zur vorherigen Seite zurück.

**Save** speichert Ihr eigenes Preset. Wählen Sie einen Namen und eine Kategorie; es wird nach `~/Documents/Redwing/Synth/Presets/<Category>/` geschrieben und erscheint im Browser. Ein Preset merkt sich jeden Regler, die Modulation, den Arpeggiator und die Effekte (aber nicht das Tempo, MPE oder die Stimmung, die zum Projekt gehören).

!!! tip "Vergleichen mit A/B"
    Machen Sie eine Änderung, bei der Sie unsicher sind, kopieren Sie den Klang mit **A → B**, feilen Sie in B weiter und wechseln Sie zwischen A und B, während ein Akkord gehalten wird, um zu hören, welcher besser ist.

## Die Seite SYNTH

### Oszillatoren

Es gibt zwei Oszillatoren. Jeder kann eine **Saw**-, **Square**-, **Triangle**- oder **Sine**-Welle sein (PolyBLEP, ohne Aliasing) oder ein **Wavetable**.

| Regler | Was er tut |
|---|---|
| **Octave**, **Semi** | Die Tonhöhe des Oszillators in Oktaven und Halbtönen. |
| **Unison** | Bis zu 7 Stimmen pro Oszillator, zusammen gespielt und leicht verstimmt. |
| **Detune** | Wie weit die Unison-Stimmen auseinandergezogen werden. |
| **Level** | Der Pegel des Oszillators. |
| **Position** | Bei Wavetables: wo in der Tabelle der Oszillator spielt. Funktioniert bei den anderen Formen auch als einfacher Regler. |
| **Table** | Wählt den Wavetable (siehe unten). |
| **Free / Sync** (Osc 2) | **Sync** synchronisiert Oszillator 2 hart auf Oszillator 1, wobei der Sprung geglättet wird, um Aliasing zu verringern. |
| **FM** (Osc 2) | Phasenmodulation von Oszillator 2 durch Oszillator 1. |

Die Anzeige neben jedem Oszillator zeigt seine Wellenform oder den aktuellen Frame des Wavetables.

### Sub und Noise

**Sub** ist eine Sinuswelle eine Oktave tiefer, und **Noise** ist weißes Rauschen. Beide werden mit eigenem Pegel beigemischt.

### Wavetables

Sieben Tabellen sind im Programm eingebaut (Classic, Pulse, Sync, Vocal, Fold, Drawbar, Steps). Zweiundzwanzig weitere sind Werkstabellen aus Single-Cycle-Wellen der Sammlung [AKWF](https://github.com/KristofferKarlAxelEkstrand/AKWF-FREE) (CC0): Bowed, Choir, FM Spectra, Tonewheel, Tines, Pickup, Low Wire, Chip, Overdrive, Reeds und andere.

Der Regler **Position** bewegt sich weich durch die Frames der Tabelle. Jeder Frame wird für jede Oktave aufbereitet, sodass hohe Töne kein Aliasing haben. Die große Anzeige zeigt die Frames in der Tiefe gestaffelt, der aktuelle ist hervorgehoben; Sie können die Position auch mit der Maus direkt auf der Anzeige ziehen.

**Ihre eigenen Tabellen.** Nutzen Sie WAV-Dateien im Serum-/Vital-Layout (Frames von 2048 Samples). Legen Sie sie in `~/Documents/Redwing/Synth/Wavetables/` ab, dann erscheinen sie in der Liste, oder wählen Sie **Load file…**, um eine beliebige WAV zu öffnen, oder ziehen Sie einfach eine WAV aus Ihrem Dateimanager auf die Liste **Table**. Presets und Projekte merken sich die Datei.

### Filter

**Filter 1** hat die Typen **LP**, **HP**, **BP** (12 dB pro Oktave), **LP24** (eine 24-dB-Kaskade), **HP24** und **Notch**, mit **Cutoff**, **Resonance**, **Env** (wie stark die Filterhüllkurve den Cutoff öffnet) und **Drive** vor dem Filter. **Filter 2** hat dieselben Typen plus **Off**, mit eigenem Cutoff und eigener Resonanz, und arbeitet **Serial** (nach Filter 1) oder **Parallel** (neben ihm). Der orange Ring um den Cutoff zeigt den Betrag der Hüllkurve.

### Hüllkurve

Eine ADSR-Sektion mit drei Reitern: **AMP** (die Lautstärke), **FILTER** und **MOD** (eine freie Hüllkurve für die Mod-Matrix). **Attack**, **Decay**, **Sustain** und **Release** sind die üblichen vier; **Curve** biegt die Segmente von geraden Linien zu einer Exponentialform (ein schneller Anschlag und ein langer Ausklang). Die Anzeige rechts zeichnet die Hüllkurve.

### Voice

- **Poly**, **Mono** und **Leg** (Legato) sind die Spielmodi; **Glide** gleitet zwischen Noten.
- **Bend Range** legt den Bereich des Pitch-Bend-Rads fest, 0–24 Halbtöne.
- **Voices** legt die Polyphonie fest, bis zu 32. Eine gestohlene Stimme wird nicht abgeschnitten: Sie gleitet zur neuen Note.

### Master

- **Velocity** bestimmt, wie stark die Anschlagstärke den Klang beeinflusst.
- **Width** stellt die Stereobreite ein, **Volume** den Ausgangspegel.
- Qualität **Normal / High**: High lässt die Stimmen mit doppelter Abtastrate laufen, mit weniger Aliasing durch FM, Sync und Resonanz, bei etwa doppelter CPU-Last.
- **MPE** (untere Zone): Jede Note hat ihr eigenes Pitch Bend (48 Halbtöne), Druck und Timbre (CC 74, eine Quelle in der Matrix).
- **Tuning**: 12-TET oder eine Scala-Skala. Legen Sie `.scl`-Dateien (mit einer gleichnamigen `.kbm`, falls vorhanden) in `~/Documents/Redwing/Synth/Tunings/` ab. MPE und Stimmung gehören zum Projekt, nicht zu den Presets.

## Die Seite MOD

![Die Seite MOD: zwei LFOs, vier Makros und die Matrix mit 8 Slots.](img/synth-mod.png)

### LFOs

Es gibt zwei LFOs mit den Formen Sinus, Dreieck, Sägezahn, Rechteck und Sample-and-Hold.

| Regler | Was er tut |
|---|---|
| **Rate** | Die Geschwindigkeit in Hertz oder bei Synchronisierung in Notenwerten. |
| **Amount** (LFO 1) | Ein direkter Betrag auf den **Cutoff** oder die **Pitch**, gewählt mit den Schaltflächen unter den Formen. LFO 2 arbeitet nur über die Matrix. |
| **Phase** | Wo in seinem Zyklus der LFO startet. |
| **Delay** | Der LFO blendet so lange nach dem Notenbeginn ein. |
| **Free / Sync** | Sync folgt dem Host-Tempo, mit Notenwerten von 4 Takten bis 1/32, einschließlich punktierter und Triolen. |
| **Retrig / Free** | **Retrig** startet den Zyklus bei jeder Note neu; **Free** lässt einen Zyklus für alle Stimmen laufen (bei Synchronisierung auf dem Schlag). |

### Makros

Vier **Makro**-Regler sind Quellen für die Matrix: Ein Regler kann mehrere Parameter gleichzeitig bewegen.

### Modulation durch Ziehen

Die Leiste über dem Keyboard listet die **Modulationsquellen** auf: LFO 1, LFO 2, Filter Env, Amp Env, Velocity, Wheel, Pressure, Key, Random, Macro 1–4, Mod Env und Timbre. **Ziehen Sie eine Quelle mit der Maus auf einen beliebigen Regler.** Um den Regler erscheint ein Ring in der Farbe der Quelle und zeigt Tiefe und Richtung; mit einem kleinen Punkt daneben ändern Sie die Tiefe durch Ziehen nach oben oder unten, und ein Doppelklick entfernt die Verbindung.

### Die Mod-Matrix

Dieselben Verbindungen stehen in der **Mod-Matrix**: acht Slots, jeder mit einer Quelle, einem Ziel und einem Betragsregler von −1 bis +1. Zu den Quellen gehören Aftertouch, die Tonhöhe der Note und eine Zufallszahl pro Note. Zu den Zielen gehören Tonhöhe, Pegel, Wavetable-Position, Detune, FM, Sub, Noise, Cutoff und Resonanz beider Filter, Drive, Lautstärke, Pan und LFO-Geschwindigkeit.

!!! note "Ein schneller Weg zum Lernen"
    Laden Sie ein Preset, das Ihnen gefällt, und sehen Sie sich die Matrix auf dieser Seite an: Sie zeigt genau, wie sich der Klang bewegt.

## Die Seite ARP

![Die Seite ARP: Arpeggiator, Schrittraster und das Trance-Gate.](img/synth-arp.png)

### Arpeggiator

Schalten Sie den Arpeggiator **On** und halten Sie einen Akkord. Die Richtung kann **Up**, **Down**, **U/D** (auf und ab) oder **Rnd** sein; **Octaves** dehnt das Muster über 1 bis 3 Oktaven aus; **Rate** legt den Notenwert fest, an das Host-Tempo gekoppelt; **Length** legt fest, wie lange jede Note klingt. **Latch** spielt weiter, nachdem Sie die Tasten losgelassen haben, und ein neuer Akkord ersetzt den alten.

### Schrittraster

Die 16 **Schritte** sind das Muster. Klicken Sie auf einen Schritt, um ihn durch **rest**, **note**, **accent** und **tie** zu schalten (eine Bindung verbindet ihn mit dem vorigen Schritt). Die Zahl unter jedem Schritt ist seine **Transposition** in Halbtönen, von −12 bis +12. **Steps** legt die Musterlänge fest, von 1 bis 16, sodass ungerade Metren wie 7/8 oder 13/16 leicht zu programmieren sind.

### Trance-Gate

Das **Gate** zerhackt den Klang rhythmisch. Wählen Sie ein **Pattern** (**Straight**, **Gallop**, **Offbeat**, **3-3-2**, **Stutter**) und eine **Rate**; **Depth** legt fest, wie tief das Gate schließt (0 ist aus).

Die Grafik **output level** darunter zeigt die letzten drei Sekunden des Ausgangs, sodass Sie sehen, wie Arpeggiator, Gate und Hüllkurven den Klang formen.

## Die Seite FX

![Die Seite FX: die Effektkette, ein Oszilloskop und ein Spektrum.](img/synth-fx.png)

Die Effekte laufen in dieser Reihenfolge: **DIST → GATE → MOD FX → DELAY → REVERB → EQ → COMP → LIMITER**.

| Effekt | Was er tut |
|---|---|
| **DIST** | **Off**, **Drive**, **Clip** (mit 4× Oversampling) oder **Crush**. **Amount** und **Tone**. |
| **MOD FX** | **Chorus**, **Flanger** oder **Phaser** mit **Rate**, **Depth** und **Mix**. |
| **LIMITER** | Ein Sicherheits-Limiter am Ausgang, standardmäßig **On**. |
| **DELAY** | **Sync** (Notenwerte aus dem Host-Tempo) oder **Time** (Millisekunden). **Feedback**, **Tone** (dunkelt die Wiederholungen ab), der Betrag (**Delay**) und **Stereo** oder **Ping-Pong**. Eine Änderung der Zeit gleitet, wie bei einem Bandecho. |
| **REVERB** | Ein Hall auf einem Feedback-Delay-Netzwerk: **Pre-Delay**, **Size**, **Decay**, **Damping**, **Width** und der Betrag (**Reverb**). |
| **EQ** | Drei Bänder: **Low**, ein Band **Mid** mit seiner **Mid Freq** und **High**. |
| **COMPRESSOR** | **Off/On**, **Threshold**, **Ratio**, **Attack**, **Release** und **Gain**. |

Das **Oszilloskop** und das **Spektrum** unten zeigen den Ausgang, während Sie spielen.

## Klangtipps

- **Fette Leads.** Nehmen Sie Unison 7 auf Oszillator 1 mit mäßigem Detune, einen zweiten Oszillator eine Oktave tiefer und etwas **Sub**.
- **Bewegung in einem Pad.** Ziehen Sie LFO 2 (langsam) auf die Wavetable-**Position** und den **Cutoff** und lassen Sie sein **Delay** lang, damit die Bewegung erst nach dem Akkordbeginn einsetzt.
- **Ausdruck.** Ziehen Sie **Wheel** oder **Pressure** auf den Cutoff für Spielkontrolle; **Velocity** auf die Lautstärke für Dynamik.
- **Rhythmus.** Schalten Sie den Arpeggiator ein, setzen Sie **Latch** und ändern Sie **Steps** auf 7 oder 13 für ein ungerades Metrum.
- **CPU sparen.** Senken Sie **Voices**, lassen Sie **Quality** auf Normal und nutzen Sie weniger Unison-Stimmen.

# Drums

Drums ist ein Multi-Mikrofon-Drum-Sampler. Er ist für das gemacht, was ein Gitarrist zu Hause braucht: ein glaubwürdiges Kit, einen Groove, der schon wie eine Band klingt, und einen Mixer, für den Sie das Plugin nicht verlassen müssen. Laden Sie ein Kit, ziehen Sie einen Groove auf eine Spur, nehmen Sie Ihre Gitarre darüber auf.

![Die Seite KIT. Klicken Sie auf eine beliebige Trommel, um sie zu spielen.](img/drums-kit.png)

### Was ihn echt klingen lässt

- **Ein Kit, das gespielt wird, keine ausgelösten Samples.** Jeder Schlag wurde auf allen Mikrofonen gleichzeitig aufgenommen. Drums wählt den Schlag nach Velocity mit etwas Zufall und spielt nie zweimal hintereinander denselben, und die Hi-Hat würgt sich selbst ab.
- **150 Grooves in 9 Stilen**, mit Tom-Fills alle 4 oder 8 Takte. Ziehen Sie einen als MIDI auf eine Spur und schreiben Sie Ihr Riff darum.
- **Ein vollständiger Mixer im Inneren**: EQ, Kompressor, Pan, Mute, Solo und Polarität für jedes Mikrofon, ein eigener Ausgang für jedes, und ein Glue-Buskompressor.
- **Bauen Sie Ihr eigenes Kit.** Ersetzen Sie jede Trommel durch eine aus einem anderen installierten Kit; Mixer und Routing bleiben, wie sie waren.
- **Spielt das MIDI, das Sie schon haben**, mit Drum-Maps für Superior Drummer 3, Steven Slate Drums 5 und MT Power Drum Kit 2.

Die Kits sind groß: Das wichtigste, CrocellKit, belegt mehrere Gigabyte Speicher (weniger bei 16 Bit, siehe *Settings*). Ein Rechner mit 16 GB Speicher wird empfohlen.

## Kits beschaffen

Kits sind nicht Teil von Redwing, weil sie Gigabytes groß sind. **MENU → Download kits…** lädt diese kostenlosen DrumGizmo-Kits in Ihren Kit-Ordner; ein abgebrochener Download wird beim nächsten Mal fortgesetzt.

| Kit | Größe | Hinweise |
|---|---|---|
| **CrocellKit** | 5,6 GB | Ein vollständiges, vielseitiges Rock-Kit mit 27 Instrumenten. |
| **DRSKit** | 2,8 GB | |
| **MuldjordKit** | 2,5 GB | |
| **The Aasimonster** | 2,4 GB | |

Sie können dort auch ein Kit von Hand entpacken: Jedes Kit kommt in einen eigenen Ordner mit seiner drumkit-XML-Datei oder seinen SFZ-Dateien. Drums liest das DrumGizmo-Kit-Format und SFZ-Kits (Velocity-Layer, Round Robin, Velocity-Gain). Manche Kits haben „Trigger“-Kanäle; sie starten stummgeschaltet.

## Das Fenster Drums

Drums hat vier Seiten, gewählt mit den Schaltflächen oben: **KIT**, **MIXER**, **GROOVES** und **MAP**. Die Kopfzeile enthält außerdem:

- **MENU**: *Settings…*, *Download kits…*, *Export .drumpack pack…*, *Open kits folder…* und *Window size…*.
- Die **Kit-Liste**: jedes Kit, das in Ihrem Kit-Ordner gefunden wurde. Die Zeile daneben zeigt, was geladen ist (zum Beispiel „CrocellKit, 27 instruments, 6.18 GB“).
- **SAVE**: speichert, was gerade spielt, als eigenes Kit, mit seinen getauschten Trommeln, dem Mixer und dem Feel. Es erscheint dann in der Kit-Liste unter *My Kits*.

Das Fenster lässt sich von 60 % bis 300 % skalieren: Ziehen Sie seine Ecke oder nutzen Sie **MENU → Window size…**. Die Regler verhalten sich überall gleich: **Ziehen** nach oben oder unten, <kbd>Shift</kbd> halten für zehnmal feinere Kontrolle, das **Rad** nutzen, **Doppelklick** zum Zurücksetzen, und ein Klick auf einen Regler zum Eintippen seines Werts.

## Die Seite KIT

Die Seite KIT zeigt das Kit als echtes Schlagzeug gezeichnet. **Klicken Sie auf eine Trommel oder ein Becken, um es zu spielen** (halten Sie <kbd>Shift</kbd>, um es leise zu spielen). Per MIDI eintreffende Schläge lassen die Teile aufleuchten, sodass Sie sehen, was gespielt wird.

### Das Panel PIECE

Klicken Sie auf ein Teil, und das Panel **PIECE** rechts zeigt seinen Namen und seine Artikulationen: Bei der Snare sind das *Hit*, *Rest*, *Rim* und *Rim Shot*, jeweils mit ihrer MIDI-Note (38 D1, 39 D#1, 37 C#1, 40 E1). Klicken Sie eine an, um sie zu hören.

Die Liste oben im Panel lässt Sie **die Trommel tauschen**: Wählen Sie eine andere Snare, ein anderes Tom, eine andere Kick oder ein anderes Becken aus demselben Kit oder aus jedem anderen installierten Kit. Drums behält die Noten, Mikrofone und den Spitzenpegel der alten Trommel, sodass sich Ihr Mixer und das Routing in Ihrer DAW nicht ändern. Die Wahl wird mit der Session gespeichert. Eine aus einem anderen Kit geholte Trommel bringt nur ihren Close-Klang mit. Wählen Sie *As in the kit*, um das Original zurückzuholen.

!!! tip "Bauen Sie ein Kit aus den besten Teilen"
    Nehmen Sie die Snare aus einem Kit, die Becken aus einem anderen und behalten Sie den Raumklang des ersten. Wenn es Ihnen gefällt, drücken Sie **SAVE**, um es als eines Ihrer eigenen Kits zu behalten.

### Das Panel FEEL

| Regler | Was er tut |
|---|---|
| **VEL CURVE** | Wie die Spielstärke in Lautstärke übersetzt wird (Standard 0,60). Niedrigere Werte machen leise Noten lauter. |
| **HUMAN VEL** | Zufällige Abweichung der Velocity, um ein mechanisches Gefühl zu vermeiden. |
| **HUMAN TIME** | Zufällige Abweichung des Timings, in Millisekunden. |
| **BLEED** | Wie laut die Mikrofone, die nicht auf die Trommel gerichtet sind, sie aufnehmen. 1,00 ist die natürliche Menge; 0 ergibt trockene, isolierte Close-Mikrofone. |
| **MASTER** | Der Ausgangspegel (Standard −6 dB). |

## Die Seite MIXER

![Die Seite MIXER: ein Kanalzug für jedes Mikrofon und rechts der Ausgangsbereich.](img/drums-mixer.png)

Jedes Mikrofon des Kits hat einen Kanalzug, von links: Ambient- und Overhead-Mikrofone, Hi-Hat, Ride, Snare oben und unten, Toms, Floor-Toms und die Kick-Mikrofone.

| Regler | Was er tut |
|---|---|
| **LOW** | Low Shelf bei 100 Hz, ±12 dB. |
| **MID** | Glocke bei 800 Hz, ±12 dB. |
| **HIGH** | High Shelf bei 6 kHz, ±12 dB. |
| **COMP** | Ein Ein-Regler-Kompressor: Er stellt Threshold und Ratio zusammen ein und fügt Makeup-Gain hinzu. |
| **PAN** | Position des Mikrofons im Stereobild. Die Standardwerte folgen der Sicht des Schlagzeugers. |
| **Fader** | Der Pegel des Mikrofons in dB. |
| **M / S / Ø** | Mute, Solo und Umkehrung der Polarität (Phase). |
| **Output** | Wohin der Kanal geht: **Main** oder **Out 2** bis **Out 9** zum Mischen in Ihrem Projekt. |

Rechts hat der Bereich **OUT** den Fader **MASTER**, **BLEED** und **GLUE**, einen Buskompressor, der das ganze Kit zusammenhält.

Ein neues Kit setzt den Mixer auf seine Standardwerte zurück. Eine gespeicherte Session stellt ihren Mixer genau wieder her.

### Getrennte Ausgänge nutzen

Stellen Sie in Redwing den Ausgang eines Mikrofonkanals auf *Out 2* (oder höher) und geben Sie dem Ausgang in Redwing eine eigene Spur (Rechtsklick auf die Spur Drums → **New track for an instrument output**). Der Kanal kommt dann auf dieser Spur an, bereit für Ihren eigenen EQ, Ihre Kompression und Effekte. Wenn ein Ausgang im Host nicht aktiviert ist, spielt sein Kanal stattdessen auf **Main**, sodass nichts verstummt. Um eine bereits vorhandene Spur zu nutzen, klicken Sie sie mit rechts an → **Play an instrument output on this track**.

## Die Seite GROOVES

![Die Seite GROOVES: links Stile und Muster, rechts das Musterraster.](img/drums-grooves.png)

Drums hat 150 eingebaute Grooves in neun Stilen: **Rock**, **Metal**, **Metalcore**, **Punk**, **Industrial**, **Shuffle**, **Funk**, **Odd** (ungerade Metren) und **Ballad**. Wählen Sie oben links einen Stil und darunter in der Liste einen Groove. Das Raster zeigt das Muster, eine Zeile pro Trommel und eine Spalte pro Schritt. Der hellblaue Teil ist der **Fill-Takt**, ein Tom-Lauf, der den letzten Takt eines Zyklus ersetzt, gefolgt von einem Crash. Ungerade Metren zeigen ihre eigene Taktlänge (zum Beispiel 7/8).

### Einen Groove spielen

- Drücken Sie **PLAY**, und der Groove spielt im Projekttempo. Solange der Transport läuft, bleibt er mit den Takten synchron; solange er steht, spielt der Groove von selbst weiter, bis Sie in Drums **STOP** drücken.
- Die Liste neben PLAY wählt, wie oft ein Fill gespielt wird (zum Beispiel *Fill every 4 bars*).
- **HUMAN VEL** und **HUMAN TIME** wirken auch hier.

### Einen Groove auf eine Spur bringen

Der Bereich **DRAG MIDI TO DAW** enthält einen Zyklus des Grooves als MIDI in der aktuellen Drum-Map. Ziehen Sie ihn auf eine Spur, und die Drums sind nun ein gewöhnlicher MIDI-Clip, den Sie bearbeiten, kopieren und arrangieren können. **SAVE MIDI…** schreibt denselben Zyklus stattdessen in eine Standard-MIDI-Datei.

## Die Seite MAP

![Die Seite MAP: jede eingehende Note und die Trommel, die sie spielt.](img/drums-map.png)

Eine Drum-Map sagt Drums, welche eingehende MIDI-Note welche Trommel spielt. So spielen Sie MIDI, das für ein anderes Drum-Plugin geschrieben wurde.

- Die Liste **Drum map** oben rechts wählt eine fertige Map: **Drums / General MIDI** (der Standard) und Maps, die den veröffentlichten Notenbelegungen von **MT Power Drum Kit 2**, **Steven Slate Drums 5** und **Superior Drummer 3** folgen.
- Jede Zeile zeigt links eine eingehende Note und rechts die Trommel von Drums, die sie spielt. Ändern Sie eine Zeile mit ihrer Liste oder drücken Sie **X**, um die Note stummzuschalten.
- **Last note in** zeigt die letzte Note, die Drums empfangen hat. Spielen Sie Ihren Controller oder eine Spur mit MIDI und drücken Sie dann **+ ADD LAST NOTE**, um eine Zeile dafür zu erzeugen.
- Das Bearbeiten einer beliebigen Zeile macht die Map zu **Custom**. Sie wird mit der Session gespeichert.

MIDI, das von der Seite GROOVES herausgezogen wird, wird in der aktuellen Map geschrieben und steuert daher auch andere Plugins, die dieselbe Map nutzen.

## Einstellungen und Packs

Öffnen Sie **MENU → Settings…**:

- **Language**: Englisch, Russisch oder Rumänisch.
- **Kits folder**: wo Drums nach Kits sucht (Standard `~/Documents/Redwing/DrumKits`).
- **Samples in memory**: 16 oder 24 Bit. 16 Bit braucht weniger Speicher; 24 Bit behält jedes Detail der Aufnahmen.

Wenn Sie mehrere Drums-Plugins in einem Projekt nutzen, teilen sie sich eine Kopie des Kits im Speicher.

**Packs.**

**MENU → Export .drumpack pack…** schreibt das aktuelle Kit mit seinen Samples in 24 Bit, seinen Mikrofonen, Tauschen und dem Mixer in eine einzige `.drumpack`-Datei. Es ist eine einzige verschlüsselte Datei, die sich bequem auf einen anderen Rechner kopieren lässt.

## Drum-Tipps

- **Mischen im Plugin.** Beginnen Sie mit der eigenen Balance des Kits. Heben Sie die Overheads und Ambient-Mikrofone für Raum an, die Close-Mikrofone für Punch. Senken Sie **BLEED** für ein strafferes, trockeneres Kit.
- **Eine straffere Kick.** Schalten Sie das äußere Kick-Mikrofon stumm oder senken Sie seinen Fader und fügen Sie dem inneren Mikrofon etwas **COMP** hinzu.
- **Lauteres oder leiseres Spielgefühl.** Nutzen Sie **VEL CURVE**: Senken hebt die leisen Schläge an, Erhöhen macht das Spiel dynamischer.
- **Von Hand programmieren.** Klicken Sie auf der Seite KIT auf die Trommeln, während Ihr Projekt aufnimmt, oder spielen Sie ein MIDI-Keyboard oder Pads.
- **Eigenes MIDI aus anderen Plugins.** Wählen Sie zuerst die passende Drum-Map. Wenn eine Trommel das falsche Teil spielt, ändern Sie diese Zeile.
- **Mehrere Ausgänge.** Schicken Sie Kick und Snare auf eigene Ausgänge für parallele Kompression in Ihrem Projekt.

# Bass, Guitar und Piano

**Bass**, **Guitar** und **Piano** sind Sample-Player. Ihre Samples sind frei (CC0 und ähnlich) und nicht Teil von Redwing: Fügen Sie das Plugin einer MIDI-Spur hinzu, drücken Sie **GET SAMPLES**, wählen Sie eine Bibliothek und warten Sie auf den Download. **FOLDER** richtet das Plugin auf Samples, die Sie schon haben. Unter Linux braucht der Download `curl`, und die als 7z gepackten Klavier-Bibliotheken brauchen `7zip`; beides sind Ubuntu-Pakete.

![Guitar mit geladener Sample-Bibliothek.](img/guitar.png)

## Bass

E-Bässe und Kontrabässe von Karoryfer Lecolds und D. Smolken: Growlybass, Fashionbass, Pastabass, Swagbass, Black And Blue Basses, Big Little Bass, Sneakybass, Meatbass und der Kontrabass von D. Smolken (je 137 bis 961 MB). Die erste Liste wählt die Bibliothek, die zweite ihr Preset. **DRIVE**, **TONE** und **LEVEL** formen den Klang. Die Bibliotheken liegen in `~/Documents/Redwing/Bass/Libraries`.

## Guitar

Zwei E-Gitarren von Karoryfer, eine Gretsch (grün) und eine Hofner (schwarz), mit den Artikulationen **Sustain**, **Staccato** und **Hammer-on**.

| Regler | Was er tut |
|---|---|
| **Legato hammer-on** | Legato gespielte Noten werden mit Hammer-on gespielt. |
| **String noise** | Wie laut die Geräusche der Saiten sind. |
| **Cabinet** | Eine Lautsprecherbox nach dem Verstärker. |
| **Crunch** | Verstärker-Drive. |
| **Tone** | Dunkler oder heller. |
| **Level** | Der Ausgangspegel (−24 bis +6 dB). |

Die Samples liegen in `~/Documents/Redwing/Guitar/Library`.

## Piano

Upright Piano KW (voll und klein), Old Piano FB (Honky-Tonk), zwei FM-E-Pianos und Scarypiano. Das Fenster funktioniert wie bei Bass: Bibliothek, Preset, **DRIVE**, **TONE**, **LEVEL**. Die Bibliotheken liegen in `~/Documents/Redwing/Piano/Libraries`.

# Lo-Fi und Transient Shaper

## Lo-Fi

Eine abgenutzte Schallplatte und ein kaputtes Band.

![Lo-Fi.](img/lo-fi.png)

| Regler | Was er tut |
|---|---|
| **Vinyl**, **Crackle** | Plattenrauschen und Knacken. |
| **Wow**, **Warp** | Unstete Tonhöhe. |
| **Tone** | Dunkler oder heller. |
| **Glitch** | Wie oft etwas kaputtgeht. |
| **Chaos** | Wie wild die Glitches sind. |
| **Mix**, **Level** | Trocken/Nass-Balance und Ausgangspegel. |

Die Schaltflächen **Stutter**, **Reverse**, **Bit crush**, **Tape stop** und **Gate** wählen, welche Glitches auftreten dürfen. Über Glitches wird einmal pro Schlag aus dem **Seed** entschieden, sodass derselbe Seed dieselben Glitches an denselben Stellen des Songs ergibt; **Reroll** wählt einen anderen Seed. **Sync** folgt dem Projekttempo.

## Transient Shaper

Macht Anschläge schärfer oder weicher und Ausklänge länger oder kürzer, ohne dass ein Schwellwert einzustellen ist: Der Pegel des Signals spielt keine Rolle.

![Transient Shaper.](img/transient-shaper.png)

| Regler | Was er tut |
|---|---|
| **Attack** | Hebt oder senkt den Beginn jedes Anschlags. |
| **Sustain** | Hebt oder senkt das, was darauf folgt. |
| **Fast**, **Normal**, **Slow** | Wie schnell er reagiert. |
| **Soft clip** | Rundet die Spitzen am Ausgang ab. |
| **Output**, **Mix** | Ausgangspegel und Trocken/Nass-Balance. |

Er fügt keine Verzögerung hinzu.

# Tastenkürzel

Das sind die Standardwerte. Jedes lässt sich unter **File → Options → Shortcuts** ändern.

### Transport

| Aktion | Taste |
|---|---|
| Wiedergabe / Stopp | <kbd>Enter</kbd> |
| Wiedergabe / Pause | <kbd>Space</kbd> |
| Aufnahme | <kbd>Ctrl</kbd>+<kbd>R</kbd> |
| Wiederholen (Loop) | <kbd>R</kbd> |
| Punch in/out | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>R</kbd> |
| Metronom | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>M</kbd> |
| Marker einfügen | <kbd>M</kbd> |
| Region aus der Zeitauswahl einfügen | <kbd>Shift</kbd>+<kbd>R</kbd> |
| Nächster / vorheriger Marker | <kbd>Ctrl</kbd>+<kbd>→</kbd> / <kbd>Ctrl</kbd>+<kbd>←</kbd> |
| Zum Anfang / Ende | <kbd>Home</kbd> / <kbd>End</kbd> |

### Bearbeiten

| Aktion | Taste |
|---|---|
| Rückgängig / wiederholen | <kbd>Ctrl</kbd>+<kbd>Z</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> oder <kbd>Ctrl</kbd>+<kbd>Y</kbd> |
| Ausschneiden / kopieren / einfügen | <kbd>Ctrl</kbd>+<kbd>X</kbd> / <kbd>C</kbd> / <kbd>V</kbd> |
| Duplizieren | <kbd>Ctrl</kbd>+<kbd>D</kbd> |
| Löschen | <kbd>Delete</kbd> oder <kbd>Backspace</kbd> |
| Am Cursor teilen | <kbd>S</kbd> |
| Verkleben / Teilungen heilen | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>G</kbd> / <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd> |
| Alles auswählen | <kbd>Ctrl</kbd>+<kbd>A</kbd> |
| Item properties (Rate, Tonhöhe) | <kbd>F2</kbd> |
| Ripple-Bearbeitung durchschalten | <kbd>Alt</kbd>+<kbd>P</kbd> |
| Stretch-Marker hinzufügen | <kbd>W</kbd> |
| Nächster / vorheriger Take | <kbd>T</kbd> / <kbd>Shift</kbd>+<kbd>T</kbd> |
| Normalisieren | <kbd>Shift</kbd>+<kbd>N</kbd> |
| Änderung von Tempo / Taktart | <kbd>Shift</kbd>+<kbd>C</kbd> |

### Spur, Datei und Ansicht

| Aktion | Taste |
|---|---|
| Neue Spur | <kbd>Ctrl</kbd>+<kbd>T</kbd> |
| Gewählte Spur entfernen | <kbd>Ctrl</kbd>+<kbd>Delete</kbd> |
| Gewählte Spuren duplizieren | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd> |
| Session neu / öffnen / speichern | <kbd>Ctrl</kbd>+<kbd>N</kbd> / <kbd>O</kbd> / <kbd>S</kbd> |
| Mix rendern | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd> |
| Options | <kbd>Ctrl</kbd>+<kbd>P</kbd> oder <kbd>Ctrl</kbd>+<kbd>,</kbd> |
| Mixer zeigen / verbergen | <kbd>Alt</kbd>+<kbd>M</kbd> |
| Hinein- / herauszoomen | <kbd>+</kbd> / <kbd>-</kbd> |
| Auf das Ganze zoomen | <kbd>F</kbd> oder <kbd>Ctrl</kbd>+<kbd>0</kbd> |

Befehlen ohne Standardtaste (Smart Tempo, Auto stretch markers, Reverse as a new take, die Markerliste und andere) können Sie auf der Seite Shortcuts eine Taste geben.

## MIDI-Controller

Ein MIDI-Controller (Regler, Fader, Pads, ein Fußpedal) kann Redwing steuern. Schalten Sie das Gerät zuerst unter **File → Options → Audio and MIDI** ein.

- **Jede Aktion.** Öffnen Sie **Options → Shortcuts**, wählen Sie die Aktion, drücken Sie **MIDI learn** und drehen Sie einen Regler oder drücken Sie eine Taste oder ein Pad. Die Aktion zeigt nun eine zweite Kappe, etwa *CC 64* oder *Note 36*. Eine Taste oder ein Pad führt sie beim Drücken aus; ein Regler oder Pedal führt sie einmal aus, jedes Mal wenn es die Mitte überschreitet. **Remove MIDI** entfernt die Zuordnung.
- **Fader, Pan, Mute und Solo.** Klicken Sie mit rechts auf einen Mixerkanal (Name oder freie Fläche) und wählen Sie **MIDI learn: volume**, **pan**, **mute** oder **solo**, dann bewegen Sie den Regler. Ein Regler setzt den Wert (der Fader läuft von −∞ bis +12 dB, Pan von links nach rechts); eine Taste oder ein Pad schaltet Mute und Solo um. Der Master hat Lautstärke.
- **Jeder Parameter jedes Plugins.** Bewegen Sie den Regler im Plugin-Fenster und klicken Sie dann mit rechts auf das Plugin im Mixerkanal oder in der Plugin-Liste: Der zuletzt bewegte Parameter hat eine eigene Zeile **MIDI learn: …**. Das Untermenü **MIDI learn** enthält alle Parameter, auch die von Plugins, die ihre Bewegungen nicht melden. Bewegen Sie dann den Regler am Controller. Er deckt den ganzen Bereich des Parameters ab; eine Taste oder ein Pad schaltet zwischen den Enden um. In Touch, Latch und Write werden die Bewegungen in die Hüllkurve geschrieben. **Remove the MIDI controls of this plugin** entfernt die Zuordnungen.
- Ein Regler gehört zu einer Sache: Wird er erneut zugeordnet, wandert er. Eine Zuordnung auf einem MIDI-Kanal hört nur diesen Kanal; beim Lernen wird der Kanal übernommen, auf dem der Controller gesendet hat.
- Die Zuordnungen werden in den Programmeinstellungen gespeichert, nicht in der Session. Die Fernsteuerung hat dafür die Methoden `midi.control.*`.

# Ordner und Dateien

| Ort | Was darin liegt |
|---|---|
| `~/Music/Redwing` | Sessions und Spurvorlagen. |
| `~/Redwing` | Die Einstellungen von Redwing und `api.json`. |
| `~/.vst3/Redwing` | Die Plugins von Redwing. |
| `~/Documents/Redwing/AmpSim`, `CabSim` | Ihre Amp-Modelle und Boxen-Impulse. |
| `~/Documents/Redwing/Synth` | Synth-Presets, Wavetables und Stimmungen. |
| `~/Documents/Redwing/DrumKits`, `DrumMidi` | Drums-Kits und gespeichertes MIDI (der Kit-Ordner lässt sich in Settings ändern). |
| `~/.config/Redwing/Drums` | Drums-Einstellungen. |
| `~/Documents/Redwing/Bass`, `Guitar`, `Piano` | Sample-Bibliotheken. |

# Fehlerbehebung

| Problem | Was zu versuchen ist |
|---|---|
| Kein Ton | Prüfen Sie das Gerät unter **Options → Audio and MIDI**; prüfen Sie Mute, Solo und die POWER-Schalter der Plugins. |
| Knacken oder Knistern | Erhöhen Sie die Puffergröße. |
| Die Plugins von Redwing fehlen in der Liste | Suchen Sie unter **Options → Plugins**; sie liegen in `~/.vst3/Redwing`. |
| Keine Kits in Drums | Nutzen Sie **MENU → Download kits…** oder prüfen Sie den Kit-Ordner unter **MENU → Settings…**. |
| Ein Kit lädt lange oder der Speicher geht aus | Wählen Sie 16-Bit-Samples oder ein kleineres Kit wie MuldjordKit. |
| MIDI spielt die falschen Trommeln | Wählen Sie auf der Seite **MAP** die passende Drum-Map. |
| Die Stimme klingt dünn oder wässrig | Senken Sie **Amount** im Denoiser oder probieren Sie den Modus **Classic**. |
| Kein Klang von Synth, Bass, Guitar oder Piano | Die Spur muss scharfgeschaltet sein oder einen MIDI-Clip enthalten; Bass, Guitar und Piano brauchen außerdem ihre Samples. |

# Mastering

Mastering ist das letzte Plugin auf dem Master: Es formt Klang, Dynamik und Breite des fertigen Mixes und bringt ihn auf die gewünschte Lautheit, ohne über die Obergrenze zu gehen. Legen Sie es ans Ende der Plugin-Kette des Masters, hinter alles andere.

Das Signal durchläuft die Stufen in dieser Reihenfolge: **Input trim → EQ → Multiband compressor → Imager → Limiter gain → Saturator → True-peak limiter → Dither**. Jede Stufe hat ihren eigenen Schalter. Das Plugin ist Stereo rein, Stereo raus.

## Das Fenster Mastering

Die Reiter oben öffnen je eine Stufe:

- **EQ**: sechs Bänder. Band 1 ist ein Low Shelf und Band 6 ein High Shelf; jedes lässt sich in einen Cut verwandeln (12 oder 24 dB pro Oktave). Die Bänder 2 bis 5 sind Glocken. Jedes Band hat **Frequency**, **Gain** (−12 bis +12 dB), **Q** und eine **Placement**: das ganze Stereosignal, nur **Mid** oder nur **Side**. Ziehen Sie die Punkte im Spektrum; das Rad über einem Punkt ändert sein **Q**.
- **MULTIBAND**: vier Bänder mit drei Weichen. Jedes Band hat **Threshold**, **Ratio**, **Attack**, **Release** und **Gain**, mit **Solo** und **Bypass**, um ein Band allein zu hören.
- **IMAGER**: die Stereobreite von drei Bändern (Low, Mid, High), 0 bis 200 %. 100 % lässt die Breite, wie sie ist; 0 % macht dieses Band mono.
- **SATURATOR**: warme Sättigung mit **Drive** (0 bis 18 dB) und **Mix**, mit vierfachem Oversampling.
- **ASSISTANT**: siehe unten.

Der Bereich **Limiter**: **Gain** (0 bis 24 dB) schiebt den Pegel in den Limiter, **Ceiling** (−6 bis 0 dBTP, Standard −1) ist der True-Peak-Pegel, über den der Klang nie hinausgeht, **Release** legt fest, wie schnell er loslässt, und **Dither** (aus, 16 oder 24 Bit) wird zuletzt hinzugefügt. **TRIM** stellt den Eingangspegel ein.

Die Messer zeigen die Lautheit nach EBU R128 und ITU BS.1770: momentane, kurzzeitige und integrierte LUFS und den True Peak. Das Spektrum hinter dem EQ zeigt den Eingang.

## Hören und Vergleichen

- **A** und **B** sind zwei Sätze von Einstellungen; **A > B** kopiert einen in den anderen. **UNDO** und **REDO** gehen durch Ihre Änderungen.
- **BYPASS** spielt den Klang ohne die Bearbeitung. **MATCH** senkt den bearbeiteten Klang auf die Lautheit des Originals, damit eine lautere Version Sie nicht täuscht. **DELTA** spielt nur das, was das Plugin verändert (ohne das **Gain** des Limiters).
- **LOAD...** und **REF**: Laden Sie einen fertigen Song und schalten Sie dann bei gleicher Lautheit zwischen ihm und Ihrem Mix um. Ein Schieberegler bewegt sich durch den Song.

Diese Schalter ändern nur, was Sie hören. Sie werden übersprungen, wenn Redwing eine Datei rendert.

## Der Assistent

**ASSISTANT** hört einen Teil Ihres Mixes (bis zu 20 Sekunden, während er spielt) und stellt die ganze Kette für Sie ein: den EQ gegen eine Zielkurve, die Kompression jedes Bandes, die Breite (ein Mono-Bass, breitere Höhen), eine milde Sättigung, wenn sie den Limiter entlastet, und das Limiter-Gain, das die gewählte Lautheit erreicht. Wählen Sie einen **Style** (**Balanced**, **Warm** oder **Bright**) und ein Lautheitsziel (**Streaming** −14 LUFS, **Loud** −11 LUFS oder **Club** −8 LUFS), starten Sie ihn und drücken Sie dann Play. **SOUND LIKE A TRACK...** tut dasselbe mit einem Referenzsong: Es gleicht stattdessen Klang, Dynamik, Breite und Lautheit dieses Songs an. **REVERT** nimmt das Ergebnis zurück.

Mastering fügt eine Verzögerung von wenigen Millisekunden hinzu (das Lookahead des Limiters und der Saturator), die es an Redwing meldet, sodass die Spuren ausgerichtet bleiben.

# Lizenzen

- **JUCE 8** (AGPLv3 oder eine kommerzielle Lizenz), das das **VST3 SDK** (MIT) enthält.
- **ONNX Runtime** (MIT), mit den Modellen **Basic Pitch** (Apache 2.0) und **Demucs** (MIT).
- **NeuralAmpModelerCore** (MIT), Eigen (MPL2), nlohmann/json (MIT).
- **RNNoise** (BSD 3-clause), von der Xiph.Org Foundation und Mitwirkenden.
- **pugixml** (MIT), **dr_flac** (Public Domain / MIT-0).
- Die Werks-Wavetables des Synth sind aus den Single-Cycle-Wellen von **AKWF** gemacht (CC0).
- Drum-Kits vom **DrumGizmo**-Team (Creative Commons Attribution 4.0); MuldjordKit bittet um „Drum samples provided by DrumGizmo.org“ in den Album-Credits. CrocellKit: Kit-Setup von Andreas (Crocell), Mikrofon-Setup von Jacob Olsen von JBOSound, aufbereitet von Lars Muldjord.
