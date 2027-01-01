---
title: Redwing
subtitle: Un studio de înregistrare multipistă cu efecte și instrumente proprii: audio, MIDI și pluginuri VST3 într-o singură fereastră liniștită și aerisită.
version: 0.17.0-rc
accent: #9a1713
cover: img/main.png
kind: Manualul utilizatorului
contents: Cuprins
manual: manual
version_label: Versiunea
---

# Bun venit în Redwing

Redwing este un studio de înregistrare multipistă. Înregistrați sau importați sunet, cântați MIDI, mixați totul pe o consolă și folosiți orice plugin VST3 ca efect sau ca instrument. Aspectul este plat și dens, în spiritul lui Reaper, iar tastele implicite urmează tot pe cele din Reaper, așa că sunt ușor de învățat, iar toate pot fi schimbate.

![Fereastra principală: lista de piste și cronologia sus, consola jos.](img/main.png)

### De ce aveți nevoie

- Un Linux pe 64 de biți (compilat și încercat pe Ubuntu).
- O interfață audio (sau placa de sunet integrată) pentru înregistrare și redare.
- Opțional: o claviatură MIDI și alte pluginuri VST3. Redwing vine cu instrumente și efecte proprii.

### Cum este organizat acest manual

Primele capitole vă duc de la un proiect gol la un mix terminat. Capitolele următoare tratează editarea, preluările, tempoul, automatizarea și detaliile fiecărei ferestre. Apoi urmează pluginurile proprii ale lui Redwing: efectele, Synth, Drums, Mastering și cele mai mici. Ultimele capitole enumeră toate scurtăturile de tastatură, folderele și licențele.

În acest manual, numele butoanelor, ale meniurilor și ale potențiometrelor sunt date așa cum sunt scrise în program (în engleză), iar explicațiile sunt în română.

!!! tip "Învățați cu clic dreapta"
    Aproape tot ce există în Redwing are un meniu la clic dreapta: piste, clipuri, preluări, rigla, markere, fade-uri, sloturi de pluginuri și benzi de automatizare. Dacă vă întrebați ce puteți face cu ceva, faceți clic dreapta pe el.

## Instalare

Redwing se compilează din sursele sale și se instalează în folderul dvs. personal:

```
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
cmake --install build-ninja --prefix ~/.local
```

Aceasta instalează programul, intrarea sa din meniu și pluginurile sale (în `~/.vst3/Redwing`, unde le găsesc și alte gazde VST3). Porniți-l din meniu sau cu `redwing`. Sesiunile se păstrează în `~/Music/Redwing`, setările în `~/Redwing`. Exportul MP3 are nevoie de pachetul `ffmpeg`.

# Primii pași

## Pornirea unei sesiuni

Un proiect în Redwing se numește **sesiune**. Este un folder care conține `session.redwing` și un folder `Media` cu fiecare înregistrare și fiecare fișier importat. Sesiunile se păstrează în `~/Music/Redwing`, dacă nu le salvați în altă parte; odată salvată, o sesiune se salvează automat cât lucrați.

- **File → New session** (<kbd>Ctrl</kbd>+<kbd>N</kbd>) pornește una goală.
- **File → Open session** (<kbd>Ctrl</kbd>+<kbd>O</kbd>) deschide o sesiune sau un pachet dintr-un singur fișier.
- **File → Open recent** enumeră ultimele zece sesiuni salvate; faceți clic pe una pentru a o deschide.
- O sesiune nouă nu este încă salvată: se păstrează într-un folder temporar. **File → Save** (<kbd>Ctrl</kbd>+<kbd>S</kbd>) cere un nume prima dată; dacă o închideți fără să salvați, vă întreabă dacă vreți să o păstrați.
- **File → Save as…** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>) salvează o copie sub alt nume și continuați în copie.
- **File → Save as one file (.redwingz)** împachetează sesiunea și tot media ei într-un singur fișier pe care îl puteți copia sau trimite. Deschiderea unui `.redwingz` îl despachetează într-un folder nou de sesiune.
- **File → Rename session…** dă sesiunii un nume nou și îi mută folderul.
- **File → Restore from a backup** readuce o stare salvată mai devreme; Redwing păstrează copii de siguranță ale sesiunii pe măsură ce salvați.

## Configurarea dispozitivului audio

Deschideți **File → Options** (<kbd>Ctrl</kbd>+<kbd>P</kbd>) și alegeți pagina **Audio and MIDI**. Alegeți dispozitivul audio, rata de eșantionare și dimensiunea bufferului și activați intrările MIDI. Un buffer mai mic înseamnă mai puțină întârziere când cântați prin efecte și mai multă încărcare pentru calculator. Pe Windows, lista tipurilor de dispozitive oferă și drivere ASIO®, cea mai bună alegere pentru întârziere mică (ASIO este o marcă înregistrată a Steinberg Media Technologies GmbH). Dreapta sus a ferestrei principale arată rata de eșantionare, dimensiunea bufferului, încărcarea procesorului, întârzierea de intrare și de ieșire și XRUN: numărul de întreruperi de la deschiderea dispozitivului. Dacă numărul crește cât cântați, măriți dimensiunea bufferului. Pistele care nu se alimentează una pe alta sunt procesate pe nuclee diferite ale procesorului.

**Safety fuse** (siguranța, pe aceeași pagină, activată implicit la +6 dB) vă protejează urechile. O pistă care devine mai tare decât nivelul ales este oprită imediat (mute), înainte să iasă sunetul puternic; coborâți-o și apăsați din nou **M**. Dacă ieșirea în ansamblu depășește acel nivel, totul se face liniște până apăsați **Turn sound on**. Randarea într-un fișier nu este afectată. Nivelul este digital (dBFS): cât de tare se aude în cameră depinde în continuare de butonul dvs. de volum.

Fereastra Options are patru pagini:

| Pagina | Ce conține |
|---|---|
| **Audio and MIDI** | Dispozitiv, rata de eșantionare, dimensiunea bufferului, intrări MIDI. |
| **Plugins** | Foldere de pluginuri, căutarea pluginurilor VST3. |
| **Shortcuts** | Fiecare scurtătură de tastatură, reasignabilă. |
| **General** | Folderul pentru sesiunile noi, starea exportului MP3, **Remote control (API)**, limba și tema, și **Sessions**: cât de des se face o copie de siguranță a sesiunii și câte se păstrează, cât de curând după o modificare se salvează, câți pași de anulare se păstrează (mai mulți pași folosesc mai multă memorie) și dacă ultima sesiune se deschide la pornire. |

## Prima înregistrare

1. Adăugați o pistă cu butonul **+**, <kbd>Ctrl</kbd>+<kbd>T</kbd> sau **Edit → New track**.
2. Apăsați butonul rotund **R** de pe pistă pentru a o arma. Faceți clic dreapta pe el pentru a alege canalul de intrare (sau o pereche stereo de intrări, sau MIDI in).
3. Apăsați butonul roșu **Record** (<kbd>Ctrl</kbd>+<kbd>R</kbd>). Cântați la un instrument sau cu vocea.
4. Apăsați <kbd>Space</kbd> pentru a opri (cursorul rămâne unde v-ați oprit) sau <kbd>Enter</kbd> pentru a opri și a readuce cursorul la începutul înregistrării. Înregistrarea ajunge pe pistă ca un clip. Redwing o mută mai devreme cu întârzierea de intrare a dispozitivului dvs., ca să se potrivească cu ce ați auzit.

Porniți **Metronome** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>M</kbd>) pentru un click. Faceți clic dreapta pe butonul metronomului pentru a stabili o numărătoare inversă de câteva măsuri înainte de începerea înregistrării, sunetul clickului, volumul lui și accentul pe primul timp.

## Șabloane de pistă

**Edit → New track from a template** adaugă pista (sau pistele) salvată mai devreme cu **Save as a track template…** din meniul antetului unei piste. Un șablon păstrează pluginurile cu setările lor, volumul, panoramarea, culoarea și rutarea dintre pistele salvate: ieșiri către altă pistă, trimiteri, ieșiri de instrument și foldere. Ceea ce arăta spre o pistă nesalvată, precum și ieșirile pe dispozitiv, se întorc la master. Aceeași listă se află în meniul butonului **+** și în meniul de clic dreapta de sub ultima pistă.

Trei lanțuri pentru voce vin cu Redwing, în partea de sus a aceluiași meniu: **Voiceover**, **Podcast** și **Vocal**. Fiecare adaugă o pistă cu pluginurile noastre deja setate (filtru trece-sus, reducător de zgomot, de-esser, egalizor, compresor, limitator și altele); luați setările ca punct de plecare și reglați gate-ul și compresorul după ureche.

## Lanțuri FX

Un șablon face întotdeauna o pistă nouă. Pentru a pune un set de pluginuri pe o pistă pe care o aveți deja, sau pe master, salvați-l ca lanț: deschideți meniul **+ plugin** și alegeți **Save chain as...**. Un lanț păstrează doar pluginurile, ordinea lor, setările și bypass-ul. **Load chain** din același meniu le adaugă după pluginurile deja existente; anularea le scoate.

## Ramuri de proiect

O ramură este o altă versiune a aranjamentului în aceeași sesiune: pistele cu clipurile, MIDI, automatizarea, pluginurile și setările fader-elor lor, markerele și tempoul. Fișierele audio sunt partajate, deci o ramură costă aproape deloc spațiu pe disc. Canalul master și rutarea masterului rămân cum sunt.

![Butonul de după măsură arată ramura în care vă aflați.](img/transport.png)

Faceți clic pe butonul de după măsură din bara de transport. Primul **New branch from here...** transformă ce aveți în **Main** și face o copie în care puteți încerca lucruri. Alegerea altei ramuri din listă trece la ea, și în timp ce muzica cântă: masterul tace o clipă și revine, deci nu se aude niciun pocnet. Pluginurile pe care le partajează două ramuri rămân încărcate, ceea ce face trecerea rapidă.

**Take a track from...** copiază o pistă dintr-o altă ramură în aceasta: totul, sau doar clipurile și automatizarea ei, lanțul ei de pluginuri sau fader-ul, panoramarea, EQ-ul, mute și solo. O pistă pe care ați șters-o aici revine întreagă. Preluarea unei piste este un singur pas de anulare. Schimbarea ramurii șterge istoricul de anulare, ca la deschiderea altei sesiuni, deci terminați mai întâi ce faceți. **Rename this branch...** și **Delete a branch** sunt în același meniu; ramura în care vă aflați nu poate fi ștearsă. Controlul de la distanță are metode `branch.*`.

## Importul de audio și MIDI

Trageți fișiere audio (wav, flac, mp3, ogg, aiff) sau MIDI pe cronologie, sau folosiți **File → Import audio or MIDI files**. Un fișier MIDI creează o pistă MIDI cu notele lui.

# Fereastra principală

De sus în jos, fereastra are meniul, **bara de transport**, **cronologia** cu antetele pistelor și un **panou de jos** care arată consola, piano roll-ul sau graful de rutare.

## Bara de transport

De la stânga la dreapta: **New track**, salt la început, stop, redare, înregistrare, afișajul poziției (măsuri și timpi, minute și secunde), **tempoul** și **măsura**, și butoane pentru **loop**, **metronome**, **snap to grid** (cu lista **grid** alături) și **input monitoring**. În dreapta se afișează rata de eșantionare, dimensiunea bufferului, utilizarea procesorului și întârzierea dispozitivului.

![Bara de transport: comenzile de redare, ceasul, tempoul, măsura, butonul de ramură și grila.](img/transport.png)

**Redare, pauză și stop.** Butonul **Play** pornește redarea de la cursor și nu face nimic altceva. <kbd>Space</kbd> este pauza: se oprește unde ați apăsat, iar o nouă apăsare continuă de acolo. <kbd>Enter</kbd> este stop: oprește și pune cursorul înapoi unde a început redarea, oricum ați pornit-o. <kbd>Ctrl</kbd>+<kbd>R</kbd> pornește și oprește înregistrarea. Aceste taste funcționează și în ferestrele de pluginuri, după ce ați făcut clic într-un plugin de-al nostru; într-un câmp de text scriu ca de obicei.

## Piste și antete

Fiecare antet de pistă arată numele, un glisor de volum cu valoarea lui, un buton de panoramare, **M** (mute), **S** (solo), **R**-ul rotund (armare pentru înregistrare), un indicator de nivel, butonul **FX** (lanțul de pluginuri) și **Env** (benzi de automatizare). Numărul pistei în proiect (de la 1, folderele contează) este desenat mare și șters în spatele comenzilor, în antet și în canalul consolei. Trageți marginea dreaptă a zonei de antete ca să o lărgiți. Trageți **marginea de jos** a unei piste pentru a-i schimba înălțimea; o pistă mai înaltă are comenzi mai mari. Faceți dublu clic pe margine ca să reveniți la înălțimea comună și folosiți <kbd>Ctrl</kbd> + rotița peste lista pistelor pentru a schimba înălțimea comună. Peste volumul sau panoramarea unui antet rotița derulează pistele ca de obicei; țineți apăsat <kbd>Ctrl</kbd> pentru a schimba valoarea cu rotița (<kbd>Ctrl</kbd>+<kbd>Shift</kbd> pentru pași fini).

O pistă foarte joasă (sub 40 de pixeli) păstrează un singur rând: numele, **M**, **S** și volumul; **R**, **FX** și butonul de panoramare li se alătură când antetul este destul de lat.

Sub ultima pistă, faceți dublu clic pentru a adăuga o pistă, sau clic dreapta pentru meniul de adăugare (**New track**, **New drum kit**, **Import**, **Paste here**). Trageți un antet de numele pistei pentru a reordona pistele.

**Alegerea mai multor piste.** <kbd>Ctrl</kbd>+clic pe un antet adaugă o pistă la selecție sau o scoate, <kbd>Shift</kbd>+clic alege tot de la ultima pistă aleasă până la aceasta; un clic simplu alege din nou o singură pistă. Pistele alese au un cadru. Apoi **M**, **S** și **R** ale uneia dintre ele le comută pe toate, glisoarele de volum și de panoramare le mută pe toate cu aceeași cantitate, **Colour**, **Move into folder**, **Delete** și **Save as a track template…** din meniul clic dreapta acționează asupra tuturor (un singur pas de anulare), iar tragerea unui antet le mută împreună, păstrându-le ordinea.

Clic dreapta pe un antet oferă:

- **Rename**, **Colour**, **Plugins…**
- **Freeze track** și **Bounce in place** (vedeți capitolul despre freeze, bounce și stackuri).
- **Save as a track template…** (pista, sau toate pistele alese, cu pluginurile și setările lor, volumul, panoramarea, culoarea și rutarea dintre ele, gata pentru orice proiect).
- **Add track inside**, **Move into folder**, **Take out of folder** și **Make a summing stack**.
- **New track for an instrument output**, pentru un instrument cu mai multe ieșiri (vedeți Pluginuri și VST3).
- **Play an instrument output on this track**: această pistă, care există deja, primește o ieșire a unui instrument cu mai multe ieșiri. Alegeți din nou ieșirea bifată pentru a o scoate. O trimitere de la acel instrument către această pistă este eliminată, pentru că ar adăuga instrumentul întreg peste.
- **Detect chords** și **Remove chords** (vedeți Acorduri).
- **Duplicate track** (cu mai multe alese, **Duplicate the chosen tracks**): copiază pista cu clipurile, plugin-urile, înfășurătoarele și rutarea imediat după ea, numită «… copie». La un folder copiază și pistele din interior. Un singur pas de anulare. Și în meniul **Track → Duplicate the selected tracks** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd>).
- **Delete track** (poate fi anulată). La un folder, **Delete track with the tracks inside** șterge tot folderul.

O pistă **înghețată** este colorată în albastru și marcată FROZEN în antetul ei.

## Panouri

Patru vederi împart panoul de jos; comutați cu butoanele de sub el sau cu meniul **View**:

- **Mixer**: un canal pentru fiecare pistă și pentru master.
- **Piano roll**: editorul clipului MIDI selectat.
- **Routing**: rack-ul, în care fiecare rută a proiectului este un cablu.
- **Keyboard**: o claviatură MIDI cântată cu mouse-ul. Cântă, și înregistrează, pistele MIDI armate; dacă niciuna nu este armată, cântă pista selectată.

Celelalte două pictograme de acolo închid panoul de jos și mută vederea lui într-o fereastră proprie (panoul se ascunde); tragerea marginii de sus a panoului de jos îi schimbă dimensiunea. <kbd>Alt</kbd>+<kbd>M</kbd> arată sau ascunde consola.

**Trageți o fereastră în panoul de jos** de antetul ei: o vedere detașată. Lăsați-o pe panoul deschis, sau la marginea de jos a ferestrei principale, acolo unde s-ar deschide unul închis (locul se luminează). Redwing ține minte aranjamentul.

Când consola este prea joasă pentru toate, canalele ei renunță la comenzi, cele mai puțin folosite întâi: lista de pluginuri se strânge într-un singur buton **FX** cu numărul lor (deschide lanțul de pluginuri), apoi dispar ieșirea și trimiterile, apoi valoarea în dB (apare cât trageți fader-ul), butonul de panoramare și butonul de plugin. Numele, fader-ul, indicatorul de nivel și **R**, **M**, **S** rămân întotdeauna.

**Linia de stare.** În dreapta butoanelor de panouri, jos în fereastră, se află o linie de text. Arată sfatul comenzii de sub mouse, iar altfel ultimul mesaj (unul nou e evidențiat câteva secunde, apoi rămâne estompat). Un clic pe ea arată lista mesajelor recente cu ora lor.

## Zoom, derulare și urmărire

<kbd>Ctrl</kbd> + rotița mouse-ului face zoom în timp. <kbd>+</kbd> și <kbd>-</kbd> măresc și micșorează, <kbd>F</kbd> face zoom pe tot proiectul. Rotița derulează în sus și în jos, <kbd>Shift</kbd> + rotița (sau o rotiță laterală) derulează în timp, la fel și bara de sub benzi. Cu **Follow the playhead** pornit, vederea derulează singură în timpul redării.

