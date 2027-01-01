---
title: Redwing
subtitle: Un estudio de grabación multipista con sus propios efectos e instrumentos: audio, MIDI y plugins VST3 en una sola ventana suave y despejada.
version: 0.17.0-rc
accent: #9a1713
cover: img/main.png
kind: Manual del usuario
contents: Contenido
manual: manual
version_label: Versión
---

# Bienvenido a Redwing

Redwing es un estudio de grabación multipista. Usted graba o importa audio, toca MIDI, mezcla todo en un mezclador y usa cualquier plugin VST3 como efecto o como instrumento. Su diseño es plano y denso, en el espíritu de Reaper, y sus teclas por defecto también siguen las de Reaper, así que son fáciles de aprender y todas se pueden cambiar.

![La ventana principal: la lista de pistas y la línea de tiempo arriba, el mezclador abajo.](img/main.png)

### Qué necesita

- Un Linux de 64 bits (compilado y probado en Ubuntu).
- Una interfaz de audio (o la tarjeta de sonido integrada) para grabar y reproducir.
- Opcional: un teclado MIDI y más plugins VST3. Redwing trae sus propios instrumentos y efectos.

### Cómo está organizado este manual

Los primeros capítulos le llevan de un proyecto vacío a una mezcla terminada. Los siguientes tratan la edición, las tomas, el tempo, la automatización y los detalles de cada ventana. Después vienen los plugins propios de Redwing: los efectos, Synth, Drums, Mastering y los más pequeños. Los últimos capítulos enumeran todos los atajos de teclado, las carpetas y las licencias.

En este manual los nombres de botones, menús y controles aparecen tal como están escritos en el programa (en inglés), y las explicaciones están en español.

!!! tip "Aprenda con el clic derecho"
    Casi todo en Redwing tiene un menú de clic derecho: pistas, clips, tomas, la regla, marcadores, fundidos, ranuras de plugins y carriles de automatización. Si se pregunta qué puede hacer con algo, haga clic derecho sobre él.

## Instalación

Redwing se compila a partir de su código fuente y se instala en su carpeta personal:

```
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
cmake --install build-ninja --prefix ~/.local
```

Esto instala el programa, su entrada de menú y sus plugins (en `~/.vst3/Redwing`, donde otros hosts VST3 también los encuentran). Inícielo desde el menú o con `redwing`. Las sesiones se guardan en `~/Music/Redwing`, los ajustes en `~/Redwing`. La exportación a MP3 necesita el paquete `ffmpeg`.

# Primeros pasos

## Iniciar una sesión

Un proyecto en Redwing se llama **sesión**. Es una carpeta que contiene `session.redwing` y una carpeta `Media` con cada grabación y cada archivo importado. Las sesiones se guardan en `~/Music/Redwing` a menos que las guarde en otro sitio; una vez guardada, una sesión se guarda automáticamente mientras trabaja.

- **File → New session** (<kbd>Ctrl</kbd>+<kbd>N</kbd>) inicia una vacía.
- **File → Open session** (<kbd>Ctrl</kbd>+<kbd>O</kbd>) abre una sesión, o un paquete de un solo archivo.
- **File → Open recent** enumera las diez últimas sesiones guardadas; haga clic en una para abrirla.
- Una sesión nueva aún no está guardada: se mantiene en una carpeta temporal. **File → Save** (<kbd>Ctrl</kbd>+<kbd>S</kbd>) pide un nombre la primera vez; cerrarla sin guardar pregunta si quiere conservarla.
- **File → Save as…** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>) guarda una copia con otro nombre y usted sigue trabajando en la copia.
- **File → Save as one file (.redwingz)** empaqueta la sesión y todos sus medios en un solo archivo que puede copiar o enviar. Al abrir un `.redwingz` se desempaqueta en una nueva carpeta de sesión.
- **File → Rename session…** le da a la sesión un nombre nuevo y mueve su carpeta.
- **File → Restore from a backup** recupera un estado guardado anterior; Redwing conserva copias de seguridad de la sesión a medida que guarda.

## Configurar su dispositivo de audio

Abra **File → Options** (<kbd>Ctrl</kbd>+<kbd>P</kbd>) y elija la página **Audio and MIDI**. Elija el dispositivo de audio, la frecuencia de muestreo y el tamaño del búfer, y active sus entradas MIDI. Un búfer más pequeño significa menos retardo cuando toca a través de efectos y más carga para el ordenador. En Windows la lista de tipos de dispositivo ofrece también controladores ASIO®, la mejor opción para poca latencia (ASIO es una marca registrada de Steinberg Media Technologies GmbH). La parte superior derecha de la ventana principal muestra la frecuencia de muestreo, el tamaño del búfer, la carga de la CPU, el retardo de entrada y salida, y XRUN: el número de cortes desde que se abrió el dispositivo. Si crece mientras toca, aumente el tamaño del búfer. Las pistas que no se alimentan entre sí se procesan en distintos núcleos del procesador.

El **Safety fuse** (fusible de seguridad, en la misma página, activado por defecto a +6 dB) protege sus oídos. Una pista que se vuelve más fuerte que el nivel elegido se silencia al instante, antes de que salga el sonido fuerte; bájela y pulse **M** de nuevo. Si la salida en conjunto pasa de ese nivel, todo se queda en silencio hasta que pulse **Turn sound on**. El renderizado a archivo no se ve afectado. El nivel es digital (dBFS): lo fuerte que suene en la habitación sigue dependiendo de su control de volumen.

La ventana Options tiene cuatro páginas:

| Página | Qué contiene |
|---|---|
| **Audio and MIDI** | Dispositivo, frecuencia de muestreo, tamaño del búfer, entradas MIDI. |
| **Plugins** | Carpetas de plugins, búsqueda de plugins VST3. |
| **Shortcuts** | Cada atajo de teclado, reasignable. |
| **General** | La carpeta de las sesiones nuevas, el estado de la exportación a MP3, **Remote control (API)**, el idioma y el tema, y **Sessions**: cada cuánto se hace una copia de seguridad de la sesión y cuántas se conservan, cuánto después de un cambio se guarda, cuántos pasos de deshacer se conservan (más pasos usan más memoria) y si la última sesión se abre al iniciar. |

## Su primera grabación

1. Añada una pista con el botón **+**, <kbd>Ctrl</kbd>+<kbd>T</kbd> o **Edit → New track**.
2. Pulse el botón redondo **R** de la pista para armarla. Haga clic derecho en él para elegir el canal de entrada (o un par estéreo de entradas, o MIDI in).
3. Pulse el botón rojo **Record** (<kbd>Ctrl</kbd>+<kbd>R</kbd>). Toque o cante.
4. Pulse <kbd>Space</kbd> para detener (el cursor se queda donde se detuvo) o <kbd>Enter</kbd> para detener y devolver el cursor al punto donde empezó la grabación. La grabación queda en la pista como un clip. Redwing la adelanta según el retardo de entrada de su dispositivo, para que coincida con lo que oyó.

Active el **Metronome** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>M</kbd>) para tener un clic. Haga clic derecho en el botón del metrónomo para ajustar una cuenta atrás de unos compases antes de empezar a grabar, el sonido del clic, su volumen y el acento en el primer tiempo.

## Plantillas de pista

**Edit → New track from a template** añade la pista (o pistas) guardada antes con **Save as a track template…** en el menú de un encabezado de pista. Una plantilla conserva los plugins con sus ajustes, el volumen, el panorama, el color y el enrutamiento entre las pistas guardadas: salidas hacia otra pista, envíos, salidas de instrumentos y carpetas. Lo que apuntaba a una pista que no se guardó, y las salidas de dispositivo, vuelven al master. La misma lista está en el menú del botón **+** y en el menú del clic derecho debajo de la última pista.

Tres cadenas de voz vienen con Redwing, al principio del mismo menú: **Voiceover**, **Podcast** y **Vocal**. Cada una añade una pista con nuestros plugins ya ajustados (filtro paso alto, reductor de ruido, de-esser, EQ, compresor, limitador y más); tome los ajustes como punto de partida y ajuste el gate y el compresor de oído.

## Cadenas de FX

Una plantilla siempre crea una pista nueva. Para poner un conjunto de plugins en una pista que ya tiene, o en el master, guárdelo como cadena: abra el menú **+ plugin** y elija **Save chain as...**. Una cadena conserva solo los plugins, su orden, ajustes y bypass. **Load chain** en el mismo menú los añade después de los plugins que ya hay; deshacer los quita.

## Ramas del proyecto

Una rama es otra versión del arreglo dentro de la misma sesión: las pistas con sus clips, MIDI, automatización, plugins y ajustes de faders, los marcadores y el tempo. Los archivos de audio se comparten, así que una rama casi no ocupa espacio en disco. El canal master y el enrutamiento del master se quedan como están.

![El botón después del compás muestra la rama en la que está.](img/transport.png)

Haga clic en el botón que hay después del compás en la barra de transporte. El primer **New branch from here...** convierte lo que tiene en **Main** y crea una copia en la que puede probar cosas. Elegir otra rama de la lista cambia a ella, también mientras suena la música: el master se silencia un instante y vuelve, así que no hay chasquido. Los plugins que comparten dos ramas siguen cargados, lo que hace rápido el cambio.

**Take a track from...** copia una pista de otra rama a esta: todo, o solo sus clips y automatización, su cadena de plugins, o su fader, panorama, EQ, mute y solo. Una pista que borró aquí vuelve entera. Tomar una pista es un solo paso de deshacer. Cambiar de rama borra el historial de deshacer, como abrir otra sesión, así que termine primero lo que está haciendo. **Rename this branch...** y **Delete a branch** están en el mismo menú; la rama en la que está no se puede borrar. El control remoto tiene métodos `branch.*`.

## Importar audio y MIDI

Arrastre archivos de audio (wav, flac, mp3, ogg, aiff) o MIDI a la línea de tiempo, o use **File → Import audio or MIDI files**. Un archivo MIDI crea una pista MIDI con sus notas.

# La ventana principal

De arriba abajo la ventana tiene el menú, la **barra de transporte**, la **línea de tiempo** con sus encabezados de pista y un **panel inferior** que muestra el mezclador, el piano roll o el gráfico de enrutamiento.

## Barra de transporte

De izquierda a derecha: **New track**, ir al principio, parar, reproducir, grabar, el indicador de posición (compases y tiempos, y minutos y segundos), el **tempo** y el **compás**, y botones para **loop**, **metronome**, **snap to grid** (con la lista **grid** al lado) e **input monitoring**. A la derecha muestra la frecuencia de muestreo, el tamaño del búfer, el uso de CPU y el retardo del dispositivo.

![La barra de transporte: controles de reproducción, el reloj, el tempo, el compás, el botón de rama y la cuadrícula.](img/transport.png)

**Reproducir, pausa y parar.** El botón **Play** inicia la reproducción desde el cursor y no hace nada más. <kbd>Space</kbd> es pausa: se detiene donde lo pulsó, y al pulsarlo otra vez continúa desde ahí. <kbd>Enter</kbd> es parar: detiene y devuelve el cursor al punto donde empezó la reproducción, sin importar cómo la iniciara. <kbd>Ctrl</kbd>+<kbd>R</kbd> inicia y detiene la grabación. Estas teclas funcionan también en las ventanas de plugins, una vez que ha hecho clic dentro de un plugin nuestro; en un campo de texto escriben como siempre.

## Pistas y encabezados

Cada encabezado de pista muestra el nombre, un deslizador de volumen con su valor, un control de panorama, **M** (mute), **S** (solo), el **R** redondo (armar para grabar), un medidor de nivel, el botón **FX** (la cadena de plugins) y **Env** (carriles de automatización). El número de la pista en el proyecto (desde 1, las carpetas cuentan) aparece grande y tenue detrás de los controles, en el encabezado y en la tira del mezclador. Arrastre el borde derecho del área de encabezados para ensancharla. Arrastre el **borde inferior** de una pista para cambiar su altura; una pista más alta tiene controles más grandes. Haga doble clic en el borde para volver a la altura común, y use <kbd>Ctrl</kbd> + rueda sobre la lista de pistas para cambiar la altura común. Sobre el volumen o el panorama de un encabezado la rueda desplaza las pistas como siempre; mantenga <kbd>Ctrl</kbd> para cambiar el valor con la rueda (<kbd>Ctrl</kbd>+<kbd>Shift</kbd> para pasos finos).

Una pista muy baja (menos de 40 píxeles) conserva una fila: el nombre, **M**, **S** y el volumen; **R**, **FX** y el control de panorama se unen cuando el encabezado es lo bastante ancho.

Debajo de la última pista, haga doble clic para añadir una pista, o clic derecho para el menú de añadir (**New track**, **New drum kit**, **Import**, **Paste here**). Arrastre un encabezado por el nombre de la pista para reordenar las pistas.

**Elegir varias pistas.** <kbd>Ctrl</kbd>+clic en un encabezado añade una pista a la selección o la quita, <kbd>Shift</kbd>+clic elige todo desde la última pista elegida hasta esta; un clic simple vuelve a elegir una sola pista. Las pistas elegidas tienen un marco. Entonces **M**, **S** y **R** de una de ellas los cambian en todas, los deslizadores de volumen y panorama mueven todas la misma cantidad, **Colour**, **Move into folder**, **Delete** y **Save as a track template…** del menú de clic derecho actúan sobre todas (un solo paso de deshacer), y arrastrar un encabezado las mueve juntas, conservando su orden.

El clic derecho en un encabezado ofrece:

- **Rename**, **Colour**, **Plugins…**
- **Freeze track** y **Bounce in place** (vea el capítulo sobre freeze, bounce y stacks).
- **Save as a track template…** (la pista, o todas las pistas elegidas, con sus plugins y ajustes, volumen, panorama, color y el enrutamiento entre ellas, lista para cualquier proyecto).
- **Add track inside**, **Move into folder**, **Take out of folder** y **Make a summing stack**.
- **New track for an instrument output**, para un instrumento de varias salidas (vea Plugins y VST3).
- **Play an instrument output on this track**: esta pista, que ya existe, recibe una salida de un instrumento de varias salidas. Elija de nuevo la salida marcada para quitarla. Un envío de ese instrumento a esta pista se elimina, porque añadiría el instrumento entero encima.
- **Detect chords** y **Remove chords** (vea Acordes).
- **Duplicate track** (con varias elegidas, **Duplicate the chosen tracks**): copia la pista con sus clips, plugins, envolventes y enrutamiento justo detrás de ella, con el nombre «… copia». En una carpeta copia también las pistas de dentro. Un solo paso de deshacer. También en el menú **Track → Duplicate the selected tracks** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd>).
- **Delete track** (se puede deshacer). En una carpeta, **Delete track with the tracks inside** elimina la carpeta entera.

Una pista **congelada** se tiñe de azul y se marca FROZEN en su encabezado.

## Paneles

Cuatro vistas comparten el panel inferior; cambie con los botones de debajo o con el menú **View**:

- **Mixer**: una tira para cada pista y para el master.
- **Piano roll**: el editor del clip MIDI seleccionado.
- **Routing**: el rack, donde cada ruta del proyecto es un cable.
- **Keyboard**: un teclado MIDI que se toca con el ratón. Toca, y graba, las pistas MIDI armadas; sin ninguna armada, toca la pista seleccionada.

Los otros dos iconos cierran el panel inferior y mueven su vista a una ventana propia (el panel se oculta); arrastrar el borde superior del panel inferior cambia su tamaño. <kbd>Alt</kbd>+<kbd>M</kbd> muestra u oculta el mezclador.

**Arrastre una ventana al panel inferior** por su encabezado: una vista separada. Suéltela sobre el panel abierto, o en el borde inferior de la ventana principal donde se abriría uno cerrado (el lugar se ilumina). Redwing recuerda la disposición.

Cuando el mezclador es demasiado bajo para todo, sus tiras renuncian a controles, los menos usados primero: la lista de plugins se pliega en un solo botón **FX** con su número (abre la cadena de plugins), luego desaparecen la salida y los envíos, luego el valor en dB (se muestra mientras arrastra el fader), el control de panorama y el botón de plugin. El nombre, el fader, el medidor y **R**, **M**, **S** siempre se quedan.

**La línea de estado.** A la derecha de los botones de paneles, abajo en la ventana, hay una línea de texto. Muestra la ayuda del control bajo el ratón y, si no hay ninguna, el último mensaje (uno nuevo se resalta unos segundos y luego queda atenuado). Un clic en ella abre la lista de los mensajes recientes con su hora.

## Zoom, desplazamiento y seguimiento

<kbd>Ctrl</kbd> + rueda del ratón hace zoom en el tiempo. <kbd>+</kbd> y <kbd>-</kbd> acercan y alejan, <kbd>F</kbd> ajusta el zoom a todo el proyecto. La rueda desplaza arriba y abajo, <kbd>Shift</kbd> + rueda (o una rueda lateral) desplaza en el tiempo, y la barra bajo los carriles también. Con **Follow the playhead** activado, la vista se desplaza sola durante la reproducción.