**Spectrogramă.** **Vizualizare → Spectrogramă în clipurile audio** desenează fiecare clip audio ca spectrogramă în loc de forma de undă: timpul merge pe orizontală, înălțimea în sus (logaritmică, de la 30 Hz la 20 kHz), iar volumul fiecărei înălțimi este culoarea, de la închis (încet) prin violet și portocaliu la galben pal (tare). Arată ce ascunde forma de undă: notele unui acord, un bâzâit, un șuierat, o tăiere la 16 kHz într-un MP3. Etichetele de la marginea stângă arată înălțimea (1 kHz, iar la o pistă mai înaltă și 100 Hz și 10 kHz; la una foarte înaltă și 200 Hz, 500 Hz, 2 kHz și 5 kHz). Ține cont de câștigul, buclele și întinderea clipului ca forma de undă. Imaginea se calculează o dată pe fișier, în fundal, iar alegerea se salvează în proiect.

# Editarea clipurilor

## Selectare, mutare și tăiere la margini

Faceți clic pe un clip pentru a-l selecta, <kbd>Shift</kbd>-clic sau <kbd>Ctrl</kbd>-clic pentru a adăuga la selecție, <kbd>Ctrl</kbd>+<kbd>A</kbd> selectează tot. Trageți un clip pentru a-l muta în timp sau pe altă pistă; mai multe clipuri selectate se mută împreună în sus și în jos. Trageți marginea lui stângă sau dreaptă pentru a-l tăia. Țineți apăsat <kbd>Alt</kbd> în timp ce trageți pentru a ocoli alinierea la grilă.

**Repetarea în buclă.** Ca în *loop source* din Reaper, trageți marginea dreaptă a unui clip dincolo de ce conține și se repetă: un clip audio (fără markere de întindere sau schimbare de înălțime) redă din nou fișierul de la început, un clip MIDI repetă notele și controlerele pe lungimea pe care o avea când i-ați tras prima dată marginea. O linie subțire marchează unde începe fiecare repetare. În piano roll repetările sunt arătate estompat; editați-o pe prima. Desenarea unei note după model, sau tăierea clipului, transformă repetările în note obișnuite.

Dacă lăsați un clip sub ultima pistă, ajunge pe o pistă nouă.

## Tăiere, duplicare, copiere, ștergere

| Acțiune | Taste |
|---|---|
| Tăiere la cursorul de redare (sau la selecția de timp) | <kbd>S</kbd> |
| Duplicare | <kbd>Ctrl</kbd>+<kbd>D</kbd> |
| Copiere / decupare / lipire la cursorul de redare | <kbd>Ctrl</kbd>+<kbd>C</kbd> / <kbd>X</kbd> / <kbd>V</kbd> |
| Ștergere | <kbd>Delete</kbd> |
| Anulare / refacere | <kbd>Ctrl</kbd>+<kbd>Z</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> |
| Normalizare | <kbd>Shift</kbd>+<kbd>N</kbd> |

**Split at transients** (clic dreapta pe un clip audio) taie clipurile audio alese chiar înaintea fiecărui început de sunet: lovituri de tobe, note ciupite. Contează doar începuturile clare (un sfert din cel mai puternic) și niciunul la mai puțin de 50 ms de altul. Cu o selecție de timp se taie doar acea parte. Un singur pas de anulare. Util pentru a muta o lovitură sau pentru a desface un loop de tobe în lovituri separate.

## Selecția de timp și repetarea

Trageți pe riglă pentru a face o **selecție de timp**; un clic pe riglă o șterge. Tăierea, auto stretch și schimbările de tempo acționează atunci doar asupra acelei părți. Butonul **Repeat** (<kbd>R</kbd>) pornește și oprește repetarea: redă selecția de timp iar și iar, urmărește selecția când o schimbați sau o ștergeți, iar fără selecție repetă tot proiectul.

## Lipire și reparare

**Glue** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>G</kbd>) randează clipurile selectate într-un singur clip, păstrând gain-ul, fade-urile și crossfade-urile. Clipurile MIDI se îmbină în schimb. **Heal splits** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd>) unește la loc bucățile vecine ale unei înregistrări fără a randa nimic.

## Fade-uri și crossfade-uri

Fiecare clip audio are **mânere de fade** rotunde la colțurile de sus; trageți-le pentru a stabili fade-in și fade-out. Faceți clic dreapta pe un fade pentru a alege una din șapte forme de curbă sau un fade trece-jos, sau pentru a folosi duratele presetate de 3 ms, 50 ms, 250 ms sau 1 s. Acolo unde două clipuri se suprapun pe o pistă, ele fac automat un **crossfade** cu putere egală, iar crossfade-ul se desenează ca un X.

## Gain, viteză și înălțime la clip

Meniul clic dreapta al unui clip are **Clip gain** (−3 dB, +3 dB, resetare) și **Normalize**. **Item properties** (<kbd>F2</kbd>) stabilește **viteza** de redare (2 înseamnă de două ori mai repede, 0,5 jumătate de viteză; clipul devine mai scurt sau mai lung) și **înălțimea** în semitonuri (lungimea rămâne).

## Editare cu lama (Razor)

O zonă de lamă este o porțiune de timp pe una sau mai multe piste vecine. Editarea ia doar acea parte: clipurile se taie singure la marginile ei.

Apăsați butonul **Razor** din bară și trageți peste piste, sau trageți cu <kbd>Alt</kbd> și butonul drept, ceea ce merge și fără buton. Cu alinierea pornită, marginile urmează grila.

| Ce faceți | Cum |
|---|---|
| Mutați partea, în timp sau pe alte piste | Trageți în interiorul zonei |
| O copiați | Țineți <kbd>Ctrl</kbd> când eliberați |
| Ștergeți, decupați, copiați | <kbd>Delete</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd>, <kbd>Ctrl</kbd>+<kbd>C</kbd> |
| Lipiți la cursorul de redare, cu pauzele zonei | <kbd>Ctrl</kbd>+<kbd>V</kbd> |
| Doar tăiați clipurile la margini | <kbd>S</kbd> |
| Renunțați la zonă | <kbd>Esc</kbd> sau un clic în afara ei |

Ce se află la destinație este înlocuit. Ștergerea ține cont de ripple, mutarea nu. O zonă pe o pistă dintr-un grup de editare acoperă tot grupul; pistele înghețate sunt lăsate deoparte. Automatizarea rămâne unde este.

## Editare ripple

Cu ripple pornit, ștergerea sau scurtarea unui clip trage înapoi clipurile următoare. <kbd>Alt</kbd>+<kbd>P</kbd> trece prin moduri: oprit, această pistă, toate pistele. Modul curent este arătat în meniul Edit.

## Markere de întindere

Selectați un clip și apăsați <kbd>W</kbd> pentru a adăuga un marker de întindere unde se află mouse-ul (sau cursorul de redare). Trageți mânerul markerului: audio dintre markere este întins sau comprimat, iar înălțimea rămâne. **Auto stretch markers** (meniul Edit) detectează loviturile unui clip și le pune pe grilă; cu o selecție de timp lucrează doar pe acea parte. Faceți clic dreapta pe un clip pentru a șterge un marker sau a le elimina pe toate.

# Preluări (takes) și comping

Un clip poate conține mai multe **preluări**: înregistrări alternative ale aceleiași părți. Redwing le păstrează în clip și le arată în **benzi de preluări** sub pistă, ca să le puteți asculta și să construiți cea mai bună interpretare din bucăți.

![Benzi de preluări sub pista Guitar. Clipul redă preluarea de sus; benzile de dedesubt le conțin pe celelalte.](img/takes.png)

## De unde vin preluările

- **Înregistrare peste un clip.** Dacă înregistrați pe o pistă unde un clip începe deja în interiorul noii înregistrări, noua trecere devine o preluare a acelui clip. Ea este cea care cântă; sunetul mai vechi trece într-o bandă de preluare.
- **Înregistrare în buclă.** Porniți bucla, începeți înregistrarea în interiorul ei și continuați să cântați. Fiecare tură devine o preluare a unui singur clip; ultima tură cântă, iar cele dinainte sunt în benzi. (Pistele MIDI nu fac ture.)
- **Punch in/out.** Selectați un interval de timp pe riglă și apăsați **Punch** în bara de transport (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>R</kbd>). Porniți înregistrarea înaintea intervalului: proiectul cântă până la punch-in, se înregistrează doar intervalul, iar la punch-out înregistrarea se oprește în timp ce muzica merge mai departe. Bucata nouă înlocuiește ce era dedesubt; restul duratei vechi rămâne de ambele părți. Punch urmează selecția de timp, ca Repeat.
- **Combinarea clipurilor ca preluări.** Selectați mai multe clipuri de pe o pistă, clic dreapta → **Combine the selected clips as takes**. Primul clip le păstrează pe celelalte ca preluări ale sale.
- **Reverse as a new take** și **Render as a new take** (mai jos).

## Afișarea benzilor și alegerea

Clic dreapta pe pistă → **Show take lanes**. Apoi:

- **Faceți clic** pe o bandă de preluare pentru a reda acea preluare întreagă.
- **Trageți** peste o bandă de preluare pentru a folosi doar acea parte din preluare (swipe comping). Redwing taie clipul la margini și face crossfade-uri.
- Trageți o preluare **în sus sau în jos** pentru a o schimba cu altă bandă sau pentru a o muta pe o pistă.
- <kbd>T</kbd> trece la preluarea următoare, <kbd>Shift</kbd>+<kbd>T</kbd> la cea anterioară.
- Clic dreapta pe o bandă de preluare oferă **Play this take**, **Use this take for the time selection**, **Render as a new take** și **Delete this take**.

## Randare ca preluare nouă

**Render as a new take** coace o preluare împreună cu markerele ei de întindere și cu înălțimea într-un fișier audio nou și o adaugă ca altă preluare. Pe un clip, meniul elementului are **Render item as a new take**: preluarea randată devine cea care cântă. Gain-ul clipului și fade-urile nu sunt coapte, deci nu se aplică niciodată de două ori.

## Grupuri de editare

O baterie înregistrată cu mai multe microfoane trebuie editată ca un întreg. Clic dreapta pe fiecare dintre pistele ei și alegeți același număr la **Edit group**. Clipurile de pe aceste piste care încep și se termină împreună sunt selectate, mutate, scurtate, estompate, tăiate și întinse împreună, iar alegerea unei duble, sau a unei părți din ea, o alege pe toate. **Split at transients** și **Auto stretch** caută loviturile pe toate pistele grupului și folosesc aceleași locuri pe fiecare.

Tăieturile păstrează microfoanele exact în fază. Întinderea tratează fiecare fișier separat, așa că ascultați overheadurile după o întindere puternică. Adăugarea sau ștergerea manuală a unui singur marcaj de întindere acționează doar pe un clip.

# Freeze, bounce și stackuri

## Freeze

**Freeze track** randează pista așa cum sună înainte de fader (clipuri și pluginuri) într-un fișier. Pista redă apoi acel fișier, iar pluginurile ei sunt în bypass, ceea ce economisește procesor. O pistă înghețată este colorată în albastru, marcată FROZEN în antetul ei și în bandă, iar clipurile ei nu pot fi editate până o dezghețați (clic dreapta pe antet → **Unfreeze track**). Clipurile și pluginurile se păstrează.

## Bounce in place

**Bounce in place** (clic dreapta pe antetul pistei) randează pista, cu pluginurile ei, înainte de fader, pe o pistă audio nouă de lângă ea. Dacă aveți o selecție de timp, face bounce pentru acea parte; altfel pentru toate clipurile. Pista originală este pusă pe mute, nu ștearsă, deci nu se pierde nimic. Pistele MIDI se transformă în audio în același fel.

## Subproiecte

Un grup de piste, de exemplu toate vocile de fundal, poate trece într-o sesiune separată. În piesă rămâne o pistă cu un singur clip, care nu consumă putere pentru pluginuri.

1. Salvează piesa. Alege pistele, dă clic dreapta pe un antet și ia **Move the chosen tracks to a subproject...**
2. Dă-i un nume. Dacă pistele sunt legate de altele (trimiteri, sidechain, ieșiri), fereastra arată ce va fi tăiat.
3. Un dublu clic pe clipul marcat **SUB** deschide subproiectul. Măsurile sunt aceleași ca în piesă.
4. Apasă numele piesei din stânga riglei (sau **File > Back to the song**). Ce ai schimbat este randat, iar toate clipurile acestui subproiect din piesă redau sunetul nou.

Dacă anulezi randarea, piesa păstrează sunetul vechi. Un clip întreg crește odată cu subproiectul; o margine tăiată rămâne pe loc.

Bine de știut: istoricul de anulare începe de la zero la intrare și la ieșire, o schimbare ulterioară de tempo în piesă nu ajunge în subproiect, sunetul este stereo, iar un subproiect nu poate conține altul. Ele stau în folderul piesei, așa că **Save as** și pachetul într-un singur fișier le iau cu ele.

## Foldere și stackuri de însumare

Un **folder** este o pistă cu alte piste înăuntru. Pistele dinăuntru cântă prin folder: fader-ul, pluginurile, mute și solo ale lui acționează asupra tuturor, iar folderul poate fi strâns. Săgeata strânge în doi pași: întâi pistele dinăuntru sunt arătate la jumătate de înălțime (nume, volum, panoramare, FX), apoi sunt ascunse; și înapoi în același fel. Trageți antetul unei piste peste altul pentru a o pune înăuntru; lăsați-o între două piste pentru a o muta acolo.

![Un folder: pistele dinăuntru sunt trase spre dreapta și cântă prin el.](img/folders.png)

**Make a summing stack with this track** creează un folder acolo unde este pista și pune pista în el. Trageți mai multe piste peste el. Este calea rapidă de a face un bus de tobe sau un grup de voci. **New drum kit** (meniul Edit) creează un folder „Drums" cu câte o pistă pentru fiecare tobă dintr-un set multipistă.

# Tempo, grilă și Smart Tempo

## Tempo și măsură

Stabiliți tempoul proiectului și măsura lângă afișajul poziției. Orice măsură merge (4/4, 3/4, 6/8, 7/8, 12/8…); măsurile, grila, accentul metronomului și piano roll-ul o urmează. Când tastați în câmpul tempoului, se editează doar numărul. Butonul **TAP** de lângă el stabilește tempoul din clicurile dvs.: bateți în ritmul muzicii (o pauză de două secunde o ia de la capăt); face media ultimelor opt bătăi.

Schimbarea tempoului acolo mută totul odată cu el: clipurile își păstrează măsurile, audio și preluările sunt întinse (înălțimea rămâne), iar controlerele MIDI, automatizarea și markerele se mută și ele. Anularea le readuce pe toate.

**Accente și ieșirea metronomului.** Clic dreapta pe butonul **Metronome**. **Accents inside the bar...** primește gruparea timpilor, de exemplu `2+2+3` pentru 7/8: primul timp al fiecărui grup sună mai înalt decât ceilalți, iar primul timp al măsurii, cel mai înalt. Dați mai multe, cu virgule (`2+2+3, 3+2`), și fiecare măsură o ia pe cea care o umple. **Click output** trimite clicul la o pereche proprie de ieșiri hardware, pentru căștile bateristului, astfel încât nu este în mixul principal.

**Accente care se schimbă de-a lungul piesei.** Dacă strofa în 7/8 merge ca `2+2+3`, iar refrenul ca `3+2+2`, dați accentele odată cu schimbarea de tempo: clic dreapta pe riglă, alegeți **Tempo / time signature change here...** și completați **Accents**. Sunt valabile până la următoarea schimbare; dacă lăsați câmpul gol, măsurile de acolo urmează setarea metronomului. A doua măsură are câmpul ei în **Accents inside the bar...**.

**Două măsuri.** Când un **2nd time signature** este pornit, metronomul o bate doar pe prima. Clic dreapta pe **Metronome** și porniți **Click the 2nd time signature too**: timpii ei sună mai jos, primul timp al măsurii ei puțin mai înalt decât restul, iar unde timpii ambelor coincid se aud amândoi. Numărătoarea dinaintea înregistrării o urmează doar pe prima.

**O pistă cu metronom.** Butonul **+**, sau un clic dreapta sub ultima pistă, oferă **Click track**: o pistă nouă cu clicurile metronomului într-un clip audio obișnuit, peste selecția de timp sau tot proiectul (cinci minute dacă e gol). Urmează schimbările de tempo și accentele și include a doua măsură dacă este pornită. Trimiteți-o la orice ieșire, schimbați-i nivelul, randați-o pentru baterist. Este făcută pentru tempoul de acum: după o schimbare de tempo, ștergeți-o și creați alta.

## Schimbări de tempo

Faceți clic dreapta pe riglă, sau apăsați <kbd>Shift</kbd>+<kbd>C</kbd>, pentru a schimba tempoul și măsura din orice punct. Clipurile pot rămâne în timp (își păstrează locul), se pot muta odată cu tempoul sau se pot muta și întinde ca să se potrivească. O selecție de timp limitează schimbarea la acea parte.

**O schimbare treptată** (accelerando, ritardando): faceți o selecție de timp peste măsuri, clic dreapta pe riglă și alegeți **Gradual tempo change over the selected range...**. Tempoul se schimbă puțin la fiecare timp, de la cel de la început la cel introdus, și rămâne acolo. Într-un clip MIDI care trece printr-o astfel de schimbare, grila din piano roll păstrează tempoul de la începutul clipului. Ca să înlăturați schimbarea, ștergeți-o la sfârșitul ei.

## Smart Tempo

**Edit → Smart Tempo** analizează clipul audio selectat, găsește tempoul lui (între 60 și 200 BPM) și poziția fiecărui timp și vă spune cât de clar este ritmul. Apoi alegeți:

- **Set the project tempo**: proiectul primește tempoul detectat, iar primul timp găsit devine primul timp al unei măsuri.
- **Follow the performance (tempo map)**: pentru un interpret live al cărui tempo alunecă. Redwing face câte un tempo pe măsură din locul în care se află cu adevărat timpii, netezit pe trei măsuri, și adaugă o schimbare de tempo doar acolo unde acesta s-a mișcat.

Dacă detectorul a ales jumătatea sau dublul tempoului pe care îl simțiți, folosiți alegerea **Twice as fast** sau **Half as fast** din aceeași fereastră. Smart Tempo nu schimbă niciodată audio; grila se adaptează la audio. Pentru a aduce audio pe o grilă existentă, folosiți **Auto stretch markers**.