**Espectrograma.** **Ver → Espectrograma en los clips de audio** dibuja cada clip de audio como un espectrograma en lugar de la forma de onda: el tiempo va a lo ancho, el tono hacia arriba (logarítmico, de 30 Hz a 20 kHz) y el volumen de cada tono es el color, de oscuro (suave) pasando por violeta y naranja hasta un amarillo pálido (fuerte). Muestra lo que una forma de onda oculta: las notas de un acorde, un zumbido, un siseo, un corte a 16 kHz en un MP3. Las etiquetas del borde izquierdo indican el tono (1 kHz, y 100 Hz y 10 kHz si la pista es más alta; en una pista muy alta, también 200 Hz, 500 Hz, 2 kHz y 5 kHz). Tiene en cuenta la ganancia, los bucles y el estiramiento del clip como la forma de onda. La imagen se calcula una vez por archivo en segundo plano y la elección se guarda con el proyecto.

# Editar clips

## Seleccionar, mover y recortar

Haga clic en un clip para seleccionarlo, <kbd>Shift</kbd>-clic o <kbd>Ctrl</kbd>-clic para añadir a la selección, <kbd>Ctrl</kbd>+<kbd>A</kbd> selecciona todo. Arrastre un clip para moverlo en el tiempo o a otra pista; varios clips seleccionados se mueven juntos arriba y abajo. Arrastre su borde izquierdo o derecho para recortar. Mantenga <kbd>Alt</kbd> mientras arrastra para saltarse el ajuste a la cuadrícula.

**Bucle.** Como el *loop source* de Reaper, arrastre el borde derecho de un clip más allá de lo que contiene y se repite: un clip de audio (sin marcadores de estiramiento ni cambio de tono) reproduce su archivo de nuevo desde el principio, un clip MIDI repite sus notas y controladores con la longitud que tenía cuando arrastró por primera vez su borde. Una línea fina marca dónde empieza cada repetición. En el piano roll las repeticiones se muestran atenuadas; edite la primera. Dibujar una nota después del patrón, o dividir el clip, convierte las repeticiones en notas normales.

Soltar un clip debajo de la última pista lo pone en una pista nueva.

## Dividir, duplicar, copiar, borrar

| Acción | Teclas |
|---|---|
| Dividir en el cursor de reproducción (o la selección de tiempo) | <kbd>S</kbd> |
| Duplicar | <kbd>Ctrl</kbd>+<kbd>D</kbd> |
| Copiar / cortar / pegar en el cursor de reproducción | <kbd>Ctrl</kbd>+<kbd>C</kbd> / <kbd>X</kbd> / <kbd>V</kbd> |
| Borrar | <kbd>Delete</kbd> |
| Deshacer / rehacer | <kbd>Ctrl</kbd>+<kbd>Z</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> |
| Normalizar | <kbd>Shift</kbd>+<kbd>N</kbd> |

**Split at transients** (clic derecho en un clip de audio) corta los clips de audio elegidos justo antes de cada inicio de sonido: golpes de batería, notas punteadas. Solo cuentan los inicios claros (una cuarta parte del más fuerte) y ninguno a menos de 50 ms del anterior. Con una selección de tiempo solo se corta esa parte. Un solo paso de deshacer. Útil para mover un golpe suelto o para separar un loop de batería en golpes individuales.

## Selección de tiempo y repetición

Arrastre sobre la regla para hacer una **selección de tiempo**; un clic en la regla la borra. Dividir, auto stretch y los cambios de tempo actúan entonces solo sobre esa parte. El botón **Repeat** (<kbd>R</kbd>) activa y desactiva la repetición: reproduce la selección de tiempo una y otra vez, sigue la selección cuando la cambia o la borra, y sin selección repite todo el proyecto.

## Unir y reparar

**Glue** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>G</kbd>) renderiza los clips seleccionados en un solo clip, conservando ganancia, fundidos y fundidos cruzados. Los clips MIDI se fusionan en su lugar. **Heal splits** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd>) une de nuevo los trozos vecinos de una misma grabación sin renderizar nada.

## Fundidos y fundidos cruzados

Cada clip de audio tiene **tiradores de fundido** redondos en sus esquinas superiores; arrástrelos para ajustar el fundido de entrada y de salida. Haga clic derecho en un fundido para elegir una de siete formas de curva o un fundido paso bajo, o para usar las duraciones predefinidas de 3 ms, 50 ms, 250 ms o 1 s. Donde dos clips se solapan en una pista hacen un **fundido cruzado** automático de potencia constante, y el fundido cruzado se dibuja como una X.

## Ganancia, velocidad y tono del clip

El menú de clic derecho de un clip tiene **Clip gain** (−3 dB, +3 dB, restablecer) y **Normalize**. **Item properties** (<kbd>F2</kbd>) ajusta la **velocidad** de reproducción (2 es el doble de rápido, 0,5 la mitad; el clip se vuelve más corto o más largo) y el **tono** en semitonos (la duración se mantiene).

## Edición con cuchilla (Razor)

Un área de cuchilla es un tramo de tiempo en una o varias pistas vecinas. La edición toma solo esa parte: los clips se cortan solos en sus bordes.

Pulse el botón **Razor** de la barra y arrastre sobre las pistas, o arrastre con <kbd>Alt</kbd> y el botón derecho, que funciona sin el botón. Con el ajuste activado, los bordes siguen la rejilla.

| Para | Cómo |
|---|---|
| Mover la parte, en el tiempo o a otras pistas | Arrastre dentro del área |
| Copiarla | Mantenga <kbd>Ctrl</kbd> al soltar |
| Borrar, cortar, copiar | <kbd>Supr</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd>, <kbd>Ctrl</kbd>+<kbd>C</kbd> |
| Pegar en el cursor, con los silencios del área | <kbd>Ctrl</kbd>+<kbd>V</kbd> |
| Solo dividir los clips en los bordes | <kbd>S</kbd> |
| Quitar el área | <kbd>Esc</kbd> o un clic fuera |

Lo que haya en el destino se reemplaza. Borrar sigue el modo ripple, mover no. Un área en una pista de un grupo de edición abarca todo el grupo; las pistas congeladas se omiten. La automatización se queda donde está.

## Edición en cascada (ripple)

Con ripple activado, borrar o acortar un clip echa atrás los clips posteriores. <kbd>Alt</kbd>+<kbd>P</kbd> recorre los modos: desactivado, esta pista, todas las pistas. El modo actual se muestra en el menú Edit.

## Marcadores de estiramiento

Seleccione un clip y pulse <kbd>W</kbd> para añadir un marcador de estiramiento donde esté el ratón (o el cursor de reproducción). Arrastre el tirador del marcador: el audio entre marcadores se estira o se comprime, y el tono se mantiene. **Auto stretch markers** (menú Edit) detecta los pulsos de un clip y los coloca en la cuadrícula; con una selección de tiempo actúa solo sobre esa parte. Haga clic derecho en un clip para borrar un marcador o quitarlos todos.

# Tomas y comping

Un clip puede contener varias **tomas**: grabaciones alternativas de la misma parte. Redwing las guarda dentro del clip y las muestra en **carriles de tomas** bajo la pista, para que pueda escucharlas y construir la mejor interpretación con los trozos.

![Carriles de tomas bajo la pista Guitar. El clip reproduce la toma de arriba; los carriles de abajo contienen las otras.](img/takes.png)

## De dónde vienen las tomas

- **Grabar sobre un clip.** Si graba en una pista donde ya empieza un clip dentro de la nueva grabación, la nueva pasada se convierte en una toma de ese clip. Es la que suena; el sonido anterior pasa a un carril de toma.
- **Grabación en bucle.** Active el bucle, empiece a grabar dentro de él y siga tocando. Cada vuelta se convierte en una toma de un solo clip; suena la última vuelta y las anteriores están en los carriles. (Las pistas MIDI no hacen vueltas.)
- **Punch in/out.** Seleccione un tramo de tiempo en la regla y pulse **Punch** en la barra de transporte (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>R</kbd>). Empiece a grabar antes del tramo: el proyecto suena hasta el punch-in, solo se graba el tramo y en el punch-out la grabación se detiene mientras la música sigue. El trozo nuevo sustituye lo que había debajo; el resto de la toma antigua queda a ambos lados. Punch sigue la selección de tiempo, como Repeat.
- **Combinar clips como tomas.** Seleccione varios clips de una pista, clic derecho → **Combine the selected clips as takes**. El primer clip conserva los demás como sus tomas.
- **Reverse as a new take** y **Render as a new take** (abajo).

## Mostrar los carriles y elegir

Clic derecho en la pista → **Show take lanes**. Después:

- **Haga clic** en un carril de toma para reproducir esa toma entera.
- **Arrastre** por un carril de toma para usar solo esa parte de la toma (comping por barrido). Redwing divide el clip en los bordes y hace fundidos cruzados.
- Arrastre una toma **arriba o abajo** para intercambiarla con otro carril o moverla a una pista.
- <kbd>T</kbd> pasa a la toma siguiente, <kbd>Shift</kbd>+<kbd>T</kbd> a la anterior.
- El clic derecho en un carril de toma ofrece **Play this take**, **Use this take for the time selection**, **Render as a new take** y **Delete this take**.

## Renderizar como toma nueva

**Render as a new take** hornea una toma junto con sus marcadores de estiramiento y su tono en un archivo de audio nuevo y lo añade como otra toma. En un clip, el menú del elemento tiene **Render item as a new take**: la toma renderizada pasa a ser la que suena. La ganancia del clip y los fundidos no se hornean, así que nunca se aplican dos veces.

## Grupos de edición

Una batería grabada con varios micrófonos debe editarse como una sola cosa. Haga clic derecho en cada una de sus pistas y elija el mismo número en **Edit group**. Los clips de esas pistas que empiezan y terminan juntos se seleccionan, mueven, recortan, funden, dividen y estiran juntos, y elegir una toma, o una parte de ella, la elige en todas. **Split at transients** y **Auto stretch** buscan los golpes en todas las pistas del grupo y usan los mismos lugares en cada una.

Los cortes mantienen los micrófonos exactamente en fase. El estiramiento trata cada archivo por separado, así que escuche los overheads después de un estiramiento fuerte. Añadir o quitar a mano un solo marcador de estiramiento afecta a un único clip.

# Freeze, bounce y stacks

## Freeze

**Freeze track** renderiza la pista tal como suena antes de su fader (clips y plugins) a un archivo. La pista reproduce entonces ese archivo y sus plugins quedan en bypass, lo que ahorra CPU. Una pista congelada se tiñe de azul, se marca FROZEN en su encabezado y en el carril, y sus clips no se pueden editar hasta que la descongele (clic derecho en el encabezado → **Unfreeze track**). Los clips y plugins se conservan.

## Bounce in place

**Bounce in place** (clic derecho en el encabezado de la pista) renderiza la pista, con sus plugins, antes del fader, a una nueva pista de audio a su lado. Si tiene una selección de tiempo, hace el bounce de esa parte; si no, de todos los clips. La pista original se silencia, no se borra, así que no se pierde nada. Las pistas MIDI se convierten a audio de la misma manera.

## Subproyectos

Un grupo de pistas, por ejemplo todos los coros, puede pasar a una sesión propia. En la canción queda una pista con un solo clip, que no gasta potencia en plugins.

1. Guarda la canción. Elige las pistas, haz clic derecho en una cabecera y toma **Move the chosen tracks to a subproject...**
2. Ponle un nombre. Si las pistas están conectadas con otras (envíos, sidechains, salidas), la ventana enumera lo que se cortará.
3. Un doble clic en el clip marcado **SUB** abre el subproyecto. Los compases son los mismos que en la canción.
4. Pulsa el nombre de la canción a la izquierda de la regla (o **File > Back to the song**). Lo que cambiaste se renderiza, y todos los clips de ese subproyecto en la canción suenan con el nuevo sonido.

Si cancelas el render, la canción conserva el sonido anterior. Un clip entero crece con el subproyecto; un borde recortado se queda donde está.

Conviene saber: el historial de deshacer empieza de nuevo al entrar y al salir, un cambio de tempo posterior en la canción no llega al subproyecto, el sonido es estéreo y un subproyecto no puede contener otro. Están en la carpeta de la canción, así que **Save as** y el paquete de un solo archivo se los llevan.

## Carpetas y stacks de suma

Una **carpeta** es una pista con otras pistas dentro. Las pistas de dentro suenan a través de la carpeta: su fader, plugins, mute y solo actúan sobre todas, y se puede plegar. La flecha pliega en dos pasos: primero las pistas de dentro se muestran a media altura (nombre, volumen, panorama, FX), luego se ocultan; y de vuelta del mismo modo. Arrastre el encabezado de una pista sobre otra para meterla dentro; suéltela entre dos pistas para moverla allí.

![Una carpeta: las pistas de dentro aparecen con sangría y suenan a través de ella.](img/folders.png)

**Make a summing stack with this track** crea una carpeta donde está la pista y la mete en ella. Arrastre más pistas sobre ella. Es la forma rápida de hacer un bus de batería o un grupo de voces. **New drum kit** (menú Edit) crea una carpeta «Drums» con una pista para cada tambor de una batería multipista.

# Tempo, cuadrícula y Smart Tempo

## Tempo y compás

Ajuste el tempo del proyecto y el compás junto al indicador de posición. Sirve cualquier compás (4/4, 3/4, 6/8, 7/8, 12/8…); los compases, la cuadrícula, el acento del metrónomo y el piano roll lo siguen. Cuando escribe en el campo del tempo, solo se edita el número. El botón **TAP** a su lado fija el tempo con sus clics: marque al compás de la música (una pausa de dos segundos empieza de nuevo); promedia los últimos ocho toques.

Cambiar el tempo ahí mueve todo con él: los clips conservan sus compases, el audio y las tomas se estiran (el tono se mantiene), y los controladores MIDI, la automatización y los marcadores se mueven también. Deshacer lo devuelve todo.

**Acentos y salida del metrónomo.** Clic derecho en el botón **Metronome**. **Accents inside the bar...** recibe la agrupación de los tiempos, por ejemplo `2+2+3` para 7/8: el primer tiempo de cada grupo suena más agudo que los demás, y el primero del compás, el más agudo. Indique varias con comas (`2+2+3, 3+2`) y cada compás toma la que lo llena. **Click output** envía el clic a un par propio de salidas de hardware, para los auriculares de la batería, de modo que no está en la mezcla principal.

**Acentos que cambian a lo largo de la canción.** Si la estrofa en 7/8 va como `2+2+3` y el estribillo como `3+2+2`, indique los acentos con el cambio de tempo: clic derecho en la regla, elija **Tempo / time signature change here...** y rellene **Accents**. Valen hasta el cambio siguiente; si el campo queda vacío, los compases siguen el ajuste del metrónomo. El segundo compás tiene su propio campo en **Accents inside the bar...**.

**Dos compases.** Con un **2nd time signature** activo, el metrónomo toca solo el primero. Haga clic derecho en **Metronome** y active **Click the 2nd time signature too**: sus tiempos suenan más graves, el primero de su compás algo más agudo que los demás, y donde coinciden tiempos de ambos se oyen los dos. La cuenta previa sigue solo el primero.

**Una pista de claqueta.** El botón **+**, o un clic derecho debajo de la última pista, ofrece **Click track**: una pista nueva con los clics del metrónomo como un clip de audio normal, sobre la selección de tiempo o todo el proyecto (cinco minutos si está vacío). Sigue los cambios de tempo y los acentos, e incluye el segundo compás si está activo. Envíela a cualquier salida, cambie su nivel, renderícela para el baterista. Está hecha para el tempo del momento: si cambia el tempo, elimínela y cree otra.

## Cambios de tempo

Haga clic derecho en la regla, o pulse <kbd>Shift</kbd>+<kbd>C</kbd>, para cambiar el tempo y el compás desde cualquier punto. Los clips pueden mantenerse en tiempo (conservan su lugar), moverse con el tempo, o moverse y estirarse para encajar. Una selección de tiempo limita el cambio a esa parte.

**Un cambio gradual** (accelerando, ritardando): haga una selección de tiempo sobre los compases, clic derecho en la regla y elija **Gradual tempo change over the selected range...**. El tempo cambia un poco en cada tiempo, desde el inicial hasta el que escriba, y se queda ahí. En un clip MIDI que atraviesa un cambio así, la cuadrícula del piano roll mantiene el tempo del inicio del clip. Para quitar el cambio, elimínelo en su final.

## Smart Tempo

**Edit → Smart Tempo** analiza el clip de audio seleccionado, encuentra su tempo (entre 60 y 200 BPM) y la posición de cada pulso, y le dice lo claro que es el pulso. Luego elige:

- **Set the project tempo**: el proyecto recibe el tempo detectado y el primer pulso encontrado pasa a ser el primer tiempo de un compás.
- **Follow the performance (tempo map)**: para un intérprete en directo cuyo tempo se desvía. Redwing crea un tempo por compás a partir de donde están realmente los pulsos, suavizado sobre tres compases, y añade un cambio de tempo solo donde se movió.

Si el detector tomó la mitad o el doble del tempo que usted siente, use la opción **Twice as fast** o **Half as fast** en la misma ventana. Smart Tempo nunca modifica el audio; la cuadrícula se adapta al audio. Para llevar el audio a una cuadrícula existente, use **Auto stretch markers**.

!!! note "Necesita ataques claros"
    Smart Tempo funciona mejor con batería, instrumentos punteados o rasgueados y todo lo que tenga ataques definidos. Para un pad suave o una voz larga y sostenida dirá que no se encontró un pulso estable.

# Marcadores y regiones