!!! note "Are nevoie de lovituri clare"
    Smart Tempo merge cel mai bine pe tobe, instrumente ciupite sau strunite și orice are atacuri distincte. Pentru un pad lin sau o voce lungă și susținută, va spune că nu a găsit un ritm stabil.

# Markere și regiuni

Markerele etichetează locuri din proiect; o **regiune** este un marker cu un sfârșit. Apăsați <kbd>M</kbd> pentru a adăuga un marker la cursorul de redare; trageți pe riglă și apăsați <kbd>Shift</kbd>+<kbd>R</kbd> pentru a face o regiune din selecția de timp. Trageți un marker pentru a-l muta (o regiune se mută întreagă, sau trageți-i sfârșitul), dublu clic pentru redenumire, clic dreapta pentru un meniu. O regiune poate fi aleasă ca selecție de timp, repetată (devine selecția de timp și Repeat se pornește) sau **randată** separat.

<kbd>Ctrl</kbd>+<kbd>→</kbd> și <kbd>Ctrl</kbd>+<kbd>←</kbd> sar la markerul următor și la cel anterior.

**Transport → Markers and regions list** deschide o fereastră cu fiecare marker și regiune și timpul lor. Un clic pe un rând mută cursorul de redare acolo, un dublu clic redenumește. Butoanele adaugă un marker la cursor, o regiune din selecție, salt la, redenumire, repetare în buclă a regiunii și ștergere.

# Consola

![Consola: un canal pe pistă și masterul în dreapta.](img/mixer.png)

Fiecare pistă are un canal: o listă de sloturi **+ plugin**, un buton de panoramare, un selector de ieșire (**Master**, altă pistă sau o pereche de ieșiri hardware), **Sends**, fader-ul cu indicatorul lui de nivel și butoanele **R**, **M**, **S**. Canalul **Master** este în dreapta. Pluginurile dintr-un canal pot fi puse în bypass și trase în alt loc sau pe altă pistă.

## Pluginuri și VST3

Faceți clic pe **+ plugin** (sau pe butonul **FX** din antetul unei piste) pentru a adăuga un efect sau un instrument. Meniul este pe grupe: instrumente, efectele noastre după ce fac (chitară, dinamică, EQ și așa mai departe), efectele altor producători după producător. Deschideți **File → Options → Plugins** și scanați mai întâi folderele; Redwing găsește pluginurile VST3 din folderele standard și din cele pe care le adăugați. Fereastra FX arată lanțul pistei în stânga și editorul pluginului ales în dreapta; **faceți dublu clic pe numele unui plugin** pentru a-i deschide editorul într-o fereastră proprie. Starea pluginului se salvează odată cu sesiunea.

**Tragerea pluginurilor.** Trageți un rând din fereastra FX sau un slot din consolă pe altă pistă sau în alt loc dintr-un lanț. Tragerea butonului **FX** al unei piste duce tot lanțul. Țineți apăsat <kbd>Ctrl</kbd> pentru a copia în loc să mutați. Anularea și refacerea funcționează.

**Pornit și oprit.** Bypass-ul din Redwing și comutatorul **POWER** al pluginurilor proprii ale lui Redwing sunt un singur comutator: verde când e pornit, roșu când e oprit. Un plugin care nu se încarcă este marcat și nu oprește proiectul.

Pentru un instrument cu mai multe ieșiri (cum este Drums), faceți clic dreapta pe pista lui → **New track for an instrument output**: o pistă MIDI cântă instrumentul, iar fiecare ieșire primește o pistă cu fader-ul și pluginurile ei.

**Pluginuri lipsă.** O sesiune încarcă doar pluginurile pe care Redwing le-a găsit la scanare, din locul unde le-a găsit. Astfel, o sesiune străină nu poate porni un fișier propriu. Un plugin care nu este în listă apare ca lipsă, își păstrează setările și lasă sunetul să treacă; scanați pluginurile în opțiuni și se va încărca.

**Pluginuri pe un singur clip.** Un ecou pe ultimul cuvânt sau un EQ pe o dublă nereușită nu cere o pistă separată: treceți cu mouse-ul peste un clip audio și apăsați butonul **FX** din colțul lui din stânga sus (sau clic dreapta pe clip → **Clip plugins...**), apoi adăugați-le în fereastra care se deschide. Pe un clip cu pluginuri butonul rămâne vizibil. Sunetul trece prin volumul și fade-urile clipului, pluginurile lui, apoi pluginurile și faderul pistei. Ecourile și reverberația continuă după sfârșitul clipului.

Fiecare bucată a unui clip tăiat sau copiat are propriile copii ale pluginurilor, cu aceleași setări. Ele rulează doar cât clipul se aude și până când coada lui a tăcut 3 secunde (cel mult 10 secunde), așa că celelalte ocupă memorie, dar nu procesor. **Glue clips** scrie pluginurile și coada în fișierul nou, până la clipul următor de pe pistă. Clipurile MIDI, inserturile hardware, automatizarea și LFO-urile nu sunt disponibile aici: folosiți lanțul pistei.

## Inserturi hardware

**Hardware Insert**, din meniul **+ plugin**, pune în lanț un compresor extern, o pedală sau un amplificator de chitară. Setați **Send to output** și **Return from input** pe canalele la care este conectat aparatul (o pereche, sau un singur canal pentru mono) și nivelurile în ambele sensuri.

Sunetul are nevoie de timp ca să iasă și să se întoarcă. Redwing pornește de la ce raportează dispozitivul audio; pentru numărul exact porniți **Measure the latency**: trimite un clic prin aparat și îi așteaptă întoarcerea. Dați mai întâi monitoarele mai încet. Celelalte piste sunt apoi întârziate la fel.

O randare, un freeze sau un bounce printr-un insert hardware merge în timp real, la rata de eșantionare a dispozitivului audio. Înghețați pista când sunetul vă mulțumește, iar aparatul e liber pentru următoarea.

## Rutare și trimiteri

Ieșirea unei piste merge implicit la master; alegeți altă pistă pentru a face un **bus** sau un **grup**, sau **None** pentru ca pista să cânte doar prin trimiterile ei. O **trimitere** (send) copiază sunetul unei piste în alt loc, cu nivelul și panoramarea ei: altă pistă, intrarea de **sidechain** a altei piste (pluginurile de acolo care au una o aud), masterul sau ieșirile dispozitivului, ca pereche stereo sau un singur canal. O trimitere poate începe înainte sau după fader, sau la o ieșire suplimentară a unui plugin instrument (**Aux**). Masterul poate cânta pe mai mult de o pereche de ieșiri. Poate cânta și pe o pistă, de exemplu pentru a ajunge la ieșirile pentru căști prin pluginuri proprii: acea pistă este scoasă din master (nu se poate face o buclă) și înregistrează în continuare doar propriile intrări. Schimbările de ieșiri, trimiteri și cabluri intră în Anulare și Refacere. În panoul **Routing**, trageți capătul unui cablu pe altă mufă pentru a-l muta. Un al doilea cablu de la **In** către o pistă care înregistrează deja de la placa de sunet adaugă încă o intrare: intrările unei piste se amestecă în preluarea ei (o intrare mono cântă în ambele părți ale unei preluări stereo). Până la 8 intrări pe pistă.

![Panoul Routing: pistele, masterul și ieșirile, unite prin cabluri.](img/routing.png)

Panoul **Routing** este un rack. Fiecare pistă, masterul, **Inputs** și **Outputs** ale plăcii de sunet și intrarea **MIDI** sunt module cu mufe; un cablu leagă o mufă de ieșire (partea dreaptă) de una de intrare (partea stângă). O ieșire are o mufă mare pentru perechea stereo și două mici pentru canalele ei stânga și dreapta: din pereche trageți un cablu stereo, dintr-un canal unul mono. Trageți de la o mufă de ieșire la una de intrare (sau pe corpul unei piste sau al masterului) pentru a conecta. Primul cablu al unei piste de la **Out** este ieșirea ei principală, următoarele sunt trimiteri. Cablurile de la **Inputs** sau **MIDI** către **In**-ul unei piste stabilesc ce înregistrează pista și o armează; scoaterea cablului o dezarmează. Faceți dublu clic pe cablul unei trimiteri (sau clic dreapta, *Level, pan, mute...*) pentru a-i stabili nivelul, panoramarea, mute și pre-fader; rotița peste un cablu îi schimbă nivelul. Faceți clic pe un cablu pentru a-l selecta (Delete îl scoate), clic dreapta pentru meniul lui, sau tăiați mai multe cabluri trăgând cu butonul drept peste ele. Trageți modulele pentru a le aranja, mutați vederea cu butonul din mijloc și măriți cu rotița.

# Automatizare

Faceți clic pe **Env** al unei piste pentru a deschide benzi de înfășurătoare pentru **volumul**, **panoramarea**, **mute**-ul ei sau **orice parametru al oricărui plugin VST3 de pe pistă**. Faceți clic pe o bandă pentru a adăuga puncte, trageți-le pentru a modela curba și alegeți forma fiecărui segment (dreaptă, pătrată sau lină) din meniul clic dreapta. Trageți marginea de jos a unei benzi pentru a-i schimba înălțimea.

![O bandă de automatizare sub o pistă: volumul pistei Guitar.](img/automation.png)

Fiecare pistă are un **mod** de automatizare:

| Mod | Ce face |
|---|---|
| **Trim/Read** | Înfășurătoarele se adaugă peste fader și butonul de panoramare. |
| **Read** | Înfășurătoarele comandă volumul și panoramarea. Fader-ul este suprascris. |
| **Touch** | O comandă pe care o țineți scrie înfășurătoarea ei cât timp o țineți. |
| **Latch** | Scrierea începe la prima atingere și durează până la stop. |
| **Write** | Fiecare înfășurătoare afișată scrie tot timpul. |

Mișcările fader-ului, ale butonului de panoramare și ale comenzilor pluginurilor sunt înregistrate în Touch, Latch și Write.

**LFO.** Un LFO mișcă singur volumul, panoramarea sau un parametru al unui plugin cât timp rulează proiectul, fără înfășurătoare. Apăsați **Env** pe o pistă și alegeți ținta de sub **LFO**: se deschide o fereastră cu **forma** (sinus, triunghi, dinte de ferăstrău, pătrat, trepte aleatorii), **viteza** (în Hz, sau în timpi dacă **Urmărește tempoul** e pornit), **adâncimea**, **faza** și, la un parametru de plugin, **centrul** în jurul căruia se mișcă. Schimbările se aud imediat; **Remove** șterge LFO-ul. LFO-ul volumului se adaugă la fader în dB, cel al panoramării la butonul de pan; un LFO pe un parametru care are și înfășurătoare preia controlul. Cât timp rulează proiectul, controalele se setează la fiecare 32 de eșantioane, deci unda urmărește muzica cu precizie de o milisecundă; un plugin care își netezește singur controalele netezește și treptele acestea. Cu proiectul oprit nu se mișcă nimic, iar un control atins de mână rămâne unde l-ați pus; în timpul redării, LFO-ul suprascrie mâna.

**Urmărirea altei piste.** Cu mai multe piste, prima listă din fereastră oferă **Volumul pistei …** pe lângă **Undă**. Volumul acelei piste (după fader, de la -60 dB la 0 dB) mișcă atunci controlul în locul undei: cu cât pista e mai tare, cu atât controlul se depărtează de centru, până la **Adâncime**. **Mai tare îl coboară** inversează asta și coboară, de pildă, un pad sub o voce. **Atac** și **Relaxare** stabilesc cât de repede e urmărit nivelul. Nivelul se citește cu un bloc întârziere, cam 5–10 ms; merge pentru ducking și crescendo, nu pentru poartă de zgomot. O pistă nu se poate urmări pe sine.

# MIDI și piano roll

O pistă MIDI conține clipuri MIDI și un plugin instrument. Armați-o și înregistrați de la o claviatură conectată, sau faceți dublu clic pe un loc gol de pe o pistă MIDI pentru a crea un clip. **Faceți dublu clic pe un clip MIDI** pentru a-l deschide în piano roll.

![Piano roll în panoul de jos: notele sus, velocitățile jos.](img/piano-roll.png)

În piano roll:

- **Dublu clic** pe un loc gol pentru a desena o notă, **dublu clic pe o notă** pentru a o șterge, trageți pentru a o muta, trageți marginea ei pentru a-i schimba dimensiunea. **Trageți peste un loc gol** pentru a selecta notele din dreptunghi (țineți <kbd>Shift</kbd> pentru a adăuga la selecție); notele selectate se mută, își schimbă dimensiunea și velocitatea împreună.
- **Banda de velocitate** editează cât de tare se cântă fiecare notă.
- **Benzile de controler și de pitch bend** desenează și șterg schimbări de control.
- **Quantize** apropie notele de grilă și deschide o căsuță mică: **Strength** (100 % le aliniază exact, mai puțin le mută doar o parte, iar interpretarea rămâne vie) și **Swing** (50 % e drept; 67 % întârzie a doua notă din fiecare pereche de pași spre un aer de triolet, până la 75 %). **Apply** acționează asupra notelor alese sau asupra tuturor. Cu a doua măsură pornită, swing-ul nu se folosește.
- **Score** (butonul din dreapta barei de instrumente) arată aceleași note ca partitură: cheie sol și fa, măsuri în măsura proiectului (și 5/4, 7/8 și altele asemenea, numărate pe grupe, și o schimbare de măsură sau tempo în interiorul clipului), armura dedusă din note, valorile și pauzele calculate pentru dumneavoastră (puncte, legături peste bara de măsură, triolete, optimi și șaisprezecimi grupate, alterații o dată pe măsură). Doar pentru citire; un clic mută cursorul de redare, care urmărește notele în timpul redării. Apăsați din nou **Score** ca să reveniți la piano roll. Ritmul se rotunjește la șaisprezecimi, treizecișidoimi și triolete de optimi (fiecare timp separat), așa că o interpretare foarte liberă merită trecută mai întâi prin Quantize.
- **Tab** (lângă **Score**) arată notele ca tabulatură de chitară: corzile pistei ca linii, numerele de fret pe ele, ritmul dedesubt. Coarda și fretul sunt găsite pentru dumneavoastră, ca mâna să se miște cât mai puțin și un acord să încapă în câteva freturi; o notă la care nu ajunge nicio coardă arată un **?**. Lista de deasupra butonului este acordajul pistei (standard, drop D, un semiton mai jos, D standard, open G, DADGAD, 7 corzi, bas cu 4 și 5 corzi, ukulele). O notă venită dintr-un fișier Guitar Pro își păstrează coarda și fretul.
- Lista **grid** de deasupra notelor are și triolete (**1/4T**, **1/8T**, **1/16T**, **1/32T** și **1/2T**): notele se desenează, se aliniază și se cuantizează la ele.
- Trei butoane de **formă** (dreptunghi, triunghi, romb) schimbă cum sunt desenate notele selectate, sau cum vor fi desenate următoarele note noi: pe o pistă de tobe ele deosebesc, de exemplu, un hi-hat deschis de unul închis. Este doar un aspect (salvat cu sesiunea), sunetul nu se schimbă. **Banda de velocitate** este colorată după velocitate, de la albastru (încet) prin verde și chihlimbar până la roșu (tare).
- **2nd time signature** (lângă **grid**, și în bara de transport) așază o a doua măsură peste prima, în același tempo: de exemplu 4/4 peste 7/8. Liniile ei de măsură sunt desenate în verde-albastru (timpii ei mai deschiși), numărate de la începutul piesei sau al schimbării de tempo, așa că cele două metrice se îndepărtează și se întâlnesc din nou. Este o setare a proiectului, salvată cu sesiunea, și funcționează și pe cronologie. Cât timp este pornită, notele și clipurile se aliniază la cea mai apropiată linie din oricare grilă, iar **Quantize** la fel.
- **Humanize** relaxează notele selectate (pe toate când niciuna nu e selectată): o deplasare aleatorie a fiecărui început (până la valoarea **Timing**, în ms, în ambele sensuri) și a fiecărei velocități (până la **Velocity**), apoi **Apply**. <kbd>Ctrl</kbd>+<kbd>Z</kbd> o anulează.
- Clipurile MIDI suprapuse pe o pistă cântă fiecare notă de două ori sau mai mult: partea comună este hașurată în roșu cu o insignă **×N**, iar în piano roll o notă scrisă de două ori în același loc are contur roșu și **×N**.
- <kbd>Ctrl</kbd>+<kbd>C</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd> și <kbd>Ctrl</kbd>+<kbd>V</kbd> copiază, decupează și lipesc notele selectate, și în alt clip. Se lipesc la cursorul de redare (la marginea stângă a vederii când cursorul este în afara clipului), pe grilă.
- O claviatură din stânga cântă instrumentul pistei ca să auziți ce desenați.
- Când instrumentul își numește notele (Drums o face), claviatura arată numele: toba mare, toba mică și așa mai departe.
- <kbd>Shift</kbd> + rotița (sau o rotiță laterală) și bara de jos derulează în timp, rotița derulează în sus și în jos, <kbd>Ctrl</kbd> + rotița face zoom.

![Aceleași note ca tabulatură.](img/piano-roll-tab.png)

![Aceleași note ca partitură.](img/piano-roll-score.png)

**Export to a .mid file** este în meniul clic dreapta al unui clip MIDI. Mai multe clipuri se scriu câte o pistă fiecare, plasate ca în proiect, cu harta de tempo.

**Export the MIDI clips as a score (MusicXML)**, **Save the score as a PDF** și **Print the score** sunt în același meniu. MusicXML se deschide în MuseScore, Sibelius, Finale, Dorico și altele: o partidă pentru fiecare clip, cu portative, armură, legături, triolete și tempo ca în vederea de partitură. PDF-ul are pagini A4 cu note negre pe alb (primul clip ales); **Print the score** trimite aceleași pagini la imprimanta implicită (e nevoie de comanda `lp` din CUPS). Ca să aduceți o partitură, trageți un fișier **.musicxml**, **.xml** sau **.mxl** pe timeline sau folosiți **Import**: fiecare partidă devine o pistă MIDI, pusă pe măsurile proiectului din locul ales (tempoul fișierului nu se preia; dacă diferă, se anunță).