Los marcadores etiquetan lugares del proyecto; una **región** es un marcador con un final. Pulse <kbd>M</kbd> para añadir un marcador en el cursor de reproducción; arrastre sobre la regla y pulse <kbd>Shift</kbd>+<kbd>R</kbd> para hacer una región a partir de la selección de tiempo. Arrastre un marcador para moverlo (una región se mueve entera, o arrastre su final), doble clic para renombrar, clic derecho para un menú. Una región se puede elegir como selección de tiempo, repetir (pasa a ser la selección de tiempo y Repeat se activa), o **renderizar** por sí sola.

<kbd>Ctrl</kbd>+<kbd>→</kbd> y <kbd>Ctrl</kbd>+<kbd>←</kbd> saltan al marcador siguiente y anterior.

**Transport → Markers and regions list** abre una ventana con cada marcador y región y su tiempo. Un clic en una fila lleva el cursor de reproducción allí, un doble clic renombra. Los botones añaden un marcador en el cursor, una región desde la selección, ir a, renombrar, repetir la región en bucle y borrar.

# El mezclador

![El mezclador: una tira por pista y el master a la derecha.](img/mixer.png)

Cada pista tiene una tira: una lista de ranuras **+ plugin**, un control de panorama, un selector de salida (**Master**, otra pista o un par de salidas de hardware), **Sends**, el fader con su medidor de nivel y los botones **R**, **M**, **S**. La tira **Master** está a la derecha. Los plugins de una tira se pueden poner en bypass y arrastrar a otro lugar u otra pista.

## Plugins y VST3

Haga clic en **+ plugin** (o en el botón **FX** de un encabezado de pista) para añadir un efecto o un instrumento. El menú está agrupado: instrumentos, nuestros efectos según lo que hacen (guitarra, dinámica, EQ y así sucesivamente), efectos de otros fabricantes por fabricante. Abra **File → Options → Plugins** y explore primero las carpetas; Redwing encuentra los plugins VST3 en las carpetas estándar y en las que usted añada. La ventana FX muestra la cadena de la pista a la izquierda y el editor del plugin elegido a la derecha; **haga doble clic en el nombre de un plugin** para abrir su editor en una ventana propia. El estado del plugin se guarda con la sesión.

**Arrastrar plugins.** Arrastre una fila de la ventana FX o una ranura del mezclador a otra pista o a otro lugar de una cadena. Arrastrar el botón **FX** de una pista lleva toda la cadena. Mantenga <kbd>Ctrl</kbd> para copiar en vez de mover. Deshacer y rehacer funcionan.

**Encendido y apagado.** El bypass en Redwing y el interruptor **POWER** de los plugins propios de Redwing son un único interruptor: verde cuando está encendido, rojo cuando está apagado. Un plugin que no se carga se marca y no detiene el proyecto.

Para un instrumento con varias salidas (como Drums), haga clic derecho en su pista → **New track for an instrument output**: una pista MIDI toca el instrumento y cada salida recibe una pista con su propio fader y plugins.

**Plugins que faltan.** Una sesión solo carga plugins que Redwing ha encontrado al buscarlos, y desde el lugar donde los encontró. Así, una sesión ajena no puede ejecutar un archivo propio. Un plugin que no está en la lista aparece como ausente, conserva sus ajustes y deja pasar el sonido; busque plugins en las opciones y se cargará.

**Plugins en un solo clip.** Un eco en la última palabra o un EQ en una toma mala no necesitan una pista propia: pase el ratón sobre un clip de audio y pulse el botón **FX** de su esquina superior izquierda (o clic derecho en el clip → **Clip plugins...**), y añádalos en la ventana que se abre. En un clip con plugins el botón está siempre visible. Su sonido pasa por la ganancia y los fundidos del clip, sus plugins y luego los plugins y el fader de la pista. Los ecos y la reverberación siguen sonando después del final del clip.

Cada trozo de un clip dividido o copiado tiene sus propias copias de los plugins, con los mismos ajustes. Solo funcionan mientras el clip suena y hasta que su cola lleva 3 segundos en silencio (10 segundos como máximo), así que los demás ocupan memoria pero no CPU. **Glue clips** escribe los plugins y la cola en el archivo nuevo, hasta el siguiente clip de la pista. Los clips MIDI, los inserts de hardware, la automatización y los LFO no están disponibles aquí: use la cadena de la pista.

## Insertos de hardware

**Hardware Insert**, en el menú **+ plugin**, pone en la cadena un compresor externo, un pedal o un amplificador de guitarra. Ponga **Send to output** y **Return from input** en los canales a los que está conectado el equipo (un par, o un solo canal para mono), y los niveles en ambos sentidos.

El sonido tarda en salir y volver. Redwing empieza con lo que informa el dispositivo de audio; para el número exacto active **Measure the latency**: envía un clic por el equipo y espera su regreso. Baje antes los monitores. Las demás pistas se retrasan para coincidir.

Un renderizado, un freeze o un bounce a través de un inserto de hardware va en tiempo real, a la frecuencia de muestreo del dispositivo de audio. Congele la pista cuando le guste el sonido y el equipo queda libre para la siguiente.

## Enrutamiento y envíos

La salida de una pista va al master por defecto; elija otra pista para hacer un **bus** o un **grupo**, o **None** para que la pista suene solo a través de sus envíos. Un **send** copia el sonido de una pista a otro lugar con su propio nivel y panorama: otra pista, la entrada de **sidechain** de otra pista (los plugins de allí que tengan una la oyen), el master, o salidas del dispositivo, como par estéreo o un solo canal. Un envío puede empezar antes o después del fader, o en una salida extra de un plugin instrumento (**Aux**). El master puede sonar por más de un par de salidas. También puede sonar en una pista, por ejemplo para llegar a las salidas de auriculares a través de plugins propios: esa pista se saca del master (no se puede hacer un bucle) y sigue grabando solo sus propias entradas. Los cambios de salidas, envíos y cables van a Deshacer y Rehacer. En el panel **Routing** arrastre el extremo de un cable a otro conector para moverlo. Un segundo cable de **In** a una pista que ya graba de la tarjeta de sonido añade una entrada más: las entradas de una pista se mezclan en su toma (una entrada mono suena en ambos lados de una toma estéreo). Hasta 8 entradas por pista.

![El panel Routing: pistas, el master y las salidas, unidos por cables.](img/routing.png)

El panel **Routing** es un rack. Cada pista, el master, las **Inputs** y **Outputs** de la tarjeta de sonido y la entrada **MIDI** son módulos con conectores; un cable une un conector de salida (lado derecho) con uno de entrada (lado izquierdo). Una salida tiene un conector grande para el par estéreo y dos pequeños para sus canales izquierdo y derecho: desde el par se dibuja un cable estéreo, desde un canal uno mono. Arrastre de un conector de salida a uno de entrada (o al cuerpo de una pista o del master) para conectar. El primer cable de una pista desde **Out** es su salida principal, los siguientes son envíos. Los cables desde **Inputs** o **MIDI** al **In** de una pista fijan lo que la pista graba y la arman; quitar el cable la desarma. Haga doble clic en el cable de un envío (o clic derecho, *Level, pan, mute...*) para ajustar su nivel, panorama, mute y pre-fader; la rueda sobre un cable cambia su nivel. Haga clic en un cable para seleccionarlo (Delete lo quita), clic derecho para su menú, o corte varios cables arrastrando con el botón derecho a través de ellos. Arrastre los módulos para ordenarlos, desplácese con el botón central y haga zoom con la rueda.

# Automatización

Haga clic en **Env** de una pista para abrir carriles de envolvente para su **volumen**, **panorama**, **mute** o **cualquier parámetro de cualquier plugin VST3 de la pista**. Haga clic en un carril para añadir puntos, arrástrelos para dar forma a la curva, y elija la forma de cada segmento (recto, cuadrado o suave) en el menú de clic derecho. Arrastre el borde inferior de un carril para cambiar su altura.

![Un carril de automatización bajo una pista: el volumen de la pista Guitar.](img/automation.png)

Cada pista tiene un **modo** de automatización:

| Modo | Qué hace |
|---|---|
| **Trim/Read** | Las envolventes se suman sobre el fader y el control de panorama. |
| **Read** | Las envolventes gobiernan el volumen y el panorama. El fader queda anulado. |
| **Touch** | Un control que mantiene pulsado escribe su envolvente mientras lo mantiene. |
| **Latch** | La escritura empieza al primer toque y dura hasta parar. |
| **Write** | Cada envolvente mostrada escribe todo el tiempo. |

Los movimientos del fader, del control de panorama y de los controles de los plugins se graban en Touch, Latch y Write.

**LFO.** Un LFO mueve por sí solo el volumen, el pan o un parámetro de un plugin mientras suena el proyecto, sin envolvente. Pulse **Env** en una pista y elija el destino en **LFO**: se abre una ventana con la **forma** (seno, triángulo, diente de sierra, cuadrada, escalones aleatorios), la **velocidad** (en Hz, o en tiempos si **Seguir el tempo** está activo), la **profundidad**, la **fase** y, en un parámetro de plugin, el **centro** alrededor del cual se mueve. Los cambios se oyen al instante; **Remove** borra el LFO. El LFO del volumen se suma al fader en dB, el del pan al mando de pan; un LFO sobre un parámetro que también tiene envolvente toma el control. Mientras suena el proyecto, los controles se fijan cada 32 muestras, así que la onda sigue la música con una precisión de un milisegundo; un plugin que suaviza sus propios controles también suaviza esos escalones. Con el proyecto parado nada se mueve y un control que toque a mano se queda donde lo deja; mientras suena, el LFO pisa su mano.

**Seguir otra pista.** Con más de una pista, la primera lista de la ventana ofrece **Volumen de …** además de **Onda**. Entonces el volumen de esa pista (tras su fader, de -60 dB a 0 dB) mueve el control en lugar de la onda: cuanto más fuerte suena la pista, más se aleja el control de su centro, hasta la **Profundidad**. **Más fuerte lo baja** lo invierte y baja, por ejemplo, un pad bajo una voz. **Ataque** y **Relajación** fijan la rapidez con que se sigue el nivel. El nivel se lee con un bloque de retraso, unos 5 a 10 ms; sirve para ducking y crescendos, no para una puerta de ruido. Una pista no puede seguirse a sí misma.

# MIDI y el piano roll

Una pista MIDI contiene clips MIDI y un plugin instrumento. Ármela y grabe desde un teclado conectado, o haga doble clic en un lugar vacío de una pista MIDI para crear un clip. **Haga doble clic en un clip MIDI** para abrirlo en el piano roll.

![El piano roll en el panel inferior: las notas arriba, las velocidades abajo.](img/piano-roll.png)

En el piano roll:

- **Doble clic** en un lugar vacío para dibujar una nota, **doble clic en una nota** para borrarla, arrastre para moverla, arrastre su borde para cambiar su tamaño. **Arrastre sobre un lugar vacío** para seleccionar las notas dentro del rectángulo (mantenga <kbd>Shift</kbd> para añadir a la selección); las notas seleccionadas se mueven, cambian de tamaño y de velocidad juntas.
- El **carril de velocidad** edita con qué fuerza se toca cada nota.
- Los **carriles de controladores y de pitch bend** dibujan y borran cambios de control.
- **Quantize** acerca las notas a la cuadrícula y abre una caja pequeña: **Strength** (100 % las ajusta exactamente, menos las mueve solo una parte y la interpretación conserva vida) y **Swing** (50 % es recto; 67 % retrasa la segunda nota de cada par de pasos a una sensación de tresillo, hasta 75 %). **Apply** actúa sobre las notas elegidas o sobre todas. Con un segundo compás activo no se usa el swing.
- **Score** (botón a la derecha de la barra de herramientas) muestra las mismas notas como partitura: clave de sol y de fa, compases en el compás del proyecto (también 5/4, 7/8 y similares, contados por grupos, y un cambio de compás o tempo dentro del clip), la armadura deducida de las notas, figuras y silencios calculados por usted (puntillos, ligaduras sobre la barra de compás, tresillos, corcheas y semicorcheas unidas, alteraciones una vez por compás). Es solo de lectura; un clic mueve el cursor de reproducción, que sigue las notas al tocar. Pulse **Score** otra vez para volver al piano roll. El ritmo se redondea a semicorcheas, fusas y tresillos de corchea (cada tiempo por separado), así que una interpretación muy suelta conviene pasarla antes por Quantize.
- **Tab** (junto a **Score**) muestra las notas como tablatura de guitarra: las cuerdas de la pista como líneas, los números de traste encima, el ritmo debajo. La cuerda y el traste se buscan por usted, de modo que la mano se mueva lo menos posible y un acorde quede en pocos trastes; una nota que ninguna cuerda alcanza muestra un **?**. La lista sobre el botón es la afinación de la pista (estándar, drop D, medio tono abajo, D estándar, open G, DADGAD, 7 cuerdas, bajo de 4 y 5 cuerdas, ukelele). Una nota que vino de un archivo de Guitar Pro conserva su cuerda y su traste.
- La lista **grid** sobre las notas tiene también tresillos (**1/4T**, **1/8T**, **1/16T**, **1/32T** y **1/2T**): las notas se dibujan, ajustan y cuantizan a ellos.
- Tres botones de **forma** (rectángulo, triángulo, rombo) cambian cómo se dibujan las notas seleccionadas, o cómo se dibujarán las próximas notas nuevas: en una pista de batería distinguen, por ejemplo, un charles abierto de uno cerrado. Es solo un aspecto (se guarda con la sesión), el sonido no cambia. El **carril de velocidad** está coloreado según la velocidad, del azul (suave) al rojo (fuerte) pasando por verde y ámbar.
- **2nd time signature** (junto a **grid**, y también en la barra de transporte) superpone un segundo compás al primero, al mismo tempo: 4/4 sobre 7/8, por ejemplo. Sus líneas de compás se dibujan en verde azulado (sus tiempos más claros), contadas desde el principio de la canción o del cambio de tempo, de modo que los dos metros se separan y vuelven a encontrarse. Es un ajuste del proyecto, se guarda con la sesión y funciona también en la línea de tiempo. Mientras está activado, las notas y los clips se ajustan a la línea más cercana de cualquiera de las dos cuadrículas, y **Quantize** también.
- **Humanize** suelta las notas seleccionadas (todas si no hay ninguna seleccionada): un desplazamiento aleatorio de cada inicio (hasta el valor **Timing**, en ms, en ambos sentidos) y de cada velocidad (hasta **Velocity**), luego **Apply**. <kbd>Ctrl</kbd>+<kbd>Z</kbd> lo deshace.
- Los clips MIDI que se solapan en una pista tocan cada nota dos veces o más: la parte compartida aparece rayada en rojo con una insignia **×N**, y en el piano roll una nota escrita dos veces en el mismo sitio tiene un contorno rojo y **×N**.
- <kbd>Ctrl</kbd>+<kbd>C</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd> y <kbd>Ctrl</kbd>+<kbd>V</kbd> copian, cortan y pegan las notas seleccionadas, también en otro clip. Se pegan en el cursor de reproducción (en el borde izquierdo de la vista cuando el cursor está fuera del clip), sobre la cuadrícula.
- Un teclado a la izquierda toca el instrumento de la pista para que oiga lo que dibuja.
- Cuando el instrumento nombra sus notas (Drums lo hace), el teclado muestra los nombres: bombo, caja y así sucesivamente.
- <kbd>Shift</kbd> + rueda (o una rueda lateral) y la barra de abajo desplazan en el tiempo, la rueda desplaza arriba y abajo, <kbd>Ctrl</kbd> + rueda hace zoom.

![Las mismas notas como tablatura.](img/piano-roll-tab.png)

![Las mismas notas como partitura.](img/piano-roll-score.png)

**Export to a .mid file** está en el menú de clic derecho de un clip MIDI. Varios clips se escriben como una pista cada uno, colocados como en el proyecto, con el mapa de tempo.

**Export the MIDI clips as a score (MusicXML)**, **Save the score as a PDF** y **Print the score** están en el mismo menú. MusicXML se abre en MuseScore, Sibelius, Finale, Dorico y similares: una parte por clip, con pentagramas, armadura, ligaduras, tresillos y tempo como en la vista de partitura. El PDF tiene páginas A4 con notas negras sobre blanco (el primer clip elegido); **Print the score** envía las mismas páginas a la impresora predeterminada (hace falta el comando `lp` de CUPS). Para traer una partitura, arrastre un archivo **.musicxml**, **.xml** o **.mxl** a la línea de tiempo o use **Import**: cada parte pasa a ser una pista MIDI, colocada sobre los compases del proyecto desde el punto elegido (el tempo del archivo no se adopta; si difiere, se avisa).