**Export the MIDI clips as a tab (Guitar Pro)**, **Save the tab as a PDF** și **Print the tab** sunt în același meniu. Fișierul este Guitar Pro 7/8 (**.gp**): o pistă pentru fiecare clip, cu acordaj, corzi și freturi, legături, triolete, armură, măsuri și tempo. Îl citesc Guitar Pro 7 și 8 și TuxGuitar; efectele se scriu și ele (bend, slide, hammer-on și pull-off, vibrato, palm mute, note mute și fantomă, armonice, let ring, triluri, accente, lovituri); notele de ornament, tremolo picking și staccato nu (o notă de ornament devine o notă scurtă). Un fișier **.gp** tras pe timeline sau deschis cu **Import** devine o pistă MIDI pentru fiecare pistă din fișier, cu corzile, freturile și acordajul păstrate; O pistă de baterie din fișier primește pluginul **Drums**, iar sunetele ei devin note de baterie General MIDI, deci cântă imediat; sunetele pe care kiturile noastre nu le au (mai ales percuția) se omit. Un acordaj care nu e în listă se arată prin notele lui. Vechile **.gp5**, **.gp4**, **.gp3** (și **.gtp** din acele versiuni) și **.gpx** (Guitar Pro 6) se citesc și ele, după începutul fișierului; Guitar Pro 1 și 2 nu. Repetările și finalurile alternative se desfășoară așa cum sună; bend-urile, slide-urile, hammer-on, vibrato, palm mute, notele mute și fantomă, armonicele și restul se păstrează; **Tab** le desenează semnele, iar la redarea pistei devin ce poate spune MIDI: bend-urile și slide-urile ca pitch bend (instrumentul trebuie să îndoaie două semitonuri, ca ale noastre; un bend mișcă tot acordul), hammer-on, pull-off și slide-urile legato ca note care se suprapun (pluginul **Guitar** cântă atunci hammer-on-ul lui), notele mute scurte și încet, armonicele cu o octavă sau mai sus, tremolo picking și trilurile ca note repetate, loviturile ca note puțin decalate. Exportul MIDI sună la fel. Dacă proiectul e gol, ia tempoul fișierului; altfel îl păstrează pe al lui și un mesaj spune tempoul fișierului.

# Acorduri

Redwing poate scrie nume de acorduri deasupra clipurilor unei piste.

![Nume de acorduri găsite pe o pistă de chitară.](img/chords.png)

- Clic dreapta pe antetul unei piste → **Detect chords**. Audio este citit prin Basic Pitch, MIDI din notele lui; acordurile se caută timp cu timp la tempoul proiectului, deci stabiliți mai întâi tempoul.
- **Remove chords** le scoate.
- Faceți dublu clic pe un nume pentru a-l schimba (un nume gol îl elimină).
- Clic dreapta pe un clip → **Add a chord here...** adaugă unul manual.

!!! note "Verificați-le după ureche"
    Numele sunt o estimare. O interpretare curată și constantă dă cel mai bun rezultat.

# Randare

**File → Render mix to WAV, FLAC or MP3** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd>) scrie rezultatul pe disc. Alegeți:

- **partea**: tot proiectul, selecția de timp sau o regiune (o regiune poate fi randată și din propriul meniu);
- **formatul**, după extensia fișierului: WAV pe 16, 24 sau 32 de biți (virgulă mobilă), FLAC pe 16 sau 24 de biți (fără pierderi și mai mic; 32 de biți devin 24), sau MP3;
- **rata de eșantionare**: cea a dispozitivului sau oricare alegeți;
- **stems**: un fișier pe pistă în loc de mix.

Apare o fereastră de progres; o puteți anula.

!!! note "MP3 are nevoie de ffmpeg"
    Exportul MP3 folosește ffmpeg, care se instalează separat (pe Ubuntu: `sudo apt install ffmpeg`). **Options → General** arată dacă Redwing l-a găsit. Exportul WAV funcționează fără el.

# Trouble Spot (loc problematic)