**Export the MIDI clips as a tab (Guitar Pro)**, **Save the tab as a PDF** y **Print the tab** están en el mismo menú. El archivo es de Guitar Pro 7/8 (**.gp**): una pista por clip, con la afinación, cuerdas y trastes, ligaduras, tresillos, armadura, compases y tempo. Lo leen Guitar Pro 7 y 8 y TuxGuitar; los los efectos también se escriben (bends, slides, hammer-ons y pull-offs, vibrato, palm mute, notas apagadas y fantasma, armónicos, let ring, trinos, acentos, rasgueos); las notas de adorno, el tremolo picking y el staccato no (una nota de adorno pasa a ser una nota corta). Un archivo **.gp** arrastrado a la línea de tiempo o abierto con **Import** pasa a ser una pista MIDI por cada pista del archivo, con cuerdas, trastes y afinación conservados; Una pista de batería del archivo recibe el plugin **Drums** y sus sonidos pasan a ser notas de batería General MIDI, así que suena enseguida; los sonidos que nuestros kits no tienen (casi toda la percusión) se omiten. Una afinación que no está en la lista se muestra con sus notas. Los antiguos **.gp5**, **.gp4**, **.gp3** (y **.gtp** de esas versiones) y **.gpx** (Guitar Pro 6) también se leen, por el comienzo del archivo; Guitar Pro 1 y 2 no. Las repeticiones y los finales alternativos se desarrollan como suenan; los bends, slides, hammer-ons, vibrato, palm mute, notas apagadas y fantasma, armónicos y el resto se conservan; **Tab** dibuja sus signos y al reproducir la pista se convierten en lo que MIDI puede decir: bends y slides como pitch bend (el instrumento debe doblar dos semitonos, como los nuestros; un bend mueve todo el acorde), hammer-ons, pull-offs y slides legato como notas que se solapan (el plugin **Guitar** toca entonces su hammer-on), las notas apagadas cortas y suaves, los armónicos una octava o más arriba, el tremolo picking y los trinos como notas repetidas, los rasgueos como notas algo separadas. La exportación MIDI suena igual. Si el proyecto está vacío, toma el tempo del archivo; si no, conserva el suyo y un mensaje nombra el tempo del archivo.

# Acordes

Redwing puede escribir nombres de acordes sobre los clips de una pista.

![Nombres de acordes encontrados en una pista de guitarra.](img/chords.png)

- Clic derecho en un encabezado de pista → **Detect chords**. El audio se lee con Basic Pitch, el MIDI a partir de sus notas; los acordes se buscan pulso a pulso al tempo del proyecto, así que ajuste primero el tempo.
- **Remove chords** los quita.
- Haga doble clic en un nombre para cambiarlo (un nombre vacío lo elimina).
- Clic derecho en un clip → **Add a chord here...** añade uno a mano.

!!! note "Compruébelos de oído"
    Los nombres son una estimación. Una interpretación limpia y regular da el mejor resultado.

# Renderizado

**File → Render mix to WAV, FLAC or MP3** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd>) escribe el resultado en el disco. Usted elige:

- la **parte**: todo el proyecto, la selección de tiempo o una región (una región también se puede renderizar desde su propio menú);
- el **formato**, según la extensión del archivo: WAV de 16, 24 o 32 bits (coma flotante), FLAC de 16 o 24 bits (sin pérdidas y más pequeño; 32 bits pasan a 24), o MP3;
- la **frecuencia de muestreo**: la del dispositivo, o cualquiera que elija;
- los **stems**: un archivo por pista en lugar de la mezcla.

Aparece una ventana de progreso; puede cancelar.

!!! note "El MP3 necesita ffmpeg"
    La exportación a MP3 usa ffmpeg, que se instala por separado (en Ubuntu: `sudo apt install ffmpeg`). **Options → General** muestra si Redwing lo encontró. La exportación a WAV funciona sin él.

# Trouble Spot (punto problemático)

¿Algo retumba o hiere en la mezcla? Mientras suena el proyecto, mantenga pulsada **H** todo el tiempo que lo oiga (un toque breve significa «justo ahora»). La reproducción se detiene y se abre una ventana: el espectro de ese trozo con hasta tres puntos que sobresalen, y una tarjeta para cada uno con el nombre que le dan los músicos (Boom, Mud, Boxy, Honk, Harsh, Sizzle), su frecuencia y las pistas de las que viene, con su parte. Con el proyecto parado, seleccione un trozo de tiempo y elija **File → Trouble Spot (the time selection)**.

![Trouble Spot: el espectro con tres puntos, y una tarjeta para cada uno.](img/trouble-spot.png)

- El botón **play** de una tarjeta (o su punto en el espectro) repite en bucle solo esa banda de la mezcla; el pequeño bajo una pista, solo la parte de esa pista. El grande sobre las tarjetas repite todo el trozo. Pulse de nuevo para parar.
- **✂ -4 dB** pone un corte en campana en esa frecuencia en el EQ de la pista. El trozo se mide de nuevo, y **Before** lo reproduce como estaba. **Ctrl+Z** deshace el corte.

Las frecuencias son candidatas, no un veredicto: una simple nota fuerte también sobresale, así que deje que decida su oído.

# Mix doctor y referencia

**File → Mix doctor** renderiza el master y cada pista y mide el volumen (LUFS), picos, recorte, fase, desplazamiento de continua (DC offset) y espectro, y luego enumera lo que parece mal.

- Elija un hallazgo y pulse **Apply** para corregirlo: un cambio de fader, un corte de EQ para una pista que enmascara, o marcadores en los lugares recortados. Las correcciones se pueden deshacer.
- **Auto-balance** ajusta los faders de todas las pistas a un equilibrio razonable en torno a −14 LUFS y mantiene los picos por debajo de −1 dB.
- **Compare with a reference…** (también **File → Compare the mix with a reference song**) mide su mezcla frente a una canción que le gusta y dibuja ambos espectros.
- **Match master EQ** añade cortes y realces en campana al EQ del master hasta que el espectro de su mezcla se acerca al de la referencia.
- **Analyse again** mide de nuevo tras sus cambios.

Los cortes de EQ hechos en una pista se pueden quitar con **Clear the EQ cuts** en el menú de su encabezado.

# Stems y audio a MIDI

Clic derecho en un clip de audio:

- **Separate stems: drums, bass, vocals, other** divide la grabación en cuatro partes. **Separate stems: 6, with guitar and piano** da seis. Las partes aparecen como pistas nuevas dentro de una carpeta con el nombre del clip.
- **Audio to MIDI** escribe las notas del clip en una nueva pista MIDI.

Ambos se ejecutan en su propio ordenador; nada de su audio se envía a ninguna parte. Los archivos largos tardan un rato.

!!! note "El modelo de stems se descarga"
    El modelo de stems no forma parte de Redwing. La primera vez que separa stems, Redwing lo descarga una vez (110 o 170 MB, en `Documents/Redwing/Models`) y lo comprueba. Esto necesita el programa `curl`, que Windows 10 y posteriores incluyen y que Ubuntu tiene como paquete. Los pesos de este modelo provienen de Demucs de Meta, cuya licencia para ellos no está clara, así que use la separación de stems solo para trabajo no comercial.

# Editor de tono

Para una grabación de **una sola voz o un solo instrumento a la vez** (una voz, un solo, un bajo), Redwing encuentra las notas y deja editar cada una, de forma parecida a Melodyne. Haga doble clic en un clip de audio o elija en su menú **Pitch editor (move single notes)...**. El panel inferior cambia al editor de tono (tiene su propia pestaña y una entrada en el menú View, y se puede separar en una ventana como los demás paneles). Muestra una rejilla de tono: cada nota encontrada es un bloque, y la línea fina encima es el tono tal como se cantó. El eje horizontal es el tiempo del clip. Funciona con una voz a la vez: los acordes y las mezclas densas no se leen bien.

![El editor de tono: notas como bloques sobre una rejilla de tono; los cambios se ven con un contorno donde estaba la nota.](img/pitch-editor.png)

**Herramienta Select** (<kbd>V</kbd>)

- Un clic selecciona una nota, <kbd>Mayús</kbd> o <kbd>Ctrl</kbd> añaden a la selección, un rectángulo sobre el fondo vacío selecciona lo que toque. <kbd>Ctrl</kbd>+<kbd>A</kbd> selecciona todo, <kbd>Esc</kbd> quita la selección. Un clic en el fondo vacío coloca allí el cursor de reproducción.
- **Arrastre una nota hacia arriba o abajo** para mover su tono; todas las notas seleccionadas se mueven juntas. La nota cae sobre una nota de la tonalidad; con <kbd>Alt</kbd> se mueve libremente. Las flechas mueven la selección un semitono (<kbd>Mayús</kbd>: una octava). El contorno muestra dónde estaba la nota.
- **Doble clic** en una nota la lleva a la nota más cercana de la tonalidad; otro doble clic la devuelve (y recupera una nota borrada).
- **Arrastre el borde izquierdo o derecho** de una nota para cambiar dónde empieza o acaba. Una nota vecina que la toque sigue al borde.
- **Snap** acerca las notas seleccionadas (todas, si no hay ninguna) a la nota más cercana de la tonalidad.

**Key** y **Strength** (segunda fila de la barra) fijan hacia dónde tiran Snap y el doble clic: una tónica y una escala (cromática, mayor, menor, pentatónica mayor o menor) y con qué fuerza, de 0 a 100 %. Las filas fuera de la tonalidad se oscurecen y las notas arrastradas caen sobre notas de la tonalidad. Con **Audition** activado, un clic en una nota la reproduce.

**Herramienta Split** (<kbd>S</kbd>) corta en dos la nota bajo el puntero donde haga clic. **Join** (<kbd>J</kbd>) convierte las notas seleccionadas en una. **Delete** (<kbd>Supr</kbd>) silencia las notas seleccionadas (quedan como un bloque discontinuo; borrar de nuevo las recupera).

**Herramienta Time** (<kbd>T</kbd>): arrastre una nota para moverla en el tiempo, o su borde para estirarla. El sonido alrededor se estira para hacer sitio; se hace con marcadores de estiramiento, que luego puede ajustar en la línea de tiempo. Con varias notas seleccionadas, arrastrar mueve todas.

**Los deslizadores** actúan sobre las notas seleccionadas: **Vibrato** (100 % como se cantó, 0 % plano, 200 % el doble de profundo), **Tremolo** (lo mismo para la oscilación de volumen), **Drift** (cuánta de la deriva lenta de tono dentro de una nota se elimina), **Glide** (cuánto tarda la nota en deslizarse a su tono desde la anterior, para que una nota movida no salte) y **Gain**. Un doble clic en un deslizador lo restablece. **Reset all** descarta todas las ediciones de las notas del clip.

La vista se mueve con la rueda (tono), <kbd>Mayús</kbd>+rueda (tiempo), <kbd>Ctrl</kbd>+rueda (zoom de tiempo), <kbd>Alt</kbd>+rueda (zoom de tono) o arrastrando con el botón central. Cada edición es un paso de deshacer (<kbd>Ctrl</kbd>+<kbd>Z</kbd>). El resultado se calcula en segundo plano, como el estiramiento, y suena con el clip. Las notas movidas conservan su duración y su vocal (se conservan los formantes); los desplazamientos muy grandes suenan menos naturales.

# Control remoto

Scripts y asistentes de IA pueden manejar Redwing mediante una API local. Actívela en **Options → General → Remote control (API)**, o inicie Redwing con `--api`. Escucha solo en este ordenador, necesita el secreto escrito en `api.json` y está desactivada por defecto. Los métodos se describen en `docs/API.md` del código fuente.

# Aspecto y opciones

- **Theme** está en el menú View y en Options → General: **Light** (el predeterminado, un tema suave), **Dark**, o **Follow the system theme**, que cambia con el ajuste claro/oscuro del escritorio mientras Redwing está en marcha (en GNOME y Ubuntu: Configuración → Apariencia → Estilo).
- **Classic light** y **Classic dark** (View → Theme y Options → General) son los aspectos anteriores de Light y Dark: grises azulados, mandos redondos claros con arco de color, un color por pista y por módulo. Light y Dark normales son solo blanco, negro y gris, con un único juego de controles para el host y todos los plugins. Las pistas de color de este manual (una pista congelada teñida de azul, interruptores de encendido verdes y rojos, líneas de compás turquesa) se ven en Classic y en los skins; en el aspecto predeterminado son tonos de gris.
- Los **skins** cambian los propios controles, no solo los colores: **View → Theme → Vatra** (panel gris de hardware, mandos y teclas gris oscuro, un acento naranja, medidores LED), **Lumen** (panel claro, mandos negros brillantes con tapa pastel, tapa de fader negra pequeña, teclas que se iluminan), **Linen** (papel crema, tarjetas blancas, mandos claros con un arco ámbar fino, faders de línea fina, teclas en forma de píldora, medidores de línea fina), **Ember** (casi negro con líneas finas naranjas, mandos oscuros mates con un fino arco de acento) y **Porcelain** (blanco y tranquilo, mandos blancos con un fino anillo de puntos, líneas finas oscuras). Los skins tienen su propio aspecto (Ember es oscuro, los demás claros), así que Dark no se aplica; elegir Light, Dark o el tema del sistema devuelve el aspecto suave. En un skin el mezclador muestra una escala de dB junto al fader, la etiqueta **PAN** y los nombres de pista en mayúsculas, y el teclado MIDI virtual ocupa todo el ancho de la ventana. Los plugins propios de Redwing también siguen el skin. La elección se recuerda entre sesiones.

![Los ocho aspectos: Light, Dark, Vatra, Lumen, Linen, Ember, Porcelain y Classic light.](img/skins.png)

- La **barra de herramientas** se puede recortar: elija qué botones se muestran.
- **Snap to grid** está en el menú View; mantenga <kbd>Alt</kbd> al arrastrar para saltárselo en un movimiento. La lista **grid** de la barra de transporte fija el paso de la línea de tiempo: **1/2**, **1/4**, **1/8**, **1/16**, **1/32** o **1/64** de redonda, o **Auto**, que sigue el zoom. Sus líneas finas aparecen cuando acerca lo suficiente. El piano roll tiene su propia lista **grid** con los mismos pasos.
- **Shortcuts**: los valores por defecto de Reaper, todos reasignables en **Options → Shortcuts**. Puede fijar una tecla, añadir una segunda, quitar una, volver al valor por defecto de un comando o restablecerlos todos.

# Efectos

Los efectos de Redwing son plugins VST3 normales: añádalos a una pista como cualquier otro plugin. Cada uno tiene un interruptor **POWER**. Juntos forman un rig de guitarra: ponga un gate, un drive, **Amp Sim**, **Cab Sim** y los efectos de tiempo en una pista.

![Amp Sim.](img/amp-sim.png)

## Tuner

Un afinador con dos modos, elegidos con **MODE**: **Chromatic** muestra la nota más cercana, **Guitar** muestra la cuerda más cercana de la afinación elegida con **TUNING** (Standard, Drop D, Drop C, Half Step Down, Open G, Open D, Open E, Open A, DADGAD). La guitarra pasa a través, o se silencia con **MUTE**.

![Tuner.](img/fx-tuner.png)

## Noise Gate

Silencia la guitarra entre notas. El umbral se dibuja en el gráfico de la señal para que pueda ajustarlo a ojo.

![Noise Gate.](img/fx-noisegate.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Threshold** | -90 a 0 dB | -60 dB |
| **Attack** | 0,1 a 50 ms | 1 ms |
| **Release** | 5 a 1000 ms | 100 ms |

## Denoiser

Quita el ruido de fondo de una voz: siseo, ventiladores, zumbido del ordenador y ambiente de la sala.

![Denoiser.](img/fx-denoiser.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Amount** | 0 a 100 % | 70 % |
| **Mode** | AI o Classic | AI |

**AI** usa [RNNoise](https://gitlab.xiph.org/xiph/rnnoise), una red neuronal entrenada con voz y ruido. **Classic** es un gate espectral que sigue por sí solo el suelo de ruido y funciona mejor con ruido constante. El botón **Mode** cambia entre ambos. Más **Amount** es más limpio pero puede dejar la voz fina o acuosa; para cantar suelen bastar de 25 a 30 %.

!!! warning "Monitorizar mientras canta"
    El Denoiser añade un retardo de unos 30 ms en ambos modos. Redwing alinea la pista automáticamente, pero el retardo es demasiado largo para escucharse a través de él: actívelo después de grabar.

## Compressor

Un compresor con dos modos, que se cambian con los botones **Simple** y **Full** de la cabecera. Simple es un compresor al estilo Dyna Comp con cuatro controles. Full tiene todos los controles, canales estéreo enlazados y una entrada sidechain. Un Compressor nuevo, o uno de una sesión antigua, se abre en Simple.

### Simple

**Sustain** baja el umbral y sube la relación a la vez, con ganancia de compensación automática. **Blend** mezcla el sonido seco para compresión paralela.

![Compressor, modo Simple.](img/fx-compressor.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Sustain** | 0 a 10 | 5 |
| **Attack** | 1 a 50 ms | 1 ms |
| **Level** | -12 a 12 dB | 0 dB |
| **Blend** | 0 a 100 % | 100 % |

### Full

El gráfico izquierdo es la curva: el nivel de salida según el nivel de entrada. El derecho muestra los últimos tres segundos: la entrada, la salida y la reducción, que cuelga desde arriba, con su valor máximo en dB.

![Compressor, modo Full.](img/fx-compressor-full.png)

| Control | Rango | Por defecto | Qué hace |
|---|---|---|---|
| **Threshold** | -60 a 0 dB | -24 dB | El nivel a partir del cual se comprime. |
| **Ratio** | 1:1 a ∞:1 | 4:1 | Cuánto se quita del nivel por encima del umbral. ∞:1 no lo deja pasar del umbral una vez transcurrido **Attack**. |
| **Attack** | 0,1 a 200 ms | 5 ms | Con qué rapidez baja el nivel. |
| **Hold** | 0 a 500 ms | 20 ms | Cuánto se mantiene la reducción antes de la liberación. |
| **Release** | 10 a 2000 ms | 150 ms | Con qué rapidez vuelve el nivel. |
| **Knee** | 0 a 24 dB | 6 dB | Con qué suavidad empieza la compresión alrededor del umbral. |
| **Range** | 0 a 60 dB | Sin límite | Lo máximo que puede bajar el nivel. Con 6 dB nunca baja más de 6 dB. |
| **Makeup** | -12 a 24 dB | 0 dB | Ganancia después de la compresión. |
| **Auto Makeup** | Sí/No | No | Calcula la compensación a partir de Threshold, Ratio, Knee y Range. Con **External** es 0 dB. |
| **Auto Release** | Sí/No | No | La liberación sigue a la señal: los picos cortos vuelven en unos 30 ms, una reducción que ha durado (unos 12 dB durante 400 ms) en un segundo. **Release** no se usa entonces. |
| **Mix** | 0 a 100 % | 100 % | Cuánto sonido comprimido se mezcla con el seco. |
| **Stereo Link** | 0 a 100 % | 100 % | Con 100 % los dos canales bajan juntos y la imagen estéreo no se mueve. Con 0 % cada uno va por su cuenta. |
| **Detector** | Peak, RMS | Peak | Peak capta golpes sueltos, RMS sigue el volumen medio. |
| **Sidechain** | Internal, External | Internal | Qué escucha el detector: la propia pista o la entrada sidechain. |
| **High-pass** | No, 21 a 1000 Hz | No | Quita los graves de lo que oye el detector para que no gobiernen la compresión. El sonido en sí no se filtra. |
| **Low-pass** | 1000 a 20000 Hz | No | Quita los agudos de lo que oye el detector; junto con **High-pass** queda una banda. El sonido en sí no se filtra. |
| **Lookahead** | 0 a 10 ms | No | Retrasa el sonido esta cantidad, para que la reducción pueda empezar antes de que llegue un pico y el ataque no deje pasar su comienzo. El plugin informa del retraso al host, que alinea con él las demás pistas. No: sin retraso. Simple no tiene lookahead. |
| **Listen** | Sí/No | No | Reproduce lo que oye el detector. |

!!! tip "Bajar un bajo con cada bombo"
    Ponga el Compressor en la pista del bajo, enciéndalo y elija **Full** y **External**. En la pista del bombo añada un envío a la entrada **sidechain** de la pista del bajo. Baje **Threshold** hasta que el bajo ceda con cada golpe, fije la profundidad con **Range** y la rapidez de la vuelta con **Release**.

## De-Esser

Doma los sonidos *s* y *sh* ásperos bajando una banda alrededor de la frecuencia elegida, solo mientras es fuerte.

![De-Esser.](img/fx-deesser.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Freq** | 3 a 10 kHz | 6,5 kHz |
| **Thresh** | -50 a 0 dB | -28 dB |
| **Range** | 0 a 20 dB (lo máximo que reduce) | 6 dB |

Ajuste **Freq** más baja para voces masculinas y más alta para las femeninas.

## Leveler

Sube despacio los pasajes suaves y baja los fuertes hacia un volumen objetivo, como lo haría moviendo el fader a mano. Se queda quieto en las pausas y no cambia el carácter de las palabras sueltas como lo hace un compresor.

![Leveler.](img/fx-leveler.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Amount** | 0 a 100 % (hasta ±12 dB) | 50 % |

!!! tip "Una cadena de voz"
    Para habla o canto ponga estos en una pista, en este orden: **High Pass**, **Denoiser**, **Noise Gate**, **De-Esser**, un EQ, **Leveler**, **Compressor**, **Saturator**, **Reverb** o **Delay**, **Limiter**.

## Vocal Rider

Mueve el fader de la voz por usted: la lleva a un nivel objetivo, sin salir del rango permitido. Por debajo de **Floor** (pausas, respiraciones) el fader se queda quieto. **Leveler** lo hace con un solo control; aquí ajusta cada parte. La barra **RIDE** muestra dónde está el fader ahora.

![Vocal Rider.](img/fx-vocalrider.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Target** | -40 a -6 dB | -18 dB |
| **Above Music** | -12 a 12 dB | 0 dB |
| **Range** | 0 a 12 dB | 6 dB |
| **Speed** | 0 a 100 % | 50 % |
| **Floor** | -70 a -20 dB | -45 dB |
| **Output** | -12 a 12 dB | 0 dB |

**Follow music** mantiene la voz no en un nivel fijo, sino a **Above Music** del nivel de la música, así que sube con un estribillo fuerte. Envíe la música sin la voz a la entrada **sidechain** de la pista de voz. Si no hay nada en el sidechain, vale **Target**.

Póngalo antes del compresor: así recibe una voz uniforme y trabaja menos.

## Overdrive

Un overdrive al estilo TS808, con el recorte en el lazo de realimentación.

![Overdrive.](img/fx-overdrive.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Drive** | 0 a 10 | 5 |
| **Tone** | 0 a 10 | 5 |
| **Level** | 0 a 10 | 5 |

## Amp Sim

Ejecuta capturas de Neural Amp Modeler (NAM) de amplificadores reales. **AMP MODEL** elige la captura. **Input**, **Bass**, **Low Mid**, **High Mid** y **High** dan forma al sonido antes del modelo, **Presence** después, y **Output** ajusta el nivel. Cada archivo `.nam` de `~/Documents/Redwing/AmpSim` aparece en la lista (las subcarpetas como submenús); cualquier otro archivo se puede cargar con **Choose file…**.

| Control | Rango | Por defecto |
|---|---|---|
| **Input** | -20 a 20 dB | 0 dB |
| **Bass** | -12 a 12 dB | 0 dB |
| **Low Mid** | -12 a 12 dB | 0 dB |
| **High Mid** | -12 a 12 dB | 0 dB |
| **High** | -12 a 12 dB | 0 dB |
| **Presence** | -12 a 12 dB | 0 dB |
| **Output** | -40 a 12 dB | 0 dB |

## Tube Amp

Un amplificador de guitarra construido a partir de su circuito, no de una grabación: etapas de ganancia 12AX7 (una de ellas polarizada en frío, de modo que recorta primero por un lado), el control de ganancia con su condensador de brillo, un control de tono de agudos/medios/graves, el volumen master y una etapa de potencia push-pull con transformador de salida, carga de altavoz y realimentación negativa que se hunde bajo carga. Cada componente se calcula muestra a muestra a cuatro veces la frecuencia de muestreo. No tiene altavoz, así que ponga **Cab Sim** después.

![Tube Amp.](img/fx-tubeamp.png)

**Model** cambia entre cuatro amplificadores, cada uno con los valores de componentes de un cabezal clásico de alta ganancia (tomados de esquemas publicados; unos pocos valores que no se pudieron leer son los habituales para esa etapa):

| Modelo | Carácter |
|---|---|
| **Brit Lead** | Un cabezal lead británico de 100 W con master volume: tres etapas, el recortador en frío con un cátodo de 10k sin puentear, el control de tono con pendiente de 33k. Reacciona a lo fuerte que toque. |
| **Cascade** | Un cabezal lead americano en cascada: cuatro etapas, cargas de placa de 220k, un recortador muy frío de 39k, la resistencia de pendiente en 47k. La etapa de potencia se mantiene limpia, toda la distorsión está en el previo. |
| **Rectified** | Un cabezal rectifier de tres canales (el canal rojo): cuatro etapas, atenuadores grandes y un condensador de brillo de 2 nF, un control de tono de 680 pF estilo Fender. Apretado, mucha ganancia, el que más se hunde (sag). |
| **Euro Lead** | Un cabezal alemán de alta ganancia (el canal lead): cuatro etapas con los cátodos totalmente puenteados, un condensador de graves de 220 nF y una resistencia de pendiente de 100k en el control de tono, un potenciómetro de agudos lineal. El que más ganancia tiene. |

**Gain** es el volumen del previo: cuanto más alto, antes recortan las etapas, y con ajustes bajos el amplificador sigue lo fuerte que toque. **Master** excita la etapa de potencia: bajo es margen limpio, alto es saturación de la etapa de potencia. **Presence** deriva los agudos de la realimentación negativa de la etapa de potencia, de modo que los agudos y la resonancia del altavoz se oyen más. **Input** es un ajuste del nivel que entrega su interfaz (una señal débil hace que el amplificador suene como si Gain estuviera más bajo). Cambiar el modelo mientras toca reinicia el circuito, así que suena un chasquido.

| Control | Rango | Por defecto |
|---|---|---|
| **Model** | Brit Lead, Cascade, Rectified, Euro Lead | Brit Lead |
| **Input** | -20 a 20 dB | 0 dB |
| **Gain** | 0 a 10 | 5 |
| **Bass** | 0 a 10 | 5 |
| **Middle** | 0 a 10 | 6 |
| **Treble** | 0 a 10 | 6 |
| **Presence** | 0 a 10 | 5 |
| **Master** | 0 a 10 | 5 |
| **Output** | -40 a 12 dB | 0 dB |

## Cab Sim

Reproduce hasta dos respuestas al impulso de pantalla a la vez, cada una con su propio nivel. **CABINET IR** y **CABINET IR 2** eligen los impulsos; cada archivo WAV, AIFF o FLAC de `~/Documents/Redwing/CabSim` aparece en la lista (las subcarpetas como submenús), y **Choose file…** toma cualquier otro. Use dos pantallas o micrófonos distintos y mézclelos con los niveles.

![Cab Sim.](img/fx-cabsim.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Level A** | -24 a 12 dB | 0 dB |
| **Level B** | -24 a 12 dB | 0 dB |

## Graphic EQ

Un ecualizador gráfico al estilo GE-7 con siete bandas de octava de 100 Hz a 6,4 kHz y un control **Level**, con espectro en vivo. Cada banda llega a ±15 dB, y cada banda y el nivel están a 0 dB por defecto.

![Graphic EQ.](img/fx-graphiceq.png)

| Banda | Rango |
|---|---|
| **100 Hz**, **200 Hz**, **400 Hz**, **800 Hz**, **1.6 kHz**, **3.2 kHz**, **6.4 kHz** | −15 a +15 dB |
| **Level** | −15 a +15 dB |

## High Pass, Low Pass y Band Pass

Tres filtros con una curva de respuesta dibujada.

![High Pass.](img/fx-highpass.png)

![Band Pass.](img/fx-bandpass.png)

| Filtro | Rango de frecuencia | Por defecto |
|---|---|---|
| **High Pass** | 20 Hz a 2 kHz | 80 Hz |
| **Low Pass** | 500 Hz a 20 kHz | 6 kHz |
| **Band Pass** | 100 Hz a 5 kHz | 800 Hz |

**Resonance** va de 0,5 a 10 (por defecto 0,707, y 2 en el Band Pass). **Slope** en High Pass y Low Pass es de 6, 12, 18, 24, 36 o 48 dB por octava. Tienen ducking por sidechain.

## Bit Crusher

Un efecto lo-fi que reduce la profundidad de bits y la frecuencia de muestreo.

![Bit Crusher.](img/fx-bitcrusher.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Drive** | 0 a 24 dB | 0 dB |
| **Bits** | 1 a 16 | 8 |
| **Rate** | 1000 a 48000 Hz | 12000 Hz |
| **Mix** | 0 a 100 % | 100 % |
| **Level** | -12 a 12 dB | 0 dB |

## Fuzz

Un fuzz al estilo Big Muff con dos etapas de recorte (sobremuestreado cuatro veces).

![Fuzz.](img/fx-fuzz.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Fuzz** | 0 a 10 | 7 |
| **Tone** | 0 a 10 | 5 |
| **Level** | 0 a 10 | 5 |
| **Bias** | 0 a 10 | 5 |

## Saturator

Saturación que añade calidez y densidad armónica, mezclada en paralelo. **Type** elige el carácter: **Tube** (asimétrico, cálido), **Tape** (suave, más apagado al apretar) o **Transistor** (limpio hasta un límite duro). **Tone** inclina el sonido saturado hacia oscuro o brillante. El nivel se mantiene igualado al girar **Drive**, así que se oye el carácter y no el volumen.

![Saturator.](img/fx-saturator.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Type** | Tube, Tape, Transistor | Tube |
| **Drive** | 0 a 100 % | 25 % |
| **Tone** | -100 a 100 % | 0 % |
| **Mix** | 0 a 100 % | 50 % |
| **Output** | -12 a 12 dB | 0 dB |

## Parametric EQ

Cuatro bandas: un shelf grave, dos bandas en campana y un shelf agudo, con curva de respuesta.

![Parametric EQ.](img/fx-parametriceq.png)

| Banda | Rango de frecuencia | Por defecto | Q por defecto |
|---|---|---|---|
| **Low** | 30 a 400 Hz | 100 Hz | 0,7 |
| **Low Mid** | 100 Hz a 2 kHz | 400 Hz | 1,0 |
| **High Mid** | 500 Hz a 8 kHz | 2 kHz | 1,0 |
| **High** | 2 a 16 kHz | 6 kHz | 0,7 |

Cada banda tiene **Gain** (−15 a +15 dB), **Freq** y **Q** (0,2 a 8). **Level** (−12 a +12 dB) ajusta la salida.

## Mid-Side EQ

Divide un sonido estéreo en el **mid** (lo que comparten ambos canales: voz, bombo, bajo) y el **side** (lo que los distingue: la anchura de las guitarras, la reverberación, los platillos), ecualiza cada uno por separado y los vuelve a unir. Corta los graves del side para dejar el bajo en el centro, sube los agudos del side para abrir una pared de guitarras o rebaja el mid donde la voz necesita sitio. Una entrada mono no tiene side y sale como mid.

![Mid-Side EQ.](img/fx-midsideeq.png)

Cada una de las dos vías, **Mid** y **Side**, tiene un shelf grave, un pico y un shelf agudo, cada uno con **Gain** (−15 a +15 dB) y **Freq**, el pico además con **Q** (0,2 a 8), y un **Level** (−12 a +12 dB). **Side Level** hacia abajo estrecha el sonido, hacia arriba lo ensancha. **Mono Below** (20 a 400 Hz, apagado en 20) saca del side todo lo que queda por debajo de esa frecuencia, así el bajo se queda en el centro; el shelf grave del side actúa por encima.

## Spectra EQ

Un EQ dinámico de 24 bandas sobre una curva interactiva, con un espectro detrás. Añada bandas sobre la curva, arrástrelas y elija su tipo.

![Spectra EQ.](img/fx-spectraeq.png)

| Control (por banda) | Rango | Qué hace |
|---|---|---|
| **On** | | Activa la banda. |
| **Type** | Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass, Tilt Shelf | La forma de la banda. |
| **Freq** | 20 Hz a 20 kHz | La frecuencia central o de corte. |
| **Gain** | −30 a +30 dB | Cuánto realza o recorta. |
| **Q** | 0,1 a 30 | El ancho de la banda. |
| **Slope** | 6, 12, 18, 24, 36, 48, 72, 96 dB/oct | La pendiente de los cortes. |
| **Dynamic** | | Hace que la banda reaccione al nivel del sonido. |
| **Threshold** | −60 a 0 dB | El nivel donde empieza la acción dinámica. |
| **Range** | 1 a 30 dB | Cuánto mueve la dinámica la ganancia de la banda. |
| **Attack** | 1 a 500 ms | Lo rápido que reacciona. |
| **Release** | 10 a 2000 ms | Lo rápido que suelta. |
| **Band Sidechain** | | La banda escucha la entrada de sidechain en lugar de la señal principal. |

**Output** (−24 a +24 dB) ajusta el nivel final. El Spectra EQ tiene también ducking por sidechain.

## Chorus y Flanger

Una línea de retardo oscilante con señal procesada estéreo. El Flanger tiene un retardo corto y realimentación; el Chorus un retardo más largo y ninguna por defecto.

![Chorus.](img/fx-chorus.png)

![Flanger.](img/fx-flanger.png)

| Control | Chorus | Flanger |
|---|---|---|
| **Rate** | 0,05 a 10 Hz (0,8 Hz) | 0,05 a 10 Hz (0,25 Hz) |
| **Depth** | 0 a 100 % (50 %) | 0 a 100 % (70 %) |
| **Delay** | 5 a 30 ms (12 ms) | 0,3 a 8 ms (2 ms) |
| **Feedback** | −90 a +90 % (0 %) | −90 a +90 % (50 %) |
| **Mix** | 0 a 100 % (50 %) | 0 a 100 % (50 %) |

## Doubler

Un doble de la toma para voces y guitarras: dos copias del sonido, una a cada lado, cada una un poco tarde y con su tiempo oscilando como en una segunda interpretación. Suenan bajo el original, que queda en el centro. Ambas copias siempre llegan tarde, así que no hay latencia.

![Doubler.](img/fx-doubler.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Delay** | 10 a 60 ms | 25 ms |
| **Variation** | 0 a 100 % | 50 % |
| **Speed** | 0.1 a 3 Hz | 0.6 Hz |
| **Width** | 0 a 100 % | 100 % |
| **Mix** | 0 a 100 % | 50 % |

**Variation** es cuánto oscila el tiempo de cada copia, **Speed**, con qué rapidez; en 0 las copias son simples ecos. **Width** 0 pone ambas copias en el centro.

## Phaser

De cuatro a doce etapas pasa-todo.

![Phaser.](img/fx-phaser.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Rate** | 0,05 a 5 Hz | 0,5 Hz |
| **Depth** | 0 a 100 % | 70 % |
| **Feedback** | -90 a 90 % | 50 % |
| **Stages** | 4, 6, 8, 12 | |
| **Mix** | 0 a 100 % | 100 % |

## Tremolo

Modulación de volumen con una onda sinusoidal, triangular o cuadrada.

![Tremolo.](img/fx-tremolo.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Rate** | 0,5 a 30 Hz | 5 Hz |
| **Depth** | 0 a 100 % | 60 % |
| **Shape** | Sine, Triangle, Square | |

## Ring Mod

Multiplica la guitarra por una portadora para sonidos metálicos, como de campana.

![Ring Mod.](img/fx-ringmod.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Freq** | 20 a 5000 Hz | 300 Hz |
| **Wave** | Sine, Square, Saw | |
| **Mix** | 0 a 100 % | 100 % |
| **Level** | -12 a 12 dB | 0 dB |

## Auto-Wah

Un filtro paso banda resonante que sigue tu forma de tocar: cuanto más fuerte el ataque, más se desplaza de **Bottom** hacia **Top** (**Down** va al revés). **Sensitivity** lo ajusta al nivel de la guitarra.

![Auto-Wah.](img/fx-autowah.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Sensitivity** | 0 a 100 % | 50 % |
| **Attack** | 1 a 100 ms | 10 ms |
| **Release** | 10 a 1000 ms | 150 ms |
| **Bottom** | 100 a 800 Hz | 300 Hz |
| **Top** | 800 a 5000 Hz | 2200 Hz |
| **Resonance** | 1 a 12 | 4 |
| **Direction** | Up, Down | Up |
| **Mix** | 0 a 100 % | 100 % |

## Clipper

Corta los picos en un techo al instante, sin ataque ni relajación. En un bus de batería quita las puntas de los golpes, y la batería suena más fuerte sin el bombeo de un limitador. **Softness** curva la señal antes del techo: 0 % es un recorte duro; más alto, más redondo y empieza antes.

![Clipper.](img/fx-clipper.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Drive** | 0 a 24 dB | 0 dB |
| **Ceiling** | -24 a 0 dB | -1 dB |
| **Softness** | 0 a 100 % | 25 % |
| **Output** | -12 a 12 dB | 0 dB |

El clipper trabaja a cuatro veces la frecuencia de muestreo para sonar limpio. **CUT** muestra cuánto se recorta de los picos. **Match level** quita el drive de la salida, para comparar el sonido y no el volumen.

## Limiter

Un limitador brick-wall con 1 ms de anticipación (lookahead).

![Limiter.](img/fx-limiter.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Input** | 0 a 24 dB | 0 dB |
| **Ceiling** | -12 a 0 dB | -1 dB |
| **Release** | 10 a 1000 ms | 100 ms |

## Multiband Comp

Tres bandas, separadas con filtros de cruce Linkwitz-Riley. Cada banda tiene su propio **Threshold** (−60 a 0 dB, por defecto −24), **Ratio** (1 a 20, por defecto 4:1) y **Gain** (−12 a +12 dB).

![Multiband Comp.](img/fx-multiband.png)

| Control | Rango | Por defecto |
|---|---|---|
| Cruce **Low / Mid** | 60 a 800 Hz | 200 Hz |
| Cruce **Mid / High** | 800 Hz a 8 kHz | 2,5 kHz |
| **Attack** | 0,5 a 100 ms | 10 ms |
| **Release** | 20 a 1000 ms | 150 ms |
| **Output** | −12 a +12 dB | 0 dB |

## Harmonizer

Añade una copia de la guitarra desplazada en tono (con un vocoder de fase) y la mezcla con la guitarra seca.

![Harmonizer.](img/fx-harmonizer.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Shift** | −12 a +12 semitonos | +12 |
| **Level** | 0 a 100 % | 50 % |
| **Dry** | 0 a 100 % | 100 % |

## Delay

Un delay de estilo analógico: el control **Tone** oscurece las repeticiones en el lazo de realimentación. Cambiar **Time** mientras toca curva el tono, como una cinta.

![Delay.](img/fx-delay.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Time** | 20 a 2000 ms | 400 ms |
| **Feedback** | 0 a 95 % | 35 % |
| **Tone** | 0 a 10 | 6 |
| **Mix** | 0 a 100 % | 35 % |
| **Ping-Pong** | Off / On | Off |
| **Sync** | Off / On | Off |
| **Note** | 1/1, 1/2, 1/2., 1/4, 1/4., 1/4T, 1/8, 1/8., 1/8T, 1/16, 1/16., 1/16T | 1/4. |

Con **Sync** activado, el tiempo sigue el tempo (el tempo del proyecto en Redwing) en el valor de nota elegido. También hay un tap tempo.

## Reverb

Una reverberación estéreo.

![Reverb.](img/fx-reverb.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Decay** | 0 a 10 | 5 |
| **Tone** | 0 a 10 | 5 |
| **Mix** | 0 a 10 | 3 |

## Shimmer

Una reverberación cuya cola se desplaza una octava hacia arriba y se realimenta, para pads cristalinos y ascendentes.

![Shimmer.](img/fx-shimmer.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Decay** | 0 a 10 | 6 |
| **Shimmer** | 0 a 10 | 5 |
| **Tone** | 0 a 10 | 6 |
| **Mix** | 0 a 10 | 4 |

## Pitch Correction

Lleva una nota cantada a la nota más cercana de la tonalidad. Para **una sola voz a la vez**: los acordes y varios cantantes en una pista no se corrigen.

![Pitch Correction.](img/fx-pitchcorrection.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Key** | C a B | C |
| **Scale** | Chromatic (cada semitono), Major, Minor (natural) | Chromatic |
| **Speed** | 0 a 400 ms: lo rápido que se lleva el tono | 40 ms |
| **Amount** | 0 a 100 %: hasta dónde se lleva | 100 % |
| **Voice** | Bass, Baritone, Tenor, Alto, Soprano: quién canta | Bass |

**Voice** fija la nota más grave que oye el plugin: cuanto más aguda la voz, menor el retardo. Una nota por debajo de eso pasa sin corregir.

| Voz | Nota más grave oída | Retardo |
|---|---|---|
| **Bass** | 75 Hz (aprox. re2) | 29 ms |
| **Baritone** | 95 Hz (fa#2) | 23 ms |
| **Tenor** | 125 Hz (si2) | 18 ms |
| **Alto** | 170 Hz (fa3) | 13 ms |
| **Soprano** | 240 Hz (si3) | 9 ms |

La lectura grande muestra la nota a la que se lleva la voz y a qué distancia estaba de ella, en cents.

- Para un resultado natural mantenga **Speed** entre 40 y 150 ms: el vibrato y los glissandos entre notas sobreviven.
- **Speed** 0 da el efecto duro y robótico.
- Si conoce la tonalidad de la canción, ajústela con **Major** o **Minor**: las notas fuera de ella nunca se eligen.

Oye tonos de hasta 1000 Hz. Las consonantes, las respiraciones y el silencio pasan tal cual. Redwing alinea el retardo en la reproducción. Para escucharse a través de él mientras canta, elija la **Voice** más aguda que aún cubra su nota más grave y mantenga pequeño el búfer de la tarjeta de sonido.

## Utility

Las tareas pequeñas en cualquier pista o bus.

![Utility.](img/fx-utility.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Gain** | -24 a +24 dB | 0 dB |
| **Width** | 0 a 200 % (0 es mono, 100 lo deja como está) | 100 % |
| **Balance** | -100 (solo izquierda) a 100 (solo derecha) | 0 |
| **Mono** | activado o desactivado | desactivado |
| **Invert L**, **Invert R** | invierten la fase de un lado | desactivado |

La fase se invierte antes de Width y Mono, de modo que puede arreglar una grabación en contrafase y luego pasarla a mono.

## Imager

La anchura estéreo de graves, medios y agudos, cada una por separado. 0 % es mono, 100 % deja la banda como está, 200 % duplica la señal lateral. Un comienzo habitual: graves estrechos, agudos más anchos. La suma mono no cambia con ninguna anchura.

![Imager.](img/fx-imager.png)

| Control | Rango | Por defecto |
|---|---|---|
| **Low Width** | 0 a 200 % | 100 % |
| **Mid Width** | 0 a 200 % | 100 % |
| **High Width** | 0 a 200 % | 100 % |
| **Low / Mid** | 40 a 800 Hz | 150 Hz |
| **Mid / High** | 1000 a 12000 Hz | 4000 Hz |

**Solo** bajo un control de anchura reproduce solo esa banda, lo que ayuda a ajustar las frecuencias de corte. Un segundo clic devuelve las demás.

**CORRELATION** cerca de +1 es casi mono, 0 es muy ancho; por debajo de 0 gran parte del sonido desaparece al escuchar en mono. En una grabación mono no hay nada que ensanchar: use antes **Doubler**.

## Meter

Muestra lo fuerte que está una pista, un bus o el master, sin cambiar el sonido.

![Meter.](img/fx-meter.png)

- Volumen **Momentary** (los últimos 400 ms), **Short term** (los últimos 3 s) e **Integrated** (todo desde el último reinicio, sin las pausas) en LUFS, como en ITU-R BS.1770.
- **True peak** en dBTP: el pico más alto desde el último reinicio, incluidos los picos entre muestras.
- **Spectrum**: las frecuencias de 20 Hz a 20 kHz.

**Reset** reinicia el volumen integrado y el true peak: púlselo y luego reproduzca la parte que quiere medir. Ponga el Meter el último de la cadena para medir lo que sale de ella.

## Ducking por sidechain

Algunos efectos tienen una sección de **ducking** para usar con una entrada de sidechain (cuando el host la proporciona). Mientras la señal de sidechain es fuerte, el efecto se desvanece hacia el sonido seco.

| Control | Rango | Qué hace |
|---|---|---|
| **Duck** | 0 a 100 % | Cuánto se quita el efecto. 0 es desactivado. |
| **Duck Threshold** | −60 a 0 dB | El nivel de sidechain donde empieza el ducking. |
| **Duck Attack** | 1 a 200 ms | Lo rápido que baja. |
| **Duck Release** | 10 a 1000 ms | Lo rápido que vuelve. |

Los filtros High Pass, Low Pass y Band Pass y los EQ Graphic, Parametric y Spectra tienen ducking.

El **Compressor** en modo Full también tiene entrada sidechain: allí el sidechain baja el sonido en lugar de desvanecer un efecto. Véase [Compressor](#compressor).

## Estéreo

Los EQ y los filtros trabajan en estéreo. Los plugins de dinámica (gate, compresor, limitador, compresor multibanda), el Denoiser, De-Esser, Leveler y Saturator procesan cada canal. Utility y Meter también trabajan en estéreo. Los demás efectos suman su entrada a mono y dan un resultado estéreo.

Los modelos de amplificador (`.nam`) y las respuestas al impulso de pantallas no se incluyen: ponga las suyas en `~/Documents/Redwing/AmpSim` y `~/Documents/Redwing/CabSim`. Las subcarpetas se convierten en submenús.

# Synth

Synth es un sintetizador de software híbrido. Tiene un supersaw de siete voces, un oscilador de tabla de ondas, dos filtros, una matriz de modulación que se configura simplemente arrastrando, un arpegiador por pasos y un trance gate. Añádalo a una pista MIDI, arme la pista y toque.

![La página SYNTH: dos osciladores, dos filtros, la envolvente, las secciones de voz y master.](img/synth.png)

### Lo más destacado

- **133 presets de fábrica**, incluidos 23 Industrial y 45 Metal, Metalcore y Punk: leads, pads, bajos, teclas, sonidos punteados y efectos. Abra el navegador de presets y encuentre un sonido en un minuto.
- **Sonido que mueve con las manos.** Tome una fuente (un LFO, una envolvente, la velocidad, una macro) y arrástrela a un control. Aparece un anillo del color de la fuente alrededor del control que muestra la profundidad.
- **Tablas de ondas sin concesiones.** 29 tablas listas; sus propios archivos WAV en formato Serum / Vital se arrastran simplemente a la ventana. Cada fotograma se prepara para cada octava, así que los sonidos agudos no tienen aliasing.
- **Un arpegiador para compases inusuales.** 16 pasos, cada uno con silencio, acento, ligadura y transposición: 7/8 y 13/16 se programan en un minuto.
- **Funciones modernas.** MPE, microafinación Scala, hasta 32 voces, un modo High quality con sobremuestreo, deshacer y rehacer, comparación A/B y MIDI learn en cada control.
- **Usted ve lo que ocurre.** La forma de los osciladores, las envolventes, los LFO en movimiento, un osciloscopio y un espectro.

## Manejar la ventana

La ventana tiene cuatro páginas, que se eligen arriba a la izquierda: **SYNTH** (la fuente de sonido), **MOD** (modulación), **ARP** (arpegiador y gate) y **FX** (efectos). La franja superior tiene:

- la **barra de presets**: flechas para recorrer los presets, el nombre (haga clic en él para abrir el navegador) y **Save**;
- **Undo** y **Redo**;
- las ranuras **A** y **B**, y **A → B** para copiar el sonido actual a la otra ranura, de modo que pueda comparar dos variantes;
- el **Tempo** (se usa cuando no hay tempo del host).

Abajo hay la **franja de fuentes de modulación** y un **teclado**.

**Controles:**

- **Arrastre** un control hacia arriba o abajo para cambiarlo, o use la **rueda**.
- Mantenga <kbd>Shift</kbd> para un control diez veces más fino.
- **Haga clic en un control** (o en el valor debajo) para escribir un valor exacto.
- **Doble clic** para restablecer el control a su valor por defecto.
- **Clic derecho** en un control para **MIDI learn**: elíjalo y luego mueva un control de su controlador. El número de controlador aprendido se muestra en la etiqueta.
- Tamaño de la ventana: arrastre la esquina de la ventana, del 70 % al 300 %.

Las casillas de pasos y flechas (como *Octave*, *Semi*, *Unison*) cambian al hacer clic en su mitad izquierda o derecha, arrastrando o con la rueda. Todo cambia suavemente, sin chasquidos, también bajo automatización.

## Presets

133 presets de fábrica: **Industrial** (23), **Metal** (15), **Metalcore** (15), **Punk** (15), **Lead** (13), **Pad** (12), **Bass** (12), **Keys** (10), **Pluck** (9), **FX** (8) e **Init**.

![El navegador de presets: búsqueda, categorías y favoritos.](img/synth-browser.png)

Haga clic en el nombre del preset para abrir el **navegador**. Escriba en el campo de búsqueda para encontrar un preset por nombre o categoría, marque favoritos con la estrella y muestre solo esos con **Favourites**. Haga clic en un preset para cargarlo; **Close** vuelve a la página donde estaba.

**Save** guarda su propio preset. Elija un nombre y una categoría; se escribe en `~/Documents/Redwing/Synth/Presets/<Category>/` y aparece en el navegador. Un preset recuerda cada control, la modulación, el arpegiador y los efectos (pero no el tempo, el MPE ni la afinación, que pertenecen al proyecto).

!!! tip "Compare con A/B"
    Haga un cambio del que no esté seguro, copie el sonido con **A → B**, siga retocando en B y alterne entre A y B mientras mantiene un acorde para oír cuál es mejor.

## La página SYNTH

### Osciladores

Hay dos osciladores. Cada uno puede ser una onda **saw**, **square**, **triangle** o **sine** (PolyBLEP, sin aliasing) o una **tabla de ondas**.

| Control | Qué hace |
|---|---|
| **Octave**, **Semi** | El tono del oscilador en octavas y semitonos. |
| **Unison** | Hasta 7 voces por oscilador, tocadas juntas y ligeramente desafinadas. |
| **Detune** | Cuánto se separan las voces del unísono. |
| **Level** | El nivel del oscilador. |
| **Position** | Para tablas de ondas: dónde de la tabla suena el oscilador. También funciona como control simple para las demás formas. |
| **Table** | Elige la tabla de ondas (vea abajo). |
| **Free / Sync** (osc 2) | **Sync** sincroniza con dureza el oscilador 2 al oscilador 1, con el salto suavizado para reducir el aliasing. |
| **FM** (osc 2) | Modulación de fase del oscilador 2 por el oscilador 1. |

La pantalla junto a cada oscilador muestra su forma de onda, o el fotograma actual de la tabla de ondas.

### Sub y ruido

**Sub** es una onda sinusoidal una octava más abajo, y **Noise** es ruido blanco. Ambos se mezclan con su propio nivel.

### Tablas de ondas

Siete tablas están integradas en el programa (Classic, Pulse, Sync, Vocal, Fold, Drawbar, Steps). Otras veintidós son tablas de fábrica hechas con ondas de ciclo único de la colección [AKWF](https://github.com/KristofferKarlAxelEkstrand/AKWF-FREE) (CC0): Bowed, Choir, FM Spectra, Tonewheel, Tines, Pickup, Low Wire, Chip, Overdrive, Reeds y otras.

El control **Position** recorre suavemente los fotogramas de la tabla. Cada fotograma se prepara para cada octava, así que los sonidos agudos no tienen aliasing. La pantalla grande muestra los fotogramas apilados en profundidad con el actual resaltado; también puede arrastrar la posición con el ratón directamente sobre la pantalla.

**Sus propias tablas.** Use archivos WAV con el diseño de Serum / Vital (fotogramas de 2048 muestras). Póngalos en `~/Documents/Redwing/Synth/Wavetables/` y aparecen en la lista, o elija **Load file…** para abrir cualquier WAV, o simplemente arrastre un WAV desde su gestor de archivos a la lista **Table**. Los presets y proyectos recuerdan el archivo.

### Filtros

**Filter 1** tiene los tipos **LP**, **HP**, **BP** (12 dB por octava), **LP24** (una escalera de 24 dB), **HP24** y **Notch**, con **Cutoff**, **Resonance**, **Env** (cuánto abre la envolvente del filtro la frecuencia de corte) y **Drive** antes del filtro. **Filter 2** tiene los mismos tipos más **Off**, con su propio corte y resonancia, y funciona en **Serial** (después del filtro 1) o **Parallel** (junto a él). El anillo naranja alrededor del corte muestra la cantidad de la envolvente.

### Envolvente

Una sección ADSR con tres pestañas: **AMP** (el volumen), **FILTER** y **MOD** (una envolvente libre para la matriz de modulación). **Attack**, **Decay**, **Sustain** y **Release** son los cuatro habituales; **Curve** curva los segmentos de líneas rectas a una forma exponencial (un ataque rápido y una cola larga). La pantalla de la derecha dibuja la envolvente.

### Voice

- **Poly**, **Mono** y **Leg** (legato) son los modos de ejecución; **Glide** se desliza entre notas.
- **Bend Range** fija el rango de la rueda de pitch bend, 0–24 semitonos.
- **Voices** fija la polifonía, hasta 32. Una voz robada no se corta: se desliza a la nueva nota.

### Master

- **Velocity** controla cuánto afecta la velocidad de la tecla al sonido.
- **Width** fija el ancho estéreo, **Volume** el nivel de salida.
- Calidad **Normal / High**: High hace funcionar las voces al doble de la frecuencia de muestreo, con menos aliasing por FM, sincronización y resonancia, a cambio de aproximadamente el doble de carga de CPU.
- **MPE** (zona inferior): cada nota tiene su propio pitch bend (48 semitonos), presión y timbre (CC 74, una fuente en la matriz).
- **Tuning**: 12-TET o una escala Scala. Ponga los archivos `.scl` (con un `.kbm` del mismo nombre, si lo tiene) en `~/Documents/Redwing/Synth/Tunings/`. El MPE y la afinación pertenecen al proyecto, no a los presets.

## La página MOD

![La página MOD: dos LFO, cuatro macros y la matriz de 8 ranuras.](img/synth-mod.png)

### LFO

Hay dos LFO con las formas seno, triángulo, diente de sierra, cuadrada y muestreo y retención (sample-and-hold).

| Control | Qué hace |
|---|---|
| **Rate** | La velocidad en hercios, o en valores de nota cuando está sincronizado. |
| **Amount** (LFO 1) | Una cantidad directa hacia **Cutoff** o **Pitch**, elegida con los botones bajo las formas. El LFO 2 solo funciona a través de la matriz. |
| **Phase** | En qué punto de su ciclo empieza el LFO. |
| **Delay** | El LFO aparece gradualmente durante este tiempo tras empezar la nota. |
| **Free / Sync** | Sync sigue el tempo del host, con valores de nota de 4 compases a 1/32, incluidos con puntillo y tresillos. |
| **Retrig / Free** | **Retrig** reinicia el ciclo en cada nota; **Free** hace correr un ciclo para todas las voces (al pulso cuando está sincronizado). |

### Macros

Cuatro controles **macro** son fuentes para la matriz: un control puede mover varios parámetros a la vez.

### Modulación arrastrando

La franja sobre el teclado enumera las **fuentes de modulación**: LFO 1, LFO 2, Filter Env, Amp Env, Velocity, Wheel, Pressure, Key, Random, Macro 1–4, Mod Env y Timbre. **Arrastre una fuente con el ratón a cualquier control.** Aparece un anillo del color de la fuente alrededor del control que muestra la profundidad y la dirección; un pequeño punto junto a él le permite arrastrar arriba o abajo para cambiar la profundidad, y un doble clic quita la conexión.

### La matriz de modulación

Las mismas conexiones se enumeran en la **matriz de modulación**: ocho ranuras, cada una con una fuente, un destino y un deslizador de cantidad de −1 a +1. Las fuentes incluyen aftertouch, el tono de la nota y un número aleatorio por nota. Los destinos incluyen tono, niveles, posición en la tabla de ondas, desafinación, FM, sub, ruido, corte y resonancia de ambos filtros, drive, volumen, panorama y velocidad del LFO.

!!! note "Una forma rápida de aprender"
    Cargue un preset que le guste y mire la matriz de esta página: muestra exactamente cómo se mueve el sonido.

## La página ARP

![La página ARP: arpegiador, cuadrícula de pasos y el trance gate.](img/synth-arp.png)

### Arpegiador

Ponga el arpegiador en **On** y mantenga un acorde. La dirección puede ser **Up**, **Down**, **U/D** (arriba y abajo) o **Rnd**; **Octaves** extiende el patrón sobre 1 a 3 octavas; **Rate** fija el valor de nota, ligado al tempo del host; **Length** fija cuánto suena cada nota. **Latch** sigue tocando después de soltar las teclas, y un acorde nuevo sustituye al anterior.

### Cuadrícula de pasos

Los 16 **pasos** son el patrón. Haga clic en un paso para recorrerlo por **rest**, **note**, **accent** y **tie** (una ligadura lo une al paso anterior). El número bajo cada paso es su **transposición** en semitonos, de −12 a +12. **Steps** fija la longitud del patrón, de 1 a 16, de modo que los compases impares como 7/8 o 13/16 son fáciles de programar.

### Trance gate

El **gate** trocea el sonido rítmicamente. Elija un **Pattern** (**Straight**, **Gallop**, **Offbeat**, **3-3-2**, **Stutter**) y un **Rate**; **Depth** fija cuán profundo cierra el gate (0 es desactivado).

El gráfico **output level** de abajo muestra los últimos tres segundos de la salida, para que vea cómo el arpegiador, el gate y las envolventes dan forma al sonido.

## La página FX

![La página FX: la cadena de efectos, un osciloscopio y un espectro.](img/synth-fx.png)

Los efectos funcionan en este orden: **DIST → GATE → MOD FX → DELAY → REVERB → EQ → COMP → LIMITER**.

| Efecto | Qué hace |
|---|---|
| **DIST** | **Off**, **Drive**, **Clip** (con sobremuestreo 4×) o **Crush**. **Amount** y **Tone**. |
| **MOD FX** | **Chorus**, **Flanger** o **Phaser** con **Rate**, **Depth** y **Mix**. |
| **LIMITER** | Un limitador de seguridad en la salida, **On** por defecto. |
| **DELAY** | **Sync** (valores de nota del tempo del host) o **Time** (milisegundos). **Feedback**, **Tone** (oscurece las repeticiones), la cantidad (**Delay**), y **Stereo** o **Ping-Pong**. Cambiar el tiempo se desliza, como un delay de cinta. |
| **REVERB** | Una reverberación sobre una red de retardos con realimentación: **Pre-Delay**, **Size**, **Decay**, **Damping**, **Width** y la cantidad (**Reverb**). |
| **EQ** | Tres bandas: **Low**, una banda **Mid** con su **Mid Freq**, y **High**. |
| **COMPRESSOR** | **Off/On**, **Threshold**, **Ratio**, **Attack**, **Release** y **Gain**. |

El **osciloscopio** y el **espectro** de abajo muestran la salida mientras toca.

## Consejos de sonido

- **Leads gruesos.** Use unison 7 en el oscilador 1 con una desafinación moderada, un segundo oscilador una octava más abajo y un poco de **Sub**.
- **Movimiento en un pad.** Arrastre el LFO 2 (lento) a la **Position** de la tabla de ondas y a **Cutoff**, y mantenga su **Delay** largo para que el movimiento llegue después de que empiece el acorde.
- **Expresión.** Arrastre **Wheel** o **Pressure** al corte para controlar la interpretación; **Velocity** al volumen para la dinámica.
- **Ritmo.** Active el arpegiador, ponga **Latch** y cambie **Steps** a 7 o 13 para un compás impar.
- **Ahorrar CPU.** Baje **Voices**, deje **Quality** en Normal y use menos voces de unison.

# Drums

Drums es un sampler de batería multi-micrófono. Está hecho para lo que un guitarrista necesita en casa: una batería creíble, un groove que ya suena a banda y un mezclador para cuyo uso no hace falta salir del plugin. Cargue una batería, arrastre un groove a una pista, grabe su guitarra encima.

![La página KIT. Haga clic en cualquier pieza para tocarla.](img/drums-kit.png)

### Qué lo hace sonar real

- **Una batería que se toca, no muestras que se disparan.** Cada golpe se grabó en todos los micrófonos a la vez. Drums elige el golpe según la velocidad con un poco de azar y nunca toca el mismo dos veces seguidas, y el charles se ahoga a sí mismo.
- **150 grooves en 9 estilos**, con redobles de toms cada 4 u 8 compases. Arrastre uno a una pista como MIDI y escriba su riff alrededor.
- **Un mezclador completo dentro**: EQ, compresor, panorama, mute, solo y polaridad para cada micrófono, una salida separada para cada uno y un compresor de bus Glue.
- **Construya su propia batería.** Sustituya cualquier pieza por una de otra batería instalada; el mezclador y el enrutamiento se quedan como estaban.
- **Toca el MIDI que ya tiene**, con mapas de batería para Superior Drummer 3, Steven Slate Drums 5 y MT Power Drum Kit 2.

Las baterías son grandes: la principal, CrocellKit, usa varios gigabytes de memoria (menos a 16 bits, vea *Settings*). Se recomienda un ordenador con 16 GB de memoria.

## Conseguir baterías

Las baterías no forman parte de Redwing porque pesan gigabytes. **MENU → Download kits…** descarga estas baterías gratuitas de DrumGizmo a su carpeta de baterías; una descarga interrumpida continúa la próxima vez.

| Batería | Tamaño | Notas |
|---|---|---|
| **CrocellKit** | 5,6 GB | Una batería de rock completa y versátil con 27 instrumentos. |
| **DRSKit** | 2,8 GB | |
| **MuldjordKit** | 2,5 GB | |
| **The Aasimonster** | 2,4 GB | |

También puede desempaquetar allí una batería a mano: cada batería va en su propia carpeta con su archivo XML drumkit, o sus archivos SFZ. Drums lee el formato de batería de DrumGizmo y las baterías SFZ (capas de velocidad, round robin, ganancia de velocidad). Algunas baterías tienen canales «trigger»; empiezan silenciados.

## La ventana de Drums

Drums tiene cuatro páginas, que se eligen con los botones de arriba: **KIT**, **MIXER**, **GROOVES** y **MAP**. La cabecera también contiene:

- **MENU**: *Settings…*, *Download kits…*, *Export .drumpack pack…*, *Open kits folder…* y *Window size…*.
- La **lista de baterías**: cada batería encontrada en su carpeta de baterías. La línea junto a ella muestra qué está cargado (por ejemplo «CrocellKit, 27 instruments, 6.18 GB»).
- **SAVE**: guarda lo que suena como una batería propia, con sus piezas cambiadas, mezclador y sensación. Después aparece en la lista de baterías bajo *My Kits*.

La ventana se puede escalar del 60 % al 300 %: arrastre su esquina, o use **MENU → Window size…**. Los controles se comportan igual en todas partes: **arrastre** arriba o abajo, mantenga <kbd>Shift</kbd> para un control diez veces más fino, use la **rueda**, **doble clic** para restablecer, y haga clic en un control para escribir su valor.

## La página KIT

La página KIT muestra la batería dibujada como un set real. **Haga clic en un tambor o platillo para tocarlo** (mantenga <kbd>Shift</kbd> para tocarlo suave). Los golpes que llegan por MIDI iluminan las piezas, así que puede ver lo que se toca.

### El panel PIECE

Haga clic en una pieza y el panel **PIECE** de la derecha muestra su nombre y sus articulaciones: para la caja son *Hit*, *Rest*, *Rim* y *Rim Shot*, cada una con su nota MIDI (38 D1, 39 D#1, 37 C#1, 40 E1). Haga clic en una para oírla.

La lista de arriba del panel le permite **cambiar la pieza**: elija otra caja, tom, bombo o platillo de la misma batería o de cualquier otra batería instalada. Drums conserva las notas, micrófonos y nivel de pico de la pieza anterior, de modo que su mezclador y el enrutamiento de su DAW no cambian. La elección se guarda con la sesión. Una pieza traída de otra batería trae solo su sonido cercano. Elija *As in the kit* para volver a poner la original.

!!! tip "Construya una batería con las mejores piezas"
    Tome la caja de una batería, los platillos de otra y conserve el sonido de sala de la primera. Cuando le guste, pulse **SAVE** para guardarla como una de sus propias baterías.

### El panel FEEL

| Control | Qué hace |
|---|---|
| **VEL CURVE** | Cómo la fuerza al tocar se traduce en volumen (por defecto 0,60). Valores más bajos hacen más fuertes las notas suaves. |
| **HUMAN VEL** | Variación aleatoria de la velocidad, para evitar una sensación mecánica. |
| **HUMAN TIME** | Variación aleatoria del tiempo, en milisegundos. |
| **BLEED** | Con cuánta fuerza la captan los micrófonos que no apuntan a la pieza. 1,00 es la cantidad natural; 0 da micrófonos cercanos secos y aislados. |
| **MASTER** | El nivel de salida (por defecto −6 dB). |

## La página MIXER

![La página MIXER: una tira para cada micrófono y la sección de salida a la derecha.](img/drums-mixer.png)

Cada micrófono de la batería tiene una tira de canal, desde la izquierda: micrófonos de ambiente y overhead, charles, ride, caja arriba y abajo, toms, toms de suelo y los micrófonos del bombo.

| Control | Qué hace |
|---|---|
| **LOW** | Shelf grave a 100 Hz, ±12 dB. |
| **MID** | Campana a 800 Hz, ±12 dB. |
| **HIGH** | Shelf agudo a 6 kHz, ±12 dB. |
| **COMP** | Un compresor de un solo control: ajusta umbral y relación juntos y añade ganancia de compensación. |
| **PAN** | Posición del micrófono en la imagen estéreo. Los valores por defecto siguen el punto de vista del baterista. |
| **Fader** | El nivel del micrófono, en dB. |
| **M / S / Ø** | Mute, solo e inversión de polaridad (fase). |
| **Output** | Adónde va el canal: **Main**, o **Out 2** a **Out 9** para mezclar en su proyecto. |

A la derecha, la sección **OUT** tiene el fader **MASTER**, **BLEED** y **GLUE**, un compresor de bus que mantiene unida toda la batería.

Una batería nueva restablece el mezclador a sus valores por defecto. Una sesión guardada restaura su mezclador exactamente.

### Usar salidas separadas

En Redwing, ponga la salida de un canal de micrófono en *Out 2* (o superior) y dé a la salida su propia pista en Redwing (clic derecho en la pista Drums → **New track for an instrument output**). El canal llega entonces a esa pista, listo para su propio EQ, compresión y efectos. Si una salida no está activada en el host, su canal suena en **Main** en su lugar, de modo que nada se queda en silencio. Para usar una pista que ya tiene, haga clic derecho en ella → **Play an instrument output on this track**.

## La página GROOVES

![La página GROOVES: estilos y patrones a la izquierda, la cuadrícula del patrón a la derecha.](img/drums-grooves.png)

Drums tiene 150 grooves integrados en nueve estilos: **Rock**, **Metal**, **Metalcore**, **Punk**, **Industrial**, **Shuffle**, **Funk**, **Odd** (compases impares) y **Ballad**. Elija un estilo arriba a la izquierda y luego un groove de la lista de debajo. La cuadrícula muestra el patrón, una fila por tambor y una columna por paso. La parte azul claro es el **compás de fill**, un redoble de toms que sustituye el último compás de un ciclo, seguido de un crash. Los compases impares muestran su propia longitud de compás (por ejemplo 7/8).

### Tocar un groove

- Pulse **PLAY** y el groove suena al tempo del proyecto. Mientras corre el transporte se mantiene sincronizado con los compases; mientras está parado el groove sigue sonando por su cuenta, hasta que pulse **STOP** en Drums.
- La lista junto a PLAY elige con qué frecuencia se toca un fill (por ejemplo *Fill every 4 bars*).
- **HUMAN VEL** y **HUMAN TIME** actúan también aquí.

### Llevar un groove a una pista

La zona marcada **DRAG MIDI TO DAW** contiene un ciclo del groove como MIDI en el mapa de batería actual. Arrástrela a una pista, y la batería pasa a ser un clip MIDI normal que puede editar, copiar y arreglar. **SAVE MIDI…** escribe el mismo ciclo en un archivo MIDI estándar en su lugar.

## La página MAP

![La página MAP: cada nota entrante y la pieza que toca.](img/drums-map.png)

Un mapa de batería le dice a Drums qué nota MIDI entrante toca qué pieza. Así toca MIDI escrito para otro plugin de batería.

- La lista **Drum map** arriba a la derecha elige un mapa ya hecho: **Drums / General MIDI** (el predeterminado), y mapas que siguen los mapas de notas publicados de **MT Power Drum Kit 2**, **Steven Slate Drums 5** y **Superior Drummer 3**.
- Cada fila muestra una nota entrante a la izquierda y la pieza de Drums que toca a la derecha. Cambie una fila con su lista, o pulse **X** para silenciar la nota.
- **Last note in** muestra la última nota que recibió Drums. Toque su controlador o una pista con MIDI y luego pulse **+ ADD LAST NOTE** para crear una fila para ella.
- Editar cualquier fila convierte el mapa en **Custom**. Se guarda con la sesión.

El MIDI arrastrado desde la página GROOVES se escribe en el mapa actual, así que también controla otros plugins que usan el mismo mapa.

## Ajustes y packs

Abra **MENU → Settings…**:

- **Language**: inglés, ruso o rumano.
- **Kits folder**: dónde busca Drums las baterías (por defecto `~/Documents/Redwing/DrumKits`).
- **Samples in memory**: 16 o 24 bits. 16 bits necesita menos memoria; 24 bits conserva cada detalle de las grabaciones.

Cuando usa varios plugins Drums en un proyecto, comparten una sola copia de la batería en memoria.

**Packs.**

**MENU → Export .drumpack pack…** escribe la batería actual, con sus muestras a 24 bits, sus micrófonos, cambios y mezclador, en un solo archivo `.drumpack`. Es un único archivo cifrado, cómodo de copiar a otro ordenador.

## Consejos para Drums

- **Mezclar en el plugin.** Empiece con el equilibrio propio de la batería. Suba los overheads y los micrófonos de ambiente para dar espacio, los micrófonos cercanos para dar pegada. Baje **BLEED** para una batería más apretada y seca.
- **Un bombo más apretado.** Silencie el micrófono exterior del bombo o baje su fader, y añada un poco de **COMP** al micrófono interior.
- **Sensación más fuerte o más suave.** Use **VEL CURVE**: bajarla levanta los golpes suaves, subirla hace la interpretación más dinámica.
- **Programar a mano.** Haga clic en los tambores de la página KIT mientras su proyecto graba, o toque un teclado MIDI o pads.
- **Su propio MIDI de otros plugins.** Elija primero el mapa de batería correcto. Si una pieza toca el sonido equivocado, cambie esa fila.
- **Varias salidas.** Envíe el bombo y la caja a sus propias salidas para compresión paralela en su proyecto.

# Bass, Guitar y Piano

**Bass**, **Guitar** y **Piano** son reproductores de muestras. Sus muestras son libres (CC0 y similares) y no forman parte de Redwing: añada el plugin a una pista MIDI y pulse **GET SAMPLES**, elija una biblioteca y espere la descarga. **FOLDER** apunta el plugin a muestras que ya tiene. En Linux la descarga necesita `curl`, y las bibliotecas de piano empaquetadas en 7z necesitan `7zip`; ambos son paquetes de Ubuntu.

![Guitar con una biblioteca de muestras cargada.](img/guitar.png)

## Bass

Bajos eléctricos y contrabajos de Karoryfer Lecolds y D. Smolken: Growlybass, Fashionbass, Pastabass, Swagbass, Black And Blue Basses, Big Little Bass, Sneakybass, Meatbass y el contrabajo de D. Smolken (de 137 a 961 MB cada uno). La primera lista elige la biblioteca, la segunda su preset. **DRIVE**, **TONE** y **LEVEL** dan forma al sonido. Las bibliotecas están en `~/Documents/Redwing/Bass/Libraries`.

## Guitar

Dos guitarras eléctricas de Karoryfer, una Gretsch (verde) y una Hofner (negra), con las articulaciones **Sustain**, **Staccato** y **Hammer-on**.

| Control | Qué hace |
|---|---|
| **Legato hammer-on** | Las notas tocadas en legato se tocan con hammer-on. |
| **String noise** | Lo fuerte que suenan los ruidos de las cuerdas. |
| **Cabinet** | Una pantalla de altavoz después del amplificador. |
| **Crunch** | Drive del amplificador. |
| **Tone** | Más oscuro o más brillante. |
| **Level** | El nivel de salida (−24 a +6 dB). |

Las muestras están en `~/Documents/Redwing/Guitar/Library`.

## Piano

Upright Piano KW (completo y pequeño), Old Piano FB (honky-tonk), dos pianos eléctricos FM y Scarypiano. La ventana funciona como la de Bass: biblioteca, preset, **DRIVE**, **TONE**, **LEVEL**. Las bibliotecas están en `~/Documents/Redwing/Piano/Libraries`.

# Lo-Fi y Transient Shaper

## Lo-Fi

Un disco gastado y una cinta rota.

![Lo-Fi.](img/lo-fi.png)

| Control | Qué hace |
|---|---|
| **Vinyl**, **Crackle** | Ruido y chasquidos de disco. |
| **Wow**, **Warp** | Tono inestable. |
| **Tone** | Más oscuro o más brillante. |
| **Glitch** | Cada cuánto se rompe algo. |
| **Chaos** | Lo salvajes que son los glitches. |
| **Mix**, **Level** | Equilibrio seco/procesado y nivel de salida. |

Los botones **Stutter**, **Reverse**, **Bit crush**, **Tape stop** y **Gate** eligen qué glitches pueden ocurrir. Los glitches se deciden una vez por pulso a partir de la **seed**, de modo que la misma seed da los mismos glitches en los mismos lugares de la canción; **Reroll** elige otra seed. **Sync** sigue el tempo del proyecto.

## Transient Shaper

Hace los golpes más agudos o más suaves y las colas más largas o más cortas, sin umbral que ajustar: el nivel de la señal no importa.

![Transient Shaper.](img/transient-shaper.png)

| Control | Qué hace |
|---|---|
| **Attack** | Sube o baja el comienzo de cada golpe. |
| **Sustain** | Sube o baja lo que le sigue. |
| **Fast**, **Normal**, **Slow** | Lo rápido que reacciona. |
| **Soft clip** | Redondea los picos en la salida. |
| **Output**, **Mix** | Nivel de salida y equilibrio seco/procesado. |

No añade retardo.

# Atajos de teclado

Estos son los valores por defecto. Cada uno se puede cambiar en **File → Options → Shortcuts**.

### Transporte

| Acción | Tecla |
|---|---|
| Reproducir / parar | <kbd>Enter</kbd> |
| Reproducir / pausa | <kbd>Space</kbd> |
| Grabar | <kbd>Ctrl</kbd>+<kbd>R</kbd> |
| Repetir (bucle) | <kbd>R</kbd> |
| Punch in/out | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>R</kbd> |
| Metrónomo | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>M</kbd> |
| Insertar un marcador | <kbd>M</kbd> |
| Insertar una región desde la selección de tiempo | <kbd>Shift</kbd>+<kbd>R</kbd> |
| Marcador siguiente / anterior | <kbd>Ctrl</kbd>+<kbd>→</kbd> / <kbd>Ctrl</kbd>+<kbd>←</kbd> |
| Ir al principio / al final | <kbd>Home</kbd> / <kbd>End</kbd> |

### Edición

| Acción | Tecla |
|---|---|
| Deshacer / rehacer | <kbd>Ctrl</kbd>+<kbd>Z</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> o <kbd>Ctrl</kbd>+<kbd>Y</kbd> |
| Cortar / copiar / pegar | <kbd>Ctrl</kbd>+<kbd>X</kbd> / <kbd>C</kbd> / <kbd>V</kbd> |
| Duplicar | <kbd>Ctrl</kbd>+<kbd>D</kbd> |
| Borrar | <kbd>Delete</kbd> o <kbd>Backspace</kbd> |
| Dividir en el cursor | <kbd>S</kbd> |
| Unir / reparar divisiones (glue / heal) | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>G</kbd> / <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd> |
| Seleccionar todo | <kbd>Ctrl</kbd>+<kbd>A</kbd> |
| Item properties (velocidad, tono) | <kbd>F2</kbd> |
| Recorrer la edición en cascada (ripple) | <kbd>Alt</kbd>+<kbd>P</kbd> |
| Añadir un marcador de estiramiento | <kbd>W</kbd> |
| Toma siguiente / anterior | <kbd>T</kbd> / <kbd>Shift</kbd>+<kbd>T</kbd> |
| Normalizar | <kbd>Shift</kbd>+<kbd>N</kbd> |
| Cambio de tempo / de compás | <kbd>Shift</kbd>+<kbd>C</kbd> |

### Pista, archivo y vista

| Acción | Tecla |
|---|---|
| Pista nueva | <kbd>Ctrl</kbd>+<kbd>T</kbd> |
| Quitar la pista seleccionada | <kbd>Ctrl</kbd>+<kbd>Delete</kbd> |
| Duplicar las pistas seleccionadas | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd> |
| Sesión nueva / abrir / guardar | <kbd>Ctrl</kbd>+<kbd>N</kbd> / <kbd>O</kbd> / <kbd>S</kbd> |
| Renderizar la mezcla | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd> |
| Options | <kbd>Ctrl</kbd>+<kbd>P</kbd> o <kbd>Ctrl</kbd>+<kbd>,</kbd> |
| Mostrar / ocultar el mezclador | <kbd>Alt</kbd>+<kbd>M</kbd> |
| Acercar / alejar | <kbd>+</kbd> / <kbd>-</kbd> |
| Ajustar el zoom a todo | <kbd>F</kbd> o <kbd>Ctrl</kbd>+<kbd>0</kbd> |

A los comandos sin tecla por defecto (Smart Tempo, Auto stretch markers, Reverse as a new take, la lista de marcadores y otros) se les puede dar una en la página Shortcuts.

## Controladores MIDI

Un controlador MIDI (mandos, faders, pads, un pedal) puede manejar Redwing. Active primero el dispositivo en **File → Options → Audio and MIDI**.

- **Cualquier acción.** Abra **Options → Shortcuts**, elija la acción, pulse **MIDI learn** y gire un mando o pulse una tecla o un pad. La acción muestra una segunda ficha, por ejemplo *CC 64* o *Note 36*. Una tecla o un pad la ejecuta al pulsar; un mando o pedal la ejecuta una vez cada vez que cruza la mitad. **Remove MIDI** quita la asignación.
- **Faders, pan, mute y solo.** Haga clic derecho en una tira del mezclador (su nombre o el espacio vacío) y elija **MIDI learn: volume**, **pan**, **mute** o **solo**, y mueva el control. Un mando fija el valor (el fader va de −∞ a +12 dB, el pan de izquierda a derecha); una tecla o un pad alterna mute y solo. La tira master tiene volumen.
- **Cualquier parámetro de cualquier plugin.** Mueva el control en la ventana del plugin y haga clic derecho en el plugin, en la tira del mezclador o en la lista de plugins: el último parámetro tocado tiene su propia línea **MIDI learn: …**. El submenú **MIDI learn** contiene todos los parámetros, también los de plugins que no avisan de sus movimientos. Después mueva el mando. Un mando recorre todo el rango del parámetro; una tecla o un pad lo alterna entre los extremos. En Touch, Latch y Write los movimientos se escriben en la envolvente. **Remove the MIDI controls of this plugin** quita las asignaciones.
- Un control se asigna a una sola cosa: volver a asignarlo lo mueve. Una asignación hecha en un canal MIDI solo oye ese canal; al aprender desde el controlador se usa el canal por el que envió.
- Las asignaciones se guardan con los ajustes del programa, no con la sesión. El control remoto tiene los métodos `midi.control.*` para ellas.

# Carpetas y archivos

| Ubicación | Qué contiene |
|---|---|
| `~/Music/Redwing` | Sesiones y plantillas de pista. |
| `~/Redwing` | Los ajustes de Redwing y `api.json`. |
| `~/.vst3/Redwing` | Los plugins de Redwing. |
| `~/Documents/Redwing/AmpSim`, `CabSim` | Sus modelos de amplificador y respuestas al impulso de pantallas. |
| `~/Documents/Redwing/Synth` | Presets, tablas de ondas y afinaciones de Synth. |
| `~/Documents/Redwing/DrumKits`, `DrumMidi` | Baterías de Drums y MIDI guardado (la carpeta de baterías se puede cambiar en Settings). |
| `~/.config/Redwing/Drums` | Ajustes de Drums. |
| `~/Documents/Redwing/Bass`, `Guitar`, `Piano` | Bibliotecas de muestras. |

# Solución de problemas

| Problema | Qué probar |
|---|---|
| No hay sonido | Compruebe el dispositivo en **Options → Audio and MIDI**; compruebe mute, solo y los interruptores POWER de los plugins. |
| Chasquidos o crepitaciones | Aumente el tamaño del búfer. |
| Los plugins de Redwing no están en la lista | Explore en **Options → Plugins**; están en `~/.vst3/Redwing`. |
| No hay baterías en Drums | Use **MENU → Download kits…**, o compruebe la carpeta de baterías en **MENU → Settings…**. |
| Una batería tarda en cargar o se acaba la memoria | Elija muestras de 16 bits, o una batería más pequeña como MuldjordKit. |
| El MIDI toca las piezas equivocadas | Elija el mapa de batería correspondiente en la página **MAP**. |
| La voz suena fina o acuosa | Baje **Amount** en el Denoiser, o pruebe el modo **Classic**. |
| No suena Synth, Bass, Guitar o Piano | La pista debe estar armada o contener un clip MIDI; Bass, Guitar y Piano necesitan además sus muestras. |

# Mastering

Mastering es el último plugin del master: da forma al tono, la dinámica y el ancho de la mezcla terminada, y la lleva al volumen que quiere sin pasar del techo. Póngalo al final de la cadena de plugins del master, después de todo lo demás.

La señal pasa por las etapas en este orden: **Input trim → EQ → Multiband compressor → Imager → Limiter gain → Saturator → True-peak limiter → Dither**. Cada etapa tiene su propio interruptor. El plugin es estéreo de entrada y estéreo de salida.

## La ventana Mastering

Las pestañas de arriba abren una etapa cada una:

- **EQ**: seis bandas. La banda 1 es un shelf grave y la banda 6 un shelf agudo; cada una se puede convertir en un corte (12 o 24 dB por octava). Las bandas 2 a 5 son campanas. Cada banda tiene **Frequency**, **Gain** (−12 a +12 dB), **Q** y un **Placement**: toda la señal estéreo, solo el **Mid** o solo el **Side**. Arrastre los puntos en el espectro; la rueda sobre un punto cambia su **Q**.
- **MULTIBAND**: cuatro bandas con tres cruces. Cada banda tiene **Threshold**, **Ratio**, **Attack**, **Release** y **Gain**, con **Solo** y **Bypass** para escuchar una banda.
- **IMAGER**: el ancho estéreo de tres bandas (grave, medio, agudo), 0 a 200 %. 100 % deja el ancho como está; 0 % hace mono esa banda.
- **SATURATOR**: saturación cálida con **Drive** (0 a 18 dB) y **Mix**, con sobremuestreo cuádruple.
- **ASSISTANT**: vea abajo.

La sección del **limitador**: **Gain** (0 a 24 dB) empuja el nivel hacia el limitador, **Ceiling** (−6 a 0 dBTP, por defecto −1) es el nivel true peak que el sonido nunca supera, **Release** fija lo rápido que suelta, y **Dither** (desactivado, 16 o 24 bits) se añade al final. **TRIM** ajusta el nivel de entrada.

Los medidores muestran el volumen según EBU R128 e ITU BS.1770: LUFS momentáneo, a corto plazo e integrado, y el true peak. El espectro detrás del EQ muestra la entrada.

## Escuchar y comparar

- **A** y **B** son dos conjuntos de ajustes; **A > B** copia uno al otro. **UNDO** y **REDO** recorren sus cambios.
- **BYPASS** reproduce el sonido sin el procesamiento. **MATCH** baja el sonido procesado al volumen del original, para que una versión más fuerte no le engañe. **DELTA** reproduce solo lo que cambia el plugin (sin el **Gain** del limitador).
- **LOAD...** y **REF**: cargue una canción terminada y luego alterne entre ella y su mezcla al mismo volumen. Un deslizador recorre la canción.

Estos interruptores solo cambian lo que oye. Se omiten cuando Redwing renderiza un archivo.

## El asistente

**ASSISTANT** escucha una parte de su mezcla (hasta 20 segundos, mientras suena) y ajusta toda la cadena por usted: el EQ hacia una curva objetivo, la compresión de cada banda, el ancho (un bajo mono, agudos más anchos), una saturación suave si alivia al limitador, y la ganancia del limitador que alcanza el volumen que eligió. Elija un **Style** (**Balanced**, **Warm** o **Bright**) y un objetivo de volumen (**Streaming** −14 LUFS, **Loud** −11 LUFS o **Club** −8 LUFS), inícielo y luego pulse reproducir. **SOUND LIKE A TRACK...** hace lo mismo con una canción de referencia: en su lugar iguala el tono, la dinámica, el ancho y el volumen de esa canción. **REVERT** deshace el resultado.

Mastering añade un retardo de unos milisegundos (la anticipación del limitador y el saturador), que comunica a Redwing, de modo que las pistas siguen alineadas.

# Licencias

- **JUCE 8** (AGPLv3 o licencia comercial), que incluye el **VST3 SDK** (MIT).
- **ONNX Runtime** (MIT), con los modelos **Basic Pitch** (Apache 2.0) y **Demucs** (MIT).
- **NeuralAmpModelerCore** (MIT), Eigen (MPL2), nlohmann/json (MIT).
- **RNNoise** (BSD 3-clause), de la Xiph.Org Foundation y colaboradores.
- **pugixml** (MIT), **dr_flac** (dominio público / MIT-0).
- Las tablas de ondas de fábrica de Synth están hechas con las ondas de ciclo único de **AKWF** (CC0).
- Baterías del equipo de **DrumGizmo** (Creative Commons Attribution 4.0); MuldjordKit pide «Drum samples provided by DrumGizmo.org» en los créditos del álbum. CrocellKit: configuración de la batería por Andreas (Crocell), configuración de micrófonos por Jacob Olsen de JBOSound, preparada por Lars Muldjord.