Ceva bubuie sau doare în mix? Cât timp proiectul cântă, țineți apăsat **H** cât timp auziți problema (o apăsare scurtă înseamnă „chiar acum"). Redarea se oprește și se deschide o fereastră: spectrul acelei bucăți, cu până la trei locuri care ies în evidență, și câte un card pentru fiecare, cu numele pe care i-l dau muzicienii (Boom, Mud, Boxy, Honk, Harsh, Sizzle), frecvența lui și pistele din care provine, cu partea lor. Cu proiectul oprit, selectați o bucată de timp și alegeți **File → Trouble Spot (the time selection)**.

![Trouble Spot: spectrul cu trei locuri și câte un card pentru fiecare.](img/trouble-spot.png)

- Butonul **play** al unui card (sau punctul lui de pe spectru) repetă în buclă doar acea bandă a mixului; cel mic de sub o pistă, doar partea acelei piste. Cel mare de deasupra cardurilor repetă toată bucata. Apăsați din nou pentru a opri.
- **✂ -4 dB** pune o tăiere în clopot la acea frecvență pe EQ-ul pistei. Bucata este măsurată din nou, iar **Before** o redă așa cum era. **Ctrl+Z** anulează tăierea.

Frecvențele sunt candidate, nu un verdict: o notă tare obișnuită iese și ea în evidență, așa că lăsați urechea să decidă.

# Mix doctor și referință

**File → Mix doctor** randează masterul și fiecare pistă și măsoară volumul (LUFS), vârfurile, clipping-ul, faza, decalajul DC și spectrul, apoi enumeră ce pare greșit.

- Alegeți o constatare și apăsați **Apply** pentru a o repara: o schimbare de fader, o tăiere de EQ pentru o pistă care maschează, sau markere în locurile cu clipping. Reparațiile pot fi anulate.
- **Auto-balance** stabilește fader-ele tuturor pistelor la un echilibru rezonabil la aproximativ −14 LUFS și ține vârfurile sub −1 dB.
- **Compare with a reference…** (și **File → Compare the mix with a reference song**) măsoară mixul dvs. față de o melodie care vă place și desenează ambele spectre.
- **Match master EQ** adaugă tăieri și accentuări în clopot la EQ-ul masterului până când spectrul mixului dvs. se apropie de cel al referinței.
- **Analyse again** măsoară din nou după modificările dvs.

Tăierile de EQ făcute pe o pistă pot fi scoase cu **Clear the EQ cuts** din meniul antetului ei.

# Stems și audio în MIDI

Clic dreapta pe un clip audio:

- **Separate stems: drums, bass, vocals, other** împarte înregistrarea în patru părți. **Separate stems: 6, with guitar and piano** dă șase. Părțile apar ca piste noi într-un folder numit după clip.
- **Audio to MIDI** scrie notele clipului pe o pistă MIDI nouă.

Ambele rulează pe propriul calculator; nimic din audio dvs. nu este trimis nicăieri. Fișierele lungi durează.

!!! note "Modelul de stems se descarcă"
    Modelul de stems nu face parte din Redwing. Prima dată când separați stems, Redwing îl descarcă o dată (110 sau 170 MB, în `Documents/Redwing/Models`) și îl verifică. Aceasta are nevoie de programul `curl`, pe care Windows 10 și mai noi îl includ, iar Ubuntu îl are ca pachet. Ponderile acestui model provin de la Demucs al Meta, a cărui licență pentru ele nu este clară, așa că folosiți separarea stems doar pentru lucru necomercial.

# Editor de înălțime

Pentru o înregistrare cu **o singură voce sau un singur instrument odată** (o voce, un solo, un bas), Redwing găsește notele și te lasă să editezi fiecare notă, asemănător cu Melodyne. Dă dublu clic pe un clip audio sau alege din meniul lui **Pitch editor (move single notes)...**. Panoul de jos trece la editorul de înălțime (are propriul tab și o intrare în meniul View și poate fi detașat într-o fereastră ca celelalte panouri). Arată o grilă de înălțime: fiecare notă găsită este un bloc, iar linia subțire deasupra este înălțimea așa cum a fost cântată. Axa orizontală este timpul clipului. Editorul lucrează cu o singură voce odată: acordurile și mixurile dense nu sunt citite corect.

![Editorul de înălțime: note ca blocuri pe o grilă de înălțime, modificările arătate cu un contur acolo unde era nota.](img/pitch-editor.png)

**Unealta Select** (<kbd>V</kbd>)

- Un clic selectează o notă, <kbd>Shift</kbd> sau <kbd>Ctrl</kbd> adaugă la selecție, un dreptunghi tras peste spațiul gol selectează tot ce atinge. <kbd>Ctrl</kbd>+<kbd>A</kbd> selectează tot, <kbd>Esc</kbd> anulează selecția. Un clic pe spațiul gol pune cursorul de redare acolo.
- **Trage o notă în sus sau în jos** ca să-i muți înălțimea; toate notele selectate se mișcă împreună. Ea se așază pe o notă din tonalitate; cu <kbd>Alt</kbd> se mișcă liber. Săgețile mută selecția cu un semiton (<kbd>Shift</kbd>: o octavă). Conturul arată unde era nota.
- **Dublu clic** pe o notă o aduce la cea mai apropiată notă din tonalitate; încă un dublu clic o pune la loc (și readuce o notă ștearsă).
- **Trage marginea stângă sau dreaptă** a unei note ca să schimbi unde începe sau unde se termină. O notă vecină care o atinge urmează marginea.
- **Snap** apropie notele selectate (toate, dacă nu e selectată niciuna) de cea mai apropiată notă din tonalitate.

**Key** și **Strength** (al doilea rând al barei) stabilesc spre ce trag Snap și dublu clic: o tonică și o scară (cromatică, major, minor, pentatonică majoră sau minoră) și cât de tare, de la 0 la 100 %. Rândurile din afara tonalității sunt întunecate, iar notele trase se așază pe note din tonalitate. Cu **Audition** pornit, un clic pe o notă o redă.

**Unealta Split** (<kbd>S</kbd>) taie în două nota de sub cursor, acolo unde faci clic. **Join** (<kbd>J</kbd>) face o singură notă din notele selectate. **Delete** (<kbd>Delete</kbd>) amuțește notele selectate (rămân ca un bloc punctat; ștergerea încă o dată le readuce).

**Unealta Time** (<kbd>T</kbd>): trage o notă ca s-o muți în timp, sau marginea ei ca s-o întinzi. Sunetul din jur este întins ca să facă loc; se face cu markere de întindere, pe care le poți ajusta apoi pe timeline. Cu mai multe note selectate, tragerea le mută pe toate.

**Cursoarele** acționează asupra notelor selectate: **Vibrato** (100 % cum a fost cântat, 0 % drept, 200 % de două ori mai adânc), **Tremolo** (la fel pentru variația volumului), **Drift** (cât din deriva lentă a înălțimii dintr-o notă este eliminată), **Glide** (cât durează nota să alunece spre înălțimea ei de la nota dinainte, ca o notă mutată să nu sară) și **Gain**. Dublu clic pe un cursor îl resetează. **Reset all** renunță la toate modificările notelor clipului.

Vederea se mută cu rotița mouse-ului (înălțime), <kbd>Shift</kbd>+rotiță (timp), <kbd>Ctrl</kbd>+rotiță (zoom pe timp), <kbd>Alt</kbd>+rotiță (zoom pe înălțime) sau trăgând cu butonul din mijloc. Fiecare modificare este un pas de anulare (<kbd>Ctrl</kbd>+<kbd>Z</kbd>). Rezultatul se calculează în fundal, ca la întindere, și se redă împreună cu clipul. Notele mutate își păstrează durata și vocala (formanții se păstrează); mutările foarte mari sună mai puțin natural.

# Control de la distanță

Scripturile și asistenții AI pot comanda Redwing printr-un API local. Porniți-l din **Options → General → Remote control (API)**, sau porniți Redwing cu `--api`. Ascultă doar pe acest calculator, are nevoie de secretul scris în `api.json` și este oprit implicit. Metodele sunt descrise în `docs/API.md` din codul sursă.

# Aspect și opțiuni

- **Theme** este în meniul View și în Options → General: **Light** (implicit, o temă blândă), **Dark**, sau **Follow the system theme**, care comută odată cu setarea deschis/închis a desktopului cât timp rulează Redwing (pe GNOME și Ubuntu: Setări → Aspect → Stil).
- **Classic light** și **Classic dark** (View → Theme și Options → General) sunt aspectele de dinainte Light și Dark: gri albăstrui, butoane rotunde deschise cu arc colorat, o culoare pe pistă și pe modul. Light și Dark obișnuite sunt doar alb, negru și gri, cu un singur set de controale pentru host și toate pluginurile. Reperele de culoare din acest manual (o pistă înghețată colorată în albastru, comutatoare de pornire verzi și roșii, linii de măsură turcoaz) se văd în Classic și în skin-uri; în aspectul implicit sunt nuanțe de gri.
- **Skin-urile** schimbă înseși controalele, nu doar culorile: **View → Theme → Vatra** (panou gri de hardware, butoane și clape gri închis, un singur accent portocaliu, indicatoare LED), **Lumen** (panou deschis, butoane negre lucioase cu capac pastel, capac mic negru la fader, clape care se aprind), **Linen** (hârtie crem, carduri albe, butoane deschise cu un arc fin chihlimbar, faderi foarte subțiri, clape în formă de pilulă, indicatoare cu linii subțiri), **Ember** (aproape negru, linii subțiri portocalii, butoane închise mate cu un arc fin de accent) și **Porcelain** (alb și calm, butoane albe cu un inel fin de puncte, linii subțiri închise). Skin-urile au propriul aspect (Ember este închis, celelalte deschise), deci Dark nu li se aplică; alegerea Light, Dark sau a temei sistemului readuce aspectul blând. Într-un skin, mixerul arată o scară în dB lângă fader, eticheta **PAN** și numele pistelor cu majuscule, iar claviatura MIDI virtuală ocupă toată lățimea ferestrei. Și plugin-urile proprii Redwing urmează skin-ul. Alegerea se păstrează între porniri.

![Cele opt aspecte: Light, Dark, Vatra, Lumen, Linen, Ember, Porcelain și Classic light.](img/skins.png)

- **Bara de unelte** poate fi redusă: alegeți ce butoane se arată.
- **Snap to grid** este în meniul View; țineți apăsat <kbd>Alt</kbd> în timp ce trageți pentru a-l ocoli pentru o singură mișcare. Lista **grid** din bara de transport stabilește pasul cronologiei: **1/2**, **1/4**, **1/8**, **1/16**, **1/32** sau **1/64** dintr-o notă întreagă, sau **Auto**, care urmează zoom-ul. Liniile fine apar când măriți destul. Piano roll-ul are propria listă **grid** cu aceiași pași.
- **Shortcuts**: valorile implicite din Reaper, toate reasignabile în **Options → Shortcuts**. Puteți stabili o tastă, adăuga a doua, scoate una, reveni la valoarea implicită a unei comenzi sau le puteți reseta pe toate.

# Efecte

Efectele lui Redwing sunt pluginuri VST3 obișnuite: adăugați-le pe o pistă ca pe orice alt plugin. Fiecare are un comutator **POWER**. Împreună formează un rig de chitară: puneți pe o pistă un gate, un drive, **Amp Sim**, **Cab Sim** și efectele de timp.

![Amp Sim.](img/amp-sim.png)

## Tuner

Un acordor cu două moduri, alese cu **MODE**: **Chromatic** arată cea mai apropiată notă, **Guitar** arată cea mai apropiată coardă din acordajul ales cu **TUNING** (Standard, Drop D, Drop C, Half Step Down, Open G, Open D, Open E, Open A, DADGAD). Chitara trece prin el sau este redusă la tăcere cu **MUTE**.

![Tuner.](img/fx-tuner.png)

## Noise Gate

Face liniște în chitară între note. Pragul este desenat pe graficul semnalului, ca să-l puteți regla din ochi.

![Noise Gate.](img/fx-noisegate.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Threshold** | -90 la 0 dB | -60 dB |
| **Attack** | 0,1 la 50 ms | 1 ms |
| **Release** | 5 la 1000 ms | 100 ms |

## Denoiser

Scoate zgomotul de fond dintr-o voce: șuierat, ventilatoare, bâzâit de calculator și ambianța camerei.

![Denoiser.](img/fx-denoiser.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Amount** | 0 la 100 % | 70 % |
| **Mode** | AI sau Classic | AI |

**AI** folosește [RNNoise](https://gitlab.xiph.org/xiph/rnnoise), o rețea neuronală antrenată pe vorbire și zgomot. **Classic** este un gate spectral care urmărește singur pragul de zgomot și merge cel mai bine pe zgomot constant. Butonul **Mode** comută între ele. Mai mult **Amount** înseamnă mai curat, dar poate face vocea subțire sau apoasă; pentru cântat, de obicei sunt de ajuns 25 până la 30 %.

!!! warning "Monitorizarea în timp ce cântați"
    Denoiser adaugă o întârziere de aproximativ 30 ms în ambele moduri. Redwing aliniază pista automat, dar întârzierea este prea lungă ca să vă ascultați prin el: porniți-l după înregistrare.

## Compressor

Un compresor cu două moduri, comutate cu butoanele **Simple** și **Full** din antet. Simple este un compresor în stilul Dyna Comp cu patru butoane rotative. Full are toate comenzile, canale stereo legate și o intrare sidechain. Un Compressor nou sau unul dintr-o sesiune mai veche se deschide în Simple.

### Simple

**Sustain** coboară pragul și ridică raportul în același timp, cu gain de compensare automat. **Blend** amestecă sunetul uscat pentru compresie paralelă.

![Compressor, modul Simple.](img/fx-compressor.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Sustain** | 0 la 10 | 5 |
| **Attack** | 1 la 50 ms | 1 ms |
| **Level** | -12 la 12 dB | 0 dB |
| **Blend** | 0 la 100 % | 100 % |

### Full

Graficul din stânga este curba: nivelul de ieșire în funcție de cel de intrare. Cel din dreapta arată ultimele trei secunde: intrarea, ieșirea și reducerea, care atârnă de sus, cu valoarea ei maximă în dB.

![Compressor, modul Full.](img/fx-compressor-full.png)

| Comandă | Interval | Implicit | Ce face |
|---|---|---|---|
| **Threshold** | -60 la 0 dB | -24 dB | Nivelul de la care începe compresia. |
| **Ratio** | 1:1 la ∞:1 | 4:1 | Cât se ia din nivelul de peste prag. ∞:1 nu îl lasă peste prag după ce a trecut **Attack**. |
| **Attack** | 0,1 la 200 ms | 5 ms | Cât de repede scade nivelul. |
| **Hold** | 0 la 500 ms | 20 ms | Cât se menține reducerea înainte de revenire. |
| **Release** | 10 la 2000 ms | 150 ms | Cât de repede revine nivelul. |
| **Knee** | 0 la 24 dB | 6 dB | Cât de treptat începe compresia în jurul pragului. |
| **Range** | 0 la 60 dB | Fără limită | Cu cât poate scădea nivelul cel mult. La 6 dB nu scade niciodată cu mai mult de 6 dB. |
| **Makeup** | -12 la 24 dB | 0 dB | Amplificarea de după compresie. |
| **Auto Makeup** | Pornit/Oprit | Oprit | Calculează compensarea din Threshold, Ratio, Knee și Range. Cu **External** este 0 dB. |
| **Auto Release** | Pornit/Oprit | Oprit | Revenirea urmează semnalul: vârfurile scurte revin în aproximativ 30 ms, o reducere care a durat (cam 12 dB timp de 400 ms) într-o secundă. **Release** nu se folosește atunci. |
| **Mix** | 0 la 100 % | 100 % | Cât sunet comprimat se amestecă cu cel uscat. |
| **Stereo Link** | 0 la 100 % | 100 % | La 100 % ambele canale scad împreună, iar imaginea stereo rămâne pe loc. La 0 % fiecare lucrează separat. |
| **Detector** | Peak, RMS | Peak | Peak prinde loviturile izolate, RMS urmărește volumul mediu. |
| **Sidechain** | Internal, External | Internal | Ce ascultă detectorul: pista însăși sau intrarea sidechain. |
| **High-pass** | Oprit, 21 la 1000 Hz | Oprit | Scoate joasele din ce aude detectorul, ca să nu comande compresia. Sunetul în sine nu este filtrat. |
| **Low-pass** | 1000 la 20000 Hz | Oprit | Scoate înaltele din ce aude detectorul; împreună cu **High-pass** rămâne o bandă. Sunetul în sine nu este filtrat. |
| **Lookahead** | 0 la 10 ms | Oprit | Întârzie sunetul cu atât, ca reducerea să poată începe înainte să sosească un vârf, iar atacul să nu lase să treacă începutul lui. Pluginul raportează întârzierea gazdei, care aliniază după ea celelalte piste. Oprit: fără întârziere. Simple nu are lookahead. |
| **Listen** | Pornit/Oprit | Oprit | Redă ce aude detectorul. |

!!! tip "Cum cobori un bas sub tobă mare"
    Puneți Compressor pe pista de bas, porniți-l și alegeți **Full** și **External**. Pe pista tobei mari adăugați o trimitere către intrarea **sidechain** a pistei de bas. Coborâți **Threshold** până când basul cedează la fiecare lovitură, stabiliți adâncimea cu **Range** și viteza revenirii cu **Release**.

## De-Esser

Îmblânzește sunetele aspre *s* și *ș* coborând o bandă în jurul frecvenței alese, doar cât timp este tare.

![De-Esser.](img/fx-deesser.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Freq** | 3 la 10 kHz | 6,5 kHz |
| **Thresh** | -50 la 0 dB | -28 dB |
| **Range** | 0 la 20 dB (cât reduce cel mult) | 6 dB |

Setați **Freq** mai jos pentru voci de bărbat și mai sus pentru voci de femeie.

## Leveler

Ridică încet pasajele line și coboară pe cele tari spre un volum țintă, așa cum ați mișca fader-ul cu mâna. Stă pe loc în pauze și nu schimbă caracterul cuvintelor singure așa cum o face un compresor.

![Leveler.](img/fx-leveler.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Amount** | 0 la 100 % (până la ±12 dB) | 50 % |

!!! tip "Un lanț pentru voce"
    Pentru vorbire sau cântat, puneți-le pe o pistă, în această ordine: **High Pass**, **Denoiser**, **Noise Gate**, **De-Esser**, un EQ, **Leveler**, **Compressor**, **Saturator**, **Reverb** sau **Delay**, **Limiter**.

## Vocal Rider

Mișcă faderul vocii în locul dumneavoastră: aduce vocea la un nivel țintă, dar nu mai departe decât intervalul permis. Sub **Floor** (pauze, respirații) faderul stă pe loc. **Leveler** face asta cu un singur buton; aici reglați fiecare parte. Bara **RIDE** arată unde este faderul acum.

![Vocal Rider.](img/fx-vocalrider.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Target** | -40 la -6 dB | -18 dB |
| **Above Music** | -12 la 12 dB | 0 dB |
| **Range** | 0 la 12 dB | 6 dB |
| **Speed** | 0 la 100 % | 50 % |
| **Floor** | -70 la -20 dB | -45 dB |
| **Output** | -12 la 12 dB | 0 dB |

**Follow music** ține vocea nu la un nivel fix, ci la **Above Music** față de nivelul muzicii, așa că urcă odată cu un refren puternic. Trimiteți muzica fără voce la intrarea **sidechain** a pistei de voce. Dacă pe sidechain nu este nimic, se aplică **Target**.

Puneți-l înaintea compresorului: acesta primește o voce uniformă și lucrează mai puțin.

## Overdrive

Un overdrive în stilul TS808, cu clipping-ul în bucla de reacție.

![Overdrive.](img/fx-overdrive.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Drive** | 0 la 10 | 5 |
| **Tone** | 0 la 10 | 5 |
| **Level** | 0 la 10 | 5 |

## Amp Sim

Rulează capturi Neural Amp Modeler (NAM) ale unor amplificatoare reale. **AMP MODEL** alege captura. **Input**, **Bass**, **Low Mid**, **High Mid** și **High** modelează sunetul înainte de model, **Presence** după el, iar **Output** stabilește nivelul. Fiecare fișier `.nam` din `~/Documents/Redwing/AmpSim` apare în listă (subfolderele ca submeniuri); orice alt fișier poate fi încărcat cu **Choose file…**.

| Comandă | Interval | Implicit |
|---|---|---|
| **Input** | -20 la 20 dB | 0 dB |
| **Bass** | -12 la 12 dB | 0 dB |
| **Low Mid** | -12 la 12 dB | 0 dB |
| **High Mid** | -12 la 12 dB | 0 dB |
| **High** | -12 la 12 dB | 0 dB |
| **Presence** | -12 la 12 dB | 0 dB |
| **Output** | -40 la 12 dB | 0 dB |

## Tube Amp

Un amplificator de chitară construit din circuitul lui, nu dintr-o înregistrare: trepte de câștig 12AX7 (una dintre ele polarizată la rece, deci taie întâi pe o parte), comanda de gain cu condensatorul ei de strălucire, un control de ton treble/middle/bass, volumul master și o treaptă de putere push-pull cu transformator de ieșire, sarcină de difuzor și reacție negativă care se lasă sub sarcină. Fiecare piesă este calculată eșantion cu eșantion la de patru ori rata de eșantionare. Nu are difuzor, deci puneți **Cab Sim** după el.

![Tube Amp.](img/fx-tubeamp.png)

**Model** comută între patru amplificatoare, fiecare cu valorile pieselor unui cap clasic cu câștig mare (luate din scheme publicate; câteva valori care nu s-au putut citi sunt cele obișnuite pentru acea treaptă):

| Model | Caracter |
|---|---|
| **Brit Lead** | Un cap lead britanic de 100 W cu master volume: trei trepte, limitatorul rece cu un catod de 10k nedecuplat, controlul de ton cu pantă de 33k. Reacționează la cât de tare cântați. |
| **Cascade** | Un cap lead american în cascadă: patru trepte, sarcini de anod de 220k, un limitator foarte rece de 39k, rezistența de pantă la 47k. Treapta de putere rămâne curată, toată distorsiunea este în preamplificator. |
| **Rectified** | Un cap rectifier cu trei canale (canalul roșu): patru trepte, atenuatoare mari și un condensator de strălucire de 2 nF, un control de ton de 680 pF în stil Fender. Strâns, câștig mare, cel mai mult sag. |
| **Euro Lead** | Un cap german cu câștig mare (canalul lead): patru trepte cu catozii complet decuplați, un condensator de bas de 220 nF și o rezistență de pantă de 100k în controlul de ton, un potențiometru de înalte liniar. Cel mai mult câștig. |

**Gain** este volumul preamplificatorului: cu cât este mai mare, cu atât mai devreme taie treptele, iar la setări mici amplificatorul urmărește cât de tare cântați. **Master** comandă treapta de putere: jos înseamnă marjă curată, sus înseamnă saturația etajului de putere. **Presence** abate înaltele din reacția negativă a treptei de putere, astfel că înaltele și rezonanța difuzorului se aud mai mult. **Input** este o reglare fină pentru nivelul pe care îl dă interfața dvs. (un semnal slab face amplificatorul să sune ca și cum Gain ar fi mai jos). Schimbarea modelului în timp ce cântați repornește circuitul, deci pocnește.

| Comandă | Interval | Implicit |
|---|---|---|
| **Model** | Brit Lead, Cascade, Rectified, Euro Lead | Brit Lead |
| **Input** | -20 la 20 dB | 0 dB |
| **Gain** | 0 la 10 | 5 |
| **Bass** | 0 la 10 | 5 |
| **Middle** | 0 la 10 | 6 |
| **Treble** | 0 la 10 | 6 |
| **Presence** | 0 la 10 | 5 |
| **Master** | 0 la 10 | 5 |
| **Output** | -40 la 12 dB | 0 dB |

## Cab Sim

Redă până la două răspunsuri la impuls de boxă simultan, fiecare cu nivelul ei. **CABINET IR** și **CABINET IR 2** aleg impulsurile; fiecare fișier WAV, AIFF sau FLAC din `~/Documents/Redwing/CabSim` este listat (subfolderele ca submeniuri), iar **Choose file…** ia orice alt fișier. Folosiți două boxe sau microfoane diferite și amestecați-le cu nivelurile.

![Cab Sim.](img/fx-cabsim.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Level A** | -24 la 12 dB | 0 dB |
| **Level B** | -24 la 12 dB | 0 dB |

## Graphic EQ

Un egalizor grafic în stilul GE-7, cu șapte benzi de octavă de la 100 Hz la 6,4 kHz și o comandă **Level**, cu spectru în timp real. Fiecare bandă merge la ±15 dB, iar fiecare bandă și nivelul sunt implicit la 0 dB.

![Graphic EQ.](img/fx-graphiceq.png)

| Banda | Interval |
|---|---|
| **100 Hz**, **200 Hz**, **400 Hz**, **800 Hz**, **1.6 kHz**, **3.2 kHz**, **6.4 kHz** | −15 la +15 dB |
| **Level** | −15 la +15 dB |

## High Pass, Low Pass și Band Pass

Trei filtre cu o curbă de răspuns desenată.

![High Pass.](img/fx-highpass.png)

![Band Pass.](img/fx-bandpass.png)

| Filtru | Interval de frecvență | Implicit |
|---|---|---|
| **High Pass** | 20 Hz la 2 kHz | 80 Hz |
| **Low Pass** | 500 Hz la 20 kHz | 6 kHz |
| **Band Pass** | 100 Hz la 5 kHz | 800 Hz |

**Resonance** merge de la 0,5 la 10 (implicit 0,707, iar 2 la Band Pass). **Slope** la High Pass și Low Pass este 6, 12, 18, 24, 36 sau 48 dB pe octavă. Au ducking prin sidechain.

## Bit Crusher

Un efect lo-fi care reduce adâncimea de biți și rata de eșantionare.

![Bit Crusher.](img/fx-bitcrusher.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Drive** | 0 la 24 dB | 0 dB |
| **Bits** | 1 la 16 | 8 |
| **Rate** | 1000 la 48000 Hz | 12000 Hz |
| **Mix** | 0 la 100 % | 100 % |
| **Level** | -12 la 12 dB | 0 dB |

## Fuzz

Un fuzz în stilul Big Muff, cu două trepte de clipping (supraeșantionat de patru ori).

![Fuzz.](img/fx-fuzz.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Fuzz** | 0 la 10 | 7 |
| **Tone** | 0 la 10 | 5 |
| **Level** | 0 la 10 | 5 |
| **Bias** | 0 la 10 | 5 |

## Saturator

Saturație care adaugă căldură și densitate armonică, amestecată în paralel. **Type** alege caracterul: **Tube** (asimetric, cald), **Tape** (moale, mai înfundat când e forțat) sau **Transistor** (curat până la o limită dură). **Tone** înclină sunetul saturat spre întunecat sau luminos. Nivelul rămâne egalat când rotești **Drive**, așa că auzi caracterul, nu volumul.

![Saturator.](img/fx-saturator.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Type** | Tube, Tape, Transistor | Tube |
| **Drive** | 0 la 100 % | 25 % |
| **Tone** | -100 la 100 % | 0 % |
| **Mix** | 0 la 100 % | 50 % |
| **Output** | -12 la 12 dB | 0 dB |

## Parametric EQ

Patru benzi: un shelf de joase, două benzi în clopot și un shelf de înalte, cu curbă de răspuns.

![Parametric EQ.](img/fx-parametriceq.png)

| Banda | Interval de frecvență | Implicit | Q implicit |
|---|---|---|---|
| **Low** | 30 la 400 Hz | 100 Hz | 0,7 |
| **Low Mid** | 100 Hz la 2 kHz | 400 Hz | 1,0 |
| **High Mid** | 500 Hz la 8 kHz | 2 kHz | 1,0 |
| **High** | 2 la 16 kHz | 6 kHz | 0,7 |

Fiecare bandă are **Gain** (−15 la +15 dB), **Freq** și **Q** (0,2 la 8). **Level** (−12 la +12 dB) stabilește ieșirea.

## Mid-Side EQ

Împarte un sunet stereo în **mid** (ce au în comun cele două canale: voce, toba mare, bas) și **side** (ce le deosebește: lățimea chitarelor, reverberația, cinelele), egalizează fiecare parte separat și le pune la loc. Taie gravele din side ca să ții basul în centru, ridică înaltele din side ca să deschizi un zid de chitare sau scoate din mid unde vocea are nevoie de loc. O intrare mono nu are side și iese ca mid.

![Mid-Side EQ.](img/fx-midsideeq.png)

Fiecare dintre cele două căi, **Mid** și **Side**, are un shelf de joase, un vârf și un shelf de înalte, fiecare cu **Gain** (−15 la +15 dB) și **Freq**, vârful și cu **Q** (0,2 la 8), și un **Level** (−12 la +12 dB). **Side Level** în jos îngustează sunetul, în sus îl lărgește. **Mono Below** (20 la 400 Hz, oprit la 20) scoate din side tot ce e sub această frecvență, astfel încât basul rămâne în centru; shelf-ul de joase al side lucrează deasupra.

## Spectra EQ

Un EQ dinamic cu 24 de benzi pe o curbă interactivă, cu un spectru în spate. Adăugați benzi pe curbă, trageți-le și alegeți tipul lor.

![Spectra EQ.](img/fx-spectraeq.png)

| Comandă (pe bandă) | Interval | Ce face |
|---|---|---|
| **On** | | Pornește banda. |
| **Type** | Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass, Tilt Shelf | Forma benzii. |
| **Freq** | 20 Hz la 20 kHz | Frecvența centrală sau de margine. |
| **Gain** | −30 la +30 dB | Cât accentuează sau taie. |
| **Q** | 0,1 la 30 | Lățimea benzii. |
| **Slope** | 6, 12, 18, 24, 36, 48, 72, 96 dB/oct | Abruptul tăierilor. |
| **Dynamic** | | Face banda să reacționeze la nivelul sunetului. |
| **Threshold** | −60 la 0 dB | Nivelul de la care începe acțiunea dinamică. |
| **Range** | 1 la 30 dB | Cât mută dinamica gain-ul benzii. |
| **Attack** | 1 la 500 ms | Cât de repede reacționează. |
| **Release** | 10 la 2000 ms | Cât de repede revine. |
| **Band Sidechain** | | Banda ascultă intrarea de sidechain în loc de semnalul principal. |

**Output** (−24 la +24 dB) stabilește nivelul final. Spectra EQ are și ducking prin sidechain.

## Chorus și Flanger

O linie de întârziere oscilantă cu semnal procesat stereo. Flanger are o întârziere scurtă și reacție; Chorus o întârziere mai lungă și implicit niciuna.

![Chorus.](img/fx-chorus.png)

![Flanger.](img/fx-flanger.png)

| Comandă | Chorus | Flanger |
|---|---|---|
| **Rate** | 0,05 la 10 Hz (0,8 Hz) | 0,05 la 10 Hz (0,25 Hz) |
| **Depth** | 0 la 100 % (50 %) | 0 la 100 % (70 %) |
| **Delay** | 5 la 30 ms (12 ms) | 0,3 la 8 ms (2 ms) |
| **Feedback** | −90 la +90 % (0 %) | −90 la +90 % (50 %) |
| **Mix** | 0 la 100 % (50 %) | 0 la 100 % (50 %) |

## Doubler

Un dublaj al înregistrării pentru voce și chitare: două copii ale sunetului, câte una în fiecare parte, fiecare puțin întârziată și cu timpul oscilant, ca la a doua interpretare. Ele stau sub original, care rămâne în centru. Ambele copii sunt mereu întârziate, deci nu există latență.

![Doubler.](img/fx-doubler.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Delay** | 10 la 60 ms | 25 ms |
| **Variation** | 0 la 100 % | 50 % |
| **Speed** | 0.1 la 3 Hz | 0.6 Hz |
| **Width** | 0 la 100 % | 100 % |
| **Mix** | 0 la 100 % | 50 % |

**Variation** este cât de mult oscilează timpul fiecărei copii, **Speed** cât de repede; la 0 copiile sunt simple ecouri. **Width** 0 pune ambele copii în centru.

## Phaser

De la patru la douăsprezece trepte all-pass.

![Phaser.](img/fx-phaser.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Rate** | 0,05 la 5 Hz | 0,5 Hz |
| **Depth** | 0 la 100 % | 70 % |
| **Feedback** | -90 la 90 % | 50 % |
| **Stages** | 4, 6, 8, 12 | |
| **Mix** | 0 la 100 % | 100 % |

## Tremolo

Modulație de volum cu o undă sinusoidală, triunghiulară sau pătrată.

![Tremolo.](img/fx-tremolo.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Rate** | 0,5 la 30 Hz | 5 Hz |
| **Depth** | 0 la 100 % | 60 % |
| **Shape** | Sine, Triangle, Square | |

## Ring Mod

Înmulțește chitara cu o purtătoare pentru sunete metalice, ca de clopot.

![Ring Mod.](img/fx-ringmod.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Freq** | 20 la 5000 Hz | 300 Hz |
| **Wave** | Sine, Square, Saw | |
| **Mix** | 0 la 100 % | 100 % |
| **Level** | -12 la 12 dB | 0 dB |

## Auto-Wah

Un filtru trece-bandă rezonant care urmărește felul în care cânți: cu cât atacul e mai puternic, cu atât se deplasează mai mult de la **Bottom** spre **Top** (**Down** merge invers). **Sensitivity** îl potrivește cu nivelul chitarei.

![Auto-Wah.](img/fx-autowah.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Sensitivity** | 0 la 100 % | 50 % |
| **Attack** | 1 la 100 ms | 10 ms |
| **Release** | 10 la 1000 ms | 150 ms |
| **Bottom** | 100 la 800 Hz | 300 Hz |
| **Top** | 800 la 5000 Hz | 2200 Hz |
| **Resonance** | 1 la 12 | 4 |
| **Direction** | Up, Down | Up |
| **Mix** | 0 la 100 % | 100 % |

## Clipper

Taie vârfurile la un plafon, instantaneu, fără atac sau revenire. Pe un bus de tobe ia vârful loviturilor, iar tobele devin mai tari fără pompajul unui limiter. **Softness** curbează semnalul înainte de plafon: 0 % este o tăiere dură, mai sus este mai rotund și începe mai devreme.

![Clipper.](img/fx-clipper.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Drive** | 0 la 24 dB | 0 dB |
| **Ceiling** | -24 la 0 dB | -1 dB |
| **Softness** | 0 la 100 % | 25 % |
| **Output** | -12 la 12 dB | 0 dB |

Clipperul lucrează la de patru ori frecvența de eșantionare ca să rămână curat. **CUT** arată cât se taie din vârfuri. **Match level** scoate drive-ul de la ieșire, ca să comparați sunetul, nu volumul.

## Limiter

Un limitator brick-wall cu anticipare (lookahead) de 1 ms.

![Limiter.](img/fx-limiter.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Input** | 0 la 24 dB | 0 dB |
| **Ceiling** | -12 la 0 dB | -1 dB |
| **Release** | 10 la 1000 ms | 100 ms |

## Multiband Comp

Trei benzi, separate cu filtre de încrucișare Linkwitz-Riley. Fiecare bandă are **Threshold** propriu (−60 la 0 dB, implicit −24), **Ratio** (1 la 20, implicit 4:1) și **Gain** (−12 la +12 dB).

![Multiband Comp.](img/fx-multiband.png)

| Comandă | Interval | Implicit |
|---|---|---|
| Încrucișare **Low / Mid** | 60 la 800 Hz | 200 Hz |
| Încrucișare **Mid / High** | 800 Hz la 8 kHz | 2,5 kHz |
| **Attack** | 0,5 la 100 ms | 10 ms |
| **Release** | 20 la 1000 ms | 150 ms |
| **Output** | −12 la +12 dB | 0 dB |

## Harmonizer

Adaugă o copie a chitarei deplasată în înălțime (cu un vocoder de fază) și o amestecă cu chitara uscată.

![Harmonizer.](img/fx-harmonizer.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Shift** | −12 la +12 semitonuri | +12 |
| **Level** | 0 la 100 % | 50 % |
| **Dry** | 0 la 100 % | 100 % |

## Delay

Un delay în stil analog: comanda **Tone** întunecă repetările în bucla de reacție. Schimbarea lui **Time** în timp ce cântați curbează înălțimea, ca pe o bandă.

![Delay.](img/fx-delay.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Time** | 20 la 2000 ms | 400 ms |
| **Feedback** | 0 la 95 % | 35 % |
| **Tone** | 0 la 10 | 6 |
| **Mix** | 0 la 100 % | 35 % |
| **Ping-Pong** | Off / On | Off |
| **Sync** | Off / On | Off |
| **Note** | 1/1, 1/2, 1/2., 1/4, 1/4., 1/4T, 1/8, 1/8., 1/8T, 1/16, 1/16., 1/16T | 1/4. |

Cu **Sync** pornit, timpul urmează tempoul (tempoul proiectului în Redwing) în valoarea de notă aleasă. Există și un tap tempo.

## Reverb

Un reverb stereo.

![Reverb.](img/fx-reverb.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Decay** | 0 la 10 | 5 |
| **Tone** | 0 la 10 | 5 |
| **Mix** | 0 la 10 | 3 |

## Shimmer

Un reverb a cărui coadă este deplasată o octavă în sus și retrimisă la intrare, pentru pad-uri cristaline, ascendente.

![Shimmer.](img/fx-shimmer.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Decay** | 0 la 10 | 6 |
| **Shimmer** | 0 la 10 | 5 |
| **Tone** | 0 la 10 | 6 |
| **Mix** | 0 la 10 | 4 |

## Pitch Correction

Trage o notă cântată spre cea mai apropiată notă din tonalitate. Pentru **o singură voce o dată**: acordurile și mai mulți cântăreți pe o pistă nu sunt corectați.

![Pitch Correction.](img/fx-pitchcorrection.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Key** | C la B | C |
| **Scale** | Chromatic (fiecare semiton), Major, Minor (naturală) | Chromatic |
| **Speed** | 0 la 400 ms: cât de repede este tras tonul | 40 ms |
| **Amount** | 0 la 100 %: cât de departe este tras | 100 % |
| **Voice** | Bass, Baritone, Tenor, Alto, Soprano: cine cântă | Bass |

**Voice** stabilește cea mai joasă notă pe care o aude pluginul: cu cât vocea este mai înaltă, cu atât întârzierea este mai mică. O notă mai joasă trece necorectată.

| Voce | Cea mai joasă notă auzită | Întârziere |
|---|---|---|
| **Bass** | 75 Hz (aproximativ re2) | 29 ms |
| **Baritone** | 95 Hz (fa#2) | 23 ms |
| **Tenor** | 125 Hz (si2) | 18 ms |
| **Alto** | 170 Hz (fa3) | 13 ms |
| **Soprano** | 240 Hz (si3) | 9 ms |

Afișajul mare arată nota spre care este trasă vocea și cât de departe se afla de ea, în cenți.

- Pentru un rezultat natural, țineți **Speed** între 40 și 150 ms: vibrato-ul și alunecările dintre note rămân.
- **Speed** 0 dă efectul dur, robotic.
- Dacă știți tonalitatea melodiei, stabiliți-o cu **Major** sau **Minor**: notele din afara ei nu mai sunt niciodată alese.

Aude înălțimi până la 1000 Hz. Consoanele, respirațiile și liniștea trec așa cum sunt. Redwing aliniază întârzierea la redare. Pentru a vă asculta prin el în timp ce cântați, alegeți cea mai înaltă **Voice** care încă acoperă cea mai joasă notă a dvs. și țineți mic bufferul plăcii de sunet.

## Utility

Treburile mici pe orice pistă sau bus.

![Utility.](img/fx-utility.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Gain** | -24 la +24 dB | 0 dB |
| **Width** | 0 la 200 % (0 este mono, 100 o lasă cum este) | 100 % |
| **Balance** | -100 (doar stânga) la 100 (doar dreapta) | 0 |
| **Mono** | pornit sau oprit | oprit |
| **Invert L**, **Invert R** | inversează faza unei părți | oprit |

Faza este inversată înainte de Width și Mono, așa că puteți repara o înregistrare în antifază și apoi o puteți aduce la mono.

## Imager

Lățimea stereo a joaselor, mediilor și înaltelor, fiecare separat. 0 % este mono, 100 % lasă banda așa cum este, 200 % dublează semnalul lateral. Un început obișnuit: joase înguste, înalte mai late. Suma mono nu se schimbă la nicio lățime.

![Imager.](img/fx-imager.png)

| Comandă | Interval | Implicit |
|---|---|---|
| **Low Width** | 0 la 200 % | 100 % |
| **Mid Width** | 0 la 200 % | 100 % |
| **High Width** | 0 la 200 % | 100 % |
| **Low / Mid** | 40 la 800 Hz | 150 Hz |
| **Mid / High** | 1000 la 12000 Hz | 4000 Hz |

**Solo** sub un buton de lățime redă doar acea bandă, ceea ce ajută la reglarea frecvențelor de separare. Al doilea clic le aduce înapoi pe celelalte.

**CORRELATION** aproape de +1 este aproape mono, 0 este foarte lat; sub 0 o mare parte din sunet dispare la redarea în mono. La o înregistrare mono nu este nimic de lărgit: folosiți întâi **Doubler**.

## Meter

Arată cât de tare este o pistă, un bus sau masterul, fără a schimba sunetul.

![Meter.](img/fx-meter.png)

- Volum **Momentary** (ultimele 400 ms), **Short term** (ultimele 3 s) și **Integrated** (tot de la ultima resetare, fără pauze) în LUFS, ca în ITU-R BS.1770.
- **True peak** în dBTP: cel mai mare vârf de la ultima resetare, inclusiv vârfurile dintre eșantioane.
- **Spectrum**: frecvențele de la 20 Hz la 20 kHz.

**Reset** reia volumul integrat și true peak-ul: apăsați-l, apoi redați partea pe care vreți să o măsurați. Puneți Meter ultimul în lanț pentru a măsura ce iese din el.

## Ducking prin sidechain

Unele efecte au o secțiune de **ducking** pentru folosirea cu o intrare de sidechain (când gazda o oferă). Cât timp semnalul de sidechain este tare, efectul se stinge spre sunetul uscat.

| Comandă | Interval | Ce face |
|---|---|---|
| **Duck** | 0 la 100 % | Cât de tare este luat efectul. 0 înseamnă oprit. |
| **Duck Threshold** | −60 la 0 dB | Nivelul de sidechain de la care începe ducking-ul. |
| **Duck Attack** | 1 la 200 ms | Cât de repede coboară. |
| **Duck Release** | 10 la 1000 ms | Cât de repede revine. |

Filtrele High Pass, Low Pass și Band Pass și EQ-urile Graphic, Parametric și Spectra au ducking.

Și **Compressor** în modul Full are o intrare sidechain: acolo sidechain-ul dă sunetul mai încet, în loc să estompeze un efect. Vezi [Compressor](#compressor).

## Stereo

EQ-urile și filtrele lucrează în stereo. Pluginurile de dinamică (gate, compresor, limitator, compresor multiband), Denoiser, De-Esser, Leveler și Saturator procesează fiecare canal. Utility și Meter lucrează tot în stereo. Celelalte efecte însumează intrarea în mono și dau un rezultat stereo.

Modelele de amplificator (`.nam`) și răspunsurile la impuls de boxă nu sunt incluse: puneți-le pe ale dvs. în `~/Documents/Redwing/AmpSim` și `~/Documents/Redwing/CabSim`. Subfolderele devin submeniuri.

# Synth

Synth este un sintetizator software hibrid. Are un supersaw cu șapte voci, un oscilator wavetable, două filtre, o matrice de modulație pe care o configurați pur și simplu trăgând, un arpegiator cu pași și un trance gate. Adăugați-l pe o pistă MIDI, armați pista și cântați.

![Pagina SYNTH: două oscilatoare, două filtre, înfășurătoarea, secțiunile voice și master.](img/synth.png)

### Punctele forte

- **133 de presetări din fabrică**, între care 23 Industrial și 45 Metal, Metalcore și Punk: lead-uri, pad-uri, bași, claviaturi, sunete ciupite și efecte. Deschideți browserul de presetări și găsiți un sunet într-un minut.
- **Un sunet pe care îl mișcați cu mâinile.** Luați o sursă (un LFO, o înfășurătoare, velocitatea, un macro) și trageți-o pe un buton. În jurul butonului apare un inel în culoarea sursei care arată adâncimea.
- **Wavetable-uri fără compromisuri.** 29 de tabele gata făcute; propriile fișiere WAV în format Serum / Vital se trag pur și simplu în fereastră. Fiecare cadru este pregătit pentru fiecare octavă, deci notele înalte nu au aliasing.
- **Un arpegiator pentru metrici neobișnuite.** 16 pași, fiecare cu pauză, accent, legato și transpoziție: 7/8 și 13/16 se programează într-un minut.
- **Funcții moderne.** MPE, microacordaj Scala, până la 32 de voci, un mod High quality cu supraeșantionare, anulare și refacere, comparație A/B și MIDI learn pe fiecare buton.
- **Vedeți ce se întâmplă.** Forma oscilatoarelor, înfășurătoarele, LFO-urile în mișcare, un osciloscop și un spectru.

## Lucrul cu fereastra

Fereastra are patru pagini, alese sus în stânga: **SYNTH** (sursa de sunet), **MOD** (modulație), **ARP** (arpegiator și gate) și **FX** (efecte). Banda de sus are:

- **bara de presetări**: săgeți pentru a parcurge presetările, numele (faceți clic pe el pentru a deschide browserul) și **Save**;
- **Undo** și **Redo**;
- sloturile **A** și **B**, și **A → B** pentru a copia sunetul curent în celălalt slot, ca să puteți compara două variante;
- **Tempo** (folosit când nu există tempo al gazdei).

Jos se află **banda surselor de modulație** și o **claviatură**.

**Butoane:**

- **Trageți** un buton în sus sau în jos pentru a-l schimba, sau folosiți **rotița**.
- Țineți apăsat <kbd>Shift</kbd> pentru un control de zece ori mai fin.
- **Faceți clic pe un buton** (sau pe valoarea de sub el) pentru a tasta o valoare exactă.
- **Dublu clic** pentru a readuce butonul la valoarea implicită.
- **Clic dreapta** pe un buton pentru **MIDI learn**: alegeți-l, apoi mișcați un buton de pe controlerul dvs. Numărul de controler învățat se arată în etichetă.
- Dimensiunea ferestrei: trageți colțul ferestrei, de la 70 % la 300 %.

Casetele cu pași și săgeți (precum *Octave*, *Semi*, *Unison*) se schimbă făcând clic pe jumătatea lor stângă sau dreaptă, trăgând sau cu rotița. Totul se schimbă lin, fără pocnete, și sub automatizare.

## Presetări

133 de presetări din fabrică: **Industrial** (23), **Metal** (15), **Metalcore** (15), **Punk** (15), **Lead** (13), **Pad** (12), **Bass** (12), **Keys** (10), **Pluck** (9), **FX** (8) și **Init**.

![Browserul de presetări: căutare, categorii și favorite.](img/synth-browser.png)

Faceți clic pe numele presetării pentru a deschide **browserul**. Tastați în câmpul de căutare pentru a găsi o presetare după nume sau categorie, marcați favoritele cu steluța și arătați doar pe acelea cu **Favourites**. Faceți clic pe o presetare pentru a o încărca; **Close** revine la pagina în care erați.

**Save** salvează propria presetare. Alegeți un nume și o categorie; se scrie în `~/Documents/Redwing/Synth/Presets/<Category>/` și apare în browser. O presetare ține minte fiecare buton, modulația, arpegiatorul și efectele (dar nu tempoul, MPE sau acordajul, care aparțin proiectului).

!!! tip "Comparați cu A/B"
    Faceți o schimbare de care nu sunteți sigur, copiați sunetul cu **A → B**, continuați să ajustați în B și comutați între A și B în timp ce țineți un acord, ca să auziți care e mai bun.

## Pagina SYNTH

### Oscilatoare

Există două oscilatoare. Fiecare poate fi o undă **saw**, **square**, **triangle** sau **sine** (PolyBLEP, fără aliasing) sau un **wavetable**.

| Comandă | Ce face |
|---|---|
| **Octave**, **Semi** | Înălțimea oscilatorului în octave și semitonuri. |
| **Unison** | Până la 7 voci pe oscilator, cântate împreună și ușor dezacordate. |
| **Detune** | Cât de mult sunt depărtate vocile unison. |
| **Level** | Nivelul oscilatorului. |
| **Position** | Pentru wavetable-uri: unde în tabel cântă oscilatorul. Funcționează și ca o simplă comandă pentru celelalte forme. |
| **Table** | Alege wavetable-ul (vedeți mai jos). |
| **Free / Sync** (osc 2) | **Sync** sincronizează dur oscilatorul 2 cu oscilatorul 1, cu saltul netezit pentru a reduce aliasing-ul. |
| **FM** (osc 2) | Modulație de fază a oscilatorului 2 de către oscilatorul 1. |

Afișajul de lângă fiecare oscilator arată forma lui de undă, sau cadrul curent al wavetable-ului.

### Sub și zgomot

**Sub** este o undă sinusoidală cu o octavă mai jos, iar **Noise** este zgomot alb. Amândouă se amestecă cu nivelul lor propriu.

### Wavetable-uri

Șapte tabele sunt integrate în program (Classic, Pulse, Sync, Vocal, Fold, Drawbar, Steps). Încă douăzeci și două sunt tabele din fabrică făcute din unde cu ciclu unic ale colecției [AKWF](https://github.com/KristofferKarlAxelEkstrand/AKWF-FREE) (CC0): Bowed, Choir, FM Spectra, Tonewheel, Tines, Pickup, Low Wire, Chip, Overdrive, Reeds și altele.

Butonul **Position** se mișcă lin prin cadrele tabelului. Fiecare cadru este pregătit pentru fiecare octavă, deci notele înalte nu au aliasing. Afișajul mare arată cadrele așezate în adâncime, cu cel curent evidențiat; puteți trage poziția și cu mouse-ul chiar pe afișaj.

**Propriile tabele.** Folosiți fișiere WAV în formatul Serum / Vital (cadre de 2048 de eșantioane). Puneți-le în `~/Documents/Redwing/Synth/Wavetables/` și apar în listă, sau alegeți **Load file…** pentru a deschide orice WAV, sau pur și simplu trageți un WAV din managerul de fișiere pe lista **Table**. Presetările și proiectele rețin fișierul.

### Filtre

**Filter 1** are tipurile **LP**, **HP**, **BP** (12 dB pe octavă), **LP24** (o scară de 24 dB), **HP24** și **Notch**, cu **Cutoff**, **Resonance**, **Env** (cât deschide înfășurătoarea filtrului frecvența de tăiere) și **Drive** înainte de filtru. **Filter 2** are aceleași tipuri plus **Off**, cu tăiere și rezonanță proprii, și lucrează **Serial** (după filtrul 1) sau **Parallel** (lângă el). Inelul portocaliu din jurul tăierii arată cantitatea înfășurătoarei.

### Înfășurătoarea

O secțiune ADSR cu trei file: **AMP** (volumul), **FILTER** și **MOD** (o înfășurătoare de rezervă pentru matricea de modulație). **Attack**, **Decay**, **Sustain** și **Release** sunt cele patru obișnuite; **Curve** curbează segmentele de la linii drepte la o formă exponențială (un atac rapid și o coadă lungă). Afișajul din dreapta desenează înfășurătoarea.

### Voice

- **Poly**, **Mono** și **Leg** (legato) sunt modurile de cântare; **Glide** alunecă între note.
- **Bend Range** stabilește intervalul rotiței de pitch bend, 0–24 de semitonuri.
- **Voices** stabilește polifonia, până la 32. O voce furată nu se taie: alunecă spre noua notă.

### Master

- **Velocity** controlează cât influențează viteza de apăsare a clapei sunetul.
- **Width** stabilește lățimea stereo, **Volume** nivelul de ieșire.
- Calitatea **Normal / High**: High rulează vocile la dublul ratei de eșantionare, cu mai puțin aliasing din FM, sincronizare și rezonanță, la aproximativ dublul încărcării procesorului.
- **MPE** (zona inferioară): fiecare notă are propriul pitch bend (48 de semitonuri), presiune și timbru (CC 74, o sursă în matrice).
- **Tuning**: 12-TET sau o scală Scala. Puneți fișierele `.scl` (cu un `.kbm` cu același nume, dacă aveți) în `~/Documents/Redwing/Synth/Tunings/`. MPE și acordajul aparțin proiectului, nu presetărilor.

## Pagina MOD

![Pagina MOD: două LFO-uri, patru macro-uri și matricea cu 8 sloturi.](img/synth-mod.png)

### LFO-uri

Există două LFO-uri cu formele sinus, triunghi, dinte de ferăstrău, pătrat și sample-and-hold.

| Comandă | Ce face |
|---|---|
| **Rate** | Viteza în herți, sau în valori de notă când este sincronizat. |
| **Amount** (LFO 1) | O cantitate directă către **Cutoff** sau **Pitch**, aleasă cu butoanele de sub forme. LFO 2 lucrează doar prin matrice. |
| **Phase** | În ce punct al ciclului pornește LFO-ul. |
| **Delay** | LFO-ul apare treptat atâta timp după începutul notei. |
| **Free / Sync** | Sync urmează tempoul gazdei, cu valori de notă de la 4 măsuri până la 1/32, inclusiv cu punct și triolete. |
| **Retrig / Free** | **Retrig** repornește ciclul la fiecare notă; **Free** rulează un ciclu pentru toate vocile (pe timp, când este sincronizat). |

### Macro-uri

Patru butoane **macro** sunt surse pentru matrice: un buton poate mișca mai mulți parametri deodată.

### Modulație prin tragere

Banda de deasupra claviaturii enumeră **sursele de modulație**: LFO 1, LFO 2, Filter Env, Amp Env, Velocity, Wheel, Pressure, Key, Random, Macro 1–4, Mod Env și Timbre. **Trageți o sursă cu mouse-ul pe orice buton.** În jurul butonului apare un inel în culoarea sursei care arată adâncimea și direcția; un punct mic de lângă el vă lasă să trageți în sus sau în jos pentru a schimba adâncimea, iar un dublu clic elimină conexiunea.

### Matricea de modulație

Aceleași conexiuni sunt enumerate în **matricea de modulație**: opt sloturi, fiecare cu o sursă, o țintă și un glisor de cantitate de la −1 la +1. Sursele includ aftertouch, înălțimea notei și un număr aleatoriu pe notă. Țintele includ înălțimea, nivelurile, poziția în wavetable, detune, FM, sub, zgomot, tăierea și rezonanța ambelor filtre, drive, volum, panoramare și viteza LFO.

!!! note "O cale rapidă de învățare"
    Încărcați o presetare care vă place și priviți matricea de pe această pagină: arată exact cum se mișcă sunetul.

## Pagina ARP

![Pagina ARP: arpegiator, grila de pași și trance gate.](img/synth-arp.png)

### Arpegiator

Porniți arpegiatorul pe **On** și țineți un acord. Direcția poate fi **Up**, **Down**, **U/D** (în sus și în jos) sau **Rnd**; **Octaves** extinde modelul pe 1 până la 3 octave; **Rate** stabilește valoarea notei, legată de tempoul gazdei; **Length** stabilește cât sună fiecare notă. **Latch** continuă să cânte după ce ați eliberat clapele, iar un acord nou îl înlocuiește pe cel vechi.

### Grila de pași

Cei 16 **pași** sunt modelul. Faceți clic pe un pas pentru a-l trece prin **rest**, **note**, **accent** și **tie** (o legatură îl unește cu pasul anterior). Numărul de sub fiecare pas este **transpoziția** lui în semitonuri, de la −12 la +12. **Steps** stabilește lungimea modelului, de la 1 la 16, deci metricile impare precum 7/8 sau 13/16 se programează ușor.

### Trance gate

**Gate**-ul taie sunetul ritmic. Alegeți un **Pattern** (**Straight**, **Gallop**, **Offbeat**, **3-3-2**, **Stutter**) și un **Rate**; **Depth** stabilește cât de adânc se închide gate-ul (0 înseamnă oprit).

Graficul **output level** de dedesubt arată ultimele trei secunde ale ieșirii, ca să vedeți cum arpegiatorul, gate-ul și înfășurătoarele modelează sunetul.

## Pagina FX

![Pagina FX: lanțul de efecte, un osciloscop și un spectru.](img/synth-fx.png)

Efectele rulează în această ordine: **DIST → GATE → MOD FX → DELAY → REVERB → EQ → COMP → LIMITER**.

| Efect | Ce face |
|---|---|
| **DIST** | **Off**, **Drive**, **Clip** (cu supraeșantionare 4×) sau **Crush**. **Amount** și **Tone**. |
| **MOD FX** | **Chorus**, **Flanger** sau **Phaser** cu **Rate**, **Depth** și **Mix**. |
| **LIMITER** | Un limitator de siguranță pe ieșire, **On** implicit. |
| **DELAY** | **Sync** (valori de notă din tempoul gazdei) sau **Time** (milisecunde). **Feedback**, **Tone** (întunecă repetările), cantitatea (**Delay**), și **Stereo** sau **Ping-Pong**. Schimbarea timpului alunecă, ca la un delay pe bandă. |
| **REVERB** | Un reverb pe o rețea de linii de întârziere cu reacție: **Pre-Delay**, **Size**, **Decay**, **Damping**, **Width** și cantitatea (**Reverb**). |
| **EQ** | Trei benzi: **Low**, o bandă **Mid** cu **Mid Freq** a ei, și **High**. |
| **COMPRESSOR** | **Off/On**, **Threshold**, **Ratio**, **Attack**, **Release** și **Gain**. |

**Osciloscopul** și **spectrul** de jos arată ieșirea pe măsură ce cântați.

## Sfaturi de sunet

- **Lead-uri groase.** Folosiți unison 7 pe oscilatorul 1 cu un detune moderat, un al doilea oscilator cu o octavă mai jos și puțin **Sub**.
- **Mișcare într-un pad.** Trageți LFO 2 (lent) pe **Position** din wavetable și pe **Cutoff** și țineți **Delay**-ul lui lung, ca mișcarea să sosească după începerea acordului.
- **Expresivitate.** Trageți **Wheel** sau **Pressure** pe tăiere pentru controlul interpretării; **Velocity** pe volum pentru dinamică.
- **Ritm.** Porniți arpegiatorul, setați **Latch** și schimbați **Steps** la 7 sau 13 pentru o metrică impară.
- **Economisirea procesorului.** Coborâți **Voices**, lăsați **Quality** pe Normal și folosiți mai puține voci unison.

# Drums

Drums este un sampler de tobe cu mai multe microfoane. Este făcut pentru ce are nevoie un chitarist acasă: un set credibil, un groove care sună deja ca o formație și o consolă pentru care nu trebuie să ieșiți din plugin. Încărcați un set, trageți un groove pe o pistă, înregistrați chitara peste el.

![Pagina KIT. Faceți clic pe orice tobă pentru a o cânta.](img/drums-kit.png)

### Ce îl face să sune real

- **Un set care este cântat, nu eșantioane declanșate.** Fiecare lovitură a fost înregistrată pe toate microfoanele deodată. Drums alege lovitura după velocitate, cu puțin hazard, și nu cântă niciodată aceeași lovitură de două ori la rând, iar hi-hat-ul se oprește singur.
- **150 de groove-uri în 9 stiluri**, cu fill-uri de tom-uri la fiecare 4 sau 8 măsuri. Trageți unul pe o pistă ca MIDI și scrieți riff-ul în jurul lui.
- **O consolă completă înăuntru**: EQ, compresor, panoramare, mute, solo și polaritate pentru fiecare microfon, o ieșire separată pentru fiecare și un compresor de bus Glue.
- **Construiți-vă propriul set.** Înlocuiți orice tobă cu una din alt set instalat; consola și rutarea rămân cum erau.
- **Cântă MIDI-ul pe care îl aveți deja**, cu hărți de tobe pentru Superior Drummer 3, Steven Slate Drums 5 și MT Power Drum Kit 2.

Seturile sunt mari: cel principal, CrocellKit, folosește câțiva gigaocteți de memorie (mai puțin la 16 biți, vedeți *Settings*). Se recomandă un calculator cu 16 GB de memorie.

## Obținerea seturilor

Seturile nu fac parte din Redwing, pentru că au gigaocteți. **MENU → Download kits…** descarcă aceste seturi DrumGizmo gratuite în folderul dvs. de seturi; o descărcare oprită continuă data viitoare.

| Set | Mărime | Note |
|---|---|---|
| **CrocellKit** | 5,6 GB | Un set de rock complet și versatil, cu 27 de instrumente. |
| **DRSKit** | 2,8 GB | |
| **MuldjordKit** | 2,5 GB | |
| **The Aasimonster** | 2,4 GB | |

Puteți și despacheta acolo un set manual: fiecare set intră în propriul folder cu fișierul lui XML drumkit sau cu fișierele SFZ. Drums citește formatul de set DrumGizmo și seturile SFZ (straturi de velocitate, round robin, velocity gain). Unele seturi au canale „trigger"; acestea pornesc cu mute.

## Fereastra Drums

Drums are patru pagini, alese cu butoanele de sus: **KIT**, **MIXER**, **GROOVES** și **MAP**. Antetul mai conține:

- **MENU**: *Settings…*, *Download kits…*, *Export .drumpack pack…*, *Open kits folder…* și *Window size…*.
- **Lista de seturi**: fiecare set găsit în folderul dvs. de seturi. Rândul de lângă ea arată ce este încărcat (de exemplu „CrocellKit, 27 instruments, 6.18 GB").
- **SAVE**: salvează ce cântă ca set propriu, cu tobele înlocuite, consola și senzația lui. Apoi apare în lista de seturi sub *My Kits*.

Fereastra poate fi scalată de la 60 % la 300 %: trageți colțul ei sau folosiți **MENU → Window size…**. Butoanele se comportă la fel peste tot: **trageți** în sus sau în jos, țineți <kbd>Shift</kbd> pentru un control de zece ori mai fin, folosiți **rotița**, **dublu clic** pentru resetare și faceți clic pe un buton pentru a tasta valoarea lui.

## Pagina KIT

Pagina KIT arată setul desenat ca o baterie reală. **Faceți clic pe o tobă sau pe o cinelă pentru a o cânta** (țineți <kbd>Shift</kbd> pentru a o cânta încet). Loviturile care sosesc prin MIDI aprind piesele, ca să vedeți ce se cântă.

### Panoul PIECE

Faceți clic pe o piesă și panoul **PIECE** din dreapta arată numele ei și articulațiile: pentru toba mică sunt *Hit*, *Rest*, *Rim* și *Rim Shot*, fiecare cu nota ei MIDI (38 D1, 39 D#1, 37 C#1, 40 E1). Faceți clic pe una pentru a o auzi.

Lista din partea de sus a panoului vă lasă să **înlocuiți toba**: alegeți altă tobă mică, alt tom, altă tobă mare sau altă cinelă din același set sau din oricare alt set instalat. Drums păstrează notele, microfoanele și nivelul de vârf ale tobei vechi, deci consola și rutarea din DAW nu se schimbă. Alegerea se salvează cu sesiunea. O tobă adusă din alt set aduce doar sunetul ei apropiat. Alegeți *As in the kit* pentru a pune la loc originalul.

!!! tip "Construiți un set din cele mai bune piese"
    Luați toba mică dintr-un set, cinelele din altul și păstrați sunetul de cameră al primului. Când vă place, apăsați **SAVE** pentru a-l păstra ca unul dintre seturile dvs.

### Panoul FEEL

| Buton | Ce face |
|---|---|
| **VEL CURVE** | Cum se traduce forța cântării în volum (implicit 0,60). Valorile mai mici fac notele line mai tari. |
| **HUMAN VEL** | Variație aleatorie a velocității, pentru a evita un aspect mecanic. |
| **HUMAN TIME** | Variație aleatorie a timpului, în milisecunde. |
| **BLEED** | Cât de tare o captează microfoanele care nu sunt îndreptate spre tobă. 1,00 este cantitatea naturală; 0 dă microfoane apropiate uscate și izolate. |
| **MASTER** | Nivelul de ieșire (implicit −6 dB). |

## Pagina MIXER

![Pagina MIXER: un canal pentru fiecare microfon și secțiunea de ieșire în dreapta.](img/drums-mixer.png)

Fiecare microfon al setului are un canal, de la stânga: microfoane ambientale și overhead, hi-hat, ride, toba mică sus și jos, tom-uri, tom-uri de podea și microfoanele tobei mari.

| Comandă | Ce face |
|---|---|
| **LOW** | Shelf de joase la 100 Hz, ±12 dB. |
| **MID** | Clopot la 800 Hz, ±12 dB. |
| **HIGH** | Shelf de înalte la 6 kHz, ±12 dB. |
| **COMP** | Un compresor cu un singur buton: stabilește împreună pragul și raportul și adaugă gain de compensare. |
| **PAN** | Poziția microfonului în imaginea stereo. Valorile implicite urmează punctul de vedere al toboșarului. |
| **Fader** | Nivelul microfonului, în dB. |
| **M / S / Ø** | Mute, solo și inversarea polarității (fazei). |
| **Output** | Încotro merge canalul: **Main**, sau **Out 2** până la **Out 9** pentru mixaj în proiectul dvs. |

În dreapta, secțiunea **OUT** are fader-ul **MASTER**, **BLEED** și **GLUE**, un compresor de bus care ține laolaltă tot setul.

Un set nou readuce consola la valorile implicite. O sesiune salvată își restaurează consola exact.

### Folosirea ieșirilor separate

În Redwing, setați ieșirea unui canal de microfon pe *Out 2* (sau mai sus) și dați ieșirii propria pistă în Redwing (clic dreapta pe pista Drums → **New track for an instrument output**). Canalul ajunge atunci pe acea pistă, gata pentru propriul EQ, propria compresie și propriile efecte. Dacă o ieșire nu este activată în gazdă, canalul ei cântă pe **Main**, ca să nu rămână nimic mut. Pentru a folosi o pistă pe care o aveți deja, faceți clic dreapta pe ea → **Play an instrument output on this track**.

## Pagina GROOVES

![Pagina GROOVES: stiluri și modele în stânga, grila modelului în dreapta.](img/drums-grooves.png)

Drums are 150 de groove-uri încorporate în nouă stiluri: **Rock**, **Metal**, **Metalcore**, **Punk**, **Industrial**, **Shuffle**, **Funk**, **Odd** (metrici impare) și **Ballad**. Alegeți un stil sus în stânga, apoi un groove din lista de sub el. Grila arată modelul, câte un rând pe tobă și câte o coloană pe pas. Partea albastru deschis este **măsura de fill**, o ruladă de tom-uri care înlocuiește ultima măsură a unui ciclu, urmată de un crash. Metricile impare își arată propria lungime de măsură (de exemplu 7/8).

### Cântarea unui groove

- Apăsați **PLAY** și groove-ul cântă la tempoul proiectului. Cât timp transportul rulează, rămâne sincronizat cu măsurile; cât timp este oprit, groove-ul continuă să cânte singur, până apăsați **STOP** în Drums.
- Lista de lângă PLAY alege cât de des se cântă un fill (de exemplu *Fill every 4 bars*).
- **HUMAN VEL** și **HUMAN TIME** acționează și aici.

### Aducerea unui groove pe o pistă

Zona marcată **DRAG MIDI TO DAW** conține un ciclu al groove-ului ca MIDI în harta de tobe curentă. Trageți-l pe o pistă și tobele devin un clip MIDI obișnuit pe care îl puteți edita, copia și aranja. **SAVE MIDI…** scrie același ciclu într-un fișier MIDI standard.

## Pagina MAP

![Pagina MAP: fiecare notă primită și toba pe care o cântă.](img/drums-map.png)

O hartă de tobe îi spune lui Drums ce notă MIDI primită cântă ce tobă. Așa cântați MIDI scris pentru alt plugin de tobe.

- Lista **Drum map** din dreapta sus alege o hartă gata făcută: **Drums / General MIDI** (implicită) și hărți care urmează hărțile de note publicate ale **MT Power Drum Kit 2**, **Steven Slate Drums 5** și **Superior Drummer 3**.
- Fiecare rând arată în stânga o notă primită și în dreapta toba din Drums pe care o cântă. Schimbați un rând cu lista lui, sau apăsați **X** pentru a face nota mută.
- **Last note in** arată ultima notă primită de Drums. Cântați pe controler sau o pistă cu MIDI, apoi apăsați **+ ADD LAST NOTE** pentru a face un rând pentru ea.
- Editarea oricărui rând transformă harta în **Custom**. Se salvează cu sesiunea.

MIDI-ul tras de pe pagina GROOVES este scris în harta curentă, deci comandă și alte pluginuri care folosesc aceeași hartă.

## Setări și pachete

Deschideți **MENU → Settings…**:

- **Language**: engleză, rusă sau română.
- **Kits folder**: unde caută Drums seturile (implicit `~/Documents/Redwing/DrumKits`).
- **Samples in memory**: 16 sau 24 de biți. 16 biți cer mai puțină memorie; 24 de biți păstrează fiecare detaliu al înregistrărilor.

Când folosiți mai multe pluginuri Drums într-un proiect, ele partajează o singură copie a setului în memorie.

**Pachete.**

**MENU → Export .drumpack pack…** scrie setul curent, cu eșantioanele lui pe 24 de biți, microfoanele, înlocuirile și consola, într-un singur fișier `.drumpack`. Este un singur fișier criptat, comod de copiat pe alt calculator.

## Sfaturi pentru Drums

- **Mixajul în plugin.** Începeți cu echilibrul propriu al setului. Ridicați overhead-urile și microfoanele ambientale pentru spațiu, microfoanele apropiate pentru atac. Coborâți **BLEED** pentru un set mai strâns și mai uscat.
- **O tobă mare mai strânsă.** Puneți pe mute microfonul exterior al tobei mari sau coborâți fader-ul lui și adăugați puțin **COMP** pe microfonul interior.
- **Senzație mai tare sau mai încet.** Folosiți **VEL CURVE**: coborârea ei ridică loviturile line, ridicarea face cântarea mai dinamică.
- **Programare manuală.** Faceți clic pe tobele din pagina KIT în timp ce proiectul înregistrează, sau cântați la o claviatură MIDI sau la pad-uri.
- **MIDI propriu din alte pluginuri.** Alegeți mai întâi harta de tobe potrivită. Dacă o tobă cântă piesa greșită, schimbați acel rând.
- **Mai multe ieșiri.** Trimiteți toba mare și toba mică pe ieșiri proprii pentru compresie paralelă în proiectul dvs.

# Bass, Guitar și Piano

**Bass**, **Guitar** și **Piano** sunt playere de eșantioane. Eșantioanele lor sunt libere (CC0 și similare) și nu fac parte din Redwing: adăugați pluginul pe o pistă MIDI și apăsați **GET SAMPLES**, alegeți o bibliotecă și așteptați descărcarea. **FOLDER** îndreaptă pluginul spre eșantioane pe care le aveți deja. Pe Linux, descărcarea are nevoie de `curl`, iar bibliotecile de pian împachetate în 7z au nevoie de `7zip`; ambele sunt pachete Ubuntu.

![Guitar cu o bibliotecă de eșantioane încărcată.](img/guitar.png)

## Bass

Chitare bas electrice și contrabași de la Karoryfer Lecolds și D. Smolken: Growlybass, Fashionbass, Pastabass, Swagbass, Black And Blue Basses, Big Little Bass, Sneakybass, Meatbass și contrabasul D. Smolken (de la 137 la 961 MB fiecare). Prima listă alege biblioteca, a doua presetarea ei. **DRIVE**, **TONE** și **LEVEL** modelează sunetul. Bibliotecile se află în `~/Documents/Redwing/Bass/Libraries`.

## Guitar

Două chitare electrice de la Karoryfer, o Gretsch (verde) și o Hofner (neagră), cu articulațiile **Sustain**, **Staccato** și **Hammer-on**.

| Comandă | Ce face |
|---|---|
| **Legato hammer-on** | Notele cântate legato sunt cântate cu hammer-on. |
| **String noise** | Cât de tare sunt zgomotele corzilor. |
| **Cabinet** | O boxă de difuzor după amplificator. |
| **Crunch** | Drive-ul amplificatorului. |
| **Tone** | Mai întunecat sau mai luminos. |
| **Level** | Nivelul de ieșire (−24 la +6 dB). |

Eșantioanele se află în `~/Documents/Redwing/Guitar/Library`.

## Piano

Upright Piano KW (întreg și mic), Old Piano FB (honky-tonk), două piane electrice FM și Scarypiano. Fereastra funcționează ca cea de la Bass: bibliotecă, presetare, **DRIVE**, **TONE**, **LEVEL**. Bibliotecile se află în `~/Documents/Redwing/Piano/Libraries`.

# Lo-Fi și Transient Shaper

## Lo-Fi

Un disc uzat și o bandă ruptă.

![Lo-Fi.](img/lo-fi.png)

| Comandă | Ce face |
|---|---|
| **Vinyl**, **Crackle** | Zgomot și pocnete de disc. |
| **Wow**, **Warp** | Înălțime nestabilă. |
| **Tone** | Mai întunecat sau mai luminos. |
| **Glitch** | Cât de des se strică ceva. |
| **Chaos** | Cât de sălbatice sunt glitch-urile. |
| **Mix**, **Level** | Echilibrul uscat/procesat și nivelul de ieșire. |

Butoanele **Stutter**, **Reverse**, **Bit crush**, **Tape stop** și **Gate** aleg ce glitch-uri au voie să apară. Glitch-urile sunt hotărâte o dată pe timp din **seed**, deci același seed dă aceleași glitch-uri în aceleași locuri ale piesei; **Reroll** alege alt seed. **Sync** urmează tempoul proiectului.

## Transient Shaper

Face loviturile mai ascuțite sau mai blânde și cozile mai lungi sau mai scurte, fără prag de setat: nivelul semnalului nu contează.

![Transient Shaper.](img/transient-shaper.png)

| Comandă | Ce face |
|---|---|
| **Attack** | Ridică sau coboară începutul fiecărei lovituri. |
| **Sustain** | Ridică sau coboară ce urmează după. |
| **Fast**, **Normal**, **Slow** | Cât de repede reacționează. |
| **Soft clip** | Rotunjește vârfurile la ieșire. |
| **Output**, **Mix** | Nivelul de ieșire și echilibrul uscat/procesat. |

Nu adaugă nicio întârziere.

# Scurtături de tastatură

Acestea sunt valorile implicite. Fiecare poate fi schimbată în **File → Options → Shortcuts**.

### Transport

| Acțiune | Tastă |
|---|---|
| Redare / stop | <kbd>Enter</kbd> |
| Redare / pauză | <kbd>Space</kbd> |
| Înregistrare | <kbd>Ctrl</kbd>+<kbd>R</kbd> |
| Repetare (buclă) | <kbd>R</kbd> |
| Punch in/out | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>R</kbd> |
| Metronom | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>M</kbd> |
| Inserare marker | <kbd>M</kbd> |
| Inserare regiune din selecția de timp | <kbd>Shift</kbd>+<kbd>R</kbd> |
| Marker următor / anterior | <kbd>Ctrl</kbd>+<kbd>→</kbd> / <kbd>Ctrl</kbd>+<kbd>←</kbd> |
| Salt la început / la sfârșit | <kbd>Home</kbd> / <kbd>End</kbd> |

### Editare

| Acțiune | Tastă |
|---|---|
| Anulare / refacere | <kbd>Ctrl</kbd>+<kbd>Z</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> sau <kbd>Ctrl</kbd>+<kbd>Y</kbd> |
| Decupare / copiere / lipire | <kbd>Ctrl</kbd>+<kbd>X</kbd> / <kbd>C</kbd> / <kbd>V</kbd> |
| Duplicare | <kbd>Ctrl</kbd>+<kbd>D</kbd> |
| Ștergere | <kbd>Delete</kbd> sau <kbd>Backspace</kbd> |
| Tăiere la cursor | <kbd>S</kbd> |
| Lipire / reparare tăieturi (glue / heal) | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>G</kbd> / <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd> |
| Selectare totală | <kbd>Ctrl</kbd>+<kbd>A</kbd> |
| Item properties (viteză, înălțime) | <kbd>F2</kbd> |
| Parcurgerea editării ripple | <kbd>Alt</kbd>+<kbd>P</kbd> |
| Adăugarea unui marker de întindere | <kbd>W</kbd> |
| Preluarea următoare / anterioară | <kbd>T</kbd> / <kbd>Shift</kbd>+<kbd>T</kbd> |
| Normalizare | <kbd>Shift</kbd>+<kbd>N</kbd> |
| Schimbare de tempo / de măsură | <kbd>Shift</kbd>+<kbd>C</kbd> |

### Pistă, fișier și vedere

| Acțiune | Tastă |
|---|---|
| Pistă nouă | <kbd>Ctrl</kbd>+<kbd>T</kbd> |
| Eliminarea pistei selectate | <kbd>Ctrl</kbd>+<kbd>Delete</kbd> |
| Duplicarea pistelor selectate | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd> |
| Sesiune nouă / deschidere / salvare | <kbd>Ctrl</kbd>+<kbd>N</kbd> / <kbd>O</kbd> / <kbd>S</kbd> |
| Randarea mixului | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd> |
| Options | <kbd>Ctrl</kbd>+<kbd>P</kbd> sau <kbd>Ctrl</kbd>+<kbd>,</kbd> |
| Arată / ascunde consola | <kbd>Alt</kbd>+<kbd>M</kbd> |
| Mărire / micșorare | <kbd>+</kbd> / <kbd>-</kbd> |
| Zoom pe tot | <kbd>F</kbd> sau <kbd>Ctrl</kbd>+<kbd>0</kbd> |

Comenzilor fără tastă implicită (Smart Tempo, Auto stretch markers, Reverse as a new take, lista de markere și altele) li se poate da una în pagina Shortcuts.

## Controlere MIDI

Un controler MIDI (butoane, faderi, pad-uri, un pedal) poate comanda Redwing. Activați mai întâi dispozitivul în **File → Options → Audio and MIDI**.

- **Orice acțiune.** Deschideți **Options → Shortcuts**, alegeți acțiunea, apăsați **MIDI learn** și rotiți un buton sau apăsați o tastă sau un pad. Acțiunea arată acum o a doua căsuță, de exemplu *CC 64* sau *Note 36*. O tastă sau un pad o pornește la apăsare; un buton sau un pedal o pornește o dată de fiecare dată când trece de mijloc. **Remove MIDI** scoate legătura.
- **Faderi, pan, mute și solo.** Clic dreapta pe o fâșie din mixer (numele sau spațiul gol) și alegeți **MIDI learn: volume**, **pan**, **mute** sau **solo**, apoi mișcați comanda. Un buton setează valoarea (faderul merge de la −∞ la +12 dB, pan-ul de la stânga la dreapta); o tastă sau un pad comută mute și solo. Fâșia master are volum.
- **Orice parametru al oricărui plugin.** Mișcați comanda în fereastra plugin-ului, apoi clic dreapta pe plugin în fâșia din mixer sau în lista de plugin-uri: ultimul parametru atins are propria linie **MIDI learn: …**. Submeniul **MIDI learn** conține toți parametrii, inclusiv ai plugin-urilor care nu își anunță mișcările. Apoi mișcați butonul controlerului. Un buton acoperă tot intervalul parametrului; o tastă sau un pad îl comută între capete. În Touch, Latch și Write mișcările se scriu în anvelopă. **Remove the MIDI controls of this plugin** scoate legăturile.
- O comandă e legată de un singur lucru: legarea ei din nou o mută. O legătură făcută pe un canal MIDI aude doar acel canal; la învățare se ține canalul pe care a trimis controlerul.
- Legăturile se salvează în setările programului, nu în sesiune. Controlul de la distanță are metodele `midi.control.*` pentru ele.

# Foldere și fișiere

| Locație | Ce se află în ea |
|---|---|
| `~/Music/Redwing` | Sesiuni și șabloane de pistă. |
| `~/Redwing` | Setările lui Redwing și `api.json`. |
| `~/.vst3/Redwing` | Pluginurile lui Redwing. |
| `~/Documents/Redwing/AmpSim`, `CabSim` | Modelele dvs. de amplificator și răspunsurile la impuls de boxă. |
| `~/Documents/Redwing/Synth` | Presetările, wavetable-urile și acordajele Synth. |
| `~/Documents/Redwing/DrumKits`, `DrumMidi` | Seturile Drums și MIDI-ul salvat (folderul de seturi poate fi schimbat în Settings). |
| `~/.config/Redwing/Drums` | Setările Drums. |
| `~/Documents/Redwing/Bass`, `Guitar`, `Piano` | Biblioteci de eșantioane. |

# Depanare

| Problemă | Ce să încercați |
|---|---|
| Nu se aude nimic | Verificați dispozitivul în **Options → Audio and MIDI**; verificați mute, solo și comutatoarele POWER ale pluginurilor. |
| Pocnete sau trosnete | Măriți dimensiunea bufferului. |
| Pluginurile lui Redwing nu apar în listă | Scanați în **Options → Plugins**; se află în `~/.vst3/Redwing`. |
| Niciun set în Drums | Folosiți **MENU → Download kits…**, sau verificați folderul de seturi în **MENU → Settings…**. |
| Un set se încarcă greu sau se termină memoria | Alegeți eșantioane pe 16 biți sau un set mai mic, precum MuldjordKit. |
| MIDI cântă tobele greșite | Alegeți harta de tobe potrivită în pagina **MAP**. |
| Vocea sună subțire sau apoasă | Coborâți **Amount** în Denoiser sau încercați modul **Classic**. |
| Niciun sunet de la Synth, Bass, Guitar sau Piano | Pista trebuie să fie armată sau să conțină un clip MIDI; Bass, Guitar și Piano au nevoie și de eșantioanele lor. |

# Mastering

Mastering este ultimul plugin de pe master: modelează tonul, dinamica și lățimea mixului terminat și îl aduce la volumul dorit fără a depăși plafonul. Puneți-l la sfârșitul lanțului de pluginuri al masterului, după toate celelalte.

Semnalul trece prin trepte în această ordine: **Input trim → EQ → Multiband compressor → Imager → Limiter gain → Saturator → True-peak limiter → Dither**. Fiecare treaptă are comutatorul ei. Pluginul este stereo la intrare, stereo la ieșire.

## Fereastra Mastering

Filele de sus deschid câte o treaptă:

- **EQ**: șase benzi. Banda 1 este un shelf de joase și banda 6 un shelf de înalte; fiecare poate fi transformată într-o tăiere (12 sau 24 dB pe octavă). Benzile 2 până la 5 sunt clopote. Fiecare bandă are **Frequency**, **Gain** (−12 la +12 dB), **Q** și un **Placement**: tot semnalul stereo, doar **Mid** sau doar **Side**. Trageți punctele pe spectru; rotița peste un punct îi schimbă **Q**.
- **MULTIBAND**: patru benzi cu trei încrucișări. Fiecare bandă are **Threshold**, **Ratio**, **Attack**, **Release** și **Gain**, cu **Solo** și **Bypass** pentru a asculta o bandă.
- **IMAGER**: lățimea stereo a trei benzi (joase, medii, înalte), 0 la 200 %. 100 % lasă lățimea cum este; 0 % face acea bandă mono.
- **SATURATOR**: saturație caldă cu **Drive** (0 la 18 dB) și **Mix**, rulată cu supraeșantionare de patru ori.
- **ASSISTANT**: vedeți mai jos.

Secțiunea **limiter**: **Gain** (0 la 24 dB) împinge nivelul în limitator, **Ceiling** (−6 la 0 dBTP, implicit −1) este nivelul true peak pe care sunetul nu îl depășește niciodată, **Release** stabilește cât de repede se eliberează, iar **Dither** (oprit, 16 sau 24 de biți) se adaugă la urmă. **TRIM** stabilește nivelul de intrare.

Indicatoarele arată volumul după EBU R128 și ITU BS.1770: LUFS momentan, pe termen scurt și integrat, și true peak. Spectrul din spatele EQ-ului arată intrarea.

## Ascultare și comparare

- **A** și **B** sunt două seturi de setări; **A > B** copiază unul în celălalt. **UNDO** și **REDO** parcurg modificările dvs.
- **BYPASS** redă sunetul fără procesare. **MATCH** coboară sunetul procesat la volumul originalului, ca o versiune mai tare să nu vă păcălească. **DELTA** redă doar ce schimbă pluginul (fără **Gain**-ul limitatorului).
- **LOAD...** și **REF**: încărcați o melodie terminată, apoi comutați între ea și mixul dvs. la același volum. Un glisor se mișcă prin melodie.

Aceste comutatoare schimbă doar ce auziți. Sunt sărite când Redwing randează un fișier.

## Asistentul

**ASSISTANT** ascultă o parte din mixul dvs. (până la 20 de secunde, pe măsură ce cântă) și setează tot lanțul pentru dvs.: EQ-ul spre o curbă țintă, compresia fiecărei benzi, lățimea (un bas mono, înalte mai largi), o saturație ușoară dacă ușurează munca limitatorului și gain-ul limitatorului care atinge volumul ales. Alegeți un **Style** (**Balanced**, **Warm** sau **Bright**) și o țintă de volum (**Streaming** −14 LUFS, **Loud** −11 LUFS sau **Club** −8 LUFS), porniți-l, apoi apăsați redare. **SOUND LIKE A TRACK...** face același lucru cu o melodie de referință: potrivește în schimb tonul, dinamica, lățimea și volumul acelei melodii. **REVERT** anulează rezultatul.

Mastering adaugă o întârziere de câteva milisecunde (anticiparea limitatorului și saturatorul), pe care o raportează lui Redwing, astfel că pistele rămân aliniate.

# Licențe

- **JUCE 8** (AGPLv3 sau o licență comercială), care include **VST3 SDK** (MIT).
- **ONNX Runtime** (MIT), cu modelele **Basic Pitch** (Apache 2.0) și **Demucs** (MIT).
- **NeuralAmpModelerCore** (MIT), Eigen (MPL2), nlohmann/json (MIT).
- **RNNoise** (BSD 3-clause), de Fundația Xiph.Org și contribuitori.
- **pugixml** (MIT), **dr_flac** (domeniu public / MIT-0).
- Wavetable-urile din fabrică ale lui Synth sunt făcute din undele cu ciclu unic **AKWF** (CC0).
- Seturi de tobe de la echipa **DrumGizmo** (Creative Commons Attribution 4.0); MuldjordKit cere „Drum samples provided by DrumGizmo.org" în creditele albumului. CrocellKit: configurarea setului de Andreas (Crocell), configurarea microfoanelor de Jacob Olsen de la JBOSound, pregătit de Lars Muldjord.
