# Changelog

## Unreleased

- **Las cajas con buscador crecen con su letra y nunca se salen de donde se abren** (2026-12-25, Claude, para AG1TEK; rama
  `ag1tek-host`). Quick Add y la del controlador MIDI medían siempre lo mismo, y con una letra mayor
  (`AppTheme::setUiFontScale()`) cortaban nombres como "Modulation Wheel". Sus medidas salen ahora de `AppTheme::uiSize()`, y
  si la ventana que las lleva es más baja que la lista, enseñan menos filas. En NME, todo igual: su letra es la de siempre.
  Comprobado: `nme_tests`; en una pantalla oculta, las dos cajas iguales punto por punto a las de `main`; y en AG1TEK, dentro
  de REAPER, también con la ventana en su tamaño más pequeño.
- **Quien lleve el lienzo dentro puede enseñar el patch entero, y añadir lo suyo al botón derecho** (2026-12-25, Claude,
  para AG1TEK, a petición de Javier; rama `ag1tek-host`). `PatchCanvasComponent::showWholePatch()` enseña las dos zonas
  enteras con el mismo zoom y reparte la altura según lo que ocupa cada una; `leaveWholePatch()` devuelve el zoom, el sitio
  y el divisor de antes, menos lo que se haya cambiado a mano mientras tanto. Se vuelve a ajustar al cambiar de tamaño, y
  el patch siguiente también sale entero. El menú del hueco es ahora una función, `showCanvasMenu()`, para abrirlo también
  desde un botón, con sitio para filas de fuera (`setCanvasMenuExtras()`); «Add Module» puede salir también en el menú de
  un módulo (`setAddModuleOnModules()`), y se puede cambiar lo que dice una zona vacía (`setEmptyHint()`). En NME, todo
  igual: nadie llama a nada de esto. Comprobado: `nme_tests` normal y con ASan/UBSan; con ratón y teclado en una pantalla
  oculta, el NME de antes y este con los mismos gestos (menús, un módulo puesto, zoom a los dos topes y a la selección, Zen,
  Performance y cambio de tamaño): las fotos, iguales punto por punto; y los mismos gestos con ASan/UBSan, sin avisos.
- **Los knobs de los módulos se pueden dibujar también fuera del lienzo** (2026-12-24, Claude, para AG1TEK; rama
  `ag1tek-host`). Su dibujo sale de `PatchCanvas::paintKnobs()` y pasa a `KnobDraw`, con los mismos seis aspectos: clásico,
  plano, los tres de «Hardware» y línea. Y `KnobDrag::setPointer()` dice dónde está el puntero cuando la ventana se enseña
  en otro sitio, como una página web: el del ordenador ni se lee, ni se esconde, ni se mueve. En NME, todo igual.
  Comprobado: 144 fotos del lienzo (tres patches, cuatro temas, los seis aspectos y dos zooms), idénticas punto por punto a
  las de antes; `nme_tests` normal y con ASan/UBSan.
- **Quien lleve el lienzo dentro puede vestirlo a su manera** (2026-12-24, Claude, para AG1TEK; rama `ag1tek-host`). Las
  esquinas de botones y campos se pueden cambiar (`AppLookAndFeel::controlRadius`), `CanvasText::clear()` tira los textos
  preparados cuando la letra es otra, y los rótulos del Mutator cogen su letra en `applyTheme()`, así que cambian con él
  abierto. En NME, todo igual. Comprobado: `nme_tests` normal y con ASan/UBSan.
- **El lienzo se dibuja hasta nueve veces más rápido** (2026-12-24, Claude; rama `ag1tek-host`). JUCE tarda un cuarto de
  milisegundo en preparar un texto y solo recuerda los 128 últimos; un patch grande enseña más, así que en cada repintado
  los preparaba todos otra vez. Ahora el lienzo lleva su propia memoria de textos (`CanvasText`). Dibujar la ventana de
  AG1TEK entera, a 1280 x 800: un patch con un módulo de cada tipo, de 140 a 15 ms; WavetableSynth, de 54 a 9. Se nota al
  desplazarse y con el zoom, sobre todo en ventanas grandes (4K: de 299 a 63). Comprobado: 304 patches dibujados antes y
  después, idénticos punto por punto; `nme_tests` normal y con ASan/UBSan.
- **Los nombres de los módulos no se meten debajo de los controles, y el Mutator cabe en una columna** (2026-12-24,
  Claude, a petición de Javier para AG1TEK; rama `ag1tek-host`):
  - **El nombre de un módulo acaba donde empieza lo primero que hay en su línea** (`ModuleTheme::titleRight`, calculado
    al leer el tema). Uno largo se metía debajo: «ZonSounds» y el «Coarse» de un OscA. Si no cabe, se estrecha antes de
    cortarse, porque lo del final es el número que lo distingue de los demás.
  - **Por debajo de su ancho natural, el Mutator va de cuatro en cuatro** (`heightForWidth()`), para ponerlo al lado del
    lienzo. Y si los botones de valor de los módulos van planos, los suyos también.
  - Para quien lleve el lienzo dentro: `MutatorPanel::generateFor()`, lo que `MainComponent` hacía al mutar, ahora en un
    solo sitio; `repaintModule()`; y `KnobMenu::panelKnobs`, cuántos knobs tiene el panel (antes, si era un Micro).
  - Comprobado: `nme_tests` normal y con ASan/UBSan; un patch con un módulo de cada tipo, en foto: todos los nombres
    enteros; NME, en sus propias fotos, con la ventana del Mutator como estaba; y el Mutator en columna, con las
    pruebas de AG1TEK y con ratón. Falta usarlo a mano en NME.
- **En Linux, NME pasa de 20 a 12 MB** (2026-12-24, Claude, idea de Javier; rama `ag1tek-host`): cada función va suelta y
  el enlazador deja fuera las que nadie llama, casi todas de JUCE, y los nombres de depuración. JUCE no se toca, y lo que
  se empiece a usar entra solo. Solo en Release. Comprobado: arranca y dibuja igual, píxel a píxel, con un patch grande
  abierto (`WavetableSynth.pch`), sin MIDI. Falta mirarlo en Windows y Mac, donde no cambia nada.
- **Cinco fallos encontrados probando AG1TEK, que también tiene NME** (2026-12-24, Claude; rama `ag1tek-host`):
  - **La barra vertical del NoteSeqB cambiaba la nota 2** en el sinte (iba como parámetro 1, el de esa nota) y, al
    soltarla, también en el patch. Ahora es solo la vista: se guarda con el patch, se deshace y no se manda.
  - **Tender un cable donde ya había otro igual** dejaba un paso de deshacer, y Ctrl+Z borraba el cable que ya estaba.
    Ahora no cuenta como cambio.
  - **Un NoteSeqB recién puesto se abría en otra altura** después de guardar y volver a abrir (su zoom y su posición
    valían 0, por debajo de su mínimo). Ahora empieza en 3 y 52, lo que llevan 1.044 de los 1.381 de la librería.
  - **Archivos con el patch escrito dos o tres veces seguidas** (15 de 33.291 en la librería, los GobrinIce de Schubert
    por ejemplo): se leían enteros, con cada módulo encima de su doble y sin sus valores al volver a abrirlos. Ahora se
    lee la primera copia.
  - **Patches con algo delante del primer `[Header]`**: la cabecera AppleSingle de un Mac o la etiqueta de una página
    web o de un correo (4 y 4 en la librería; `AGSupersqr02.pch`, por ejemplo). No se abrían.
  - Comprobado: `nme_tests` normal y con ASan/UBSan, con casos nuevos en `tests/test_pch_text.cpp` y
    `tests/test_pch_macbinary.cpp`; la barra y el cable, con las pruebas de AG1TEK, que fallaban antes; y 440 patches al
    azar de la librería, que se guardan y se vuelven a leer iguales. Falta probarlo a mano en NME y en un G1 real.
- **El lienzo, dentro de otro programa** (2026-12-24, Claude, para AG1TEK; rama `ag1tek-host`): `setDialogParent()` abre
  los menús, el buscador de módulos (doble clic), los cuadros de texto y la ayuda (F1) dentro de la ventana que se le
  diga, en vez de en ventanas sueltas, que en un DAW se quedan detrás o sin teclado. Sin llamarla, todo sigue como
  estaba. `undo/PatchActions.h` puede compilar con otra conexión que la MIDI de NME (`NME_EDIT_LINK_HEADER`), y
  `PchFileIO` lee y escribe patches como texto, sin archivo, y dice cuántos módulos no conocía. De la revisión de Codex,
  también para NME: contestar a un menú o a un cuadro cuando el patch ya es otro no hace nada (apuntaban a módulos que
  ya no existen), y al cambiar de patch se cierra el buscador y se suelta el botón de valor que estuviera pulsado.
  Comprobado: `nme_tests` normal y con ASan/UBSan, con `tests/test_pch_text.cpp` nuevo; los menús, con las pruebas de
  AG1TEK. Falta probarlo a mano en NME.
## 0.30.0 — 2026-12-29

Notas en `docs/releases/RELEASE_NOTES_0.30.0.md`.

- **El slot en pantalla se lee siempre al conectar** (2026-12-29, Claude; visto por Javier con su G1): con los cuatro slots
  encendidos salían B, C y D, y A se quedaba en «No patch open» hasta cambiar de slot y volver. NME esperaba que el sinte
  anunciara su slot; si no lo hacía, lo pedía a los 3 s, pero solo con el cable libre, y a esa hora suele estar leyendo B.
  Ahora el slot en pantalla va el primero de la cola, y ese aviso de los 3 s insiste mientras el cable esté ocupado. Venía de
  antes (los registros de la 0.29 hacen lo mismo). Test nuevo, que falla con el código anterior. Comprobado por Javier al conectar en Linux.

- **La caja del controlador MIDI compila en Windows** (2026-12-29, Claude): MSVC perdía el `this` dentro de la captura de
  dos funciones y el paquete de Windows no salía. Se copia antes; no cambia lo que hace. La CI de los push solo compila en Linux.

- **Con Bloq Mayús, ninguna tecla suelta es un atajo (#127)** (2026-12-27, Claude; pedido por Javier):
  el arreglo de la 0.29 solo cubría las teclas que tocan. `I` y `N` seguían cambiando los hijos del Mutator, `1`-`8`
  el foco y `C` ocultaba los cables. Ahora las demás letras, los números y los signos (también `+` y `-`) no hacen nada.
  Siguen `Shift+Z`, las F, las flechas, Esc, Enter, Supr y todo lo que lleva Ctrl, Cmd o Alt. En un plugin, el lienzo
  suelta esas teclas en vez de usarlas. Comprobado en Linux: test nuevo y la suite entera (283), y las teclas, por Javier en la Release.
  Sin probar en Windows ni macOS.
- **Los mods, dentro de las categorías de Clavia, en una segunda fila** (2026-12-26, Claude; pedido por Javier, que lo eligió
  en dos maquetas): ya no hay pestañas «Osc mods», «MIDI mods» y demás. Están las de siempre, con los módulos de Clavia en la
  fila de arriba y los de G1-Mods en la de abajo, con el color secundario del theme (`knobArc`), su nombre corto y la
  descripción al pasar el ratón. Los de MIDI van en In/Out. La fila sale solo si el sinte tiene ese OS.
  En una sola fila, detrás de un separador, quedaban fuera más de una docena de módulos en Osc y en Audio.
- **Si los nombres de una categoría no caben en la barra, pasan a los cortos** (2026-12-26, Claude; pedido por Javier):
  «Expander» en vez de «Stereo Expander/Gate», con el entero al pasar el ratón. También con un OS de Clavia. A 1300 px
  caben Osc y Audio sin desplazar.
  Comprobado en Linux: suite entera (282) e imágenes a 1770, 1500 y 1300 px con Animatek, Nord Classic y Nord.
  En el menú Add Module y en el buscador rápido, los mods van también con su familia.
- **Los módulos que el sinte no tiene salen en gris, y un aviso los nombra todos** (2026-12-26, Claude; pedido por Javier):
  un patch con módulos de G1-Mods en un G1 sin ese OS se abre entero, con esos módulos apagados y «Not in this synth», y
  una franja arriba dice cuántos son, que no se enviará y, con «Show which», cuáles. Antes solo se nombraba el primero, unos
  segundos y abajo del todo. Solo con un sinte conectado: sin él no se sabe qué falta.
  Comprobado: dos tests nuevos, la suite entera (282) e imágenes de NME en Linux con un sinte simulado. El menú del botón
  derecho, sin mirar en pantalla. Sin probar con un G1 real, ni en Windows o macOS.
- **F1 en los módulos de G1-Mods, en español y en inglés** (2026-12-26, Claude; pedido por Javier): los 54 tienen ya su
  ayuda: qué es, cómo empezar y qué hace cada control, entrada y salida. En la ventana hay dos botones, EN y ES, y NME
  recuerda el último; la primera vez va en el idioma del sistema. Antes F1 no enseñaba nada en ellos, o la ayuda de un
  módulo de Clavia con un nombre parecido. Los textos son `data/mods-help.json`, que escribe `tools/make_nme_data.py` de
  G1-Mods con el resto de la capa. La ayuda de los módulos de Clavia no cambia. Comprobado: test nuevo
  (`tests/test_mods_help.cpp`: los 54, los dos idiomas), la suite entera y una imagen de cada ventana en los dos idiomas.
  Sin probar en Windows ni macOS.
- **Stores que se perdían, y luces de knobs que no se encendían** (2026-12-26, Claude; pedido por Javier): con un patch con
  muchos knobs asignados, uno de cada tres Store no se guardaba (NME avisaba con "NOT confirmed"). Tras subir un patch, NME
  mandaba de golpe todas sus asignaciones; el G1 contesta a cada una, y de 18 juntas atendía unas diez y tiraba el resto y
  el Store que iba detrás. Ahora van de una en una (unos 9 ms cada una en un G1 real). Además, NME esperaba 3 segundos
  después de cada Store antes de mandar otra edición, porque no reconocía la respuesta; y la respuesta a una edición de un
  slot sin foco se apuntaba al que lo tenía. Comprobado: test nuevo en `tests/test_midi_lifecycle.cpp`, la suite entera
  (también con ASan/UBSan), seis Store seguidos con el G1 emulado (antes fallaban dos), y las asignaciones con un G1 real.
  Sin probar el Store en un G1 real, ni en Windows o macOS.
- **Cuatro maneras de perder un patch, cerradas** (2026-12-25, Claude, con una revisión de Codex; pedido por Javier):
  - **Store con un clic** guardaba un patch abierto de disco en la posición del banco del patch anterior, sin preguntar.
    Al abrir un archivo, el slot olvida esa posición y Store pregunta dónde.
  - **Ctrl+S** después de traer otro patch del sinte lo escribía encima del archivo que había antes en el slot. Ahora
    pregunta dónde; si lo que llega es el mismo patch, sigue guardando en su archivo.
  - **LOCAL es de verdad solo en el editor.** Deshacer, los knobs, los nombres, los morphs y las asignaciones de un slot
    LOCAL llegaban al sinte y cambiaban el patch que tenía allí. El corte está en un solo sitio
    (`ConnectionManager::setSlotDetached`), por donde pasan todos, también el MCP. Un Store o un patch nuevo, que sí
    mandan el patch entero, quitan el LOCAL. El cambio de voces sube el slot que se ve, y no el que tenga el foco en el sinte.
  - **Los cambios sin guardar** parecían guardados tras escribir una copia en otro sitio: lo hacía el plugin cada dos
    segundos con el proyecto, y el MCP. Abrir otra vez ese patch desde AG1TEK los perdía sin avisar.
  Comprobado: test nuevo en `tests/test_midi_lifecycle.cpp`, la suite entera (también con ASan/UBSan), y el NME de antes y
  este contra un G1 emulado con los mismos pasos: el de antes falla en los cuatro y este en ninguno. LOCAL, también con un
  G1 real (2026-12-26). Sin probar el plugin dentro de un DAW, ni en Windows o macOS.
- **Editar aquí el patch que se tiene en AG1TEK** (2026-12-25, Claude; pedido por Javier): el botón "Open in Animatek NME"
  del plugin lo abre en un slot libre, solo en el editor (no se manda al G1), y al guardarlo con Ctrl+S el plugin vuelve a
  leerlo. Si no hay slot libre, pregunta en cuál; si ya estaba abierto y con cambios sin guardar, pregunta antes de
  perderlos. NME deja escrito al arrancar dónde está, para que el plugin pueda abrirlo si está cerrado.
- **La carpeta de los patches, compartida con AG1TEK** (2026-12-25, Claude; pedido por Javier): los dos programas miran la
  misma, y elegir otra en uno la cambia en el otro, también con los dos abiertos. La elección va en un archivo que no es de
  ninguno (`Nord Modular/library.txt`, en los datos de aplicaciones); quien ya tenía una se queda con ella. Si aún no hay
  ninguna y AG1TEK ya ha creado `Documentos/Nord Modular`, se usa esa. Dentro de `Patches` hay ahora una carpeta `User`, y
  "Save Patch As" empieza en ella con un patch que no viene de un archivo. Elegir por error la carpeta `Patches` de una
  librería vale por la librería. `source/patch/NordLibrary.h`.
- **El plugin, limpio en los validadores** (2026-12-25, Claude): un proyecto guardado sin haber
  abierto nunca la ventana guardaba un estado de cero bytes, que en CLAP no se puede volver a cargar y el DAW recibía un
  error; ahora guarda una marca que al cargar significa "sin sesión". Y el único programa del VST3 ya tiene nombre. Pasa
  pluginval a nivel 10 y el validador de Steinberg (537 de 537); en clap-validator queda un fallo que es del propio
  validador (divide por cero porque el plugin no tiene parámetros). Solo en Linux.
- **Elegir el controlador MIDI en una cajita con buscador, sin la lista de 120** (2026-12-25, Claude; pedido por
  Javier): al hacer clic derecho en un knob en la mitad de abajo de la pantalla, el menú se abre hacia arriba y su
  última fila, "MIDI Controller", quedaba junto al ratón: su submenú de 120 filas se abría solo y tapaba la pantalla,
  justo cuando se quería otra cosa. Ahora esa fila es "MIDI Controller..." y no despliega nada: abre una caja junto al
  knob donde se escribe el número o el nombre ("74", "cutoff", "mod wheel") y Enter, o se pincha una fila; cada fila
  dice qué parámetro tiene ese controlador. "Remove CC 74" lo quita desde el propio menú. Igual en los cuatro morphs.
  Un controlador mueve un solo parámetro (así lo guarda el sinte): elegir uno ocupado se lo quita al otro en el mismo
  paso de deshacer; antes se quedaban los dos en el patch. El 32 y el 64 se ven pero no se eligen, como en el editor
  original (también por MCP): ninguno de los 28.725 patches con controladores de la librería los usa. La caja es la de
  Quick Add, sacada a `source/ui/SearchPopup.*`: de paso las dos caben siempre en la pantalla, enseñan su texto de
  ayuda y ya no cambian de fila si el ratón está quieto encima. `source/ui/CcPicker.*`,
  `source/model/MidiControllers.*`, `assignMidiController` en `PatchActions.h`. Comprobado: test nuevo
  `tests/test_midi_controllers.cpp`, la suite entera (también con ASan/UBSan), y con ratón y teclado en una pantalla
  oculta, el NME de antes y este con los mismos gestos; las fotos de los menús y ventanas, iguales salvo este menú.
- **ChainVCA** (2026-12-17, zombieFredrik con Claude; propuesta): la capa de G1-Mods (`data/mods-modules.xml`,
  `data/mods-theme.xml`) tiene el nuevo módulo ChainVCA (frame8 46, categoría Mixer), un VCA como eslabón de una
  cadena de mezcladores. Generada con `tools/make_nme_data.py --layer` de G1-Mods (rama `chainvca`). Comprobado:
  check_nme_data de G1-Mods contra esta capa.
- **Lorenz con Rst** (2026-12-17, zombieFredrik con Claude; propuesta): la capa de G1-Mods (`data/mods-modules.xml`,
  `data/mods-theme.xml`) tiene la nueva entrada lógica Rst del Lorenz (entrada 1), generada con
  `tools/make_nme_data.py --layer` de G1-Mods (rama `lorenz-reset`). Comprobado: check_nme_data de G1-Mods contra
  esta capa.
- **Abrir patches soltándolos en la ventana** (2026-12-16, zombieFredrik con Claude; propuesta, pedido por un beta
  tester): arrastrar archivos `.pch` (o `.PCH`) a la ventana los abre por el mismo camino que File > Open
  (`openPatchFileWithChooser`): con el selector de slot, uno por patch y en orden, cada selector cuando se ha
  contestado el anterior; con el selector desactivado (o un Micro) solo el primero, porque los demás irían al mismo
  slot. Un `.nmset` se abre como File > Open Slot Set (`loadSlotSet`), solo. Otros archivos se ignoran. Un marco fino
  en el color de acento del tema mientras se arrastra encima. En macOS también al soltar en el icono del Dock, con
  Abrir con de Finder y con doble clic (`DOCUMENT_EXTENSIONS pch nmset`, `anotherInstanceStarted`); en Windows/Linux
  los archivos de la línea de comandos. Clasificación en `source/ui/FileDrop.*`, test nuevo `tests/test_file_drop.cpp`.
- **Lienzo: "Cable drag" con tres modos en vez del interruptor** (2026-12-16, zombieFredrik con Claude; propuesta):
  *Editor Options > Cables > Cable drag*: **NME** (por defecto, el comportamiento de siempre, sin cambios),
  **Clavia** (como el manual 3.0, p. 26: arrastrar crea un cable; Ctrl/Cmd/Alt+arrastrar o doble clic mantenido
  levanta uno; soltarlo en otro conector lo mueve, en el lienzo vacío lo borra; `Esc` lo devuelve) y **Drag off** (el
  modo de la entrada anterior: arrastrar levanta, `Shift`+arrastrar crea). Clave nueva `cableDragMode`; un
  `cableDragOff` = true guardado se lee como Drag off. Mismos caminos de deshacer y de mensajes al sinte; tests de los
  tres modos en `tests/test_cable_lift.cpp`.
- **Lienzo: arrastrar un cable fuera de su conector, como opción** (2026-12-16, zombieFredrik con Claude; propuesta,
  pedido por un beta tester): nueva opción en *Editor Options > Cables*, "Drag a cable off its connector",
  **desactivada por defecto**, así que nada cambia para quien no la active. Activada, arrastrar un conector que tiene
  cable levanta ese cable: soltarlo en otro conector lo mueve, en el lienzo vacío lo borra, `Esc` lo devuelve (también
  al soltarlo en un conector que no lo acepta o fuera de la ventana); `Shift`+arrastrar empieza un cable nuevo. Mover y
  borrar son un solo paso de deshacer y mandan al sinte un CableDelete (y un CableInsert al mover), por los mismos
  caminos que el borrado con clic derecho y el re-route con Ctrl. El editor de Clavia lo hace con doble clic mantenido
  o Ctrl(PC)/Alt(Mac)+arrastrar (manual 3.0), por eso es opción y no el gesto por defecto. Lógica en
  `source/ui/CableLift.*`; test nuevo `tests/test_cable_lift.cpp` (ambas posiciones de la opción, y los mensajes al
  sinte por el sincronizador real con su undo).
- [Acerca de] zombieFredrik, Claude: sección TRADEMARKS en los créditos: los nombres de productos (Based on) son marcas de sus dueños, sin afiliación ni respaldo.
- **Capa: Strike y StrikeFold con ataque de 2 ms** (2026-12-16, zombieFredrik con Claude; G1-Mods `strike-attack`): un
  golpe abría el VCA y Env de 0 al máximo en una muestra, un clic en cada golpe; ahora la envolvente sube en 2 ms, como
  un vactrol, y cae como antes. En la capa: ciclos de Strike 4.2 -> 5.0 (39 en el chip), de StrikeFold 11.0 -> 11.5
  (90 con sus esperas). Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra esta capa: ok.
- [Lucy] zombieFredrik, Claude: los botones de Wave habían recibido por error los nombres nuevos de Rate; vuelven Gate .. Gld, y los primeros ocho de Rate dicen /64 .. /6.
- **Inspector: quién hizo el módulo y en qué se basa; el nombre completo entero; sin parámetros "unused"**
  (2026-12-16, zombieFredrik con Claude; G1-Mods `credits`): bajo el nombre, **By** (el autor) y **Based on** (de qué
  viene: un instrumento, un artículo, otro módulo), de los atributos `author` y `based_on` que la capa trae ahora para
  cada módulo de G1-Mods (de su `module.json`); un tipo de Clavia dice By Clavia, y Based on se oculta si está vacío.
  El nombre completo del tipo se parte en dos o tres líneas en vez de cortarse ("Wavefolder with a VCA and Strike
  (G1-Mods)"), y un valor largo (Based on) también. Los parámetros de relleno de una variante de frame ("unused N") ya
  no se listan en Parameters; siguen en los datos y en el protocolo. Capa escrita con `make_nme_data.py --layer`;
  `check_nme_data.py` y `check_web_bundle.py` de G1-Mods: ok; test nuevo en `test_mods_categories.cpp`; capturas del
  Inspector con StrikeFold, Lucy, Level y OscA (modo foto, sin sinte).
- [Lucy] zombieFredrik, Claude: **Rate cuenta en semicorcheas**: x1 es un paso por semicorchea, como en un secuenciador de pasos, y es el valor por defecto (antes un paso por pulsación); las mismas veinte velocidades con nombres cuatro veces menores (/64 .. x12): los patches guardados suenan igual.
- **Capa: Strike (frame8, variante 45), un VCA golpeado por un disparo con una salida Env para el CV de un
  modelador** (2026-12-16, zombieFredrik con Claude; G1-Mods `strike`): la ley de StrikeFold sin su plegador, como en
  el DPO, donde Strike no es parte del plegador. Entradas In, Trig, CV y Decay CV; salidas Out (audio) y Env (control);
  parámetros Decay, Level, CV amt y Decay amt; el LED de Trig. Env al CV de Fold (CV amt 127, Fold 0) da el empuje de
  StrikeFold. Ciclos 4.2 (33 en el chip), x-mem 0.7, y-mem 0.1, prog-mem 1.2 (de sus 10 palabras de X, 2 de Y y 33 de código, como StrikeFold las cuenta). StrikeFold se queda: con un oscilador a
  nivel completo Strike -> Fold suena distinto al principio de cada golpe. Escrito con `make_nme_data.py --layer`;
  `check_nme_data.py` de G1-Mods contra esta capa: ok.
- G1-Mods, Claude: **tests de los frames al día**: desde abd099c (2026-12-12) el parámetro 4 de Fold es un interruptor (0-1); dos casos de `test_escape_frames` aún esperaban 127 y escribían 90 en él (el valor se recorta, el volcado no cambia de anchura). Solo el test cambia.
- **El EventSeq arranca con Loop encendido** (2026-12-11, Claude; lo vio zombieFredrik). Su botón Loop
  venía apagado y con el nombre heredado «active», el mismo fallo que el #76 arregló en NoteSeqA y
  NoteSeqB: un EventSeq recién puesto sonaba una vez y se paraba. `data/modules.xml`: `loop`,
  `defaultValue="1"`. `nme_tests` pasa entero.

- **Nada de la cola sale entre los paquetes de una subida** (2026-12-07, Claude). G1-Emu #81 (código 6, «Unfinished bubble»): la traza de GitHubberGeko mostró un
  SlotActivated de NME entre el paquete 1 y el 2. Los paquetes van en crudo, fuera de la cola, y el
  ACK del paquete 1 liberaba la cola, que soltaba el SlotActivated (o el SlotsSelected) de una
  selección de slot pendiente. `NmProtocol::holdQueue`: mientras hay una subida en marcha
  (`waitingForUploadAck`) la cola espera, y el latido la vacía al acabar. Test nuevo en
  `test_midi_lifecycle.cpp`, que falla sin el arreglo; `nme_tests` pasa entero.
- **Capa: Rotary con sus líneas otra vez en X; Organ, Rotary y Reverb vuelven a cargar** (2026-12-16, zombieFredrik
  con Claude; G1-Mods `rotary-fit`): con las líneas de retardo en Y, el área común de un parche con el Rotary y la
  Reverb pedía 1.558 palabras de Y y un DSP tiene 1.472 (las líneas de la Reverb son 1.295): el sinte no daba ninguna
  voz. Las líneas vuelven a X y en Y quedan cuatro palabras; el sonido es el mismo, palabra por palabra, y cuesta un
  ciclo menos. En la capa: ciclos 13.7 → 13.6, x-mem 3.5 → 20.9, y-mem 17.7 → 0.3. Escrito con `make_nme_data.py
  --layer`; `check_nme_data.py` de G1-Mods contra esta capa: ok.
- **Capa: 34 módulos con menos ciclos, el mismo sonido palabra por palabra** (2026-12-16, zombieFredrik con Claude;
  G1-Mods `stalls`): el código de 35 módulos nuestros se reordenó para que el DSP no tenga que esperar (un movimiento
  que lee un acumulador ya no va justo detrás de la instrucción que lo calcula, cuando otro orden calcula lo mismo);
  nada de lo que calculan cambia. Bajan las cifras de carga de 34 (KnobCV se queda en 1.2): Wave 23.3 → 19.8,
  Reverb 24.3 → 21.7, Triple 27.5 → 24.7, OP4 21.4 → 19.3, Monk 19.4 → 17.3, Swarm 20.7 → 18.3, DirtySpike 25.6 →
  24.0, LPG 13.9 → 12.7, TZFM 7.2 → 6.6, Lorenz 12.3 → 10.2, Source 12.6 → 11.3 y las demás. Solo cambia el atributo
  `cycles`. Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra esta capa: ok.
- **Capa: DirtySpkB (frame8, variante 44), la alternativa ligera de DirtySpike** (2026-12-16, zombieFredrik con Claude;
  G1-Mods `dirtyspike-b`): las mismas entradas, salida, parámetros y panel que DirtySpike, para compararlos; solo
  cambia cómo se protege un pico desplazado (la punta redondeada, sin división). Ciclos 17.3 (DirtySpike 25.6),
  x-mem 1.6, y-mem 0.6, prog-mem 3.8. Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra
  esta capa: ok.
- **Capa: Rotary en 107 ciclos (antes 209), las mismas palabras** (2026-12-16, zombieFredrik con Claude; G1-Mods
  `rotary-cycles`): el altavoz rotatorio cuesta la mitad en el chip y suena igual, palabra por palabra; solo cambia
  cómo el código llega a sus datos (dos cadenas que se turnan en `a` y `b`, las palabras de cada trabajo lento en
  fila, las dos líneas de retardo y los tres retardos en Y). En la capa cambian los ciclos, 26.7 → 13.7, y las
  cifras de memoria, que nadie había puesto: x-mem 2.0 → 3.5, y-mem 0.0 → 17.7, prog-mem 0.75 → 5.6 (las líneas
  pasan de X a Y: 256 palabras de X libres por DSP). Parámetros, conectores y panel, sin cambios. Escrito con
  `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra esta capa: ok.
- **Capa: los ciclos de cada módulo cuentan las paradas del pipeline del DSP56300** (2026-12-15, zombieFredrik con
  Claude; G1-Mods `stalls`): la cifra de carga de un módulo es ahora lo que cuesta en el chip (una parada de un
  ciclo cuando un movimiento lee un acumulador que la instrucción anterior acaba de calcular o cargar, hasta tres
  cuando se forma una dirección con un registro recién escrito: manual de la familia, 3.6 y A.2), sin el margen
  del 15 % que hacía sus veces. La suma de todos apenas cambia; cada uno pasa a su cifra propia (Rotary 23.8 →
  26.7, DirtySpike 23.5 → 25.6, LPG 12.3 → 13.9, OP4 19.6 → 21.4, Organ 12.0 → 12.9; Envelope 3.8 → 3.4,
  ChipArp 8.5 → 7.8). Solo cambia el atributo `cycles` de 48 módulos. Escrito con `make_nme_data.py --layer`;
  `check_nme_data.py` de G1-Mods contra esta capa: ok.
- **Capa: DirtySpike en 160 ciclos (antes 190), las mismas palabras** (2026-12-15, zombieFredrik con Claude; G1-Mods
  `dirtyspike-angle`): solo cambia cómo el código llega a sus datos (los estados en Y, las palabras leídas en los
  movimientos paralelos, `max`, las potencias sacadas del acumulador por la multiplicación siguiente); el glide de
  Drive es ahora una suma y un mac sobre la palabra del mando dividida por 512 en el 68k. Ciclos 23.5 (28.0), x-mem
  1.6, y-mem 0.6, prog-mem 3.8, escrito con `make_nme_data.py --layer` sobre `next` (sin tocar el `vca`/`hold` de
  StrikeFold); `check_nme_data.py` de G1-Mods: ok.
- **Capa: Follow a la velocidad de control** (2026-12-15, zombieFredrik con Claude; G1-Mods `follow-cycles`): Follow
  pasa a ser un tipo de control, como el MasterOsc, en dos turnos; los ciclos bajan de 10.5 a 2.0 (71 por muestra a
  96 kHz → 53 en el tick más caro). Los tiempos, la retención a 0 y el CV no cambian. Escrito con `make_nme_data.py
  --layer`; `check_nme_data.py` de G1-Mods contra esta capa.
- **Capa: Cartesian más barato** (2026-12-15, zombieFredrik con Claude; G1-Mods `pll-cycles`): los mismos valores,
  tick a tick, con 161 ciclos en su tick más caro en vez de 189 (un evento por tick, como antes, hecho en su tick).
  Solo cambian los ciclos, 7.0 → 5.9. Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra
  esta capa.
- **Capa: LPG más barato** (2026-12-15, zombieFredrik con Claude; G1-Mods `pll-cycles`): el mismo sonido, palabra por
  palabra, con 83 ciclos en su muestra más cara en vez de 96 (las palabras de cada turno en el orden en que las
  encuentra). Solo cambian los ciclos, 14.2 → 12.3. Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de
  G1-Mods contra esta capa.
- **Capa: PLL más barato** (2026-12-15, zombieFredrik con Claude; G1-Mods `pll-cycles`): el mismo lazo, palabra por
  palabra (mismo tiempo de enganche, 31 ms a Rate 64), con 50 ciclos en la muestra con flanco en vez de 91. Solo
  cambian los ciclos, 13.4 → 7.4. Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra esta
  capa.
- **Capa: TZFM más barato** (2026-12-15, zombieFredrik con Claude; G1-Mods `pll-cycles`): el mismo sonido, palabra por
  palabra, con 44 ciclos en vez de 60 (lee sus datos y sus entradas en los movimientos paralelos de las instrucciones
  que calculan). Solo cambian los ciclos, 8.8 → 6.5. Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de
  G1-Mods contra esta capa.
- **Capa: Fold y StrikeFold a la mitad de ciclos** (2026-12-15, zombieFredrik con Claude; G1-Mods `fold-cycles`): el
  mismo sonido, palabra por palabra en G1-Emu, con la mitad de carga. Solo cambian los ciclos de los dos módulos:
  Fold 13.7 → 7.3 (49 ciclos, eran 93) y StrikeFold 21.1 → 10.5 (71, eran 143). Parámetros, conectores y paneles
  como estaban. Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra esta capa: ok.
- **Capa: Follow suelta al fondo** (2026-12-15, zombieFredrik con Claude; G1-Mods `follow-hold`): como el FOLLOW del
  DPO, a 0 la salida ya no sigue y se queda en la altura que tenía (también si el CV lleva Follow por debajo de 0);
  cerca del fondo el retardo crece sin límite (1.5 s a 15, 57 s a 1). Solo cambian los ciclos, 8.8 → 10.5 (71 ciclos
  con su log de quinto grado). Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra esta capa.
- **Capa: DirtySpike vuelve al primer pico; solo se protege un pico desplazado; Drive se desliza** (2026-12-15,
  zombieFredrik con Claude; G1-Mods `dirtyspike-angle`): la campana suave de R17 (la entrada siguiente) se retira:
  Fredrik la tocó con un seno simple y no se parecía en nada al primer DirtySpike (el modelo cambió la fórmula y
  perdió el sonido). Ahora se conserva la primera fórmula y solo la variable de q se ensancha y redondea en la
  punta tanto como se mueven la onda y el nivel de Angle en una muestra, y solo lejos de los extremos: con Angle
  en 127 (y en 0) la salida es el primer DirtySpike palabra por palabra. Un pico desplazado ya no aliasa (un seno
  a 330 Hz: unos -56 dB fuera de los armónicos, antes -26; a 1.3 kHz -38 a -47, antes -10); donde la onda es
  empinada su pico es más bajo (limitado en banda). Drive se desliza como los otros mandos (se oían saltos).
  Mismos parámetros y entradas; ciclos 28.0 (190), x-mem 1.9, y-mem 0.4, prog-mem 4.5, escrito con
  `make_nme_data.py --layer` (sin tocar el `vca`/`hold` de StrikeFold); `check_nme_data.py` de G1-Mods: ok.
- **Capa: DirtySpike sin aliasing** (2026-12-15, zombieFredrik con Claude; G1-Mods `dirtyspike-angle`): cada pico es
  ahora una campana suave sin esquina cuyo ancho sigue el paso de la onda, nunca más estrecho que dos muestras; con
  Angle por debajo de 127 el pico anterior aliasaba (-27 dB fuera de los armónicos a 330 Hz, -8 dB a 1.3 kHz; ahora
  unos -58). Angle 127 ya no es la primera versión palabra por palabra (mismo ancho, la cima algo más plana). Mismos
  parámetros y entradas; ciclos 18.3 (124), escrito con `make_nme_data.py --layer` (sin tocar el `vca`/`hold` de
  StrikeFold); `check_nme_data.py` de G1-Mods: ok.
- **Capa: DirtySpike con Angle y Drive** (2026-12-15, zombieFredrik con Claude; G1-Mods `dirtyspike-angle`): tres
  parámetros nuevos y una entrada. Angle (por defecto 127) es el nivel de la onda donde se forman los picos: arriba en
  las crestas, como antes; al bajar cada pico se parte en dos que se separan hacia los cruces por cero, donde el positivo y
  el negativo se encuentran, y abajo vuelven a las crestas invertidos; con una sierra el pico recorre el ciclo entero.
  Angle CV (control, bipolar) con su cantidad, Angle amt; Drive (por defecto 0, la ganancia de antes) para una entrada
  más baja que la de un oscilador, hasta cuatro veces. Panel por las reglas de la casa, alto 5 filas: Shape grande,
  Angle, Drive y Level arriba; abajo los dos pares CV y cantidad (Shape y Angle), In y Out. Los parámetros viejos
  conservan su índice (Shape, CV amt, Level); ciclos 15.2. Escrito con `make_nme_data.py --layer` (el `vca`/`hold` del
  `fold-display` de StrikeFold, que la rama `next` de G1-Mods aún no tiene, se dejó como estaba);
  `check_nme_data.py` de G1-Mods contra esta capa: ok.
- G1-Mods, Claude: **la pantalla de StrikeFold dibuja su VCA**: `fold-display` toma `vca` y `hold` (StrikeFold: 0.3 y 3); por debajo de 0.3 de Fold solo baja el nivel (en 0, silencio), luego pliega, y la cima se aplana como en el sonido. Fold sigue igual.
- **Capa: Follow** (2026-12-15, zombieFredrik con Claude; G1-Mods `follow`): un módulo nuevo de G1-Mods, frame8
  variante 43, en Oscillator (mods): un glide sobre una línea master. Mst (master-slave) y CV (control) de entrada, Mst
  de salida (como el Slv de un MasterOsc); Follow (127 al instante, de 126 a 0 de 1 ms a 1.45 s) y CV amt, con su morph.
  Panel por las reglas de la casa: Mst a la izquierda, CV junto a su Amt, Follow como mando grande (29), la flecha y
  Mst a la derecha; alto 3 filas. Ciclos 8.8. Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods
  contra esta capa.
- **Arreglo: un cambio sin ACK ya no adelanta a un NewModule en cola** (2026-12-15, zombieFredrik con Claude): un parche
  construido paso a paso por el puente MCP (create_patch, add_module x12, connect_cable, set_parameter) sonaba con otros
  valores de los que mostraba NME. NewModule y los cables esperan en la cola el ACK del anterior, pero un cambio de
  parámetro salía al instante: en el flujo grabado del PC Port del emulador, 24 cambios de ocho módulos llegaron antes que
  su NewModule; el OS descarta un cambio para un módulo que aún no tiene y el NewModule lo creaba con sus valores por
  defecto (en el banco: 18 palabras de DSP distintas de la subida entera, entre ellas el OnOff encendido y los 16 pasos del
  secuenciador a 0; con los cambios después de sus módulos, 0). Ahora todo cambio que el sintetizador no confirma
  (parámetro, foco, asignación de knob, de controlador o de morph, nombre del patch) espera detrás de los cambios en cola, en
  orden, con el pid al día; sin nada en cola sale enseguida, como antes. Un mismo parámetro en cola se reemplaza por su
  último valor. Prueba nueva en `test_midi_lifecycle.cpp` (falla sin el arreglo).
- **Capa: Fold y StrikeFold con un CV en Symm** (2026-12-15, zombieFredrik con Claude; G1-Mods `shape`): cada uno gana
  una entrada Symm CV (bipolar) y su cantidad, Symm amt, en una fila de abajo con el CV de Fold (paneles de 5 filas);
  el recorrido de Symm es ahora una vuelta entera del plegado (0 a 4), y el `fold-display` lo dibuja así
  (`symm * 127 / 32` en vez de `symm / 2`). El LED de Strike sigue en su sitio.
- **Capa: el DirtySpike** (2026-12-15, zombieFredrik con Claude; G1-Mods `shape`): un módulo nuevo de G1-Mods, frame8
  variante 42, un modelador de onda en la categoría Audio (mods): de un seno a un pico fino (Shape 64) y a un triángulo
  sucio con una muesca en cada punta (127). In y CV de entrada, Out de salida; Shape, CV amt y Level. Escrito con
  `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra esta capa: ok.
- G1-Mods, Claude: **capa: el LED de Strike en el panel de StrikeFold** (el OS lo manda; sin él, los LED de los módulos después de StrikeFold salían corridos uno: un AD-Env parpadeaba sin nada en su entrada).
- **Capa: el TZFM con Sync (hard) y el PLL** (2026-12-15, zombieFredrik con Claude; G1-Mods `tzfm-complex`): el TZFM
  se queda con sus cinco parámetros y gana solo una entrada Sync (audio, arriba a la izquierda): Lag y Sync off/hard/soft
  de la entrada anterior se quitan (un portamento antes y un plegador después son bloques del G1). Nuevo el **PLL**
  (frame8 variante 41, Oscillator (mods)): In (audio) y CV (control) de entrada, Mst de salida (master-slave, como el
  Slv de un MasterOsc), Rate y un LED de enganche; alto 3 filas. Ciclos: TZFM 13.0 → 8.8, PLL 13.4 (con su filtro de banda, el commit siguiente de G1-Mods). Escrito con
  `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra esta capa.
- **Capa: Lag y Sync en el TZFM** (2026-12-15, zombieFredrik con Claude; G1-Mods `tzfm-complex`): el TZFM (frame8
  variante 2) es ahora el portador de un oscilador complejo: una entrada Sync (audio), Lag (0-127, un retardo de la
  altura que llega por Master; 0 la sigue al instante) y Sync (Off, Hard, Soft, tres botones en vertical junto a la
  entrada), parámetros 6 y 7 del frame con su morph; los cinco de antes no cambian de sitio. Ciclos 11.1 → 13.0.
  Escrito con `make_nme_data.py --layer`.
- G1-Mods, Claude: **quitar un parámetro de su grupo de morph se lo dice al sintetizador** (MorphAssignment con morph 4): antes el editor lo quitaba solo en su lado y el sintetizador seguía haciendo morph del parámetro (Fredrik en G1-Emu, 2026-12-15).
- G1-Mods, Claude: **tests de los frames al día**: desde abd099c (2026-12-12) el parámetro 4 de Fold es un interruptor (0-1); dos casos de `test_escape_frames` aún esperaban 127 y escribían 90 en él (el valor se recorta, el volcado no cambia de anchura). Solo el test cambia.
- **Capa: el Slope** (2026-12-15, zombieFredrik con Claude; G1-Mods `slope` 9ad30e2): un módulo nuevo de G1-Mods,
  frame8 variante 40, un generador de pendientes (slew, envolvente y LFO) en la categoría Envelope (mods): In, Trig
  y Both de entrada, Out, EOR y EOC de salida, Rise, Fall, Shape (mostrado como -64..63), Mode (Once, Hold, Cycle)
  y Level, un LED. Escrito con `make_nme_data.py --layer`; `check_nme_data.py` de G1-Mods contra esta capa: ok.
- **Capa: Cartesian, Off (Skip o Wait)** (2026-12-15, zombieFredrik con Claude; G1-Mods `cartesian` 03b13c6): un parámetro nuevo, 34 Off: Skip salta las celdas apagadas, como antes; Wait pasa por todas, y en una apagada no hay gate (un silencio) y Out se queda en la última encendida. En el panel, dos botones Skip/Wait con la etiqueta Off arriba. Escrito con `make_nme_data.py --layer`.
- **Capa: Cartesian con un solo control, Path** (2026-12-15, zombieFredrik con Claude; G1-Mods `cartesian` 957551c): ya no hay Mode; Path va de 0 a 16: 0 es XY (Clk X por la fila, Clk Y por la columna), 1 a 16 los dieciséis caminos. El selector Path empieza por XY; los botones de Mode desaparecen. Parámetros: 32 Path, 33 Range. Escrito con `make_nme_data.py --layer`.
- G1-Mods, zombieFredrik, Claude: **botón con `led-step`**: un botón que se enciende en rojo mientras el medidor de pasos del módulo está en su paso; el interruptor de una celda de secuenciador hace también de LED de paso (Cartesian). El módulo pide su par de medidores aunque no tenga led-array.
- G1-Mods, zombieFredrik, Claude: **led-array con `first`**: el paso que muestra su primer LED, para que varios led-arrays (una fila, o un LED cada uno) compartan los pasos de un secuenciador por el panel. Cartesian lo usa: un LED junto a cada celda; sus modos se llaman XY y Path.
- **Capa: Cartesian, un módulo nuevo de G1-Mods** (2026-12-15, zombieFredrik con Claude; G1-Mods rama
  `cartesian`): un secuenciador cartesiano de 4 x 4 (frame40, subtipo 4). Dieciséis valores con un interruptor
  cada uno que salta su celda; Mode Cartesian (Clk X por la fila, Clk Y por la columna) o Snake (Clk X por uno
  de dieciséis caminos, Clk Y al siguiente camino); Rst, Out, Gate, X, Y, Path y Range; los LED de paso llevan
  la celda. Panel con las mismas reglas que los demás: la rejilla de 4 x 4 con el interruptor junto a cada
  perilla, Path como selector con los nombres de los caminos. Escrito con `make_nme_data.py --layer`.
- **Capa: los ciclos del Monk de R6** (2026-12-14, zombieFredrik con Claude; G1-Mods `next` 60c7b58): Breath vuelve a sus dos resonadores agudos, sin ruido; los ciclos vuelven a los de antes de R5.
- **Capa: ciclos y memoria de R5** (2026-12-14, zombieFredrik con Claude; G1-Mods `next` 26c46c6): Fold 14.1 → 13.2,
  StrikeFold 23.9 → 20.5, Monk 19.8 → 19.2 y Hat9 14.5 → 14.3 ciclos; el banco del Hat9 pasa de X a Y
  (X 3.2 %, Y 86.6 %; antes la capa decía X 0.25 %, un error). Escrito con `make_nme_data.py --layer`.
- **Presets de fábrica desde los datos del módulo** (2026-12-14, zombieFredrik con Claude; G1-Mods `r5-panel`):
  la entrada de un módulo en los datos puede llevar `<preset name="..." values="..."/>` (un valor por
  parámetro, en el orden de sus índices); `ModuleDescriptions` los lee y el editor los registra como presets
  de fábrica del tipo, en el Inspector, junto a los del DrumSynth. El Op4 de G1-Mods (40 parámetros) trae cinco
  (E.Piano, Brass, Bell, Bass, Drawbars), escritos por G1-Mods desde sus propios patches. Comprobado: los
  tests nuevos en `test_mods_categories.cpp` y, en el modo de capturas, un Op4 con Brass recuperado lleva sus
  40 valores.
- **`fmtTripleInterval`: los intervalos del Triple** (2026-12-14, zombieFredrik con Claude): Int2 e Int3 del
  Triple de G1-Mods se leen en semitonos con el nombre del intervalo cuando es un semitono entero ("+7 5th",
  "-12 Oct", "0 Uni"), y como número cuando no ("+0.03"), con una copia de la tabla de 65 intervalos del módulo
  (G1-Mods comprueba que es la misma). La capa trae un display junto a cada perilla, y la etiqueta PosMod en
  el Wave.

- **Capa: el Rho de Lorenz se desliza** (2026-12-14, zombieFredrik con Claude; G1-Mods `next`): en el Key el
  Rho hacía ruido de cremallera; ahora el DSP lo lleva a su valor en 5 ms. La capa sólo cambia los ciclos
  de Lorenz, 10.5 -> 11.5.
- **Capa: Lorenz, un módulo nuevo de G1-Mods** (2026-12-12, zombieFredrik con Claude; G1-Mods rama
  `lorenz`): el atractor de Lorenz, tres salidas caóticas (X, Y, Z), Rate, Rho, Sigma, Level y un LED en
  el ala de X. Panel con las mismas reglas que los demás.

- **Capa: nuestros paneles de G1-Mods como los de Clavia, y doce LEDs** (2026-12-12, zombieFredrik con
  Claude). Todos los nuestros menos Level, Bits, 8Counter, Divider y Op4 (G1-Mods `room` 2c917bf); los
  módulos de Animatek no cambian aquí (la misma propuesta para ellos va aparte, rama `animatek-panels`).
  Osciladores como CSaw y Chip, cuentas con display y ◀▶, modos como filas de botones (iconos de Clavia
  donde caben), sin texto descriptivo; alturas nuevas para CZ, Organ, ChipArp, Lucy y otros. LEDs nuevos
  en Lucy, Organ, las seis baterías, Speak, StrikeFold y LPG (`ledControlOut`, `ledGateIn`,
  `ledTriggerIn`), comprobados en G1-Emu por `tests/check_leds.py` de G1-Mods. Mirado en el modo de
  capturas de NME junto a los paneles de Clavia.

- **`fold-display`, la curva del Fold** (2026-12-12, zombieFredrik con Claude). Un nuevo display para el Fold y
  el StrikeFold de G1-Mods (`room` 43a9755): un periodo de un seno a través del módulo tal como lo hace su
  código DSP (la ganancia 1 + 15 Fold, Symm / 2, el plegado con las puntas redondeadas o, con Mode 1, el
  wrap, y sin la continua que quita su bloqueador de DC), con el seno de entrada detrás, tenue. Sus
  subelementos `<fold>`, `<symmetry>` y `<mode>` (dos nuevos en `ThemeData`). Comprobado en el modo de
  capturas de NME con ambos modos junto al WaveWrap de Clavia; la capa lleva los paneles nuevos de los dos.

- **Tres iconos de onda nuevos** (2026-12-12, zombieFredrik con Claude). `wf_steps` (una onda en escalones, el
  canal de onda de la Game Boy), `wf_pulse_saw` y `wf_pulse_tri` (las ondas combinadas del SID: la sierra o el
  triángulo mientras el pulso está alto, abajo después), dibujados como los demás en `drawButtonIcon`: el mismo
  rectángulo y un trazo de 1 px. Los usa la fila de ondas de Chip en la capa (G1-Mods `room` 07c6453). Comprobado
  en el modo de capturas de NME, junto a los iconos de Clavia.

- **La capa: Chip, CSaw y Fold con paneles como los de Clavia** (2026-12-12, zombieFredrik con Claude). Chip y
  CSaw como los osciladores esclavos (OscSlvA, OscA): Mst a la izquierda, el valor de Pitch en un display junto a
  un mando grande, Fine con su punto de reinicio, cada entrada CV junto al mando que mueve, Out en el borde
  derecho; las ocho ondas de Chip son una fila de botones (NES · GB y SID) donde eran un mando. Fold como
  WaveWrap: la CV y su cantidad, el mando grande, Symm y Level, In -> Out. Pitch y Fine muestran -64..63
  (value-64). Alturas: Chip 5 filas, CSaw 5, Fold 3. También la carga de CSaw tras su corrección (132 ciclos).
  Escrita desde la rama `room` de G1-Mods (14ee2a2). `tests/check_nme_data.py` de G1-Mods: OK.

- **La capa: Lucy es una pista por módulo** (2026-12-11, zombieFredrik con Claude). Lucy pasa del frame40
  (subtipo 3, retirado) al frame16 (subtipo 3): una pista con Clk y Rst, una salida y diez mandos (Rate, Wave,
  Width, Phase, Swing, Steps, Fill, Rot, Prob, Loop); se ponen tantas como se quiera en un reloj. Wave es una fila
  de ocho botones (Gate, Down, Up, Tri, Sine, Rnd, Chs, Gld). Su carga, 3,3 % de un DSP (6 % antes de repartir su trabajo en ocho turnos). Escrita desde la rama
  `room` de G1-Mods: `data/mods-modules.xml`, `data/mods-theme.xml`. `tests/check_nme_data.py` de G1-Mods: OK.

- **La capa: las cargas de ocho módulos tras reescribirlos** (2026-12-11, zombieFredrik con Claude). Ocho
  módulos de G1-Mods se reescribieron para que su muestra más cara cueste menos ciclos; aquí solo cambia la
  cifra de carga de cada uno (% de un DSP): Acid 45,9 a 22,5; Triple 78,4 a 25,8; Circles 74,7 a 28,1; CZ
  40,2 a 21,1; LPG 37,0 a 14,2; Swarm 36,1 a 19,9; CSaw 31,7 a 19,3; Chip 32,4 a 15,3. Escrita desde la rama `room` de G1-Mods: `data/mods-modules.xml`. `tests/check_nme_data.py` de G1-Mods vuelve a dar OK. Local.

- **La capa: Lucy sigue un reloj** (2026-12-11, zombieFredrik con Claude). Lucy ya no tiene tempo propio:
  una entrada Clk (la primera) junto a Rst, y el mando Pulses en lugar de Tempo (cuántos pulsos del reloj
  son un tiempo: 1 a 96; 24 para la primera salida del ClkGen y un reloj MIDI). Su carga, 11 % de un DSP.
  KnobCV: solo su cifra de carga. Escrita desde la rama `room` de G1-Mods: `data/mods-modules.xml` y
  `data/mods-theme.xml`. Local.

- **La capa: KnobCV** (2026-12-11, zombieFredrik con Claude). Un módulo nuevo de G1-Mods, un prototipo
  (la variante 38 de frame8): un CV que gira un mando. El parámetro al que está asignado el mando del
  panel elegido en Knob sigue a In alrededor del valor que tiene, en la proporción Amount. Escrita desde
  la rama `room` de G1-Mods: `data/mods-modules.xml` y `data/mods-theme.xml`. Local.

- **La capa: la carga de Lucy, 9,1 %** (2026-12-11, zombieFredrik con Claude). Rnd tiene su propia tirada
  (antes compartía la de Prob y perdía la parte alta de su rango) y mantiene su valor en los pasos que no
  suenan: 247 ciclos en el tick más caro. Solo el atributo `cycles` de Lucy en `data/mods-modules.xml`.
  Local.

- **La capa: la carga de Lucy, 8,8 %** (2026-12-11, zombieFredrik con Claude). Chaos y Glide mantienen
  su valor en los pasos que no suenan (el caos avanza solo cuando el paso suena): 239 ciclos en el tick
  más caro. Solo el atributo `cycles` de Lucy en `data/mods-modules.xml`. Local.

- **La capa: Lucy con caos** (2026-12-11, zombieFredrik con Claude). Lucy tiene dos formas más, Chaos
  y Glide (un mapa logístico por canal, un paso en cada paso; Width es cuánto caos), así que Wave llega
  a 7 en sus cuatro canales, y su carga es 8,7 % de un DSP (236 ciclos en el tick más caro). Solo
  `data/mods-modules.xml`, escrita desde la rama `room` de G1-Mods. Local.

- **La capa: la carga de Lucy, 8 % de un DSP** (2026-12-11, zombieFredrik con Claude). Lucy pasó de 416
  a 220 ciclos por tick (un canal por tick; la forma elegida con un salto por registro), y la capa lleva
  su cifra nueva. Solo el atributo `cycles` de Lucy en `data/mods-modules.xml`. Local.

- **La capa: Lucy con Loop, Sine y las salidas a la derecha** (2026-12-11, zombieFredrik con Claude).
  Escrita otra vez desde la rama `room` de G1-Mods: Lucy tiene un mando nuevo, Loop (las tiradas de
  dados se repiten en cada vuelta del patrón), la forma Sine en lugar de Hump, y sus cuatro salidas a
  la derecha de cada fila (petición de Fredrik: las salidas abajo o a la derecha, no a la izquierda).
  Solo `data/mods-modules.xml` y `data/mods-theme.xml`. El panel, visto en la pasada de fotos. Local.

- **La capa: Lucy, cuatro canales de reloj** (2026-12-11, zombieFredrik con Claude). Escrita otra vez con
  `make_nme_data.py --layer` desde la rama `room` de G1-Mods, que tiene otro módulo nuevo, un prototipo:
  Lucy (variante 3 de frame40, «Lucy's Gym»), cuatro canales sobre un tempo, cada uno con Rate, Wave,
  Width, Phase, Swing, un patrón euclidiano (Steps, Fill, Rot) y Prob; Tempo y Run; entrada Rst y cuatro
  salidas. Solo `data/mods-modules.xml` y `data/mods-theme.xml`. El panel, visto en la pasada de fotos.
  Local.

- **La capa: Op4, una voz de cuatro operadores** (2026-12-11, zombieFredrik con Claude). Escrita otra
  vez con `make_nme_data.py --layer` desde la rama `room` de G1-Mods, que tiene un módulo nuevo:
  Op4 (variante 2 de frame40), síntesis FM de cuatro operadores con ocho algoritmos, una fila de
  nueve mandos por operador (Ratio, Fine, Detune, Level, Attack, Decay, Sustain, Release,
  Velocity), Algorithm, Feedback, Bright y Level; entradas Master, Gate, Vel, Bright y una por
  operador, salidas Out y Out 3. Solo `data/mods-modules.xml` y `data/mods-theme.xml`. El panel,
  visto en la pasada de fotos (`NME_SNAPSHOT_OFFLINE=1`). Local.

- **La capa: la carga de cada módulo con el margen de ciclos** (2026-12-10, zombieFredrik con
  Claude). Escrita otra vez con `make_nme_data.py --layer` desde la rama `room` de G1-Mods, que
  ahora declara al OS los ciclos de cada módulo con un 15 % de margen (y la Reverb pasa de 150 a
  161): 44 líneas de `data/mods-modules.xml`, solo el atributo `cycles`. Las cifras son las que
  lleva la imagen 10 de la rama. Local, sin reconstruir la app todavía.

- **`NME_SNAPSHOT_OFFLINE=1`: las fotos sin abrir ningún puerto MIDI** (2026-12-10, zombieFredrik con
  Claude). La pasada de fotos (`NME_SNAPSHOT_DIR`) se conectaba sola al sinte recordado, y el patch de
  su slot sustituía al de `NME_SNAPSHOT_PATCH`: las fotos enseñaban el sinte, no el patch pedido. Con
  la variable no se llama a `attemptAutoConnect`. Y **la capa escrita otra vez** desde la rama `room`
  de G1-Mods: las filas de arriba de doce paneles de zombieFredrik ya no pisan el nombre del módulo
  (solo `data/mods-theme.xml`). Visto en las fotos, antes y después. Local.

- **La capa: los nombres largos de los módulos de zombieFredrik terminan en «(G1M-zF)»**
  (2026-12-10, zombieFredrik con Claude). Escrita otra vez con `make_nme_data.py --layer` desde la
  rama `room` de G1-Mods: 31 líneas de `data/mods-modules.xml`, solo nombres largos. Local.

- **El formateador «value+N» / «value-N» vale para cualquier N** (2026-12-10, zombieFredrik con
  Claude). `ValueFormatters::format` solo reconocía dos textos, «value+1» y «value-64»; cualquier
  otro caía al valor en crudo. Los módulos de la capa dicen «value+2» (Steps de ChipArp: 0..2 son
  2..4 notas) y «value+3», y el editor mostraba 0-2. Ahora se lee el signo y el número. Probado:
  seis comprobaciones nuevas en `tests/test_seq_note_names.cpp`; `nme_tests` 252 de 254 (los dos
  que fallan son de antes y de macOS: un puerto MIDI que el sistema no da y «Ctrl» frente a «Cmd»).

- **Una subida completa lleva los valores custom de cada módulo, no los del que tuvo su índice**
  (2026-12-09, zombieFredrik con Claude). `PatchSerializer::serializeCustomDump` tomaba, para cada
  módulo, la entrada con la que se leyó el patch (`polyCustomDump`/`commonCustomDump`) si había una
  con su índice, y solo si no, los valores por defecto. Esas entradas van por índice de módulo y un
  índice se reutiliza: se borra un módulo, se añade otro y el nuevo ocupa el hueco. La siguiente
  subida completa (la que sigue a un borrado, por ejemplo) enviaba el módulo nuevo con los valores
  del antiguo, y un valor custom cambiado en el editor salía como se había cargado. En un módulo de
  fábrica es la unidad de frecuencia de OscA; en un marco de escape es qué módulo es: un Monk
  (109 / 32) borrado y un Organ (116 / 2) añadido en su índice, y la subida mandó el Organ como
  subtipo 32 de su marco, que no existe, así que el patch quedó mudo. Ahora salen los parámetros
  custom del propio módulo, como en el `.pch` y en el NewModule (al leer un patch esas entradas ya
  se aplican a los parámetros). Comprobado: caso nuevo en `tests/test_escape_frames.cpp`, que falla
  con el código anterior; la sesión grabada (el `pcport-in.bin` de G1-Emu) reproducida en
  `g1patchtest` deja el patch mudo con el subtipo 32 y suena con el 2.
- **Marcos de escape: los parámetros de una variante viajan con el ancho de su marco** (2026-12-08,
  zombieFredrik con Claude). Una variante puede dar a un parámetro un máximo propio (un selector 0-7:
  el Mode de Chip, las ondas de CZ, la forma de Triple, la fórmula de Byte), pero en un volcado sus
  parámetros son los del marco, de 7 bits cada uno. `PatchSerializer` y `PatchParser` tomaban el ancho
  del máximo de la variante (3 bits para 0-7): el volcado quedaba desalineado y el sinte rechazaba el
  patch con «stream execute error» (Chip, CZ, Triple, Swarm), o lo aceptaba con los valores cambiados
  (Byte). Ahora una variante usa 7 bits, también en los anchos que `MainComponent` da a
  `ParameterEncoder`. No se había visto porque el banco de pruebas de G1-Mods estaba compilado contra
  un árbol de NME sin variantes, que enviaba el marco tal cual. Comprobado: caso nuevo en
  `tests/test_escape_frames.cpp` (el volcado de Chip es el de otra variante del mismo marco con los
  mismos valores, y vuelve con su Mode); `g1patchtest` compilado contra este árbol, donde cinco
  pruebas de módulos de G1-Mods fallaban y ahora pasan; y con NME y G1-Emu, `chip.pch` subido desde
  el editor.
- **Marcos de escape de G1-Mods: más módulos que los 128 números de tipo** (2026-12-07, zombieFredrik
  con Claude). Un marco es un número de tipo que contiene muchos módulos; cuál es cada instancia lo
  dice su valor custom 0, el subtipo (G1-Mods, NOTES.md, «More than 128 types»). Aquí cada uno es un
  módulo propio, una variante: con su índice (marco × 1000 + subtipo, que ningún patch lleva), su
  panel y su nombre, y el tipo del marco allí donde un tipo sale del editor. `ModuleDescriptor`:
  `frame`, `subtype` y `wireType()`; `ModuleDescriptions::getVariant`; `role="frame"` deja el marco
  fuera de la barra de módulos. Hacia el sinte y al `.pch` va el tipo del marco (`PatchSerializer`,
  `PchFileIO`, `PatchSynchronizer`: el NewModule ya llevaba los valores custom, así que el subtipo
  viaja en el mismo paquete). Al leer, del sinte o de un fichero, se lee una vez para conocer los
  subtipos y otra con las variantes en su sitio (`ModuleVariants.h`): el volcado de módulos llega
  antes que los valores custom. La descripción de una variante trae los parámetros del marco (los
  suyos primero, el resto sin usar) y un parámetro custom, el subtipo, de modo que sus volcados son
  los del marco tal cual. `data/mods-modules.xml` y `mods-theme.xml`: el marco 109 (Frame8) con las
  variantes Fold y TZFM, escritos por `make_nme_data.py` de G1-Mods. Verificado: `nme_tests`
  (`test_escape_frames.cpp`: el marco y sus variantes; una variante va al sinte como su marco y
  vuelve como ella misma, con parámetros y cables; en un `.pch` es el tipo del marco y el subtipo;
  un subtipo desconocido deja el marco), 250 de 252 casos (los dos que fallan en macOS fallan
  igual sin el cambio: `test_midi_lifecycle`, `test_shortcut_table`); la aplicación compila; y con
  el banco de G1-Emu (`g1patchtest`) enlazado contra este árbol y un OS de G1-Mods con el marco:
  `frame8/both.pch` leído, enviado y sonando (−43,4 y −54,1 dBFS), y una variante añadida en vivo
  por su índice deja el código de TZFM en el DSP, mientras que el marco solo no. Sin probar:
  morphs y mandos sobre una variante, un G1 real.

- **A un sinte con G1-Mods se le piden también sus valores custom** (2026-12-07, zombieFredrik con
  Claude). Las 13 peticiones GetPatch de un editor no los incluyen: eran cosa del editor. Con los
  marcos de escape el valor custom 0 de un módulo dice qué módulo es, y al leer un patch del sinte
  las variantes volvían como el marco vacío. El OS responde a `$4F` (con el byte de área, como los
  nombres) con un CustomDump: `GetPatchMessage::PolyCustom` y `CommonCustom`, pedidos después de
  las 13 solo si el sinte dice 3.09 (`totalSections` 13 o 15). Un CustomDump que llega cuando los
  nombres ya han llegado es la respuesta a esa petición; delante de un NameDump sigue siendo la de
  los nombres. Verificado en la aplicación contra G1-Emu con un OS de G1-Mods, por el puente MCP:
  un patch hecho en el editor con OscA, Fold, MasterOsc, TZFM y 2Output, cableado y con mandos
  movidos; antes del cambio, al leerlo del sinte, Fold y TZFM volvían como Frame8 con custom 0;
  después, cerrando y abriendo NME, vuelven como Fold (109001, custom 1) y TZFM (109002, custom 2)
  con sus parámetros y sus 5 cables. `nme_tests`: 250 de 252, como antes. La ventana no se ha
  visto (sin permiso de captura de pantalla en esta máquina): lo que se ha comprobado es el modelo
  que la aplicación tiene, por el puente.

## 0.29.0 — 2026-12-04

La 0.28.0 no llegó a publicarse: la 0.29.0 lleva sus cambios y los nuevos (notas en
`docs/releases/RELEASE_NOTES_0.29.0.md`).

- **Knob Floater, Mutator y Keyboard Floater, redimensionables** (2026-12-04, Claude). Se
  arrastran por la esquina y el panel entero se escala en proporción (mandos y texto), del 60 % al
  150 % de su tamaño; la altura sigue al ancho para que no se deforme. `ScaledFloater.h`. Patch
  Notes ya lo era. El tamaño no se guarda entre sesiones, como tampoco la posición. Captura nueva
  `knob-floater-small.png` (al 60 %).

- **Tema nuevo «Mono»** (2026-12-04, Claude): negro, blanco y grises con un solo azul (#2C7FFF)
  para lo que está encendido o elegido, siguiendo el estilo del plugin que se hace con Antonio
  Blanca (fondo casi negro, líneas finas, rellenos gris claro #CFCBC8), con azul donde ese lleva
  verde. Módulos sin colores propios, con un borde gris tenue (#333333) para que se separen del fondo; cables y conectores en grises y azul (audio blanco, control
  azul, lógica gris); gráficas, LEDs, medidores y morph en grises y azul; Flat knobs al elegirlo.
  Campo `jacksFromTheme` en `ColorScheme` (solo Mono: conectores con los colores de cable del tema
  en vez de los fijos del G1). Exportado como `mono.json` a `nme-themes`, con `animatek`/`mono` en
  la lista de nombres oficiales de `build_index.py` e `index.json` regenerado.
- **Los colores de morph y de cables fuera del lienzo siguen al tema** (2026-12-04, Claude): los
  diales de morph y los filtros de cables de la cabecera y las macros del inspector tenían los
  colores del editor Java fijos; ahora toman los del tema en uso (`ColorScheme::shown()`), igual
  que el lienzo. Las luces del Knob panel usan el LED del tema (`ledStep`); en Nord Classic, azul.
  El corazón y el botón de Patreon, en el color de acento del tema en vez de rojo y naranja.

- **Menú del botón derecho de un parámetro, rediseñado** (2026-12-04, Claude). Título como el de la
  ayuda de módulo: el parámetro en negrita con mayúscula inicial («Rate»), el módulo en gris a la
  derecha y una línea debajo; alineado con las opciones. Los menús ya no reservan una columna
  vacía a la izquierda (empujaba todas las palabras): las marcas de activado van a la derecha,
  junto al atajo. Captura nueva `menu-parameter.png`; las de menús cogían a veces un flotante en vez
  del menú (ahora la ventana más reciente).
- **Módulos excluidos del Mutator, con un marco discreto** (2026-12-04, Claude): una línea fina en
  el color del texto del módulo, en vez del marco rojo de 2 px. Manual actualizado.

- **Nord Classic en azul, sin dorado ni verde** (2026-12-04, Claude). El acento pasa del ámbar
  oscuro al azul de los botones pulsados del original (#2862B2): slot activo, sinte, selección del
  navegador de patches, Mutator, casillas. Conectado, LEDs de slot y barras de carga usan un azul
  más claro (#4A7FD0) en vez de verde. Las barras de carga (PVA/E y la de cada sinte) toman ahora
  sus colores del tema (éxito → aviso → rojo) en vez de un verde fijo, y se dibujan como contorno
  con el relleno dentro, para que no tape el borde. `AppLookAndFeel::loadColour/drawLoadMeter`.

- **Nord Classic, más cerca del editor original** (2026-12-04, Claude). Colores medidos sobre una
  captura del editor de Clavia (sin copiar nada de su código ni de su arte): gráficas de envolvente,
  filtro y clip en verde azulado #008080 con la curva verde pálido (o verde vivo en clip/overdrive);
  botones de módulo sin pulsar en #A5A5A5 y pulsados en azul pálido #C6CCDE con letra azul #2862B2
  (antes salían rosas, de saturar un gris); cuadros de grupo (OSC, Noise Filter) solo con su borde;
  mandos en #999999; sin rejilla sobre el lienzo. Elegirlo apaga Flat knobs, como el original.
  Campos nuevos `buttonOff`, `buttonOn` y `groupBoxFill` en `ColorScheme` (fuera de los archivos de
  tema: los toman del tema base). En `nme-themes`, `nord-classic.json` regenerado.
- **La ventana de Temas sigue al tema** (2026-12-04, Claude). Tenía su propia paleta oscura fija;
  ahora copia la del tema en uso al abrirse y se vuelve a abrir (misma página y sitio) al elegir
  otro. Mientras se editan colores en Colours no cambia, que era la razón de la paleta fija.
  `ThemesLook::follow`. La página elegida de su barra lateral y la de Atajos, con un velo en vez de
  la caja gris; las teclas de Atajos, con contorno fino. La zona SYNTHS (A B C D y el nombre del
  sinte) también pasa a contorno fino.

- **Botones − / + más discretos** (2026-12-04, Claude). Los de las cajas de número (Voices, Vel Lo,
  BPM, Master Tune...) son ahora solo el signo, fino y sin contorno, con un velo suave bajo el ratón;
  el área de clic no cambia. `StepButton` en `AppLookAndFeel.h` (`createSliderButton`), para toda la
  app. Capturas revisadas en Animatek y Nord Classic.

- **Contorno fino en toda la app** (2026-12-04, Claude). Lo que estrenó Editor Options pasa a
  `AppLookAndFeel` y llega a todas las ventanas: botones, selectores, campos de texto y cajas de
  número sin relleno, con un contorno fino (más tenue en reposo, entero con el ratón). Los botones
  principales (OK, Save, Start, Install, Donate) y los encendidos van en contorno y velo del color de
  acento; el texto de los botones, siempre en el color principal. Las casillas sin marcar, solo el
  contorno. Fuera del LookAndFeel, a mano: la barra de arriba (nombre del patch, Voices, Store, S,
  snapshots 1-8, MUTATOR, donación), los chips de módulos y ABCD, las casillas del Mutator (Temporary
  storage, Variations) y Restore Defaults de los atajos. Los mandos del Mutator y del Knob Floater
  heredan el LookAndFeel de la app. `CornerLook.h` desaparece. Capturas de todas las ventanas revisadas
  en Dark, Nord Classic y Animatek.

- **UI size: máximo 200 % y nunca más grande que la pantalla** (2026-12-04, Claude). A 300 % la
  ventana de Opciones no cabía y no había forma de volver a un tamaño menor. La lista queda en
  100-200 %; un 250 % o 300 % guardado se carga como 200 %, y la escala se recorta a lo que deja ver
  Opciones entera en la pantalla principal (en 1920×1080, 154 %). El log dice la escala en uso
  (`[UI] Interface scale`). Probado con unos ajustes que guardaban 300 %: arranca a 1.54.

- **Botón Apply en Editor Options** (2026-12-04, Claude). Aplica los ajustes (tema, tamaño, cables,
  mandos...) sin cerrar la ventana; OK aplica y cierra, Cancel cierra. Si el tema elegido trae su
  estilo de render (Animatek enciende Flat knobs), los interruptores de la ventana lo muestran tras
  Apply. Cancel devuelve la opacidad de cables a la del último Apply, no a la de apertura.
  `EditorOptionsDialog.*`, `MainComponent.cpp`. Captura de la ventana revisada.
- **Editor Options sin cajas de colores** (2026-12-04, Claude). Selectores, botones (Apply, OK,
  Cancel, Browse, Copy) y campos sin relleno: el fondo de la ventana se ve a través y un contorno fino
  en el gris del texto secundario marca el control (entero con el ratón encima). Primero fueron cuatro
  esquinas `[ ]`, pero con los botones juntos se leían como corchetes. Se
  leen igual en temas oscuros y en Nord Classic, donde los selectores negros quedaban mal. La página
  elegida de la barra lateral lleva un velo suave en vez de la caja gris. `CornerLook.h` (nuevo),
  `EditorOptionsDialog.*`. Capturas revisadas en Dark, Nord Classic y Animatek.
- **Duplicate pone la copia debajo del original** (2026-12-04, Claude). En la misma columna, justo
  debajo; si ahí hay algo, en el primer hueco libre más abajo donde quepa el bloque entero, sin
  empujar nada. Solo si la columna no tiene hueco hasta la fila 128 vuelve a lo de antes (una
  columna a la derecha y dos filas abajo, empujando). `duplicateRowOffset` en
  `model/ModulePlacement.h`, 7 tests nuevos.
- **El tema «Animatek Rack» pasa a llamarse «Animatek» y sigue al tema de Bitwig** (2026-12-04,
  Claude). Paleta de `Bitwig-Mods/themes/animatek`: pizarras de #0D0F13 a #33384A, texto #E2E8F0,
  azul de marca #2C7FFF como acento, ámbar en el morph, cian en las pantallas. El nombre viejo se
  sigue entendiendo: un ajuste o un archivo de tema que diga «Animatek Rack» abre «Animatek», y un
  archivo oficial viejo no vuelve como tema de usuario. `ThemeRegistry::currentName`. Tests nuevos;
  pasan normales y con ASan/UBSan; probado con unos ajustes que guardaban «Animatek Rack».
  En `nme-themes`: `animatek.json` sustituye a `animatek-rack.json`.

### Lo que iba a ser la 0.28.0

- **Manual en español: cómo cambiar un atajo** (2026-12-04, Claude). `manual/es/07-shortcuts.md`
  recoge la sección nueva del manual en inglés.
- **Prioridad al teclado musical con Caps Lock** (#127). Las teclas de notas y octava
  llegan al teclado antes que a los atajos del Patch Mutator y del lienzo.
- **Etiquetas completas en las capas del patch** (#128). Los indicadores de MIDI CC,
  asignaciones, valores y coste usan la medición de texto de JUCE 8 con margen adicional.
- **Los atajos de teclado se pueden cambiar** (2026-12-03, Claude; #110, fase 2). En Help >
  Keyboard Shortcuts se hace clic en una tecla y se pulsa la nueva; Esc cancela. Si otra acción ya la
  tiene, la ventana lo dice y ofrece intercambiarlas (Swap / Cancel), así que ninguna acción se queda
  sin tecla. Las filas con dos teclas (Redo, Delete, F3/F10, F4/F11) cambian una a una; la flecha de
  una fila cambiada la devuelve a fábrica y Restore Defaults las devuelve todas. Fijas y sin clic:
  Esc, Enter, Tab, las flechas (también Ctrl+Shift+flechas), +/- sin Ctrl y los gestos; las teclas
  del Mutator van sin Ctrl. Se guardan en los ajustes del usuario (`customShortcuts`, por nombre
  estable de acción: `file.save`...), compartidos por la app y el plugin; al cargarlas se descarta lo
  roto o lo que choque. Los menús, los tooltips del StatusBar y del Mutator, los avisos de estado, el
  lienzo vacío y el diálogo de temas leen la tecla de la tabla en vez de llevarla escrita. La ventana
  pasa a una fila por acción (Copy, Paste, Zoom out, cada slot y cada caja del Mutator, con su nombre)
  y el grupo Sub-window queda como nota. Arreglado de paso: «Ctrl+,» salía como «Ctrl+» en la
  ventana. `ShortcutTable.*`, `ShortcutsDialog.*`, `manual/07-shortcuts.md`. Tests nuevos: nombres
  únicos, tecla libre, intercambio, una de dos teclas, teclas fijas, letras del Mutator, restaurar
  deshaciendo intercambios, ida y vuelta por los ajustes, ajustes rotos y 2000 cambios al azar sin
  dejar ninguna acción sin tecla ni teclas repetidas. Pasan normales y con ASan/UBSan; compilan la app
  y el plugin; capturas de la ventana (escuchando una tecla y ofreciendo el intercambio) revisadas.
  Sin probar a mano con teclado real.
- **Los atajos de teclado, en una tabla** (2026-12-03, Claude; #110, fase 1). Cada atajo es una
  acción con nombre, tecla por defecto, grupo y texto en `source/ui/ShortcutTable.cpp`. Los
  manejadores (`MainComponent::keyPressed`, `handleFloaterShortcut`, el lienzo, los overlays F3-F10
  y el Patch Mutator) preguntan a la tabla qué acción es la tecla y ejecutan solo las que ya
  ejecutaban; la ventana Keyboard Shortcuts y los textos de los menús salen de la misma tabla. Las
  rarezas de X11 (Ctrl+8 como DEL, Ctrl+Shift+1 como «!», el menos del teclado numérico) se leen
  allí. Esc, Enter, flechas, +/- y los gestos son filas fijas, solo documentación; ninguna acción
  queda sin tecla. Nada cambia en pantalla: las 70 filas de la ventana salieron idénticas a la
  lista anterior. Diferencias mínimas: Ctrl/Cmd con un modificador de más (Ctrl+Alt+I…) ya no
  dispara el atajo, C con Caps Lock activo también muestra u oculta los cables, y en macOS
  Cmd+Retroceso ya no abre el Mutator. Tests nuevos (`tests/test_shortcut_table.cpp`): cada acción
  una vez y con tecla, ninguna tecla repetida en el mismo ámbito, Esc/Enter/flechas fijas, alias y
  textos de los menús. Pasan normales y con ASan/UBSan; compilan la app y el plugin.
- **Revisión de Codex (`reviewCODEX.md`) resuelta** (2026-12-03, Claude). Compilan la app, el
  plugin (VST3/CLAP) y los tests, que pasan normales y con ASan/UBSan; sin probar aún en un DAW
  ni con un G1 físico.
  - **Guardar en banco no se queda armado tras una carga rechazada.** Un patch con módulos de
    G1-Mods en un sinte sin ese OS se rechaza antes de nada, con aviso; y una carga rechazada
    retira lo que tenía que seguirla, para que la siguiente (New Patch) no escriba un patch
    distinto en esa posición del banco. `MainComponent::storeSlotPatchToBank`, `ConnectionManager::startUpload`.
  - **Plugin y estado del proyecto (#94).** El editor abierto refresca cada 2 s la copia del
    estado que guarda el procesador, así un DAW que la pide desde otro hilo no guarda una vieja
    o vacía; la copia va bajo lock. Una restauración que llega desde otro hilo se pasa al hilo de
    mensajes con una copia del bloque, y mientras espera no se pisa con el estado viejo.
    `PluginProcessor.*`, `PluginEditor.*`.
  - **Restaurar una sesión vacía las ranuras que no trae**, en vez de dejar el patch anterior para
    que el siguiente guardado lo meta en el proyecto; las ranuras con solo un «Init Patch» vacío
    no se guardan. `MainComponent::restoreSessionState`, `isBlankSessionSlot`.
  - **Sobrescribir un `.pch` sin snapshots borra su `.var` viejo**, que si no volvía con el
    archivo y movía otros módulos. `saveSlotPatchToFile`.
  - **Los valores de Morph de los snapshots cuentan para guardar los extras**: recapturar A o B
    cambiando solo un Morph ya se guarda. La huella de cada snapshot es un hash de todas sus
    entradas (sección, módulo, parámetro, valor) y de los cuatro Morph. `extrasRevision`.
  - **Borrar desde el navegador ya no borra para siempre en silencio**: si la papelera no acepta
    el `.pch` o su `.var`, pregunta antes de borrarlos definitivamente. `PresetBrowserWindow.*`.
  - **El fin de nota del teclado del ordenador va al sinte que recibió el inicio**, aunque se
    cambie de sinte con la tecla pulsada; y **las notas se sueltan al perder la aplicación el
    foco** (X11 no avisa de la tecla soltada en otra ventana). `MainComponent.cpp`, `KeyboardFloaterWindow.cpp`.
  - **Caps Lock en Linux se lee del servidor X** (estado lógico, `XQueryPointer` con libX11
    abierta en tiempo de ejecución), con los LED de `/sys/class/leds` solo si no hay X: las
    sesiones virtuales o remotas no tienen LED. `CapsLock.cpp`.
  - **Shift+Z vuelve a restablecer el zoom** con Caps Lock activado; Z sola baja la octava.
  - **El parche de ALSA de JUCE limita el SysEx sin terminar** a 1 MB, lo descarta si llega otro
    byte de estado (salvo tiempo real) y al desconectarse el emisor del puerto. CMake reaplica el
    parche nuevo sobre un JUCE con el viejo. `packaging/patches/juce-alsa-sysex-reassembly.patch`.

## 0.27.0 — 2026-11-16

- **Release notes for 0.27.0** (2026-11-16, Claude): `docs/releases/RELEASE_NOTES_0.27.0.md`, with
  G1-Emu alpha.31 as the emulator to use. Version 0.27.0 in `CMakeLists.txt` and the README.

- **Caps Lock plays the synth from the computer keyboard** (2026-11-14, Claude; #124, bacizone).
  In the standalone app, with Caps Lock on, the middle letter row is the white keys and the row
  above it the black ones (A W S E D F T G Y H U J K O L P ;, C up to the E of the next octave; `;`
  is `Ñ` on a Spanish layout), and Z/X shift the octave (C1 to C7, shared with the floater's Oct
  buttons, shown on the status bar), the way Bitwig does it. The notes go
  through the Keyboard Floater, so DRONE, REPEAT and its octave apply, and its keys light up when it
  is open; it plays with the floater closed too. Text fields still take what you type. Caps Lock is
  read from the system (`GetKeyState` on Windows, the event source flags on macOS, the keyboard LEDs
  under `/sys/class/leds` on Linux). The floater's keyboard no longer has JUCE's own key mapping,
  which only played while it had the focus and an octave off. In a DAW nothing changes: the host has
  its own computer keyboard. `ComputerKeys.h`, `CapsLock.*`, `KeyboardFloaterWindow.*`,
  `MainComponent.cpp`; the shortcuts dialog and `manual/07-shortcuts.md`. Checked: the tests pass,
  plain and under ASan/UBSan (three new ones for the layout), and Javier played the notes and the
  octave shift in the Release build on Linux.

- **The two EQs have one name each, the original editor's** (2026-11-14, Claude; #126, bacizone asked
  for one name). The EqMid's chip read "EQ Mid" and the right-click menu "Parametric Eq"; the
  EqShelving's "Hi/Lo Shelving EQ" and "Hi and lo shelving eq". The chips now say "Parametric Eq" and
  "Hi and lo shelving eq", as the menu and Clavia's module menu. Checked: the Release build compiles.

- **The Disk tab's BANK view is a list of banks to step into** (2026-11-14, Claude; #125, bacizone).
  BANK listed every backup of every bank in one long list, each named `MM30bank1\patch`. It now
  shows the bank folders under `Banks/` (with how many patches each holds); a double click (or
  Enter) steps into one and lists only its patches, by their own names, with the folder pinned over
  the list. A click on that bar goes one folder up (folders inside folders work), and pressing BANK
  again goes back to the list of banks. Typing in the search still looks through every bank at
  once, as before; the step arrows pass over folders. A right click on a row (Javier) gives
  **Show in folder** (the file manager, on that file; on a bank folder, that folder) and **Delete from
  disk...**, asked first, to the trash where the system has one, with the patch's `.var` beside it.
  `PresetBrowserWindow.*`. Checked by Javier in the Release build: the bank folders, stepping in and
  out, and both menu items work.

- **The EqMid reads "EQ Mid" in the module bar** (2026-11-14, Claude; #126, bacizone). It was always
  in the Filter tab, but its chip read "Center Freq EQ" (Clavia's full name, shortened), so anyone
  looking for EqMid saw only the shelving EQ and took it for missing. "EQ Mid" is the name the
  original editor's help gives it. `ModuleIconBar.cpp` (`chipLabelFor`). Checked: the Release build
  compiles; the Filter tab not yet looked at on screen.

- **The MCP bridge comes with the editor, and an old copy of it is turned down** (2026-11-13, Claude;
  #99, bacizone). `server.py` lived only in the source repository, so people downloaded it once and
  their client kept running that copy long after a fix (the `port` error of #99, fixed in 0.23). The
  editor now carries `server.py` and `pyproject.toml` (BinaryData) and writes them to its data folder
  on every start (`%APPDATA%\AnimatekNME\mcp-bridge`, `~/Library/Application Support/...`,
  `~/.config/...`), and Editor Options gives the command for that copy, with `python` and
  `.venv\Scripts\python.exe` on Windows (it offered `python3` and `.venv/bin/python` there). Every
  request from the script carries a fingerprint of it (FNV-1a over its bytes, CRs left out); one from
  a different copy gets `bridge_mismatch`, with the command to register instead. A request with no
  fingerprint (a script of one's own on the socket) is served as before. `source/mcp/BridgeScript.*`;
  manual chapter 9 (EN, ES) and the bridge README say how. Checked against the running editor: the
  folder is written and identical to the repo's script; the right fingerprint and none are served, a
  wrong one is refused with the message; `get_synth_status` works through the installed copy. Tests:
  `test_bridge_script.cpp`, plain and under ASan/UBSan.

- **The A-B Snapshot is saved with the patch, and travels with a slot set** (2026-11-12, Claude; #119,
  bacizone). Its two ends, the knob or control driving the fader and where the fader was left now live
  in the slot's variations, so they go into the `.var` sidecar, the library's extras and a slot set's
  folder, and each slot keeps its own instead of losing it on every slot switch. The new sections go
  before the variations in the `.var`, where an older NME skips them; unknown sections are skipped
  now too. Tests: `test_var_morph_ab.cpp`.

- **The Constant reads 0 to 64 when unipolar, and flat knobs' arcs start where the value's zero is**
  (2026-11-12, Claude; #122, #123, Nocticore). The Constant's value went by its own formatter alone
  and always read -64..+64; it now reads through its polarity switch (0.0 to 64.0 in halves, as the
  original editor and the synth show) on the module, the hover readout, the inspector and the knob
  floater. A flat knob's arc started from the middle whenever the default was 64, which put ClkGen's
  Rate (and LFO rates, frequencies) there and left NoteQuant's signed range at the minimum: it now
  starts at the zero of a value that reads signed, the middle of pulse width, KBT and bare numbers
  with a centred default, and follows a polarity switch (Constant, LevAdd, LevMult). Tests:
  `test_param_polarity.cpp`.

- **The MCP bridge pins `mcp` below 2** (2026-11-12, Claude; found while checking #99): mcp 2 renamed
  `FastMCP` and the bridge did not start with a fresh install.

- **The builds in the Animatek store too** (2026-11-06, Claude): a one-time purchase of 19 €, updates
  included, besides Patreon. When a new version is out, About shows two items (Patreon and the store),
  both with the red dot; About also has Buy the Builds (Animatek Store). The link is
  `VersionCheck::kStoreUrl` (`animatek.net/products/animatek-nme/`, a SureCart product); README,
  CLAUDE.md and the option's tooltip say so.

- **Release notes for 0.26.0** (2026-11-05, Claude): `docs/releases/RELEASE_NOTES_0.26.0.md`, the
  text of the public release, with G1-Emu alpha.30 as the emulator to use. The synth menu (Rename,
  Release port, Switch to) is marked as tried by Javier.

## 0.26.0 — 2026-11-03

For G1-Emu alpha.29 and many synths at once. A synth's name has a right-click menu (release its port,
release all, put a waiting G1-Emu or a MIDI port on it), a port is kept only for a real synth known
to live there, emulators keep the names given to them, and a Micro Modular shows its one bank.

### Fixed

- **Release all ports, and a quiet synth count** (2026-11-03, Javier). The right-click menu on a
  synth's name has Release all ports: every synth off its port, the emulators set aside so none
  comes back on its own. The slot panel's header says only the count ("1/8"), in the theme's
  secondary colour on the right; "+8 G1-Emu waiting, ports full" in warning colour is gone, and the
  emulators left waiting are in the panel's tooltip and in Switch to. Checked: builds, `nme_tests`
  pass; tried by Javier.
- **Right-click on a synth's name: Rename, Release port, Switch to** (2026-11-03, Javier: with more
  than eight G1-Emu, one waited for good and there was no way to swap it in). Release port
  disconnects the synth and leaves the port free; a G1-Emu released so is set aside (the next look
  does not take it back on its own) and counts as waiting, and a real synth's port stops being
  kept for it. Switch to lists the G1-Emu instances no editor has and the MIDI inputs no port uses
  (with an output of the same name): the chosen one comes onto the port, and an emulator that was
  there is set aside. Checked: builds, `nme_tests` pass; tried by Javier (2026-11-05).
- **An emulator's new name is checked, and sent again when it did not stick** (2026-11-03, Javier:
  opening a project with many synths left some "Modular", now and then). The name was sent once per
  connection and taken as done; sent under a patch id the synth no longer had, it was ignored, and
  the settings coming back put "Modular" again. Now the synth is asked for its settings 2 s later
  and, if the name is not there, the same name is sent again, up to five times. Checked: builds,
  `nme_tests` pass; not yet tried by hand.
- **A port is kept for a real synth only once one is known there** (2026-11-03, Javier: with eight
  G1-Emu open, one waited, "ports full", because Port 1 kept its USB MIDI interface with the G1
  off). Any saved MIDI device that was plugged in kept its port for a synth that might answer, so
  an interface with nothing behind it took a place from the emulators for good. Now a port is kept
  only when a real synth has answered on it (`midiRealSynth`, learnt on connecting through a MIDI
  port that is not G1-Emu's direct link nor its "G1-Emu ... PC Port", and forgotten when the port
  is given another device), whatever the interface is. At start, a saved port with no known synth
  is tried for 5 s and, if nothing answers, closed and left free for the first connection,
  automatic or by hand. Once, the MIDI devices saved by then count as known (they were set by hand
  or connected). Checked: builds, `nme_tests` pass; not yet tried by hand.
- **A Micro Modular shows and offers bank 1 only** (2026-11-03, Javier testing G1-Emu Micro). The
  Micro has one bank of 99 places, and its OS refuses a Store into banks 2-9 (`0D bank 00 00 03`,
  nothing written; found with G1-Emu's `g1storetest`), but the synth browser listed nine banks and
  Store to Bank, Copy and Move offered them all. `ConnectionManager::bankCount()` (1 on a Micro, 9
  on the rack) now drives the browser (`PatchBrowserPanel::setBankCount`), the bank box of the
  location dialog, and Store to Bank's check, which says why. Checked: builds, `nme_tests` pass;
  Javier saw one bank against G1-Emu Micro. Still listing nine: the bank transfer dialog.

## 0.25.0 — 2026-10-29

NME knows the module types of a G1-Mods OS and offers them to a synth that has it. Two views for working
without the panels (Zen and Performance), a lock to open every patch into one slot, a log file for every
run, and the Micro Modular's three knobs.

### Added

- **8Steps' Rnd and Clr** (2026-10-30). A sequencer's Rnd and Clr act on its "steps": the sliders, and the parameters named `seq N, step M`. Parameters named `step N` count too now (`PatchCanvasMouse.cpp`), which is what G1-Mods' 8Steps has, knobs and not sliders. The only other module with parameters of that name, NoteSeqA, has sliders, so nothing changes there. Not clicked: read from the code.

- **The G1-Mods layer, per synth** (2026-10-18, branch `mods-layer`; brought onto 0.23 and the OS update on 2026-10-25, branch `mods-layer-2`; merged into `main` on 2026-10-29, for 0.25). The module types a
  modified OS adds (G1-Mods: FlipFlop, Mix1-1A, 8Steps, Turing Machine, Scale Quantizer,
  8Counter, Mux8-1, Random, Bits, Level, Envelope, Osc String, Note Out, CCOut) live in files of their own,
  `data/mods-modules.xml` and `data/mods-theme.xml`, written by G1-Mods' `make_nme_data.py
  --layer` and loaded on top of Clavia's, which stay byte for byte as they were. They are always
  loaded, so a patch with one opens. **NME knows which synths have them**: G1-Mods' builder
  marks its OS, whose IAm says version **3.09** instead of 3.03 (Clavia never released a 3.09;
  Clavia's editor 3.03 still connects to it), so each connection knows on connecting and
  forgets on disconnecting (`ConnectionManager::isModsVersion`), and the status says "(G1-Mods)".
  With several synths a Clavia OS can sit next to a modified one: the module bar, menus and
  quick add offer them only while the active synth has them; a slot of another synth refuses
  them however they come (dropped, pasted, a snippet, the MCP's add or replace), and its
  connection never sends one: a patch with one is not uploaded, and the status bar says which
  module. A layer module never replaces a Clavia type. Their parameter widths come from their
  `maxValue` (`ParameterEncoder::setWidthsFromData`), as a whole patch's already did, so a new
  module needs no C++. Also from the old `g1-mods` branch: each family's "(mods)" tab and
  submenu, led-arrays with `steps` and `bits`, and the Scale Quantizer's and Random's
  formatters. Tests: `test_mods_categories` (without them NME offers exactly Clavia's, the layer
  adds only free types and replaces none, the encoder has no case of its own for them, a synth
  without them takes none, 3.09 and only 3.09 is theirs); plain and ASan/UBSan pass; G1-Mods'
  `check_mark.py` boots both OSes in G1-Emu (3.03 and 3.09). On a real G1 (2026-10-26): NME
  installed G1-Mods' OS with all 13 modules through Update Synth OS, knew it (MODDED OS) and every
  module played (Javier).
  On bringing it over: Note Out (type 60) and its Gate thru are in the layer too; a bank upload a
  slot refuses for a layer module is told it failed instead of waiting; `test_mods_categories`
  takes a family the G1 has not (Note Out's MIDI) at the end of the list, as the code always put it.
  The status bar says "- MODDED OS (G1-Mods)" after the version (2026-10-25).

- **A log file for every run** (issue #115, 2026-10-29): everything the editor wrote to the console now
  also goes to `AnimatekNME/Logs/nme-<date>-<time>-<id>.log` in the user's application data folder
  (`%APPDATA%` on Windows), a time stamp on each line, the ten latest runs kept, 20 MB at most per run.
  Windows has no console, which is why only the emulator had a log. Help > Open Log Folder opens it,
  the synth-error message now points there instead of at "the console", and every connection state
  change is logged (`[CONN]`). Manual chapter 8 (English and Spanish) explains it. Checked: a run
  writes its log with time stamps; the editor's own plugin build does not use it. Still open from the
  issue: the "code 3" and "code 6" errors come from the synth itself ("Error in synth", "Unfinished
  bubble"), and the connection that only a Windows restart recovered needs a log from that run.
- **Knob panel of the inspector shows a Micro Modular's three knobs** (issue #111, 2026-10-29): with a
  Micro as the synth being edited, the miniature of the front panel shows its one column of three
  knobs, titled "KNOB PANEL - MICRO", instead of the G1's eighteen. Assignments the patch holds on
  other knobs are untouched and still appear in the inspector's list. The "Knob" submenu of a
  parameter's and a morph's context menu lists just those three knobs and After touch (no pedals on a
  Micro); a knob the target already has stays in the list, ticked. Assumes the Micro's knobs are
  knobs 1-3 of the patch; to be confirmed on a real Micro. The Knob Floater still shows all of them.
  Checked: builds, unit tests pass; not yet tried by hand.
- **Lock opening to the active slot** (issue #117, 2026-10-29): File > Lock Loading to Active Slot, or
  `Ctrl+L`, makes every patch opened from disk (File > Open, the Disk browser with Enter or a double
  click) go straight into the slot on screen with no question, until it is unlocked. It is the editor
  option *Ask which slot when opening a patch*, now one keystroke away. A Micro Modular, which has
  one slot, is never asked. Not done: loading from the Synth browser with Enter. Checked: builds,
  unit tests pass; not yet tried by hand.
- **Hide or show all cables at once** (issue #116, 2026-10-29): `C` hides every cable colour, or shows
  them all when none is on, and in the header you can press on one colour circle and swipe across the
  others to set them the same way (the first one pressed decides show or hide). The folded cables
  menu has "Show / hide all cables" too. These are the patch's own cable switches, saved with it.
  Checked: builds, unit tests pass; not yet tried by hand.
- **Zen mode (F6) and Performance mode (Shift+F6)** (issue #118, 2026-10-29): Zen closes the inspector and
  the patch browser and zooms every module of each open slot to fill the area; pressing it again
  puts the panels and the zoom back. Performance goes further: it also takes away the module bar,
  the status bar and all the cables (a view setting, the cable switches saved in the patch are
  untouched), leaving the modules and the header with the macros and snapshots. `Esc` leaves either.
  View menu, shortcuts dialog and manual chapter 7 updated. Checked: builds, unit tests pass; not yet
  tried by hand in the window.

### Fixed

- **A program change on the synth's front panel loads in the editor again, after a long editing session** (2026-10-30): every cable or module added or deleted from NME counted an echo to expect from the synth, and the count only went back to zero on disconnect; the G1 does not always send that echo, so after enough edits (36 in Javier's session) each front-panel program change was taken for one of those echoes and swallowed, and the patch stayed as it was (it seemed tied to Zen and Performance mode, but it was not). An expected echo now lapses after four seconds with the edit queue idle.
- **Six or more sequencers (or meters) now run on the panels** (2026-10-30): the synth numbers its meter pairs from 0 and sends five a message, and NME placed the second message's pairs on half the slots, so the sixth sequencer and later stood still on screen while they ran on the synth (found by Javier: Clavia's own editor showed them moving).
- **The Windows build compiles again** (2026-10-29): the refused-module message of the G1-Mods layer built its
  `SafePointer` inside a lambda's init-capture, which MSVC reads as the outer lambda's `this`
  (`error C2440`); it is a named `SafePointer`, as in the rest of the file. Found by the Patreon build of
  0.25.0, which failed only on Windows. Checked: the Linux build and the tests pass; the Windows build is run again.
- **Update Synth OS says what a whole ROM is** (2026-10-29): a 512 KB file (what G1-Emu boots, and what
  the G1-Mods web builder hands out beside the update image) was refused with "too big for an OS
  update", which does not tell you that you picked the wrong one of the two downloads. It now says it
  is a whole ROM and which file to use. Checked: unit test; unit tests pass.
- **Patch Mutator: right-click on a slot can save the current sound there** (issue #114, 2026-10-29):
  every entry of the menu needed a sound already in the slot, so an empty slot offered nothing to
  click. New first entry, "Save Current Sound Here", works on any box (Mother, Children, Father,
  Temporary Storage and Variations; in a variation slot it is stored in the patch as well). Checked:
  builds, unit tests pass; not yet tried by hand.
- **Status bar names the patch that is on screen** (issue #113, 2026-10-29): loading a patch from disk
  left the name of the last patch the synth had sent, and a synth error ("Error from synth (code N)")
  stayed in the bar after later loads worked. Disk loads now rewrite the bar. Not yet tried with a synth.
- **Loading a slot set into a Micro Modular no longer ends with a false warning** (issue #119,
  2026-10-29): the Micro has one slot and never reports which slots are enabled, so the closing step
  of switching slots on and off could only fail with "the synth has not reported which slots are
  enabled yet", after the patch had loaded fine. That step is skipped on a Micro. Not yet tried on a
  Micro; saving the A-B snapshot inside a set is still open.
- **Synth patch browser no longer empties itself** (issue #112, 2026-10-29): the name list was wiped
  when a fetch started and the partial list was published when the fetch was cut short (cancelled by a
  patch operation, or the fixed 10 s timeout, too short for a Micro or a slow USB driver). The fetch
  now fills a buffer, only the positions it reached overwrite the shown names, and the timeout counts
  the synth's silence instead of the whole fetch. Not yet tried on a real G1 or Micro.

## 0.24.0 — 2026-10-27

NME installs an OS into a G1 (Device > Update Synth OS), on a real G1 or on G1-Emu, and knows a
Micro Modular, which it shows with its one slot.

### Fixed

- **Update Synth OS refuses an image the G1 cannot take** (2026-10-26): at most 393,184 bytes, not
  458,716. The G1's update utility erases only the flash's first six sectors, so a longer image is
  written over the seventh unerased: it worked once on a real G1 and then failed with "Write Error"
  (G1-Mods' NOTES.md, "The first real G1"). Checked: `test_os_update.cpp` (the largest image that
  fits, and one long word more refused); the same update installed OS images on a real G1 that day,
  Clavia's 3.03b among them.

### Added

- **A Micro Modular shows one slot** (2026-10-26). With a Micro connected its row in
  the slot bar has one button (A), the Slot menu lists only A, and the others cannot be opened, focused or
  toggled from the keyboard: `ConnectionManager::slotCount()`, `SlotBar::setSlotCount`,
  `MainComponent::slotExists`. The slot windows the synth asks for are limited to that one. The Slot-select
  dialog still shows four buttons. Checked: the whole Release build compiles and NME connects to G1-Emu's
  Micro model ("Connected: Nord Micro Modular v3.3"); Javier confirmed the one-slot bar.

- **NME knows when the synth is a Micro Modular** (2026-10-26). The device
  byte of a synth's IAm (0 keyboard, 1 rack, 2 Micro, from `docs/RESEARCH.md`) is now read:
  `IAmMessage::model()`, `ConnectionManager::Status::synthModel` and `isMicroModular()`. The connection
  line says "Connected: Nord Micro Modular v3.3" and the MCP `get_synth_status` gives `synthModel`
  (`rack`, `micro`, `keyboard`). Written for G1-Emu's new Micro model (its OS answers `02`). Checked: the new
  `test_synth_model.cpp` (the rack's and the Micro's real payloads, 7 assertions) passes, the whole
  Release build compiles, and NME connected to G1-Emu's Micro model, loaded a patch and played it (Javier).

- **Device > Update Synth OS** (2026-10-25, branch `os-update`). Installs an OS image into a G1's flash
  over MIDI, as Clavia's OS updater does, on a real G1 or on G1-Emu. Laid out like Editor Options:
  **Warning** (the risk, plainly: it opens there, and Install waits for its box to be ticked), **Install
  OS** (the image, the synth it goes to, the speed, the transfer), **Update mode** (how a G1 or G1-Emu
  gets ready) and **Recovery** (the ways back). The synth list offers every port NME has open with its
  state, and picks the one in update mode, so with a G1 and G1-Emu both there the OS goes only where it
  is awaited. The format (`source/midi/OsUpdate.*`) was read from the G1's boot ROM and checked against a
  capture of Clavia's 3.03b updater: the same messages byte for byte but the last one's padding. A synth
  in its update mode (its IAm carries 7F) is no longer taken for a connected one: the status bar says so
  and the opening sequence does not start. Nothing of Clavia's comes with NME: the user brings the image.
  Checked: `nme_tests` (201, with `test_os_update.cpp` and a new connection case); the C++ stream against
  the updater's capture (3,439 of 3,440 messages identical, the last differing only in padding); and by
  Javier with G1-Emu in update mode on its direct link, a G1 on a UM-ONE also open: the OS went to
  G1-Emu only, its checksum was answered right, Store, Update completed, and G1-Emu booted it.

## 0.23.0 — 2026-10-24

The new look. The whole interface is redrawn in a flat, dark style with one amber accent: the header
bar, the module bar, the inspector, both browsers, every menu, every dialog and floater, and a status bar
with the inspector, browser, MIDI and options buttons. Underneath: the plugin keeps its patches in the
DAW project (#94), a UI size option for 4K screens (#105), banks that go straight to the synth's memory,
a Mutator that mutates like the G2's, and a handful of fixes reported by email and by issue. The
entries below are in the order they were made, newest first; the redesign ones say "branch
`ui-redesign`", which was merged into `main` on 2026-10-24.

### Changed

- **Snapshot run beside a running editor** (2026-10-24, branch `ui-redesign`). The editor allows one
  instance only, so a picture-taking run (`NME_SNAPSHOT_DIR`) started while you had NME open handed over
  to yours and quit without a picture. That run now counts as its own instance.

- **Keyboard Shortcuts, like Editor Options** (2026-10-24, `main`). The window was a plain block of
  monospaced text. It is now 880x640 with the groups (File, Edit, Canvas, Slots, Floaters, Sub-window,
  Mutator) in a list at the left, the action at the left of each row and its keys as key caps at the right,
  and a **filter** on top that searches the action and the keys of every group at once (grouped under
  the name of each group that matches). It toggles like the other dialogs: asking again closes it. The list is
  data in `ui/ShortcutsDialog.cpp`, and Ctrl+M (MIDI setup) is in it.

- **Patch name field without the outline** (2026-10-24, `main`). The grey line round the name field is
  gone: only the darker ground says it is a field (a touch darker still), in the resting state and
  while typing.

- **Header bar: the patch name is a field, and the elements sit closer** (2026-10-24, `main`). The name
  was bare text, with nothing to say it can be edited: it is in a field now (the input colour, darker than
  the bar, with a thin border and 11px of room), 150px wide (it was 168), and the editor that replaces it
  while typing has the same size and margin. The most the gaps between groups can grow is 30px (it was
  48), so the voices and everything after them sit nearer the name and further left on a wide window.

- **Tabs: the word centred in its box, and a hairline between tabs** (2026-10-24, branch `ui-redesign`).
  The titles of the tabs (Synth, Disk of the browser) rode high above the underline: they sit in the
  middle of the room above it now, and a thin rule between one tab and the next tells them apart.

- **Alert windows: a small icon instead of JUCE's triangle** (2026-10-24, branch `ui-redesign`). The
  default warning mark is a huge red triangle that the window clips. A ring with a mark in it (! warning,
  ? question, i info) in the theme's accent replaces it, and the window has a thin outline.

- **The first-start Beta warning, the shortcuts window and the alert windows** (2026-10-24, branch
  `ui-redesign`). Found by opening the menus and a fresh start for the final review. The Beta warning
  that a clean install shows still wore the old look (gold title, boxed x, a tiny line under it): it is now a
  540x468 dialog with Editor Options' title bar and footer, the text in 14px with room round it, and the
  button filled with the accent. The Keyboard Shortcuts window keeps its text 20px from the edge. And the
  alert windows (delete a patch, rename...) have a size more of type and 36px buttons.

- **A/B crossfade: bigger, between the snapshots and the Mutator, resting in the middle**
  (2026-10-24, branch `ui-redesign`). It moves to the right of the eight snapshots and the left of
  MUTATOR; it is 150px wide (it was 104) and 26px tall, with 28px of room at each end for its letters (13px
  bold), a 5px track and a 10x20 thumb. While there is no A and B captured, the thumb sits in the middle
  instead of hard against the A; the value behind it is untouched.

- **Snapshot run: a patch and every options page** (2026-10-24, branch `ui-redesign`). With
  `NME_SNAPSHOT_PATCH=<file.pch>` the picture-taking run opens that patch first, and Editor Options is
  pictured page by page (22 images in all). The A/B crossfade keeps 20px at each end for its letters, in
  the drawing and in the hit test alike (they differed: 14 and 11).

- **Header bar: nothing runs under the heart at 1280px** (2026-10-24, branch `ui-redesign`). Found in the
  final review with the snapshots. With the bigger macro dials the bar no longer fitted a 1280px window,
  and the crossfader ran under the heart and Patreon buttons. The patch name now gives way last (down to
  104px) and the dials are 8px apart again, so it fits.

- **The A/B crossfade, as in the mockup** (2026-10-24, branch `ui-redesign`). The boxed fader with a
  thin bar becomes an "A" and a "B" at the ends of a slim track filled in the accent up to a tall rounded
  thumb. The old box border that said "armed to learn" or "already on a knob" is a ring round the thumb now
  (yellow while armed, accent once assigned). Same hit area and behaviour.

- **Module bar: a rule under the categories and room round ABCD** (2026-10-24, branch `ui-redesign`).
  A horizontal rule runs between the row of categories (In/Out, Osc, LFO...) and the row of module chips,
  and the ABCD button has 16px more room before the chips (the column is 74px, it was 58), with its
  hairline in the middle of the gap, as in the mockup.

- **Status bar: hairlines and the link text against the buttons** (2026-10-24, branch `ui-redesign`).
  A thin vertical rule after the "i" of the inspector, as in Bitwig, and another between the text on the
  right ("Real G1 (UM-ONE MIDI 1)") and the lens. The text is now as wide as it needs and sits against
  the buttons: the hidden Voices and DSP labels used to keep 200px free in between, which left it
  floating in the middle.

- **One window each: asking again closes it** (2026-10-24, branch `ui-redesign`). Pressing the MIDI
  button (or Ctrl+M) several times opened one MIDI Setup after another, and so did the other dialogs.
  MIDI Setup, Editor Options, Patch Settings and Synth Settings now toggle: the second press closes the
  window that is open (Editor Options puts the cable opacity back, as Cancel does). About is modal, so
  it cannot be asked twice; Slot Select and the location and set dialogs belong to an action in progress
  and are left as they were.

- **MIDI and Options buttons in the status bar** (2026-10-24, branch `ui-redesign`). At the right of the
  status bar, after the lens of the browser, a little **keyboard** opens MIDI Setup and a **cogwheel**
  opens Editor Options: lens, keyboard, cogwheel. Same dialogs as Ctrl+M and Ctrl+, and the menus;
  their tooltips say so.

- **Fold arrows the right way round** (2026-10-24, branch `ui-redesign`). The banks of the patch browser
  and the inspector's sections pointed up while folded and down while open. They now point down when
  folded (open me) and up when open (fold me away).

- **Inspector and browser switches as icons in the status bar** (2026-10-24, branch `ui-redesign`).
  The two thin strips with a chevron at the edges of the window, which were hard to read as buttons, are
  gone. As in Bitwig, an **"i"** at the left of the status bar opens and closes the inspector and a
  **magnifying glass** at the right does the same for the patch browser; each lights in the accent while
  its panel is open and has a tooltip with its shortcut. The status bar is 30px tall (it was 24) and the
  canvas gets the 14px at each edge back. Ctrl+I and Ctrl+Shift+I are unchanged.

- **The menu bar, restyled** (2026-10-24, branch `ui-redesign`). 32px tall (it was 24) in the ground
  colour with a rule under it; each title (File, Edit, View, Device, Help, About) is a 14px pill that
  lights up under the mouse and stays lit while its menu is open, with 14px of room either side. The red
  dot that flags something new in a menu sits after its title as before.

- **Round radios, legible In/Out, air in the options rows** (2026-10-24, branch `ui-redesign`). Found
  with the snapshots. A toggle that belongs to a group (only one can be on) now draws as a round radio
  in every dialog (Octave, Pedal, Portamento, Clock...) while a lone one stays a checkbox; the In and
  Out captions of MIDI Setup are 13px bold in the normal text colour instead of nearly invisible; and the
  Editor Options rows are 74px tall with the description pushed down so its second line no longer
  touches the rule under it.

- **Developer aid: the editor can picture itself** (2026-10-24, branch `ui-redesign`). With
  `NME_SNAPSHOT_DIR=<folder>` set, three and a half seconds after start NME saves PNGs of the window, the
  header bar (3x), the five floaters and eight dialogs (About, Editor Options, MIDI Setup, Patch Settings,
  Synth Settings, Patch Location, Save Slot Set, Slot Select), and quits. JUCE draws them offscreen, so nothing on the desktop
  is captured, Wayland included. Meant for checking a restyle without a screen grab; with a throwaway
  `HOME`, so the real settings are not touched.

- **The four macro knobs of the header bar, redrawn** (2026-10-24, branch `ui-redesign`). They were flat
  coloured discs with a thick outline that looked pixelated at 24px. They are now 32px dials: a track, the
  value as an arc in the macro's colour (red, green, blue, yellow) with round ends, a dark face and a
  light pointer. Hit tests and spacing follow the new size.

- **Knob Floater: the flat knob, as in the modules** (2026-10-24, branch `ui-redesign`). The knob was not
  the one the modules wear (the dark disc with a rim, a pointer and the value arc in the theme's blue):
  the floater now draws that very one (`skeuo::drawFlatKnob`) in the canvas theme's colours, with the arc
  growing from the centre on bipolar ranges and the ticks at 7 and 5 o'clock. It follows the theme when
  it changes.

- **Knob Floater: the modules' own knob** (2026-10-24, branch `ui-redesign`). The arc knob is swapped for
  the knob the modules wear on the canvas (a plain circle, a grip line, a tick at each end of its
  travel), the same the Mutator uses. The labels, the formatted value and "Free" stay as they were.

- **Knob Floater, like the mockup** (2026-10-24, branch `ui-redesign`). Each cell reads from the top:
  the module's name (small, muted), the parameter's name (bold), an **arc knob** (dark track, the value
  in the accent, a white pointer; it replaces the old filled blob) and the value as the parameter
  formats it (C4, 340 ms, -6 dB) in a monospaced line. An empty knob says "Free" (its number where the
  module's name goes) with a dimmed knob and a dash; the assignment lamp is gone, since the colour of the
  arc says it already.

- **Knob Floater restyled** (2026-10-24, branch `ui-redesign`). Bigger cells (112x86) and knobs (46px),
  18px margins and 22px between the three groups, module names and parameter names in 12px (the
  parameter in bold), and the lamp and knob number moved with them.

- **Keyboard Floater restyled** (2026-10-24, branch `ui-redesign`). 760x202, 16px margins, 32px controls
  with a rule under them, bolder Rate and Gate captions, and Drone and Repeat show as an accent fill
  when on.

- **Patch Notes and SysEx Monitor restyled** (2026-10-24, branch `ui-redesign`). 16px margins instead of
  6-8, text with room from the edge of its field (indents), the notes field in the input colour with the
  accent when focused; the monitor's toolbar is 34px with bigger buttons and a rule under it, and the log
  in 13px.

- **Mutator: the separator dot in the section titles** (2026-10-24, branch `ui-redesign`). It was read as
  Latin-1 and showed as "A" with a stray mark; the titles are read as UTF-8.

- **Patch Mutator restyled** (2026-10-24, branch `ui-redesign`). Same controls and keys, new layout: more
  air (24px margins, 10px gaps), a rule between sections, muted section titles, rounder sound boxes with
  Mother and Father named in the accent, bigger knob captions, **Mutate** filled with the accent first in
  the row of operations and Mother = Patch at its right end. The panel measures its own height now
  (`layoutAll`), so it is no longer a fixed number.

- **Slot Select: no rule under "Local"** (2026-10-24, branch `ui-redesign`). The footer already draws one:
  the last row leaves its own out (`OptionRow::setShowRule`) and the dialog is shorter again.

- **Slot Select: room under "Local"** (2026-10-24, branch `ui-redesign`). The last row's text sat on its
  own rule and that rule on the footer's: the row is taller and there is a gap before the footer.

- **Synth Settings redesigned** (2026-10-24, branch `ui-redesign`). 720x640: the same controls (name and
  master tune, MIDI channels, velocity scale and switches, clock, knob, pedal and keyboard behaviour) on
  34px rows with bigger type, muted section titles and rules between sections, and Editor Options' title
  bar and footer with Cancel and **OK** (filled with the accent).

- **Patch Settings redesigned** (2026-10-24, branch `ui-redesign`). 620x572: the same controls (voices,
  velocity and keyboard ranges, pedal and bend, portamento, octave and retrigger) with much more air, 34px
  rows, bigger type, muted section titles, a rule between sections and Editor Options' title bar and
  footer with Cancel and **OK** (filled with the accent).

- **Ctrl+T works whatever has the keyboard, and the progress bars are thicker** (2026-10-24, branch
  `ui-redesign`). A menu that is open, or a dialog, swallowed the key press, so Ctrl+T did nothing: a
  light timer now watches the keyboard and cycles the theme then too (only when no window took the press
  a moment before, so it never fires twice). The progress bars (the bank transfer ones) were a thin
  strip with a tiny percentage: they are 26px tall, rounded, with the fill in the accent and the
  percentage in 13px bold.

- **Bank Transfer redesigned** (2026-10-24, branch `ui-redesign`). Save Bank to Disk, Backup All Banks and
  Send Bank to Synth: 520x440, muted section labels, taller fields with larger type, a thinner progress
  bar, Editor Options' title bar and a footer band with Cancel and **Start** (filled with the accent).

- **Patch Location redesigned** (2026-10-24, branch `ui-redesign`). The dialog that asks where a patch goes
  (Slot, Bank, Position): 440px wide, muted section labels over taller lists, Editor Options' title bar
  and a footer band with Cancel and **OK** (filled with the accent).

- **Save Slot Set redesigned** (2026-10-24, branch `ui-redesign`). 520x480: the set's name over a full-width
  field, the four slots as rows with a rule between and their mode list at the right, the notes field below
  and the footer band with Cancel and **Save** (filled with the accent). Same rules as before for when
  Save is enabled.

- **Slot Select redesigned** (2026-10-24, branch `ui-redesign`). The dialog that asks which slot to open a
  patch into: the four slots and the "Local" choice (a name and a line saying it is editor-only) are
  rows with a round radio at the right, the title bar is Editor Options' and the footer band has Cancel and
  **OK** (filled with the accent). The OptionRow control moves to its own header (`OptionRow.h`) so
  the dialogs can share it, and `AppTheme::drawDialogChrome` draws the title bar and footer common to them.

- **MIDI Setup redesigned** (2026-10-24, branch `ui-redesign`). The framed groups become **one card per
  port** (640px wide): its number and name, the connection status in words with a dot (green when
  connected) and the **switch** that enables it, and below it the In and Out ports, one under the other,
  each a full-width list. The title bar is Editor Options' (40px, bold title, rule), and the buttons sit
  at the right of a footer band: Apply, **OK** (filled with the accent) and Cancel. The same ports,
  statuses, retries and Apply/OK/Cancel as before; only the layout is new.

- **Renaming the patch in the header, and every window's title bar** (2026-10-24, branch `ui-redesign`).
  After a rename the name label stayed on screen as a boxed field instead of the bar going back to its
  flat title: it is hidden when the editing ends, and the editor is typed in the title's own size and
  bold. And the windows JUCE draws (the floaters, the browser window, About) had its default grey title
  bar with a red cross: they now wear the dialogs' own, the ground colour, the title bold at the left, a
  rule under it, and the same gold cross.

- **About restyled** (2026-10-24, branch `ui-redesign`). 520x620, a bigger icon, title (25), the subtitle
  in the accent and the version in a quiet line; the credits list in a clean field with breathing room;
  and a footer band with the buttons in two rows: **Donate** (filled with the accent) and **Patreon** on
  top, **Website**, **GitHub** and **Copy version** below.

- **The other dialogs: no stray window drag, and readable text fields** (2026-10-24, branch
  `ui-redesign`). MIDI Setup, Bank Transfer, Patch Location, Patch Settings and Synth Settings dragged
  the window on any mouse movement with the anchor of the last title-bar drag, the same fault as Editor
  Options had: they now drag only when the press began on the title bar (the press position tells).
  The name field of Synth Settings and the name and notes fields of Save Slot Set use size 14, centred
  in the field.

- **Editor Options: the window no longer moves by itself, and its text fields read better**
  (2026-10-24, branch `ui-redesign`). Picking a page in the sidebar could carry the whole dialog across
  the screen: `mouseDrag` dragged the window on any movement, with the anchor of the last time the
  title bar was dragged. Now only a press that starts on the title bar drags. The library path and the
  MCP command fields use size 14 with the text centred in the field (it sat small at the top).

- **Every window wears a thin outline** (2026-10-24, branch `ui-redesign`). A dialog or a floater on
  the same dark ground as what is behind it melted into it. The dialogs (Editor Options, About, MIDI
  Setup, Bank Transfer, Patch and Synth Settings, Patch Location, Save Slot Set, Slot Select) draw a 1px
  frame over everything they hold, and the windows JUCE draws itself (the floaters, the browser window,
  the About box) get it from the look and feel's window border. The line is the theme's border colour,
  lightened.

- **Editor Options redesigned** (2026-10-24, branch `ui-redesign`). The one long list becomes a dialog
  (860x640) with a **sidebar of eight pages**: Appearance (theme, UI size, hardware look, knob style,
  flat knobs, wireframe), Cables (style, opacity), Knobs (drag mode), Behaviour (ask slot, animate
  tiling, reopen windows, note names), Synth link (auto upload, synth display, send speed), Library,
  Updates (community themes, new version) and Advanced (MCP bridge). Each setting is a row with its name and
  a line saying what it does, instead of a tooltip; the check boxes become **switches** and the
  one-among-several choices **round radios**. The page's name is a heading, and the dialog does not
  change size when a page is picked. The settings, their saving and Cancel (which puts the cable
  opacity back) work as before; only the layout is new. Not looked at on screen yet.

- **Menus: the section heading is no longer stretched, and the check column is narrower**
  (2026-10-24, branch `ui-redesign`). The 32px minimum row height applied to a menu's section heading
  as well (the "value" over a parameter's right-click menu), which JUCE then enlarges by half again, so
  it had a big gap above it. The heading keeps its natural height now and is drawn level with the
  words, and the column reserved on the left for the check marks is 20px (was 24+).

- **Menus on Linux are one clean rectangle** (2026-10-24, branch `ui-redesign`). JUCE can only give a
  window see-through corners on Linux when it is built with `JUCE_USE_XRENDER`, which this build is
  not, so a rounded box showed square dark corners behind it (most visible on the right-click menus).
  Where the window cannot be transparent the menu is now a plain rectangle in the panel colour with a
  thin border and its rows rounded inside it; where it can (macOS, Windows) the rounded box still
  floats with its margin.

- **Menus: the highlight is clear of the box's edge** (2026-10-24, branch `ui-redesign`): 6px of room
  between the highlighted row and the rounded box on each side (it was 2), and the words 10px inside the
  highlight; the menus are a little wider for it.

- **Menus: the highlighted row stays inside the box** (2026-10-24, branch `ui-redesign`): the rows are
  given the whole width of the window, margin included, so the highlight stuck out of the rounded box
  by the margin on each side; the rows are now drawn 6px in.

- **Menus float a little away from the menu bar** (2026-10-24, branch `ui-redesign`): the rounded box
  is drawn 6px inside the menu window, so there is a gap between it and the bar (and a margin on every
  side) instead of touching it.

- **Menus restyled** (2026-10-24, branch `ui-redesign`). Every drop-down and context menu (File, Edit, View,
  Device, the right-click menus, the Cables menu) gets rounded corners and a thin border, 6px of
  padding, 32px rows, a rounded highlight under the pointer, a hairline for a separator, a check
  mark in the accent for what is on, a chevron for a sub-menu and the shortcut at the right, quiet
  and in monospaced type. The menu bar itself (File, Edit... along the top) is unchanged for now.

- **Disk list: it appears at once, from one scan, in a third of the time** (2026-10-24, branch
  `ui-redesign`). The first background version showed an empty list with "Hide 2.10" on: two scans
  started (the panel was asked for the same folder twice) and each opened all 53,759 files before
  showing anything. Now the scan reads only names, so the list shows as soon as it is read; which
  patches are old is found out afterwards, in the background, and only then are they hidden. The
  same folder asked for again while it is being read is ignored. And the tree is walked with
  `std::filesystem`, which reads each entry's type from the directory listing, where the JUCE
  iterator asks about every file: 3.2s instead of 10.5s on the real library (53,797 patches).
  While it reads, the status line says "Reading the library...".

- **The Disk list is read on a background thread** (2026-10-24, branch `ui-redesign`). With a library
  of tens of thousands of patches (53,759 here) the editor froze at startup and on Refresh: the
  recursive scan ran on the message thread and, with "Hide 2.10" on (which is now remembered, and made
  this much worse), every patch file was opened to tell an old one from a modern one. Now the scan, and
  that check, run on a background thread; the status line says "Reading the library..." and the list
  appears when it is ready. A scan overtaken by a newer one (Refresh again, another folder) is dropped.
  Switching "Hide 2.10" on later does the check in the background too, and the list is rebuilt when
  it is known. Nothing is hidden until then.

- **Browser tabs: more room under the words** (2026-10-24, branch `ui-redesign`). The "Synth" and "Disk"
  titles were touching the rule below them. The tab bar is 40px (was 28) and the word is lifted so
  there is air between it and the underline.

- **Disk tab: hairlines between the search and filters, the count row and the list** (2026-10-24,
  branch `ui-redesign`), edge to edge like the rules of the inspector and of the Synth banks; and
  "Hide 2.10" gets enough room to read in full (it was cut to "Hide 2....").

- **The browsers remember "Hide empty" and "Hide 2.10"** (2026-10-24, branch `ui-redesign`). Both
  switches went back to off every time the editor was opened. They are now saved in the editor's
  settings (`browserHideEmpty`, `browserHidePch2`) and set again at startup.

- **Synth tab: the banks as section headings** (2026-10-24, branch `ui-redesign`). Each bank is drawn
  like the inspector's sections: a rule above it, its name in small capitals ("BANK 1", the 101-199
  range is gone), and the fold mark at the right edge (up when folded, down when open). The tree draws
  no open/close button of its own, so the patches sit right under their bank; a click anywhere on the
  bank's row folds or unfolds it, as before.

- **Synth tab: patch locations as pills, and the list closer to the left** (2026-10-24, branch
  `ui-redesign`). Each patch shows its location (101, 102...) as a pill in the style of the Disk
  list's type tags, blue for a patch, muted for an empty slot and in the accent for the one loaded
  in the slot, with the name after it, both centred in a 32px row. The tree's indentation drops to
  14px (room for the chevron only), so the patches sit close to their bank instead of far to the right.

- **Browser search fields: the text is centred and bigger** (2026-10-24, branch `ui-redesign`). The
  typed text and the hint sat at the top of the field in a small size; both search fields (Disk and
  Synth) now centre it vertically and use size 15.

- **Browser: more room, and the Synth tab redone** (2026-10-24, branch `ui-redesign`). Both tabs have
  12px margins and 10px between the search, the chips and the list, instead of a squeeze. **Disk:** the
  chips are as wide as their word and sit side by side from the left, no longer stretched across the
  panel; the count row says "N files" (or "N of M" when filtered), with Hide 2.10 and the two arrows on
  its right; 32px rows. **Synth:** a bank is its name in bold with its range ("101 - 199") quietly on the
  right, the open/close mark is a chevron (the app-wide tree look), each patch is its location in a
  muted mono number and then its name, rows are 30px (banks 36px), and the Hide empty check box and
  the Refresh button share one row. **App-wide:** check boxes are rounded and fill with the accent when on.

- **Browser (right panel) restyled** (2026-10-24, branch `ui-redesign`). The **Synth / Disk tabs** are
  flat now: just the word, with an underline in the accent under the front one (`AppLookAndFeel`).
  **Text fields app-wide get rounded corners** (6px, the focus ring too), so the search fields, the
  dialogs and the inspector's editors match the buttons. **Disk tab:** no "Search" label (the field's
  hint says it), a taller search row with a rounded refresh button, the filter chips (All, Patch, Snip,
  Bank, Set) as pills with the chosen one filled in the accent, 30px rows with no hairline between them,
  the selected one a raised rounded row, and the type tag (PATCH, SNIP, BANK, SET) a pill. **Synth tab:**
  the same search field, and the selected and the loaded patch as rounded rows (the loaded one tinted
  with the accent) instead of a boxed outline.

- **Inspector: no hairline under the last assignment of a section** (2026-10-24, branch
  `ui-redesign`): the next section's title already draws its own rule, so two lines in a row read as noise.

- **Inspector: with a module selected, only its own knobs, MIDI CC and macros** (2026-10-24,
  branch `ui-redesign`). The Knobs, MIDI CC and Macros sections listed the whole patch whichever module
  was selected. Now, with a module selected they show that module's assignments only; with none
  selected, all of the patch's, as before. A section left empty by that is not drawn.

- **Inspector: assignment rows as in the mockup** (2026-10-24, branch `ui-redesign`). Macros,
  knobs and MIDI CC share one look, told apart by their icon: an arch in the macro's colour, a knob
  glyph, a "CC" pill. Each row reads "parameter -> target" with a drawn arrow (e.g. "Coarse -> Macro 1",
  "Res -> Knob 3", "Freq -> CC 74"), the module it belongs to in small type under it, a hairline between
  rows (40px high) and the cross at the right edge, with the macro's amount bar just left of it. The
  coloured band per macro is gone: the icon colour and the target say which one it is. The cross and
  the amount bar keep working; only their place moved.

- **Inspector: new order, and what is empty is hidden** (2026-10-24, branch `ui-redesign`). From
  the top: the knob panel, the **Module** block, its **Parameters**, then **Knobs** (with **MIDI CC**
  right after), **Macros**, and the module's **Presets** last. With no module selected the Module
  block is not there at all (no "Nothing selected"), and a section with nothing in it (no knobs, no
  macros, no CC, no presets) is not drawn either, so an empty panel is just the knob panel.

- **Inspector: the module's name is the title, and the type sits in the accent** (2026-10-24,
  branch `ui-redesign`). In the Module block the bold title line is now the module's **name**
  (FilterC), and clicking it selects the text to rename it in place: no separate Name field. The
  module's **type** as Clavia calls it ("12dB Static Multimode Filter"), not editable, is the accent
  text on the right of the "MODULE" heading (a long one narrows to fit). Below: Area and DSP cost.
  The name no longer appears twice.

- **Inspector: knob panel, Module, then Macros and Knobs** (2026-10-24, branch `ui-redesign`).
  The panel is now laid out from the top as: the knob panel (its miniature, untouched, with a
  "KNOB PANEL" label), a **Module** block (a "MODULE" heading with the module's own name in the
  accent, the module type in full, its area, its DSP cost and a Name field), the module's
  **Parameters** and **Presets**, and then the whole patch's **Macros** (the morph groups, renamed
  from "Morphs"), **Knobs** and **MIDI CC**. The umbrella "Assignments" heading is gone, and with
  nothing selected the Module block says "Nothing selected" while the macros, knobs and CC still show.
  This replaces the entry below, which was the first attempt.

- **Inspector: the module and the assignments are two sections, shown together** (2026-10-24,
  branch `ui-redesign`). Selecting a module used to swap the patch's assignments for that module's
  own, so the module's name took over the "Assignments" heading. Now the header and the list top
  show the module (name, area, DSP cost, its Parameters, its Presets) and, below, a section of its own,
  **Assignments**, with the morph, knob and MIDI CC rows of the whole patch (with the number of
  them), each naming the module it belongs to. With nothing selected the header says "Inspector /
  Nothing selected" and only the assignments show. The section label ("ALL MOD...") no longer gets
  cut off: it has the whole row when there is no DSP cost to share it with.

- **Inspector rows and header restyled** (2026-10-24, branch `ui-redesign`). Flat rows with no
  zebra stripes: the parameter's name on the left in the secondary ink and its value on the right
  in a monospaced field (rows 30px, were 26); morph, knob and MIDI CC rows lose the boxed "x" for a
  light cross, and their badge ("Knob 3", "CC 74") becomes a pill; a morph group shows its colour as
  a dot with its name instead of a coloured band. The header gets a bigger title (15), and the area
  and DSP cost as bold small labels ("POLY AREA", "COMMON AREA", "ALL MODULES"). Same controls and
  behaviour underneath: dragging values, typing over the cell, folding the sections, presets.

- **Inspector section titles restyled** (2026-10-24, branch `ui-redesign`). Parameters, Morphs,
  Knobs, MIDI CC and Presets lose their coloured wash and strong rule: a small uppercase title
  (in the theme's secondary ink, still readable) with a hairline above it and more air (30px, was
  22). The rows, the knob map and the name field are unchanged.

- **Synth list restyled** (2026-10-24, branch `ui-redesign`). Same one-row-per-synth list at the
  bottom of the inspector, in the new look: the synth's number (lit when it is the one being
  edited), the four slot buttons as rounded squares, the name as a pill with a connection dot and
  and the load as a thin bar under the row (no number: the header's PVA/E show it). Rows are
  42px (were 30). Click, drag-and-drop, rename and Ctrl+click behave as before.

- **Header bar: MUTATOR sits between the snapshots and the A/B crossfader** (2026-10-24, branch
  `ui-redesign`), with a hairline on each side. Order: ... cable colours | snapshots | MUTATOR |
  A/B | free room | heart, Patreon.

- **Header bar: the gap between groups grows with the window** (2026-10-24, branch
  `ui-redesign`). The room the window has left over is shared out between the nine groups, from
  18px (the minimum, narrow windows) up to 48px (a very wide one), instead of one fixed 12 or 18.
  At 1920px the groups breathe and the free space on the right shrinks to what the 48px cap leaves.

- **Header bar: more room between groups, and MUTATOR after the crossfader** (2026-10-24,
  branch `ui-redesign`). The gap between groups goes from 12 to 18px, with the hairline in the
  middle, and MUTATOR follows the A/B crossfader instead of sitting in the right-hand corner,
  which now holds only the heart and Patreon. The cable colours fold into "Cables" under about
  1385px (the default plugin width, 1280px, still fits with them folded).

- **Header bar: the cable colours move between the morph dials and the snapshots** (2026-10-24,
  branch `ui-redesign`), with a hairline on each side. The order is now: name, Voices, Load,
  Store | morph | cable colours and S | snapshots, crossfader ... MUTATOR | heart, Patreon. Under
  about 1355px they fold into the "Cables" button, in that same place. The free room is now between
  the crossfader and MUTATOR.

- **Header bar redesign, step 2** (2026-10-24, branch `ui-redesign`). ABCD moves out of the
  header to the left of the module chips (fixed, outside the scrolling strip). The module bar is
  restyled: flat tabs with an underline under the one showing, and the module chips as pills.
  **Store** is as wide as its text really is, so the word and the bank location no longer overlap
  (they did at the 1.15 font scale). Every part of the header now has a tooltip (name, voices,
  load, store, morph, snapshots, crossfader, cable colours, shake, Mutator, donate, Patreon), and
  so does the ABCD button. The module bar is a little taller (63px instead of 48). Not looked at
  on screen yet.

- **Header bar redesign, step 1** (2026-10-24, branch `ui-redesign`). Flat bar with no boxes
  or group titles, in the order: patch name, Voices (number with its arrows), Load (PVA and E,
  each with its bar and number), Store, the four morph dials, the eight snapshots, the A/B
  crossfader, the cable colours with the shake key (centred in the room that is left),
  MUTATOR, ABCD, and the heart and Patreon at the right edge. Every rectangle is now worked
  out once in `resized()` and the paint and hit tests only read it. "Report a bug" left the bar
  (Help > Report a Bug has it) and so did the synth name box (the synth list shows it). Too
  narrow for the seven dots (under about 1376px) they become one "Cables" button with a menu.
  ABCD moves to the module bar in the next step. Checked in the Release build at 1920px;
  the narrow mode is built but was not looked at.

- **The plugin keeps its patches in the DAW project** (2026-10-24, #94). `getStateInformation` /
  `setStateInformation` were empty, so a reopened project showed an empty editor. Now the project
  keeps the patch of every slot (as the .pch and .var the editor would save, in `model/SessionState`)
  and the slot on screen; reopening puts them back. They come back **LOCAL** (editor only): nothing
  is sent to the synth, since opening a project must not overwrite what is on a real G1. The MIDI
  ports and G1-Emu links were already remembered by the editor's settings. What the editor holds is
  also kept when its window is closed, and a host asking from another thread gets the last state
  seen. Tests for the format; the plugin builds (VST3); capture and restore checked in the app
  (two slots out, empty app, two slots back, B active). Not tried inside a DAW.

- **UI size: the whole interface scales for 4K screens** (2026-10-24, #105). A new **UI size**
  choice in Editor Options (100%-300%) sets JUCE's global scale factor, so every window, menu,
  dialog and the module help (F1) grow together; it applies when OK is pressed and at startup.
  Standalone app only: as a plugin it would rescale the host's windows. Checked in the Release
  build with 200% in the settings (everything doubled, menus included); the selector in the dialog
  was built but not clicked through. Manual (EN/ES) updated.

- **The double-click on a module shows the whole "name  cost" badge** (2026-10-24, #104). The
  badge was capped at 110px, so a long module name ("2/24dB Dynamic Multifilter", the slave
  oscillators) cut off the DSP cost at the end. Now up to 240px, the longest name with its cost
  being about 206px; a badge wider than its module starts at the module's left edge instead of
  sticking out past the canvas. Checked in the Release build with the longest module name.

- **Ctrl+B opens the right panel if it is folded away** (2026-10-24, #107). The Preset Browser is
  the right panel's Disk tab; with the panel hidden (Ctrl+Shift+I) Ctrl+B and File > Preset
  Browser only chose the tab and nothing showed. Now they unfold the panel first. Checked in the
  Release build: panel folded, then the Ctrl+B action: panel back on the Disk tab with its list.

- **The Disk tab lists every .pch under the library folder** (2026-10-24, #106). It only looked
  inside `Patches/`, `Snippets/`, `Banks/` and `Sets/`, so a library pointed at the folder where
  someone already keeps their patches, spread over other subfolders, showed an empty list. Now any
  `.pch` under the library root is a patch; `Snippets/`, `Banks/`, `Sets/` and `Presets/` keep their
  own meaning and are not listed twice. The options hint says so. Checked in the Release build with
  a library of `Leads/`, `Antiguos/Bass/` and `Snippets/`: 3 of 3 files, two patches and a snippet.

- **Heart and Patreon buttons in the patch bar** (2026-10-24). Two small icon buttons in the far
  right corner, like GitHub's Sponsor button: a heart that opens the PayPal donation page and
  Patreon's mark that opens the Patreon page. The synth name box moves left to make room. The
  heart, Patreon, MUT and ABCD buttons get tooltips (the bar has its own top-level tooltip
  window, as the 48px bar would clip a child one). Release build checked by eye.

- **Donate button next to Patreon** (2026-10-24, branch `apoyo-donar`). The About box gets a
  Donate button (five buttons across now), the About menu a "Donate (PayPal)..." item, and the
  repo a `.github/FUNDING.yml` (GitHub's Sponsor button) plus a "Support the project" section
  in the README. The PayPal link lives once, in `VersionCheck.h`. Release build compiles.

- **Banks go to and from the synth's memory directly, as in Clavia's editor** (2026-10-18,
  branch `bank-flash-transfer`). Read off the wire from editor 3.03 against a real G1
  (`G1originaleditor/notes/15-bancos-pchlist.md`):
  - **Save Bank to Disk** asks each position with `41 17 bank position` (FlashDumpRequest);
    the synth answers with the whole stored patch in one message, opened by a `0x18` section
    (parsed now), or with an ACK `18 04` for an empty position. Nothing is loaded into a slot.
    A bank of 99 positions reads in 1.7 s on G1-Emu; the old way loaded each patch into a
    temp slot and fetched it section by section.
  - **Send Bank to Synth** sends each patch with the upload NME already had, but its
    PatchName section reads `37 01 bank position` instead of `37 00 00 00`: the synth writes
    it to flash and answers `18 00` once written (`18` with anything else stops the transfer
    as refused). No selectSlot, no Store, no slot left holding the last patch. 7 patches in
    5.3 s on G1-Emu.
  - **`.pchList`**, Clavia's bank list: Save writes `BankN.pchList` beside the files, Send
    reads one (NME's or Clavia's, chosen as a file or found alone in the folder). A folder
    without a list goes by the files' `NN - ` prefix, as the manual already said it did.
  - The dialog loses its TEMP SLOT box. A single-bank save no longer needs the patch list:
    without it all 99 positions are asked.
  - **MCP**: `save_bank`, `send_bank`, `get_bank_transfer` and `cancel_bank_transfer`. Tried
    through the bridge on NME + G1-Emu (direct link): the original's 7-patch bank 8 list in
    5.6 s and read back in 1.1 s, identical to the files Clavia's editor saved; a full 99-patch
    bank written in 84 s and read in 17 s, 99/99 identical; an NME folder round trip
    byte-identical; a cancel stops after the patch in progress; slots untouched throughout.

- **The Patch Mutator mutates like the G2's** (2026-10-15, branch `mutator-g2`). Javier found
  the G2's mutations more musical than NME's, so the G2's own mutator was studied in Clavia's G2
  Demo (notes in `G2-Emu/NOTES.md`) and its ideas rebuilt here, with no code of theirs:
  - **Every parameter has a shape** (`getMutationCurve`): linear, finer near the bottom (attack,
    release, times, feedback, FM amount), finer near the top (an oscillator's or drum's own
    levels) or finer around the middle (coarse/fine tune, detune, pan, EQ gain, decay). A
    change is drawn evenly within ±range in that shape's space.
  - **Set-up switches are never mutated**: on/off, mute, bypass, modes, KBT and LFO range
    switches, pads, input levels, step counts. Waveforms, sequencer steps and key-quantiser
    notes still are, as on the G2. Before, everything with a range moved, which is what broke
    sounds apart.
  - **A change comes back in at the edges** instead of piling up on the minimum or maximum.
  - **Probability and Range are tied by the G2's curve** (Range 19 % → Probability 37 %), and
    Range stops at 50 %. Before, they were tied as `1 − x`.
  - **No more octave jumps** on oscillator pitch: it is a centred knob like the rest.
  - Randomize draws each parameter over its whole range in its shape, and leaves the switches.
  - **The boxes draw the sound as a path**: a turtle reads the parameters in pairs, turning by
    one and walking the other, so a mother's children draw alike and adding a module bends it
    (`Mutator::chromosomePath`). Before, it was a bar per sampled parameter.
  - **Stored sounds follow the patch**: adding, deleting or replacing a module brings every
    box (Mother, Children, Father, storage) and the variations in line at once, the new
    module with its current values, as the G2 does; the drawings change with it. The panel
    looks at the module layout five times a second while it is shown (`Mutator::conform`),
    since undo goes around the add/delete callbacks.
  - **Mother and Father start as the patch**, as on the G2: Mutate works straight away,
    without dragging a sound into Mother first.
  Checked with `tests/test_mutator.cpp` (8 cases: shapes of real G1 parameters, the tie, edges,
  switches, the turtle, following the patch) and the whole suite; still to be tried by ear on the G1. Not done yet:
  Cross and Interpolate do not carry per-parameter morph ranges, which the G2 does, because the
  variations do not store them.

### Fixed

- **Screenshots from the editor itself** (2026-10-24, `main`). The picture-taking run (`NME_SNAPSHOT_DIR`)
  takes three more settings, for making screenshots without touching the desktop: `NME_SNAPSHOT_SIZE=1920x1080`
  gives the window that size, `NME_SNAPSHOT_SCALE=2` makes every picture twice as sharp, and the Mutator
  has its children drawn (Mutate) before its picture. It also pictures the Themes window as it opens in the
  editor.

- **Colour swatches without the white edge** (2026-10-24, `main`). The swatches of the Colours page were
  drawn over a grey checkerboard whose square corners showed at the rounded edge, with a pale outline. The
  checkerboard now only sits under a translucent colour and is clipped to the rounded shape; the
  outline is the window's own border colour.

- **Z zooms in and Z again zooms back** (2026-10-24, `main`; asked for by Blaise by email). Z zoomed to the
  selection and every further Z did the same; going back needed Shift+Z, which resets to 100% and not to
  where you were. Now the first Z zooms to the selection and remembers the zoom and the place, and
  the next Z returns to them. Zooming by hand (wheel, Ctrl+plus and minus) starts it over, and with
  nothing selected Z still resets to 100%. Shift+Z is unchanged. The View menu item does the same.

- **One Themes window instead of a long submenu and two windows** (2026-10-24, `main`). View > Theme was
  a list of every theme with eight options under it, and the editor and the community list were windows of
  their own. It is now one item, **View > Themes...**, that opens a window laid out like Editor Options:
  **Themes** (every theme with a preview of its colours; click to use), **Colours** (the editor), **Community**
  (with a red dot while something there is new) and **Files** (import, export, save as file, reload, open
  the folder). The same item closes it again, Ctrl+T still cycles, and closing puts the chosen theme back.
  The window keeps colours of its own so it does not move while a theme is edited. The manual (English and
  Spanish) describes it.

- **Module help (F1) in the new look** (2026-10-24, `main`). The help window of a module had the old
  gold title and a tiny line under it: it has the dialogs' title bar and frame now, 520px wide, 24px of
  margin, the parameter names in the accent over their text in 13.5px, and it only drags from its title
  bar (it dragged from anywhere).

- **Found in a last sweep for what the redesign had missed** (2026-10-24, `main`). The **Quick Add**
  popup (Enter on the canvas) wears the new look: 400px wide, a 48px field, 30px rows with a rounded
  highlight and 11.5px categories and DSP costs. The **maximise button** of a slot's sub-window is a
  small rounded square in the accent (it was JUCE's green plus). **Tooltips** are rounded boxes in the
  panel colour with a hairline and the UI font.

- **Theme editor and Community Themes, in the new look** (2026-10-24, `main`). The two windows still wore
  the system's title bar and the old controls. The **Theme editor** has its own title bar with the gold
  cross, a name field and a **Save** filled with the accent, the colour groups as quiet headings, rows of
  40px with a hairline between them and a rounded swatch, and a footer band with the render-style
  switch and the status. It keeps colours of its own (the new look's dark ground and amber) instead of
  following the theme, so it does not move under the mouse while a theme is edited. **Community
  Themes** takes the editor's title bar, a roomier list (72px rows) in a rounded box, and Install and
  Update in the accent.

- **The macOS build compiles again** (2026-10-24). The Disk tab's fast scan used `std::filesystem`
  directory iterators, which the macOS 10.13 target does not have (they came with 10.15), so the macOS
  job of the build workflow stopped. On macOS the scan uses JUCE's iterator (slower on a huge library);
  Linux and Windows keep the fast one.

- **Daisy-chained cables take the colour of the net's source output** (#108, teezdalien). A cable chained
  from an input took the colour of the input it starts at, so a chain from a blue source showed a green
  cable. `ModuleContainer::colourOf`: a stored colour still wins, a cable from an output is unchanged, and
  a chained one takes the signal type of the output driving the net; drawing, the cable filters, saving
  and the synth messages all use it. In the hardware look, jack rings take the colour of the cable plugged
  in. Existing patches are unchanged because their colours are stored.

- **Store to Bank is confirmed by the synth, and goes to the right synth** (2026-10-24, #109). On G1-Emu a patch stored from the dialog showed
  "Stored" but the position was empty after a refresh. Clavia's editor 3.03 captured against G1-Emu
  (`G1originaleditor/notes/16-store-un-patch.md`):
  - The store now uploads the patch to the slot first, sends `Store`, waits for the synth's
    one-entry list reply (bank, position, name) and re-reads the patch list. No reply in 4 s
    reports "not stored" instead of "Stored"; the name is no longer written locally by guess.
  - `PatchLocationDialog` deals in local slots A-D, but Store, Copy and Move passed it the global
    slot and used its answer as global: the store went to the first synth, not the one in use,
    and with a second synth the SLOT box came up empty. They convert now (`SynthSlot`).
  - A cable made in NME keeps its colour when it goes to the synth live (`NewCable` carries
    `colourOf`), so a daisy-chained cable (#108) is no longer recoloured after Store + reload.
  - `tests/test_store_confirmation.cpp` decodes the captured store reply.

- **A saved .pch has the same [Header] line as one saved by Clavia's editor** (#103,
  2026-10-18, branch `pch-header-flags-103`). Four fields of that line held what the synth sent
  (`0 0 15 7`) where Clavia's editor 3.03 writes `1 1 1 1`. Read in the original
  (`0x004d87e0`, `0x00431980`): they are four one-bit flags of unknown meaning, on by default,
  four numbers in the file and four bits on the wire; nmedit's `unknown3:4` is those four bits,
  `unknown4:3` is padding, and `unknown2:2` is the top of the separator position, which the
  original sends as 14 bits. Now `PatchHeader::headerFlags` carries them both ways, and the
  13-section header no longer puts a file's numbers into the separator's bits. The 205 .pch
  files Clavia's editor saved here come out of NME with their header line unchanged, and a
  G1's header read from flash writes the exact line the original wrote for that patch.

- **Dialogs and floaters no longer hide behind the main window** (#98, after Javier noticed
  windows going behind the app). NME's other windows are top-level windows of their own, and
  JUCE does not tie them to the main one, so a click on it raised it over them. The slot
  chooser a double-click in the patch browser opens was the one that hurt: it went behind, and
  NME looked stuck after a patch or two, waiting for an answer nobody could see. The main
  window is now their owner, so the system keeps them above it: a transient window
  (`WM_TRANSIENT_FOR`, libX11 opened at run time) on Linux, an owned window on Windows
  (`ui/WindowOwner.cpp`). Raising them by hand was tried first and fought the menu bar: the
  raise took the focus, and File or Edit would not open. On macOS, whose menu bar is the
  system's, they are raised back above the main window when it comes forward. Checked by
  Javier on Linux (KDE); not tried on Windows or macOS.

- **A cable keeps the colour the patch stores for it** (#100, reported by email). NME threw the
  stored colour away and derived it from the source connector, reading a `.pch` and reading a
  patch from the G1, so a patch came back from NME with other colours: measured over 3,000
  archive patches, 8 % of cables (22 % of chained ones), and user1/user2, on no connector,
  could not come back at all; an OscC out into an OscSlvE's Mst, stored grey (master-slave),
  turned red. Now each cable keeps its stored colour (`Connection::storedColor`), the canvas
  draws it and hides it by it, and the `.pch` writer and the upload to the synth write it back
  unchanged, as Clavia's editor 3.03 does; undo of a deleted cable or module gives it back.
  Only a cable made in NME is coloured by where it starts. Tests: `test_cable_colours` (a
  `.pch` with user1 and grey on an audio out: read, written back, and sent and parsed back
  from the synth's format, all unchanged; a cable made anew derives).

- **Linux: no display no longer crashes NME at start-up** (#101, reported by email, on
  0.17.0). With `$DISPLAY` unset or unreachable (a stale `xauth` cookie
  after renaming the machine, in that case), JUCE has no screen, and centring the main window
  segfaulted. NME now checks for a display before making the window, prints "no display to open
  the window on" with what to check, and exits with code 1. Checked with `DISPLAY=:99`: before,
  a segfault (139); now the message and exit 1.

- **MCP: a refused connection says where the bridge is turned on** (#102, reported by email). With the bridge off, a refused connection looked exactly like
  "NME isn't running". `mcp-bridge/server.py` now tells the two cases apart from a timeout:
  refused says nothing is listening, so either NME is closed or its bridge is off, and names
  the switch (Editor Options, `Ctrl+,` > MCP Bridge); a timeout says NME is running but busy.
  The troubleshooting chapter (English and Spanish) explains how to tell which. Checked
  against a port nobody listens on.

- **MCP: `list_assignments`, `unassign_knob`, `unassign_midi_cc` and `fetch_patch` failed with
  "name 'port' is not defined"** (#99, reported by bacizone, 2026-10-18). Step 7 of the
  multi-synth work gave every tool a `port`, but these four only got it in their body, not in
  their signature. They take `port` now, as the rest do; a check of every tool for names it
  never defines found no others. Checked by calling the four with `slot` and `port` against a
  stubbed bridge: each sends both.

- **Adding and deleting modules fast no longer gets the patch rejected** (2026-10-14, G1-Emu #63,
  reported by Nocticore). A delete is synced by a full upload 80 ms later; the upload dropped the
  queued edits but not the one already sent, whose ACK then arrived and was taken for the first
  packet's. The second packet went out while the synth was still on the first, it answered
  "Error in synth" (code 3), the slot went LOCAL and later edits never reached it. It showed with
  G1-Emu, whose ACKs for a new module come late (the DSP code is rewritten), and more on a loaded
  Mac. The upload now waits for that ACK, or for its 3 s timeout, before its first packet
  (`ConnectionManager::uploadPatch`). Checked against G1-Emu through the MCP bridge with
  Nocticore's patch: eight Compressors added and deleted in bursts failed on the first burst
  before, 20 bursts pass after, and a fetch from the synth matches the editor's patch; the unit
  tests pass. Against a real G1 (rack, OS 3.03) the same bursts fail on the first one with 0.22.0
  (code 3, and the synth's slot ends up empty while the editor shows the patch), and pass 10 of 10
  with this fix, the synth's patch matching the editor's after them.

## 0.22.0 — 2026-10-13

### Added

- **NME says when a new version is out** (2026-10-13, #97). On startup, at most once a day,
  it reads the release tags of this repository from GitHub's tag list (`vX.Y.Z` only: a tag is a
  release, a push is not). When one is newer than the running build, **About** gets a red dot and
  a first item "Version X.Y.Z is out: get it on Patreon" that opens the Patreon collection; the
  status bar says so once. Choosing the item clears the dot; the item stays until that version is
  installed. Not an updater: the builds are behind Patreon, so NME never downloads anything.
  Silent when offline or rate-limited. Editor Options: "Tell me when a new version of NME is
  out", on by default; off also hides the last answer. New `VersionCheck` (`source/ui/`), tested
  in `test_version_check.cpp` (plain tags only, numeric compare so 0.10 is after 0.9, the highest
  tag whatever GitHub's order, error answers ignored); tried by Javier with a fake 0.99.0 in the settings. Also fixed on the way: OK in Editor Options
  no longer puts back what the background checks wrote while the dialog was open (the themes
  check's date and seen list included).
- **Community themes from animatek/nme-themes** (2026-10-13, #91). View > Theme > **Community
  Themes...** opens a window listing the repository's themes (name, author, description), with a
  New badge on the ones not seen before and Update on the ones whose file changed, and an
  Install / Update / Use button that downloads the file, checks its SHA-256 against the list,
  reads it as a theme, writes it as it is into the user themes folder and switches to it. The
  list is the repository's `index.json`, rebuilt there by CI on every merge
  (`tools/build_index.py`, which also checks each theme on pull requests). NME reads it on
  startup at most once a day (Editor Options: "Look for new community themes once a day", on by
  default), caches it in `community-themes.json` next to the settings, shows "(N new)" in the menu,
  a red dot on **View** and on **Theme** (as VCV Rack does for its library) until the window is
  opened (drawn by `AppLookAndFeel`, the app's default LookAndFeel from now on; macOS's native menu
  bar shows a text bullet instead), and says so in the status bar; Check Now reads it at once. Downloads run off the message thread;
  on Linux through `curl`, since the app is built without libcurl. New `juce_cryptography` link
  for the SHA-256. Manual (en/es). Checked: `nme_tests` passes with `test_community_themes.cpp`
  (index parsing drops file names that could leave the folder; new/seen/changed), the Release
  build compiles clean, and the live index and theme file from raw.githubusercontent.com match by
  hash. Tried on the window: installing Tokyo Super Dark from the list works.
- **NME's own themes are kept in animatek/nme-themes too, and update from there** (2026-10-13, #91).
  The 14 built-in themes are in the repository as official files (`"official": true`), written by
  the new `nme_theme_export` tool (`tests/theme_export.cpp`, `ThemeFile::officialJson`: every colour,
  LF line ends, so the hash is the same on every OS). Community Themes lists them as **Built in**
  while the repository's copy hashes the same as what NME ships; when one is touched there it
  offers an **Update**, and the installed official file replaces the built-in in place
  (`ThemeRegistry::mergeUserThemes`: same index, same saved choice) instead of appearing beside it
  as "(user)". Checked: `nme_tests` passes with two new cases (official file round trip and state,
  replacement in place).
- **A theme can set the render style, and themes import and export as single files** (2026-10-13,
  #90). A theme file may carry `"render"` (`wireframe`, `hardwareLook`, `knobStyle`, `flatKnobs`,
  each optional) and, when the theme is chosen (View menu, `Ctrl+T`, Editor Options, the theme
  editor's Save, an import), those keys are applied over the user's own style. The user's style is
  kept (`renderBeforeTheme` in the settings) and given back when a theme that sets none is chosen,
  so a theme's flat knobs do not follow the user into every theme after it. **Animatek Rack** now
  turns Flat knobs on. The theme editor has a "Save the render style with the theme" box. View >
  Theme has **Import Theme File...** (checked with the same reader, files over 256 KB refused, a
  built-in's name gets " (imported)", a user theme of the same name replaced only on confirmation)
  and **Export Current Theme...**. Manual (en/es) gets a "Your own themes" section, which 0.20 did
  not have. Checked: `nme_tests` passes with two new cases in `test_theme_file.cpp`; the Release
  build compiles clean. The theme editor and Community Themes tried by Javier on the window
  (2026-10-13); import and export not tried there.
- **A Windows installer for the Patreon builds** (2026-10-13, asked by Javier). `build-binaries.yml`
  now also makes `AnimatekNME-x.y.z-windows-setup.exe` (Inno Setup 6, `packaging/windows/AnimatekNME.iss`)
  from the same files as the ZIP, with its SHA-256 and in the same Sigstore attestation, and puts
  it in the private draft. It installs for the current user, in `%LOCALAPPDATA%\Programs`, so no
  administrator and no UAC prompt; adds a Start menu entry (a desktop one is optional); replaces
  an earlier version in place, offering to close a running NME; and uninstalls from Settings →
  Apps. Settings and patches are never touched. The ZIP stays. Manual (en/es), the README in the
  package, `PATREON_BUILDS.md` and the release checklist say so. Checked here with 0.21.0's files:
  it compiles, installs silently with no prompt, shows in the Start menu and in Windows' installed
  apps, and uninstalls leaving nothing behind. The workflow's new step runs on the next build.

### Fixed

- **The theme editor had no swatch for the module panel colour** (2026-10-13, asked by Javier).
  `moduleBg` was in theme files but not in the editor: it is now under "Modules and canvas" as
  "Module panel (empty = each module's own colour)", since transparent means each module keeps its
  type colour (Nomad, Nord Classic). Rows that can be automatic (this one and the sequencer
  colours) have an **Auto** button that sets them back, instead of dragging alpha down to 0.
- **The theme editor's colour picker showed its values black on black** (2026-10-13, reported by
  Javier). The red/green/blue/alpha boxes took the theme's text colour on the picker's fixed dark
  background; they now have the editor window's own light-on-dark colours.
- **Old 2.10 patches are converted as Clavia's editor converts them; most factory patches loaded
  silent** (2026-10-13, G1-Emu issue #65; first reported by Fredi, GitHub alfnot, by email in August). A 2.10 file was read with its values copied verbatim
  and its morph and assignment sections left out. The rules now come from Clavia's editor 3.03
  itself (`NME303.exe`, read for its behaviour in `G1originaleditor/notes/14-conversion-pch-2.10.md`):
  - in 13 modules (outputs, OscA/OscB/OscSlvA, LFOs, FilterE/FilterF, the 1-4 and 4-1 switches,
    SpectralOsc) a selector's 0 meant "off": 3.0 takes it one lower and adds the mute or bypass
    2.10 did not have. Outputs, waveforms and filter types were one step off, and an "off" one
    played;
  - in 10 modules (the slave oscillators, OscC, PercOsc, FormantOsc, DrumSynth, the sine bank's
    six) the switch meant "on", the inverse of 3.0's mute: they arrived muted (FM Dream 2, Poing,
    Big Syn...);
  - the switches after the last `P` come packed in `BP0`, which was ignored: every sequencer's
    steps came out empty (In The Air);
  - the morph knobs were a module (type 6), which was dropped: its four values are now the morph
    groups', and `[Morphs]`, `[Knobs]` and `[Controllers]` (with velocity and note on a morph as
    controllers 127 and 126) become the morph, knob and MIDI CC maps; `[Notes]` the patch notes.

  Checked: `nme_tests` passes, with `test_pch_legacy210.cpp`, which fails without it. Over 800
  patches the community archive holds in both formats, the parameter values that differ from the
  3.0 copy drop from 3,486 to 1,305 of 75,772, and what is left is the copies' authors' own edits
  (both formats show a waveform's full range, 0 to 4, so the conversion is not what differs). In the
  emulated G1, of 40 2.10 factory patches 16 were silent; now all sound but five that are silent by
  design: two need the MIDI clock running, one starts when knob 4 is turned (its notes say so), and
  two process the audio inputs.

- **Every port looked taken after a few emulators came and went** (2026-10-08). A port whose
  emulator had gone keeps that emulator's direct link as its device; MIDI Setup could not show it,
  left the port's lists empty, and took that as a change: OK or Apply saved the port as switched
  off by hand, and the editor never gave it to an emulator again. One by one the ports went, until
  new emulators found none free while most were empty. MIDI Setup now keeps a device it cannot
  show, a port is only made the user's when the user changes it (Apply retrying an enabled port is
  not a change), and on the first start the ports saved that way are handed back to the emulators
  (`emulatorPortsRepaired`). Seen in Javier's settings: Ports 3 to 8 switched off, none by him.
- **A new emulator kept "Modular" until it was clicked** (2026-10-08). The name is given once the
  synth's settings and a patch have both arrived; when that moment was missed the editor did not
  try again until something else brought a patch. It now tries again on every look for emulators
  (every 3 s) while one is still waiting for its name. Not tried on the window yet.

## 0.21.0 — 2026-10-08

### Added

- **Hardware look follows the theme editor** (2026-10-08, PR #93; Grant Atkinson (teezdalien)).
  The knurled knobs take their metal from the theme's Knob colour (black is that colour taken down
  to near black), and their pointer turns light or dark to stay readable, using the theme's pointer
  colour when it contrasts enough. Hardware jacks get a thin rim in the Jack outline colour, and the
  jack rings and cords now follow the theme editor's "... cable and jack" swatches together, so a
  cable still matches its jacks. Lit step and activity LEDs have their own colour, "Step LED on
  (hardware look)", saved as `ledStep` in theme files (green by default). Checked: builds and the
  tests pass; the three knob styles looked at by Javier (2026-10-08).
- **G1-Emu without a MIDI port: the direct link, found and connected on its own** (2026-10-06, #83,
  G1-Emu #8). G1-Emu listens on a local socket (127.0.0.1, from port 47310, one per instance) and
  NME talks to it there with the same SysEx as the PC Port, with no virtual MIDI port, driver or
  loopMIDI: this is the way to the emulator where none can be made (the plugin on Windows). Every
  3 seconds the editor looks for instances and connects each free one to a free port of MIDI Setup
  (a port switched off, connected, or kept for MIDI ports that are plugged in is left alone);
  Device > Connect to G1-Emu Automatically turns it off. The instances are also listed in MIDI
  Setup as "G1-Emu (direct link)". `source/midi/DirectLink.*`, used by `MidiDeviceManager`, so the
  rest of the editor sees a connection like any other. Checked: `tests/test_direct_link.cpp`
  (SysEx split across any cut of the stream) and, against a running `g1run`, the editor's IAm over
  the link answered by the emulated G1 (`NME_G1EMU_LINK_TEST=1`); the automatic connection in the
  window tried by Javier (2026-10-08). An instance already connected through its MIDI PC Port is not connected
  again over the link: G1-Emu's greeting names its PC Port's ids (or its name, where JUCE gives no
  id) and the editor compares them with its ports.
- **Rename a synth with a double-click on its name** in the slot panel (2026-10-06). It sends the
  synth its own settings back with the new name (up to 16 plain characters), as Synth Settings
  does, so the name is the synth's and not only the editor's: each G1-Emu instance keeps its own
  (flash.bin for the standalone, the DAW project for the plugin), which is what tells them apart.
  Tried by Javier on the window (2026-10-08).
- **A new G1-Emu instance gets a name of its own** (2026-10-06). A new plugin instance starts as a
  copy of the standalone, name included. When an emulator this editor connected by itself still has
  its factory name ("Modular") or answers to a name another connected synth already has, the editor
  gives it one from a short list ("G1 Basalt",
  "G1 Nebula"...) and stores it in the synth, as a rename would. Never a real G1 nor a port set by
  hand; the emulator itself keeps its factory behaviour. Not tried on the window yet.
- **Ports follow the emulators** (2026-10-06). A G1-Emu instance found on its direct link switches
  its port on (Enabled in MIDI Setup) and connects; when the instance goes, the editor switches that
  port off again, its row leaves the slot panel, and if it was the synth being edited the editor
  moves to one that is still connected. A port switched off by hand in MIDI Setup stays off.
- **Only the windows of the synths that are there** (2026-10-06). On startup only Port 1's slot
  windows come back from the saved layout; another synth's windows open when it connects (its
  enabled slots, as before) and close when it disconnects, so the work area no longer starts full of
  "No patch open" windows for synths that are not there. Editor Options > Reopen Every Slot Window
  of the Last Session brings back every window left open instead, and keeps them open.
- **The slot panel has a frame** (2026-10-06): a rule that ends the inspector above it, a "SYNTHS"
  header with how many are connected, and a margin before the status bar. When more G1-Emu
  instances are running than there are free ports, the header says how many are waiting in the
  warning colour instead of leaving them out silently. The load bar loses its white marker: the
  colour edge and the percentage say the same. MIDI Setup scrolls its port groups, with OK,
  Cancel and Apply always in sight.
- **The slot panel shows only the synths that are there** (2026-10-06). Port 1's row always, any
  other port's row while it is connected or connecting, or while it is the one being edited; the
  View menu's slot list follows. The bar's height follows the rows.
- **Two synths at once, the way the original editor does it** (2026-10-05, #84, #88; tried by
  Javier with a real G1 and G1-Emu at once). MIDI Setup is now one group per port (In, Out, Enabled and
  the synth's Status, with OK / Cancel / Apply), and each enabled port is its own connection with its own
  four slots. Slots are numbered globally (synth * 4 + slot), so patches, windows, undo and snapshots keep
  working with a bigger range; `SynthHub` (`source/midi/SynthHub.h`) turns a global slot into its synth and
  its local slot, and the calls that carry a slot are routed by it. The slot panel has one row per synth
  (click its name to edit that synth), each patch window is titled with its slot, patch and synth ("Slot A - Bella - animatek", or the port until the synth says its name), the tiling is a grid
  from four windows up, and the saved ports of the first synth keep their old settings keys. The MCP bridge
  takes an optional `port` (1-based) on every slot tool. Slot sets, the bank browser and the bank transfers
  follow the synth being edited. Eight ports since 2026-10-06 (the original editor has four; G1-Emu's direct link
  serves eight instances): the number is `kMaxSynths` in `source/midi/SynthHub.h`. The saved window
  order uses one character per slot from 0-9a-v (32 slots) and the open-window masks are unsigned. The "show/hide slot" menu ids moved to 1000+ (they overlapped the theme
  list's 200+), and the window order is saved in hexadecimal so sixteen slots fit.

### Fixed

- **Plugin on macOS: the editor no longer takes over the DAW's menu bar** (2026-10-08, #95). The
  editor set its menus as the application's menu bar whether it ran as the app or inside a host, so
  after opening it in Ableton the host's own menus (Settings, opening a project) were gone. Only
  the app sets them now (`JUCEApplicationBase::isStandaloneApp()`); in a DAW the menus stay in
  the editor's window, where they already were. Not built or tried on a Mac yet.
- **Synth Settings: Global Sync is the number of quarter notes, 1 to 32** (2026-10-08, #92). It was
  a checkbox that wrote 1 (2 quarter notes) whenever it was ticked, so pressing OK, even without
  touching it, turned a G1 set to 4 quarter notes into 2. It is now a selector like the MIDI
  channels, showing the field plus one as the G1's own GLOBAL SYNC page does
  (`SynthSettings::globalSyncQuarters()`). Checked: `tests/test_synth_settings_clock.cpp` (1-32
  through an encode/decode round trip) and by Javier on a synth (2026-10-08).
- **Opening a patch from the Disk browser (or File > Open) closed the editor** (2026-10-06). The
  slot chooser was filled with every slot of the editor (32 now, eight synths of four) into an
  array of four, and it was handed a global slot as if it were 0-3. It now lists the four slots of
  the synth being edited, labelled with it (2A..2D), and loads into that synth's slot. Compiles;
  not tried on the window yet.
- **No "No synth" row for Port 1 when the only synth is on another port** (2026-10-06). Port 1's
  row was always shown; it now follows the same rule as the others: there while connected,
  connecting or being edited, so the panel is never empty.
- **Emulators found at startup: renamed in a loop, or counted as gone** (2026-10-06). Seen with three
  G1-Emu plugins in Bitwig and NME's log: (1) the automatic name was sent before the synth had a
  patch, with patch id 0, so the synth ignored it, came back "Modular" and was renamed again and
  again; it is now one try per connection, made once the synth has a patch (checked: "G1 Ferro"
  sent with pid 1 and confirmed by the synth). (2) A synth on the direct link gets 15 s to answer
  the greeting, which is said again every 3 s, instead of 3 s: emulators sharing a DAW's CPU can be
  slower than a G1. (3) A synth that has not answered yet is "Disconnected" with its link still
  open: its port is no longer switched off nor its windows closed for that, nor given to another
  instance; only a connection that is really closed does that.
- **Every synth's name, not "Modular"** (2026-10-06). On connecting, only the synth being edited was
  asked for its settings (where its name is) and its bank list; its ports were saved and its slots'
  edits re-enabled only for it too. All of that is done for every synth now, so a real G1 called
  "animatek" beside G1-Emu reads "animatek".

## 0.20.0 — 2026-10-05

### Added

- **The slot panel is now a synth row, like the original editor's** (2026-10-05, #88, first step). The four `A : PatchName` rows are one line: the `A B C D` buttons, the synth's name in a box (dark, as the synth being edited) and its DSP load as a green-to-red bar, which is what its slots add up to, with a marker at the value and the percentage under it; it refreshes with the LED blink, so edits reach it without every call site saying so. The slot LED is a bar under each letter (blinking = focused, fixed = enabled, off = disabled), LOCAL is an orange dot on the button; click, Ctrl+click, right-click and dropping a patch on a button work as before. The patch names per slot are no longer listed here (they are in the header bar and the sub-window titles). The `MIDI`, `Library` and `Store` buttons are gone from the panel: MIDI Settings opens with **Ctrl+M** (also in the Device menu), the library folder is in Editor Options and Store to Bank in the Device menu. One synth for now; the row is meant to repeat up to four (#84).
- **Where the editor is connected, in the status bar** (2026-10-05, #83, first part). A label on the right reads `Real G1 (port)`, `G1-Emu (port)` or `Not connected`. Until G1-Emu has its direct link (G1-Emu#8) the emulator is told by its port name (`G1Emu`, `G1Emu 2`, ...). `source/midi/SynthLink.h`, `tests/test_synth_link.cpp`.
- **Theme editor** (2026-10-05, #90, step 2; the colour options asked for by Grant). View > Theme > Edit Theme Colours opens a window with a swatch per colour, grouped: LEDs and meters, cables and matching jacks, morph knobs, sequencers, knobs, modules and the app. The canvas follows live while a colour is dragged; Save writes a user theme file, closing without saving restores the chosen theme. New colours: NoteSeqA/CtrlSeq slider grip, EventSeq lit step, NoteSeqB notes and playhead note; left empty they keep the old derived look.
- **Theme files and a user theme folder** (2026-10-05, #90, step 1). A theme can be saved by name to `~/.AnimatekNME/themes`, reloaded and opened from View > Theme. Grant's drawing code now carries his credit in its headers (licence confirmed by him).
- **Hardware look: an optional skeuomorphic way to draw the canvas** (2026-10-05, #89;
  code by Grant (teezdalien), a Patreon supporter, integrated by Claude). Knobs, jacks,
  module faceplates, displays, sliders, LEDs, meters and cables are drawn as physical
  hardware instead of flat shapes. It is a render style, not a theme: it works over every
  theme, like Wireframe, is off by default and is ignored while Wireframe is on. `Ctrl+H`
  (macOS: `Cmd+Shift+H`), View menu, or Editor Options > Appearance, where a knob style
  can be picked: Domed cap, Black knurled, Aluminium knurled (renamed from Grant's
  original names to avoid a trademark). All the drawing is in the new header
  `source/ui/SkeuoDraw.h`, in canvas coordinates, so hit testing and cable anchors are
  untouched. Builds and the unit tests pass; Javier looked at it with the Release build and
  it runs smoothly (the Debug build is visibly slower). Not measured on a very large patch,
  and **Grant has not yet confirmed the licence of his contribution.**

- **Flat knobs, and an "Animatek Rack" theme** (2026-10-05, #89; Claude, at Javier's
  request). A second knob look for the normal (non-hardware) mode, taken from the Animatek
  modules for VCV Rack: a disc with a thin rim, a slightly different face, a pointer, and
  the value painted over the rim (bipolar ranges fill from the centre). Editor Options >
  Appearance > "Flat knobs"; off by default, ignored with Hardware look or Wireframe on.
  The colours follow the theme: light disc and dark pointer on light themes, dark disc on
  dark ones, and the arc takes a new per-theme colour (`ColorScheme::knobArc`: the palette's
  blue, or indigo on the light themes). A morph group still colours the rim. New theme
  **Animatek Rack**, last in the list so saved theme indices do not move: bluish graphite
  panels, pale blue-grey text and the style guide's accents. Builds, tests pass, and Javier
  looked at it on the Release build; some themes still need their colours polished.

### Changed

- **Sine Bank: the ratio arrows sit beside the tune knob** (2026-10-05, #89; Grant,
  integrated by Claude). The two-halves bar under each ratio window hid the "Tune" label.
  Drawing and hit test now take the arrow rectangles from one helper
  (`source/ui/PartialArrows.h`) so they cannot drift apart, and the first column is moved
  3 px in from the module's left edge.

- **A patch fetch skips the common area's parameters and names when it has no
  modules** (2026-10-04; Claude, from the original editor, see
  `../G1originaleditor/notes/12`). The original asks for the common area's
  `4C 00` and `4E 00` only when its module list is not empty. NME asked for
  both always, two round trips for nothing on most patches. Once the common
  module list comes back empty those two requests are dropped from the queue
  and counted as received, so the patch does not read as incomplete. The poly
  area is never skipped. Tried on G1-Emu with a patch with an empty common
  area (the synth answered 11 sections instead of 13, patch received complete,
  34 poly modules as in the `.pch`) and one with common modules (13 sections as
  before). Not tried on a G1. Unit test for `moduleDumpCount` added.

### Fixed

- **Buttons sometimes needed two clicks** (2026-10-04, #82 by Nocticore; Claude).
  `mouseDrag` had no case for a button, so the pointer drifting a pixel during a
  click fell into the generic path, which puts the parameter back to the value it
  had when the press began and sends it: the new value went out, then the old one
  a few ms behind it, exactly as in Nocticore's SysEx dumps (`04 03` then `04 00`;
  mute `01` then `00`). A button now ignores drags. Found by reading the code and
  matched against the dumps; **not reproduced or tried on a synth or with a
  trackpad.**

- **Patches wrapped in a MacBinary header open** (2026-10-04, #87; Claude). Old
  Mac patches carry 128 binary bytes (name, type `PCH `, creator `NORD`) before
  the text, and its leading 0 made the reader see an empty file. The header is
  now taken off (`PchFileIO::patchTextFromBytes`). Tried on all six of them in the
  community archive; unit test added.

- **Synth error codes 3, 5 and 6 were mislabelled** (2026-10-04; Claude, from the original
  editor). NME called 5 "no slot focused" and 3/6 "non-fatal warnings". The original editor's
  own table says 3 = "Error in synth", 5 = "Stream execute error. Synth may be corrupted.
  Please turn it off and on." and 6 = "Unfinished bubble error". The numbering was checked on
  G1-Emu (a bad checksum comes back as 4, as in that table); 3, 5 and 6 were not provoked.
  One function, `synthErrorName`, now serves both the console and the status bar, which had
  their own copy. The MCP `synth_error` event carries the new description text. Unit test added.

- **The module bar listed modules in modules.xml order, not the original's**
  (2026-10-04, #81 by Nocticore; Claude). Each category now follows the order of
  the original editor's icon bar (read off its screenshots in
  `Implementaciones/Icon Bar Icons`): Keyboard, Keyboard Patch, MIDI Global, ...
  in In/Out, Master Osc first among the oscillators, and so on. Also applies to
  the module tree. A module missing from the list goes last. Mixer, Audio and Logic were first read off icons and then corrected against the original exe's own menu builder (`G1originaleditor/notes/02-orden-real-barra-modulos.md`).

- **Oscillator note names jumped an octave at F#** (2026-10-04, #80 by
  Nocticore; Claude). `fmtNote` rounded the octave instead of flooring it, so
  every note from F# up read an octave high. Same cause as NoteSeqB's #76.
  Unit test added.

- **Sine Bank: the ratio arrows reset an oscillator's level** (2026-10-04,
  reported by Grant on Patreon; Claude). The arrows reset the fine detune as a
  hard-coded `p3`, which on `OscSineBank` is osc 1's level, not any fine. The
  fine is now the parameter after the coarse. Builds; not tried by ear.

- **Patches lost a module and a cable, or put everything in the common area**
  (2026-10-02, Javier's request; Claude; #85, #86). The per-area sections of a
  `.pch` open with the area number, and the reader took it from the first line
  and the rows from the second on. Files that glue the first row to the area
  (`1 1 18 1 10`) lost that module or cable without a warning (1,344 patches
  of the community archive), and files with `\r\r\n` line endings read the
  area from an empty line as 0, so every module went to the common area (9).
  `PchFileIO::splitAreaRows` now skips empty lines and keeps whatever follows
  the area as the first row, for `[ModuleDump]`, `[CableDump]`,
  `[ParameterDump]`, `[CustomDump]` and `[NameDump]`. Verification: two new
  test cases (`test_pch_area_rows.cpp`) that fail without the fix; full suite
  passes, also under ASan/UBSan; `nme_pch_dump` over the 29,639 readable
  archive patches against g1-taller's reader: 27,763 identical (26,478
  before), none left with #85 or #86, the rest only editor decisions (empty
  titles filled in, titles cut to 16, clamped values) or odd files.

### Added

- **The synth's display follows the knob you grab** (2026-10-04; Claude, from a capture of the
  original editor against G1-Emu). Like the original, NME now sends a `ParamFocus` (cc 0x13, sc
  0x2F, no checksum) the first time a different parameter is moved in a slot, from the canvas, the
  inspector, the knob floater or the morph knobs, and then the value. The frame is byte for byte the
  captured one (unit test). Undo, morph sweeps and randomize still send values only, so they never
  move the synth's focus. The emulator does not answer a focus, so **what the G1's display does
  with it has not been seen yet**: check on hardware.

- **Incoming checksums are checked, and a `CableRecolor` message exists** (2026-10-04;
  Claude, from reading the original editor with Ghidra, see `../G1originaleditor`).
  `SysEx::decode` now reports whether a frame carries a checksum (header bit 4, the
  bit the original reads) and whether it matches; `NmProtocol` counts and logs a
  mismatch but still dispatches the frame, because nothing is known to fail yet and
  dropping on a misread flag would cut the link. `RecolorCableMessage` (sc 0x54) is the
  original's way of recolouring a cable on the synth; nothing calls it, so cable colour
  still changes only in the editor. Unit tests added (3 cases). **Neither has been tried
  on a synth.** Docs: the envelope is `F0 33 [cc|slot] 06`, not `F0 33 06 [cc|slot]`
  as `CLAUDE.md`, `AGENTS.md` and `RESEARCH.md` said.

- **`nme_pch_dump`: a reading battery for the patch loader** (2026-10-01,
  Javier's request; Claude). A console target next to the tests
  (`tests/pch_dump.cpp`): it reads every `.pch` path on stdin with `PchFileIO`
  and prints, one JSON line per patch, what NME understood (modules with
  their parameter, custom and title values; cables as pairs of ends). The
  `g1-taller` repo compares that with its own reader over the 29,639 readable
  patches of the community archive: 26,478 match, 1,784 differ only by editor
  decisions (empty titles filled with the module name, titles cut to 16,
  out-of-range values clamped), and the rest are real reading bugs: #85 (area
  number on the first row: 1,344 patches lose a module and its cables), files
  with `\r\r\n` line endings (9 patches: everything lands in the common area)
  and MacBinary-wrapped files NME cannot open (10). Verification: builds; ran
  over the whole archive in ~45 s.

## 0.19.0 — 2026-09-27

### Added

- **MIDI settings: Reconnect, and a dialog that follows the connection**
  (2026-09-27, Javier's request; Claude). While connected the dialog offers
  **Reconnect** beside **Disconnect**: the handshake again on the ports chosen
  in it, so switching between a real G1 and G1-Emu is one click
  (`ConnectionManager::connect` already drops the old connection first). Enter
  presses Connect/Reconnect, never Disconnect. Also fixed: the dialog kept the
  state it opened with, so Connect stayed Connect after the synth answered;
  `MainComponent` now passes it every connection change while it is open. The
  dialog is a little wider for the status text. Manual: chapter 1, English and
  Spanish. Verification: builds; Javier tried Reconnect and the switch between
  synths in the dialog.

- **MCP: choose the MIDI ports and reload a slot from the synth** (2026-09-27,
  Javier's request; Claude). Four bridge tools: `list_midi_ports`,
  `connect_midi(input, output)`, `disconnect_midi` and `fetch_patch(slot?)`.
  `connect_midi` does what the MIDI settings dialog does, naming a port by id,
  exact name or a part only one port has (`McpRules::matchPort`); anything
  ambiguous or unknown is refused with the list, because on a machine with
  G1-Emu and a real G1 the wrong port is the wrong synth. `fetch_patch` asks the
  synth for a slot again (`MainComponent::refetchSlotFromSynth`), refused while
  another transfer runs. Also fixed: `get_synth_status` kept reporting the
  previous synth's name for a second or two after switching; it is now null
  from a disconnect until the new synth sends its settings.
  Verification: builds; 4 new test cases (id, name, exact over partial,
  ambiguous and empty names); full suite passes, also under ASan/UBSan. Live:
  switched three times between G1-Emu (`PC Port`, "Modular") and the real G1
  (`UM-ONE`, "animatek"), the name read null right after each switch and then
  the right one; ButohDrone fetched back from both matched the file section by
  section except the header's 3-bit `unknown4`, which the OS itself rewrites.

- **Slot sets: save the four slots as one sound and load them back together**
  (2026-09-13, Javier's request; Claude). Layered patches, one per slot, only
  make their sound as a group, and the G1 cannot store that: a bank position
  holds one patch and performances only arrived with the G2. **File > Save Slot
  Set...** asks for a name, optional notes and, per slot, *Include patch*,
  *Switch slot off* or *Leave as is*, so a set can be two or three patches. It
  writes `Sets/<name>/` in the preset library: a copy of each patch with its
  `.var`, named after the slot letter, and a `<name>.nmset` JSON manifest
  (`source/model/SlotSet`). **File > Open Slot Set...** or a double click on the
  new **SET** entries of the Disk tab (with their own filter) says what goes
  where and what it replaces, then loads the patches one at a time, each
  waiting for the previous upload's ACK, switches slots on/off as saved with a
  single mask message (`ConnectionManager::setSlotPins`) and moves focus to a
  slot the set leaves on, since the synth never disables its focused slot.
  Disconnected, it loads LOCAL and touches no enable state; a failed upload
  leaves that slot LOCAL and is reported at the end. Manifests naming files
  outside their folder, unknown modes or a newer version are refused. The bank
  location is recorded (`414`) but not used yet: loading always uses the set's
  own copies. Manual: chapter 4 *Slot sets* and chapter 6 `.nmset`, English and
  Spanish. Three starter sets (Mareas en Re, Horizontes, Fractura) were created
  in the library from `patches/*-ABCD/`, bank numbers 406–417.
  Verification: builds; 8 new test cases (manifest round trip, refusals, file
  and folder names, bank numbers, enable mask and focus); full suite 105 cases,
  2,859 assertions, also under ASan/UBSan. Javier tried it the same day and
  reports that it works.

- **Twelve original G1 patches and a private ABCD patch guide** (2026-09-13,
  Javier's request; Codex). Bank 406–409 holds Mareas en Re with the user's
  live tweaks preserved and slot-letter names. This includes A at 115 BPM
  and B at 52 BPM with its clock stopped. Bank 410–413 adds Horizontes:
  four continuous drones with independent smooth random sources, quantized
  melody/countermelody, and no clocks, sequencers or triggered envelopes.
  Bank 414–417 adds Fractura: kick/sub, FM metal/tom, digital hats and acid
  voice, with 4:3, 8:3 and 3:2 internal clock ratios and 5/7/11-step cycles.
  New parts start at 132 BPM with free phase between slots. Pitched voices
  share D harmonic minor. All twelve have eight knobs and two morph groups.
  The final working slots hold Horizontes. Later live A-drone and D-techno
  performances are also preserved as separate snapshots; the latter was
  reconstructed from the reported parameter/morph events before restoring
  the drones. Files and limits: `patches/README.md` and
  `patches/generative-collections/verification.json`.
  Verification: all eight new patches parsed and loaded on G1 OS 3.03,
  four enabled slots with one voice each, live generator/sequencer activity,
  bank cache listing all twelve names at 406–417. Intermittent B upload
  timeouts were recovered from disk; no synth errors after recovery through
  event 464. Parameter ranges, morph endpoints, scale masks, eight knob
  assignments per new patch and connected audio paths validated. Two short
  stereo-mix captures through Komplete Audio 6 contain signal with no clipped
  samples (techno peak −13.51 dBFS; drones −11.72 dBFS); these are not isolated
  stems or a listening assessment. No power-cycle or memory-recall test.
  The patches and their guide live outside the repository (`patches/` is not
  tracked) and are not part of the release.

- **Key Quantizer scales on any root, and the one it is on now** (2026-09-13,
  Javier's request). The right-click menu already had sixteen scales, all on C and
  undocumented, so A minor meant choosing C's natural minor and moving every switch
  by hand. The **Scale** submenu now opens with what the switches spell at the
  moment, then Chromatic, then one list per root from C to B, and the current scale
  is ticked. Every scale with those notes is ticked, since the switches do not know
  the root: the white keys are C Major, A Natural Minor and D Dorian at once. New
  scales: Phrygian Dominant (Andalusian), Double Harmonic, Hungarian Minor,
  Neapolitan Minor and Major, Hirajoshi, In-sen and Diminished (H-W). Scales are
  written once as intervals in `source/model/KeyQuantScales.*` and moved onto the
  switches for the root chosen.
  Verification: `tests/test_keyquant_scales.cpp` checks that the sixteen scales on
  C write exactly the switches the old menu did, the move to other roots (E
  Andalusian is E F G# A B C D), recognition of every scale a set of switches
  spells, and the switch ids against the module description; the suite passes, 97
  test cases / 2,766 assertions, plain and under ASan/UBSan. **Not verified:** the menu on screen. Choosing a
  scale is still one undo step per switch, as it was.

- **Replace a module with another of its family, from its right-click menu**
  (2026-09-13, Javier's request). Turning a FilterE into a FilterD used to mean
  deleting it, adding the new one and wiring it all again. "Replace with" lists the
  module's own family, each entry with its DSP share and how many cables it would
  drop, and swaps it in place as one undo step. It keeps the position, the name if
  the module was renamed, the cables on connectors the new type also has (by name,
  or where only one choice exists: FilterD's lp into FilterE's single out), the
  values of parameters with the same name and range, and the knob, morph and MIDI
  CC assignments on those parameters. Anything else is dropped and said in the
  status bar, never rewired to a plausible guess: an OscA's sync does not become an
  OscB's FM input. A taller module pushes the ones below it down the column, or is
  refused if the column has no room. The MCP bridge gets the same as
  `replace_module`. Logic in `source/model/ModuleReplacement.*`, the undoable swap
  in `ReplaceModuleAction`.
  Verification: `tests/test_module_replacement.cpp` covers the connector and
  parameter matching against the real module descriptions, the family list, and a
  swap with a cable, a knob, a morph and a CC through undo and redo; the suite
  passes, 92 test cases / 2,398 assertions, plain and under ASan/UBSan. Javier
  tried it in the editor the same day and it works; edge cases to come from use.

- **The MCP bridge can read the synth back, and assign knobs, morphs and MIDI CCs**
  (M1, and the groundwork for testing against hardware, 2026-09-13). Until now a
  client could send edits but never learn what the synth made of them. Thirteen new
  tools. `get_synth_status`: connection and synth OS version, the slot the synth
  has focused versus the editor's active tab, transfers in flight, and per slot the
  patch, LOCAL, enabled, voice count and bank location. `get_events`: a 512-entry
  log of synth errors, connection changes, values the synth reported itself (a
  front-panel knob, a morph dial, a MIDI CC), slot focus and enable changes, patches
  received or incomplete and voice counts, read with a cursor that says when the log
  wrapped. `read_lights`: per-module LEDs and meters for the focused slot. `list_bank`: the patch name in
  each position of a synth bank, so a store can pick a free one.
  `list_assignments`, `assign_knob`/`unassign_knob`, `assign_morph`/`unassign_morph`,
  `assign_midi_cc`/`unassign_midi_cc`, and `set_morph_value` and `play_note` to hear
  or meter the result. Assignments go through the same undo actions as the canvas. A
  knob or CC already in use is refused unless the caller asks to replace it, and one
  undo then gives it back; morph groups are capped at the G1's 25 assignments; knobs
  are named as on the panel ("Knob 7", "Pedal"), and a bare "7" is refused as
  ambiguous. `set_parameter` now shares its parameter lookup with the new tools,
  with the same behaviour.
  Verification: `tests/test_mcp_event_log.cpp` (cursor, limit, wrap-around) and
  `tests/test_mcp_rules.cpp` (knob names, ranges); the full suite passes, 86 test
  cases / 2,284 assertions, plain and under ASan/UBSan, and `server.py` registers
  all 29 tools. Against a G1 (OS 3.03) the same day, in a scratch slot: a patch
  built over the bridge, notes played, the ADSR's gate LED and the LFO's LED read
  back through `read_lights`, knobs assigned, moved, refused when in use and
  removed, a morph group put on a knob, two morph assignments with ranges, a CC,
  the morph dial turned and everything unassigned again. 44 calls, and no synth
  error or disconnect in the event log. **Not verified:** the sound itself, which
  nobody listened to on this side, and the front-panel LEDs. The G1 sent no
  voice-count change while notes played, so `voice_count` is not a way to tell a
  note sounded. LOCAL slots still receive edits while connected (S4).

### Changed

- **Disk tab type filters are text chips now, not icons** (2026-09-18,
  Javier's request; Claude). The six abstract icons (grid, sheet, brackets,
  stacked squares, bars, a struck-out "2") said nothing about what they kept.
  Each filter is now a neutral chip with the word its rows carry (ALL, PATCH,
  SNIP, BANK, SET); only the active one is highlighted, so the row tags stay
  the one place with colours. Chips never cut their label: on a narrow panel
  the padding tightens instead. *Hide PCH2* was drawn like one more filter though it
  narrows whichever one is active; it is now a **Hide 2.10** checkbox next to
  the file count. The count line no longer trails the library path, which
  never fit; the path is its tooltip now.

### Fixed

- **The source builds again with the compilers CI uses** (2026-09-27; Claude).
  `KeyQuantScales.cpp` used `size_t` without including `<cstddef>`, which this
  machine's compiler forgave and CI's did not: every push since the Key
  Quantizer scales failed to build there. Verification: CI green again.

- **Closing G1-Emu (or unplugging the MIDI interface) disconnects the editor**
  (2026-09-27, found testing against G1-Emu; Claude). The ports vanished and the editor went on saying "Connected",
  sending into nothing, until the user reconnected by hand; nothing reported
  it, because a synth that is gone cannot time out a request nobody makes.
  `MidiDeviceManager` now listens to JUCE's device-list changes
  (`MidiDeviceListConnection`) and, when a port it has open leaves the system,
  the connection drops with "MIDI port gone: <port>" (`ConnectionManager::
  disconnect` takes the reason). Verification: a new test opens a virtual port
  as the synth, connects, destroys it and expects the disconnect (fails without
  the change; skipped where virtual ports cannot be made); the suite passes.
  Live: Javier closed G1-Emu with NME connected and it showed "MIDI port gone".

- **A patch loaded from the synth's front panel arrives whole** (2026-09-27,
  found testing against G1-Emu; Claude). Loading
  from the panel ended in "Incomplete Patch Load: 0 of 13 sections", and the
  editor looked disconnected until the deferred fetch caught up. The OS
  announces such a load with two NewPatchInSlot in a row (pids `0b` then `0c`
  in the capture); the editor's RequestPatch was answered with the first, the
  second landed while the 13 GetPatch went out with the first, and the synth
  answers a GetPatch with a pid the slot no longer has with a bare ACK and no
  section. Now a newer pid on the slot being fetched restarts the fetch
  (dropping the GetPatch still queued, `NmProtocol::discardQueued`), a newer
  pid while the request is unanswered makes the answer ask again, only the
  RequestPatch answer (ACK `0x36`) starts a fetch, and a stalled fetch whose
  slot has moved to another pid asks for the patch again instead of the same
  sections. Verification: a new test replays the captured exchange in both
  orders (fails without the change); the suite passes. Live: Javier loaded
  patches from G1-Emu's panel with NME connected and each one arrived.

- **A failed upload, a silent synth and a switch of synths no longer leave the
  editor pretending** (2026-09-27, found testing against G1-Emu; Claude). Three
  things the tests turned up, all about the editor believing a slot matched the
  synth when it did not:
  - An upload that timed out or was rejected only put a message in the status
    bar: the slot stayed as if uploaded, with its synchronizer sending edits to a
    synth slot holding another patch. Now the slot turns LOCAL, its synchronizer
    goes, the status bar says so, and the MCP log gets an `upload_failed` event
    (`ConnectionManager::setUploadFailedCallback`).
  - After such a timeout, or an unanswered patch request, the editor stayed
    "Connected" to a synth that answered nothing. It now says hello and, if
    nothing at all comes back within the reply timeout, marks the synth "not
    responding" (disconnected, port kept open, per-connection state forgotten
    through the new `forgetSynthState`); it reconnects by itself as soon as the
    synth speaks again.
  - Losing the connection now turns every loaded slot LOCAL and drops its
    synchronizer, and connecting no longer gives a LOCAL slot one. Switching
    from G1-Emu to the real G1 left slot A showing the emulator's patch, not
    LOCAL and synced, for the ~3.5 s before the new synth's patch arrived, so an
    edit then went to the real synth's own patch.
  - Module names are held to the G1's 16 characters in `Module::setTitle`, the
    one place every path goes through; renames already were, but a `.pch` with
    longer names loaded them whole and the synth gave them back cut, so two
    patches in bank 9 no longer matched their own files.
  Verification: builds; 2 new test cases (title limit, long name from a file);
  full suite 121 cases, 2,935 assertions, also under ASan/UBSan. Live against
  G1-Emu: with the emulator made to hang (G1-Emu's `G1_SINGLEOP_CACHE=1`) the
  upload timeout gave `upload_failed`, slot A LOCAL and "Synth not responding"
  3 s later; switching G1-Emu -> real G1 -> G1-Emu showed slot A LOCAL until
  each synth's patch arrived (no writes to the real G1); the two bank 9 patches
  now round-trip with no difference.

- **The Synth Settings dialog shows the master tune centred on 0** (2026-09-27). The
  setting is a signed byte, 0 = in tune, -127 to 127 cents, as nmedit's editor reads
  it; NME took 64 as the centre, so Javier's G1, at 0 on its own display, showed as
  -64 cents, and saving the dialog would have detuned it. `SynthSettings` gets
  `masterTuneCents()`/`setMasterTuneCents()`, the dialog's slider now runs -127..127.
  Verification: `tests/test_synth_settings_clock.cpp` reads 0 cents from a real reply
  and round-trips -127, -10, 0, 25 and 127 through the encoder; suite green plain and
  under ASan/UBSan, the app builds. Javier opened the dialog against his G1 with this
  build: Master Tune 0, +0 cents, as on the synth's own display.

- **The Synth Settings dialog shows the MIDI clock source the right way round**
  (2026-09-27). The bit is 1 for Internal and 0 for External, and NME read it the
  other way: Javier's G1, set to Internal at 100 BPM on its own display, showed as
  External, and choosing Internal in the dialog stopped the synth's master clock, so
  every patch clocked by MIDIGlobal (sequencers, arpeggios) fell silent. Found in
  G1-Emu, whose OS starts the internal clock only on 1 (G1-Emu `NOTES.md`, "The master
  clock"). `SynthSettings` now says what the bit means (`clockIsInternal()`,
  `setClockInternal()`), the dialog uses them, and settings not yet read from the
  synth default to Internal.
  Verification: `tests/test_synth_settings_clock.cpp` decodes a real settings reply
  whose bit is 0 as External and round-trips both values through the encoder; the
  suite passes plain and under ASan/UBSan and the app builds. Javier opened the
  dialog against his G1 with this build: Internal, 100 BPM, as on the synth's display.

- **The keyboard floater no longer leaves notes stuck on the synth** (2026-09-26,
  G1-Emu issue #4, "the keyboard floater stacks notes"). The G1's OS takes the
  editor's note messages as one key, not a keyboard: a press stores its note and
  sets the key down, a release sets it up without looking at the note, and only the
  key's changes become note-on and note-off. Two editor notes that overlapped (the
  floater's repeat and drone modes, or two `play_note` calls from the MCP) left one
  sounding for ever. Checked on a real G1 with a gate-only test patch, whose gate
  LED stayed lit after both notes were released; the G1-Emu emulator does the same
  (G1-Emu `NOTES.md`, "The editor's keyboard is one key"). `ConnectionManager` now
  sends every editor note through `EditorKey` (`source/midi/EditorKey.h`): a press
  while another note is down releases that note first, and a release of a note that
  is no longer down sends nothing. The editor's keyboard stays monophonic, as the
  synth makes it; chords still need the regular MIDI input.
  Verification: `tests/test_editor_key.cpp` covers a lone note, a second press,
  releases in either order, a repeated press and a reset; the suite passes plain and
  under ASan/UBSan. On the G1-Emu test bench, the sequence it produces for two
  overlapping notes plays the second note (330 Hz for note 64) and ends silent,
  where the raw overlap left a note at full level. Not yet tried from the editor
  against the real synth.
- **`Ctrl+R` leaves modules excluded from mutation alone** (2026-09-13, reported by
  Javier). The manual said locked parameters and excluded modules are never
  touched, but `randomizeSlotParameters` only checked locks, so "Exclude from
  Mutation" protected a module from the Patch Mutator and the MCP bridge and not from
  `Ctrl+R` or `Ctrl+Shift+R`. Both now skip excluded modules, and the status bar says
  how many were left alone, or that nothing was randomized because everything left
  is excluded. To make the exclusion usable for this: the menu item is now **Exclude
  from Random & Mutation**, it is also on the right-click menu of a selection (one
  state for all of it: exclude them all, or include them all again when all already
  are), and the red frame marking an excluded module is drawn always, not only in
  Mutator mode. The manual also said `Ctrl+Shift+R` spreads values around the current
  ones; the code centres them on the middle of each parameter's range, and the manual
  now says so. Verification: built, full test suite passes (97 test cases); the
  randomize path and the menus have no unit tests. **Not verified:** on screen.

- **A store to a bank no longer gets lost when it follows an upload** (2026-09-13).
  Storing a patch uploads it first and sends the store as soon as the synth ACKs
  the upload, and that store went out raw, without waiting for an answer. Of four
  stores in a row made over the MCP bridge, one never reached the bank, with no
  error on either side: only the synth's bank list, fetched again, showed the gap.
  The store now goes through the ACK queue, as `storeLoadedSlotToBank` already did.
  Verification: the missing patch was stored again, and all four positions read
  back from a patch list fetched fresh after reconnecting. The failure depends on
  timing and was seen once, so this is the likely cause, not a reproduced one.

- **The bank list follows a store** (2026-09-13). The editor fetches the synth's
  patch names once, on connect, and a store never updated them, so the patch
  browser and `list_bank` went on showing the stored position as empty, or under
  its old name, until the next connection. The stored name is now written into the
  list and the browser is refreshed. Built and tested, not yet seen on screen.

- **Undoing a morph assignment no longer leaves it drawn on the knob** (2026-09-13).
  A morph is held twice: in the patch's assignment list, which is what is saved and
  sent, and in each parameter's own group and range, which is what the canvas and
  the inspector draw. The canvas copied the list into the parameters only when a
  patch was set, and the undo actions touched only the list, so Ctrl+Z took the
  morph out of the patch but left it drawn until the patch was reloaded. The actions
  now update both. Found by reading the code while adding the MCP morph tools, which
  set nothing on the parameter themselves. `tests/test_morph_assign_action.cpp` covers
  assign, range change, undo and redo; not yet checked on screen.

- **A failed backup no longer destroys the good one** (S2, 2026-09-12). Backing up
  all banks deleted every `.pch` in `Bank1`-`Bank9` before fetching a single patch,
  so a synth that stopped answering halfway through, a cancelled run or a
  disconnect left you with neither the new backup nor the old one. The download
  now goes to a staging folder beside the mirror, and the bank folders are
  replaced only once every patch has been fetched, parsed and written. Anything
  short of that (a failure, a timeout, a cancellation, a disconnect, or items
  never reached) discards the staged copy and leaves the previous backup exactly
  as it was, reporting that it was kept. If the move itself fails, the complete
  staged copy is kept rather than thrown away and its path is logged.
  Mirror semantics are unchanged but now applied at publication, so patches
  deleted on the synth still drop out of a backup that completed. An all-banks
  backup also refuses to start without a loaded patch list: every position would
  read as empty, which is how an empty mirror could replace a good one. The
  dialog's warning has been rewritten to say what now happens.
  Verification: `tests/test_bank_backup_safety.cpp` covers the two refusals,
  asserting the existing files and their contents survive untouched and no
  staging is left behind. Cancellation, mid-download disconnect, a partial fetch
  and a publication failure are **not** covered by tests: they need a patch list
  on the connection, which needs the injectable seam T1 calls for. Those paths
  rest on the staging design and still need hardware testing.

- **A patch loaded from disk goes to the slot you chose, with its own contents**
  (S3, 2026-09-11). The upload was deliberately addressed to the destination slot,
  but 200 ms later it read `currentPatch()`, which follows the focused tab. Switch
  tabs inside that window and the patch you had just switched to was uploaded into
  the slot the file was meant for, silently overwriting it. The delayed upload now
  addresses that slot's own patch, and a per-slot generation counter drops it
  entirely if the slot was loaded again, replaced by New Patch or filled from the
  synth in the meantime. The Patch Settings dialog had the same mismatch twice
  over: it applied its result to whichever patch had focus when the dialog closed
  and uploaded it to whichever slot the synth was looking at. It is now bound to
  the slot it was opened on, and does nothing if that patch is gone.

- **Adding a module sends its custom values** (S7, 2026-09-11). The synchronizer
  always passed an empty CustomDump, so OscA's frequency-display unit, the note
  sequencers' steps and every other custom control arrived at the synth as
  whatever default it chose for itself. The values are now collected in
  descriptor order, zeros included: the dump is positional, so a skipped zero
  shifts every later value. The encoder and its byte-for-byte agreement with
  jnmprotocol's reference OscA packet were already right and already tested; only
  the caller was empty. This was reported fixed in 0.18.0 and was not: the change
  was never committed and the release shipped without it.
  Verification: `tests/test_synchronizer_new_module.cpp` drives the real
  synchronizer against a real patch and the real descriptors, recording the frames
  off the protocol instead of a MIDI port, and checks OscA (one custom value) and
  NoteSeqB (two). Confirmed to fail without the fix. This has nothing to do with
  the G1 freezing when an oscillator was added: that was the corrupt patch left
  by an incremental `DeleteModule`, fixed and hardware-tested in 0.18.0. What
  was missing here is simply that the synth chose its own defaults for a new
  module's custom controls. Not yet exercised on hardware.

- **Disconnecting cancels the old MIDI session, not just its ports** (S1,
  2026-09-11). The protocol's sender captured a destroyed `MidiDeviceManager`,
  so a queued request drained after its timeout through freed memory. Detaching
  or replacing the sender now clears the queue and reply wait; input callbacks
  already posted to the message thread are invalidated before the ports close.
- Connection-owned ACK/parameter queues, partial downloads, bank locations and
  one-shot completion callbacks are cleared on disconnect. Delayed operations
  use a fresh cancellation flag per session, preventing settings/list requests
  and upload completions from crossing a reconnect. The settings-readback timer
  also had an unguarded `this` capture, reproduced under ASan before the fix.
  An interrupted upload still sends its terminating packet before detaching;
  an outstanding bank-upload callback receives failure once, never stale success.
- **MIDI lifetime regressions now run in the normal test target.** Immediate and
  queued sends share the existing transport callback, allowing frame recording
  and simulated replies without opening MIDI ports. Ten new test cases cover
  teardown, timeout, reconnect, queue cancellation and upload completion.
  Verification: full Linux Debug app build succeeded (existing warnings remain);
  all 75 cases / 2,153 assertions pass in Debug and ASan/UBSan, including five
  consecutive sanitizer runs with DISPLAY and WAYLAND_DISPLAY unset.
  Real port-open failure/reconnect and G1/platform smoke tests remain pending;
  no hardware was operated and no new release was published.

### Documentation

- Added [the post-0.18.0 development plan](POST_0180_PLAN.md): seven safety
  findings with regression criteria, integration/performance work, session recovery,
  patch and bank version history, library tags/favourites, comparison and MCP.
  The proposed release sequence is linked from the roadmap; the August plan is
  retained as historical context. This is planning only, not shipped functionality.

## 0.18.0 — 2026-09-10

### Added

- **Note sequencer steps can read as note names** (#76). A new **Read sequencer steps as
  note names** in Editor Options changes what a step says wherever a value is shown: hovering
  it, dragging it, the F5 overlay and the Inspector, which also accepts what it shows, so a
  NoteSeqB step can be set by typing `C4`. NoteSeqB reads absolute pitches on the same
  60 = C4 its piano roll is drawn around; NoteSeqA's steps are a bipolar control value whose
  zero is 64 and which only become a pitch once they reach an oscillator, so they read as the
  interval they transpose by: `0`, `+7 (G)`, `-1 (B)`. Off by default, and the editor's
  setting rather than the patch's: the note sequencers have no room left in the G1's patch
  format for a preference of their own.

- **Dragging a note in NoteSeqB's piano roll says which note it landed on** (#76). Every
  other parameter edit puts its value on screen while the mouse is down; the one gesture that
  sets notes did not. The badge appears over the step's own arrow button, so it reads in
  whichever of the two units the setting above asks for.

- **The Inspector marks the preset it recalled, and the arrows walk them**
  ([#60](https://github.com/animatek/Animatek-NME/issues/60)). Recalling a preset changed
  the module and left no trace of which one it had been, so a list of eight was eight
  identical rows and no way back to the one you liked. The recalled row is now marked, and
  with the list focused the up and down keys walk the presets **recalling each as they pass
  it** — the gesture wanted here is auditioning, not selecting and then confirming. They
  walk the visible rows, so a collapsed Factory folder is skipped by the arrows exactly as
  it is skipped by the eye, and the chosen row scrolls into view if it falls outside it.
  Nothing wraps.

- **Arrows to step through the disk preset browser**
  ([#60](https://github.com/animatek/Animatek-NME/issues/60)). Every preset asked for a
  double click, so auditioning a folder meant going back to the mouse for each file. Two
  arrows beside the counter load the previous and next entry outright, and in the list the
  arrow keys plus `Enter` do the same without leaving the keyboard. They walk the
  **visible** entries, so the search box and the type filters bound them exactly as they
  bound the list. Nothing wraps: the arrow greys out at either end, which on a long library
  is what is meant.

### Fixed

- **An orphaned LED no longer stays lit for good.** The sweep for dangling assignments
  dropped them from the model and stopped there: the synth still held the assignment and
  still had its LED on, and the editor no longer knew it existed, so no delete and no
  upload could ever reach it. Caught on "DRUM VICIUS": the patch arrived with an assignment
  dangling off Knob 16, the sweep threw it away, and deleting the modules sent deassigns
  for knobs 1-15 and 18 — not 16, because it was no longer in the model. The sweep now
  reports which knobs and which MIDI CCs it dropped, and installing a patch that came from
  the synth deassigns each of them.

- **Replacing a slot's patch no longer reads freed memory.** All four paths that destroy a
  patch — the one arriving from the synth, the MCP bridge's `replacePatchInSlot`, New
  Patch, and opening a `.pch` — detached the Inspector with `clearModule()`, which **keeps**
  its own patch pointer and re-arms the assignments list with it: the very patch the next
  line destroys. `clearSnapshots()` then walks that list and reads freed memory. It survived
  only because the freed container's module slots read back as null. They now detach with
  `setPatch(nullptr)`, the one call that drops both pointers; all four re-point at the
  incoming patch further down, as they already did. The crash this caused has been covered
  since #61, but the use-after-free underneath it had not been touched.

- **Deleting several modules at once puts their LEDs out, not just deleting them one by
  one.** The knob lights do not follow the patch: they move only for the incremental
  assign and deassign messages, and both are resolved against the patch the synth holds at
  that moment. A `deassign` lands if the synth still has the module the knob pointed at and
  if it is addressed to the current patch. Deleting a selection runs the actions back to
  back in a single pass, and one incremental `DeleteModule` or `DeleteCable` let out
  mid-pass was enough to move the synth's patch on: every deassign still to go was
  addressed to a patch that no longer existed, and the synth dropped it. Which is why one
  at a time worked and all at once did not. **Every** delete is now suppressed and synced
  by one full upload, even one that frees nothing: with nothing let out during the pass the
  synth's patch and its id hold still, and every deassign is valid. Knob assignment changes
  do not move the id themselves — the synth ACKs them with it unchanged.

- **An upload states only what the patch holds.** Blanket-deassigning the rest from there
  achieved nothing: after an upload that removed modules, the assignment the message names
  is already gone, the synth has nothing to act on, and the LED stays lit anyway. Putting a
  light out is the delete's job, before the module goes; lighting one is the upload's, once
  the synth has the module.

- **Deleting a module no longer leaves its assignments on the synth.** The editor's model
  did drop the deleted module's morphs, knobs and MIDI CCs, but there is no way in the
  protocol to unassign a morph, so an incremental `DeleteModule` left the synth's morph and
  knob maps naming the module that had just gone. Re-reading the patch brought those
  leftovers back into the editor and into the saved `.pch`: the patch was corrupt, and the
  rubbish latched onto whatever module landed on that index next. That is where the G1
  froze when an oscillator was added. A module that carried assignments is now synced by a
  full upload, which rewrites both maps; it is debounced and coalesced, so deleting a whole
  selection sends one. A module with no assignments keeps the cheap incremental path.

- **A patch coming in is swept of orphaned assignments.** Every morph, knob and MIDI CC
  naming a module the patch does not have is discarded as it is read, from the synth or
  from a `.pch`. An already corrupted patch therefore heals when it is opened, instead of
  carrying the leftovers into the next upload. Section 2, the morph section, is left alone:
  its module is not in a voice area's list and always exists.

- **NewModule's pid fits in its six bits.** `PatchPacket := 0:1 command:1 pid:6`:
  NewModule is the only edit message on cc=0x1f, and so the only one whose pid is six bits
  wide — move, delete, rename and the cables all ride cc=0x17, where it gets seven. It was
  masked with `0x7F` both when the message was built and when the pid was rewritten in the
  send queue, so a pid of 64 or more raised the `command` bit, which is what marks a bulk
  upload stream (`UploadPacketizer::frame`), and the synth would have read the packet as
  something else entirely.

- **An unanswered PatchPacket closes its transfer.** When an acked-queue message on
  cc=0x1c-0x1f runs out its three seconds with no reply, the empty terminating packet goes
  out. The synth stays in bulk-receive state until it sees a packet flagged `last`, and
  there it stops answering anything at all (issue #40): the close gets it back without a
  power cycle.

- **Adding an OscA carries its custom values in the SysEx.** The synchronizer always sent
  an empty CustomDump, leaving out OscA's frequency-display unit and every other module's
  custom settings. NewModule now keeps the protocol's eight-bit fields and respects the
  sixteen-character limit without the extra NUL that shifted the sections along. Verified
  byte for byte against jnmprotocol's reference OscA packet.

- **No patch and an empty patch no longer look the same** (#75). Starting the editor with
  the synth off left you looking at the working canvas, grid and all, under "Press Enter to
  add modules", which is an instruction that cannot be followed: there is nothing to add the
  module to. Without a patch the canvas now goes flat, drops its grid and its grain, and says
  "No patch open" over the two keys that make one.

- **NoteSeqB's note arrows line up with the steps they belong to** (#76). The piano roll kept
  a 16px piano-key strip down its left side, so its sixteen steps were squeezed into the
  remaining width while the arrow buttons below stayed on the module's own 12px grid: every
  arrow pointed at roughly the step after the one above it, and the key strip itself read as
  an extra empty first step. The strip is gone and the steps fill the display, one per arrow.
  The black-key lanes still mark the pitches.

- **Loop starts on in NoteSeqA and NoteSeqB**, as it does in the original editor. Both sat at
  off on a freshly added module.

- **The Vocoder's buttons can be read again** (#77). Mon, INV, Rnd and the five shift buttons
  are cyclic buttons 20px and under, which put them down the path meant for the single-letter
  mute and bypass toggles: it squares the button off to 13x13, so INV lost its I and Rnd came
  out as "...". That shape is now only used where the face is an icon or one letter, and any
  label too wide for its button shrinks to fit instead of being handed to the ellipsis. Mon
  also keeps its name in both states rather than reading "Off" when off.

- **The Vocoder's Rnd leaves the output gain alone** (#77). It shuffled every parameter on the
  module that was not a switch, the output level with them. It is declared in the theme as a
  call on the routing display, so it now moves what that display shows: the 16 analysis bands.
  FilterBank's Rnd, which is declared on the module, still takes the whole module.

- **`+` and `-` step the arrow-pair controls** (#76, #77). The keys looked for a knob or a
  slider under the pointer, so the controls that are already a pair of arrows, the Vocoder's
  bands and NoteSeqB's notes, had nothing to step; NoteSeqA, which has sliders, worked. The
  arrows are now targets like anything else, without a second floating pair appearing over
  them.

- **The numeric keypad's minus steps and zooms out.** Its plus always worked. JUCE's X11 layer
  folds the keypad onto the main keyboard before a component sees the key, and it folds
  KP_Subtract onto the soft hyphen rather than the ASCII one, so the code that arrived matched
  nothing. This was true of every knob and slider, not just the new arrow targets.

- **NoteSeqB's Gclk output is spelled the way NoteSeqA spells it** (#76). It read "Gclck".

- **A synth switched on after the editor connects on its own again** (#73). Starting the editor
  with the synth off sent the editor's hello into a dead cable, and the only route from
  disconnected to connected without opening MIDI Settings was an `IAm` from the synth, which a
  G1 does not reliably volunteer: it answers the hello it is sent. The editor therefore sat at
  "No response from synth (timeout)" with the synth's own chatter arriving all the while.
  Anything the synth sends of its own accord, a light frame, the slot mask, the voice counts, is
  now taken as proof that it is there and the hello is sent again, at most once every three
  seconds and only while disconnected.

### Changed

- **The About box names the people paying for this editor.** The Supporters section listed only
  a Patreon link; it now lists the backers on the 5 EUR tier and above by the name they use on
  Patreon, alphabetically, with no ranking by amount and nothing else from the membership export.
  Kept in `data/credits.txt`, so it is one file to update per release.

- **The mixers' input knobs are named "In level" rather than "In sense"** (#78). Clavia's own
  documentation calls them attenuation controls and never uses "sense", which came from the
  community's reverse-engineered parameter dump along with NoteSeqA's "active" above;
  EqMid and EqShelving already called the same kind of control an in level. The name is only
  ever seen in the Inspector, the hover badge and the right-click menus, since the knobs carry
  no label on the panel. The MCP bridge's `set_parameter` still accepts the old name, so a
  script that used it keeps working.

## 0.17.0 — 2026-08-19

### Added

- **Cables can be re-routed, not just cut** (#67). Hold `Ctrl` (`Cmd` or `Alt` also work)
  and drag a connector that already has a cable: the cable comes off that end and follows the
  pointer from the end that stays put, ready to drop on another connector. This is the gesture
  the original editor had, and it is what moving a patch's wiring onto a replacement module one
  cable at a time needs. Nothing happens to the patch until you let go: the cable is only hidden
  from the canvas while you carry it, so a re-route that lands nowhere legal costs nothing, sends
  nothing to the synth and leaves nothing on the undo stack. Where the connector has several
  cables the one drawn on top comes off first, and repeating the gesture takes the ones under
  it. The move itself is one undo step.

- **Drag a patch onto a slot to load it there** (#50). Works from both browsers: a patch in
  the synth's banks from the **Synth** tab, and a `.pch` from the **Disk** tab or the `Ctrl+B`
  window. Two places accept the drop: the slot's own sub-window, which is the obvious gesture,
  and its row in the slot bar down the left side, which is the one that still works when that
  slot's window is closed (it opens on the way). The target lights up while you are over it, and
  bank nodes and empty bank positions cannot be picked up at all. Each drop ends in
  the load that already existed, so nothing new goes to the synth: the bank ones in the same call
  as the right-click **Load to Slot A..D**, the disk ones in the same call as File → Open, minus
  the slot question because the drop already answered it. Snippets keep dragging onto the canvas
  as before.

  The `Ctrl+B` preset window could not start a drag at all until now, snippets included: it was
  missing the drag container that the same panel gets from the main window.

### Fixed

- **The patch stops reloading itself every few seconds** (#73). The canvas jumped back to its
  top-left corner on its own, and the status bar flashed "loading patch 1/13", with nobody
  touching anything. The G1 does not only answer an `IAm`, it announces itself: the SysEx dumps
  on the issue have one arriving roughly every three seconds for as long as the synth is on.
  The editor read each announcement as a connection that had just come up and re-ran its whole
  opening sequence, patch list and synth settings and a patch fetch included, so the patch was
  pulled down again on top of the one you were working in. An announcement from a synth the
  editor is already talking to now changes nothing. It is still listened to while disconnected,
  so a synth switched on after the editor still brings the connection up by itself.

- **The macOS menus show their keyboard shortcuts again** (#74). The Mac menu bar is the
  system's own, and it only prints a shortcut that comes from a JUCE command manager: the
  hint field that the Windows and Linux menus right-align is thrown away there. Moving the
  hints into that field in 0.16.0 (so the Mac would stop printing a literal tab, #56) left
  every Mac menu with no shortcuts at all. They are now written into the item's own text on
  macOS, in the symbols a Mac reads: **New Patch ⌘N**, **Save As... ⇧⌘S**, **Slot A ⌥⌘1**.
  Nothing changes on Windows or Linux.

- **Cable opacity moves to Editor Options, where every platform can reach it** (#74). It was
  a slider inside the View menu, and the Mac's menu bar is the system's own: it cannot host a
  custom control, so JUCE dropped it and left a blank line. The setting was untouchable on
  macOS. It now sits under **File → Editor Options**, next to the cable style it belongs
  with, as a percentage slider: the canvas follows it while you drag so you can see what you
  are choosing, and Cancel puts the old value back. It also survives a restart now, which it
  never did from the menu: the value went to the canvas and nowhere else, so it came back at
  80% on the next launch.

- **A patch opened from a bank backup no longer keeps the position number in its name.** Bank
  backups are saved as `NN - Name.pch` so the folder sorts by position, and a classic `.pch`
  carries no name inside it, so the reader falls back to the file name and the prefix travelled
  into the patch and on to the synth: loading `35 - BELLS++` stored it as `35 - BELLS++` instead
  of `BELLS++`. Restoring a whole bank already stripped it; now the reader does, so every way of
  opening one agrees, including the browsers, File → Open and a drag onto a slot.

- **An ABCD button that puts the slot windows back in order** (#51). Right of MUT in the header
  bar, its four letters drawn in the quadrants they land in so the button pictures the
  arrangement it produces. It re-tiles the open sub-windows into A|B over C|D, or A|B|C in thirds, or A|B side by
  side, depending on how many are open, and it puts the slots back into that order whatever
  order you opened or shuffled them into. It also drops focus mode and a layout you had dragged
  about, so one click is the way back to a patch you can read after loading four patches in
  whatever order they came. Greyed out when there is nothing left to put in order.
  **View > Slots > Reset Slot Order (ABCD)** is the same thing.

- **The editor can show itself on the synth's own display.** Off by default; turn on
  **Show the editor on the synth display** in Editor Options. The G1's display normally shows the
  active slot's patch name, and with this on any editor dialog borrows it: it reads `ANME 0.17v`
  while the window is up, and the patch name comes back when it closes. Nothing happens to the
  patch. Only the
  message that sets the name on the synth is sent, so the editor's own patch object is untouched,
  nothing is marked modified, nothing lands on the undo stack, and the bank-location matching that
  works by comparing patch names goes on seeing the real one. On the synth it changes the edit
  buffer only, never the bank. It is opt-in because an editor killed with a dialog open leaves the
  caption on the display until the patch is reloaded. The caption is also never sent while an edit
  or a transfer is already on the wire, and it is put back before the port closes on quit.

- **Pinch to zoom on a trackpad** (#72). The canvas zooms around the pointer on a two-finger
  pinch, the same zoom `Ctrl`/`Cmd`+wheel already did, so the gesture Mac users reach for first
  now works. The pinch multiplies the zoom rather than adding to it, which is what makes
  pinching out and back in land on the level you started from.

### Changed

- **Uni/Bip switches say which polarity they are in** (#69). Constant, LevMult, LevAdd and the
  Control Sequencer all have a polarity switch, and the inherited panel data labelled *both* of
  its states "Uni": the panel read the same whichever way the switch was set, and the only clue
  was the bevel. The button now reads **Bip** when it is out and **Uni** when it is in. The rule
  is keyed off the parameter the button drives rather than a list of modules, so a polarity
  switch that turns up later is labelled without anyone remembering to do it, and a test pins
  all four.

### Fixed

- **The empty-canvas hint is readable on every theme** (#70). "Press Enter to add modules" took
  its ink from the module text colour, which is black on the themes with light module faces
  (Nomad, Nord Classic) while the canvas behind it is nearly black. It now takes its ink from
  the canvas background it is actually drawn on: white on the dark canvases, black on Nord
  Classic's mid grey, which is the one canvas in the registry that falls on the light side.

- **The status bar follows the theme** (#71). The slot/connection readout and the centre message
  were an accent green and an accent orange that washed out on several palettes. Both now use
  the same ink as the Inspector's assignments, which is white on the dark themes and black on
  the light ones; the LED beside the readout still goes green when the synth is connected. The
  bar also re-reads the palette when the theme changes, which it never did: its colours were
  whatever the theme at startup had been.

## 0.16.0 — 2026-08-16

### Added

- **A unit test suite and continuous integration.** `tests/` covers the layers where a quiet
  regression costs the most: the patch codec (a patch is serialized, parsed back and serialized
  again, and the bytes must match), the SysEx envelope, the upload packetizer (the 166-byte
  packet rule from #39 and the transfer-closing packet from #40), and module placement
  including the #54 refusals. They run in seconds with `ctest`, need no synth and no display,
  and GitHub Actions now builds the app and runs them on every push, once normally and once
  under AddressSanitizer/UBSan. The packet cutting and framing rules moved into their own
  little module (`UploadPacketizer`) to be testable at all: byte-for-byte the same wire format,
  now with a test holding it there.

- **Every parameter of the selected module, listed in the Inspector, and editable there.** A
  module's face is knobs, and a knob is a few pixels holding 128 steps: fine for sweeping,
  useless for saying what a value actually is. Selecting a module now fills a **Parameters**
  section at the top of the Inspector with every control it has, each as its name and the figure
  it reads in its own units. Drag a value to walk it, or **double-click it and type one in**.
  Typing accepts the reading as it is written, so `440Hz`, `C#3` and `-12(Oct)` all land where
  you mean them to: the editor formats every step the parameter can hold and looks for the one
  you asked for, and a bare number picks the nearest step to it, so `9.5` finds the 9.45s next
  door rather than being refused. Whatever the module wears as a **button** is a button here
  too, carrying the same lettering its face does: a two-state switch flips and lights up while
  it is on, and a selector like the DrumSynth's LP/BP/HP walks round its options. Every edit
  goes out to the synth as it happens and undoes in one step, and the list follows the module
  rather than the other way round, so a knob turned on the canvas reads true here as it moves.

- **`+` and `-` step the control the pointer is over** (#66). The nudge arrows that pop under a
  hovered knob are easy to reach with a mouse and awkward with a touchpad, and the original
  editor took these two keys for the same job. They step whatever has the arrows under it, so
  the note on a NoteDetect can be walked to exactly the one you want without touching the
  pointer. Held down the key repeats, and the whole run is a single undo step, the same way a
  held arrow is.

- **The Inspector's sections fold away, and stay folded.** Parameters, Morphs, Knobs and MIDI CC
  each grew the chevron the Presets section already had, so a module with thirty parameters and
  no assignments doesn't push its presets off the bottom of the column. The choice is a display
  preference like the panel toggles: it is shared by every Inspector on screen and remembered
  between runs.

- **Nudge arrows under the knob you are pointing at.** A knob packs its whole range into a few
  pixels, so landing on an exact frequency or MIDI note by dragging one is guesswork. Hovering a
  knob or a slider now pops the same two little buttons the original editor shows: the left one
  steps the value down by one, the right one up by one, and holding either repeats. The value
  reads out while you step it, without the pause a plain hover waits through, and the whole
  press is a single undo step however many times it repeated. The four morph dials in the header
  bar have them too, sitting inside the dial rather than under it because the caption is directly
  below, so a macro can be set to an exact figure instead of swept to roughly the right place.

- **A patch loaded from the synth gets its comments, notes, variations and Mutator exclusions
  back.** None of that fits on the wire, so a patch read off the front panel used to arrive
  stripped of everything the editor knows about it, and only the `.pch` on disk had it. The
  editor now keeps its own copy of every patch's extras, one small file per patch in `extras/`
  beside the settings, and puts them back the moment it recognises the patch. Recognition goes
  by the id patches saved here carry in a new `[NME]` section of the `.pch`, and, for a patch
  coming off the wire, by a fingerprint of its name, modules and cables. The fingerprint
  deliberately leaves the parameter values out, so turning a knob never costs a patch its notes,
  and the previous fingerprints are remembered as the patch grows so the link survives editing.
  Nothing about this is on screen and there is nothing to set up: load PercDetect from the synth
  and your notes are on it. Opening a `.pch` from disk still lets the file win, and a patch you
  create is always given an entry of its own rather than being matched against other new patches,
  which all look exactly alike.

- **Comments on the patch: a text note you can drop into any empty space.** The module bar has
  a new **ANME** tab at the end, holding what this editor adds to a patch that Clavia never
  shipped, and a **Comment** chip is the first thing in it: click or drag it onto the canvas the
  way you place a module, or right-click the canvas and pick **Add Comment**. A two-row note
  lands where you put it, ready to write in: double-click it to type, drag it around, pull either
  bottom corner to make it as wide and as tall as you want, right-click for exact sizes or to
  delete it, `Delete` while it is selected does the same, and `Z` zooms to it. It copies, cuts,
  pastes and duplicates on the keys the modules use, `Ctrl+C`/`Ctrl+X`/`Ctrl+V`/`Ctrl+D`, and a
  pasted note hangs off the pointer as an outline until you click where it goes, so it can be
  copied into the other voice area or into another slot's window. Every one of those is undoable. It is painted as a module panel, in the same colour the modules around it wear
  under whichever theme you are using, and its text is centred and bold and grows with the panel,
  so a note you made big is a heading you can read across the patch. It holds its rectangle of the grid the way a module does, so dropping a module makes
  room for it and it makes room for modules. The synth never hears about it: the G1 has no such
  module, and nothing about a comment ever goes on the wire. Notes are saved inside the `.pch`,
  in a `[Comments]` section of the same kind as the `[Notes]` the patch already carries, so they
  travel with the patch when you share it and editors that don't know the section skip it.

- **A store button next to the patch name**, showing the bank location the patch on screen came
  from as `bank:position`. One click writes the patch straight back there, no dialog and no
  hunting: exactly what the front panel's STORE does, without leaving the editor. Each slot
  carries its own location, so with four sub-windows open the button always speaks for the slot
  you are looking at, and a patch with nowhere to go yet (just created, or opened from a file)
  shows `--` and falls back to the dialog. Loading from the browser or storing gives the editor
  the location outright. It has to work the rest out on its own, because the G1 never says where
  a patch came from: a front-panel load only reports which slot changed, and the patches already
  in the slots at connection time are announced by nobody. There the patch name is looked up in
  the bank list, and a single match settles it. Several positions with the same name leave the
  button showing `?`: a click then opens the dialog on the first match with the full list of
  matches in the status bar, and picking one settles that slot for good.

- **The Store Patch to Bank dialog opens on the patch's own location** instead of bank 1
  position 1 every time. Putting a patch back where it came from is now a single OK, and storing
  it somewhere else makes that new place its location from then on.

- **Save Patch As opens with the filename already typed in.** The name field used to come up
  empty, so every save meant typing the patch's name out again, and a patch read off the synth
  is normally saved under the name the synth gives it. The dialog now suggests the file the
  patch was last saved to, or, for a patch that has none yet, the patch's own name with `.pch`
  on the end.

- **Opening a patch can stop asking which slot** (#59). Editor Options gains **Ask which slot
  when opening a patch**; turn it off and every open goes straight into the slot on screen and
  uploads, which is what anyone working in a single slot wants.

- **Knobs assigned to the morph groups are listed in the Inspector** (#63). The Knob Floater has
  always shown them, but the Inspector's patch-wide view (click empty canvas, nothing selected)
  listed only the knobs assigned to module parameters, so the four that drive Macro 1 to Macro 4
  were invisible there. They now sit in the same Knobs section as the rest, named by the group
  they drive, and their **x** deassigns them like any other.

### Changed

- **The editor no longer keeps hold of modules it has deleted.** Selecting a module, hovering
  one, pointing at a knob or reading a DSP cost all left the editor holding the module itself
  in memory, and deleting it, or undoing the add that made it, left those pointing at nothing.
  That was the crash macOS users saw and Linux users never did (#61), and it was kept at bay by
  sweeping every one of them before each redraw. Modules are now identified by where they live
  in the patch rather than by where they sit in memory, so the question cannot be got wrong, and
  the sweep is gone. It also behaves better than it did: deleting a selected module and undoing
  it gets the selection back, where before the selection was simply dropped.

- **Big patches draw far faster.** Every time the canvas painted a module it worked out, from
  scratch and twice over, where every module in the patch keeps its LEDs and meters: a sorted
  table rebuilt once per module, per repaint. On a hundred-module patch that came to roughly
  18 ms of pure bookkeeping on every single redraw, and the synth asks for a redraw several
  times a second while the meters are moving. The table is now worked out once and reused
  until the patch's structure actually changes, which takes that 18 ms down to about 14
  microseconds. Cables no longer rebuild a lookup of every connector in the patch on each
  redraw either, and resting the pointer on a knob stopped redrawing the entire canvas on
  every mouse movement for the sake of the two little nudge arrows.

- **The DSP cost overlay moved to `F3` and focus mode to `F4`** (#55). F10 belongs to the menu
  bar on Windows and some Linux desktops, and macOS keeps F11 for Show Desktop, so both readouts
  now live on keys nobody else is holding. The old keys still work as quiet aliases for fingers
  that learned them.

- **On macOS, wireframe modules moved to `Cmd+Shift+W`** (#55). The naked `Cmd+W` is the
  system's own "close window" and fired both ways at once. Linux and Windows keep `Ctrl+W`.

- **Menu shortcuts sit right-aligned in their own column** (#56), instead of riding inside the
  item text, which the macOS menu bar printed literally, tab character and all.

- **A sequencer's Clr button now parks every step at its default** (#53): a CtrlSeq fader
  returns to centre (64) rather than being slammed to zero, which is a floor, not "empty".

### Fixed

- **Closing the editor with the slot chooser open no longer leaks it.** Open a patch, leave the
  "open into which slot" question on screen, quit, and the dialog and everything in it were
  left behind, which a debug build reports as a page of leaked-object warnings. The same was
  true of the store-location dialog. Both put themselves on screen and take themselves down
  when answered, so nobody owned one that was never answered; the editor closes them itself
  now. The same change also stops each of them deleting itself from inside its own button's
  click, which was a crash waiting for the right timing.

- **Select All takes the text notes too**, instead of every module and none of the notes.

- **Nudging a selection into an edge stops it as a block.** With several modules selected, the
  arrow keys clamped each one on its own, so at the border they ended up stacked on the same
  row. The selection stops when its leading edge reaches the edge, and nothing moves.

- **Undoing a delete gives the selection back.** The modules returned unselected, so recovering
  something you had just deleted meant finding and re-picking it.

- **Pressing A, B, C or D on the synth now brings that slot up on screen.** It looked like the
  buttons did nothing: the editor was adopting the slot and moving its own slot bar, but it only
  ever opened onto a sub-window that already happened to be open, so with the others closed
  there was nothing to see and no way to tell whether the press had landed. Opening a slot from
  the editor first made the panel buttons appear to start working, which is what made it look
  intermittent rather than broken. A slot button on the front panel is the user asking for that
  slot from the other end of the cable, and the editor follows it now the way it follows its own
  slot bar. It still will not do so in the middle of a gesture, where a slot press would cut a
  cable drag in half.

- **A module can no longer be buried under another at the bottom of the canvas** (#54).
  Dropping, pasting or growing something into a column with no room left used to clamp the
  push at row 128 and leave two things on the same rows; every placement now checks the whole
  chain of pushes first and refuses outright when the column cannot absorb it, the way the
  original editor does. A refused paste rolls the whole block back rather than leaving half
  of it placed.

- **Nothing can be dragged off the canvas any more.** Dragging a module (or a selection)
  kept going past the edges: below row 128 or beyond the last column it still existed but
  could not be seen or grabbed again. Drags, arrow-key nudges and the free-spot search now
  stop at all four edges, and the bottom bound accounts for the module's own height, so a
  tall module cannot be left hanging half out of the area either.

- **Error messages no longer outstay their welcome** (#65). "Failed to add module" was posted
  to the permanent status line and sat there for the rest of the session; it is a transient
  message now, and any status message can also be dismissed by clicking it.

- **The Help popup's description follows the theme** (#58) instead of staying near-white, which
  made it invisible on light themes.

- **Module help no longer shows `$Contents` and friends** (#57). The scraper that lifted the
  original manual's text dragged a few of its navigation pages in as if they were controls, on
  Constant, EQ Mid, LFOC, Oscillator slave FM and Sine Bank; they are filtered out now.

- **The Knob Floater follows the morph dials** (#64). A knob assigned to a morph group has a cell
  in the floater like any other, and it redrew when a module parameter moved but not when a morph
  did: dragging a morph dial in the header bar, stepping it with its arrows, recalling a
  variation or sweeping the Morph A/B fader all left that cell reading whatever it last showed.
  Every one of those now redraws it. A morph moved on the synth itself already did.

- **Renaming a module now reaches the synth.** The new name went into the editor's patch and
  waited there for a full patch upload, which meant that storing the patch to a bank right after
  the rename saved the module's old name: Store to Bank keeps whatever the synth already holds.
  Renames are now sent as they happen with the protocol's SetModuleTitle message, the same way
  the patch name has always been sent, so the synth is in step and the stored patch carries the
  names you gave. Undo and redo of a rename update the synth too.

## 0.15.1 — 2026-08-10

### Fixed

- **Deleting a selected module no longer crashes the editor on macOS** (#61). The Inspector holds
  a plain pointer to whatever module is selected, and deleting one redrew the Inspector *after*
  the patch had already destroyed it, so the panel read freed memory. On Linux and Windows that
  memory still happened to be readable and nothing showed; macOS segfaulted on the spot. The
  selection is now dropped before anything is deleted, and the Inspector and the canvas both
  check with the patch that a module is still there before touching it, which also covers undoing
  an Add Module or a paste while the new modules are selected.

## 0.15.0 — 2026-08-09

### Added

- **The module bar is back** (#17), the way the original editor presents its palette: a row of
  category tabs (In/Out, Osc, LFO, Env, Filter, Mixer, Audio, Ctrl, Logic, Seq) with the modules
  of the chosen category underneath, each in a thin outlined chip carrying its name. Drag a chip
  onto the patch area, or click it and drop it where you like, the same gesture Add Module has
  used since 0.14.0. The bar sits under the header, remembers which tab it was left on, and can
  be turned off from **View > Module Icon Bar** for anyone who prefers the text browser or Quick
  Add. Pictograms are what the original shows and what this will show too, but only once the
  artwork is ours and follows the theme (#52).

- **The frequency displays rotate their units when clicked** (#30), as the original does. An
  oscillator's or filter's box alternates between the frequency and the note it lands on; a slave
  oscillator's box goes round ratio, semitones and the frequency its master puts it at. Hovering
  reads out the units the box is *not* showing, so `-12` and the octave below are both one glance
  away. The choice is per module and is stored in the patch, in the same place the original keeps
  it, and never reaches the synth.

### Fixed

- **A patch with around a hundred modules can be uploaded again** (#39). The upload sent each of
  the sixteen sections as one packet, which the synth refuses once a section grows past about a
  kilobyte: it answered with a checksum error and the transfer died partway through, so patches
  such as `SY-1 RndBlips1` could be downloaded but never sent back. The patch now goes out as one
  continuous stream cut into packets of 166 bytes, which is what the original protocol library
  does and what the synth was built to receive.

- **An upload that fails no longer leaves the synth deaf** (#40). The synth waits in bulk-receive
  state until a packet arrives marked as the last one, and an upload that simply stopped — a
  rejected section, a timeout, unplugging mid-transfer — never sent one. From then on it answered
  nothing at all: no ACKs, no reply to the handshake, not even its idle stream, so it looked dead
  and appeared to need a power cycle. Every path out of an upload now closes the transfer.

- **Loading a patch from the synth's own bank refreshes the editor** (#41). A synth busy writing a
  large patch into a slot never answered the request that follows its own notification, and the
  editor gave up silently and sat on the previous patch. It now asks again, and a notification
  that arrives while another transfer owns the wire is held rather than dropped.

- **Buttons answer as readily as knobs** (#37). Every press of `KBT`, a mute, or a waveform
  selector put the same message on the wire twice and rebuilt the morph list and recounted the DSP
  cost, which walk the whole patch — work a knob does once per drag and a button was doing on
  every click. A parameter edit adds and removes nothing, so none of that can have changed.

- **Zooming the Note Sequencer's piano roll no longer retunes its first step.** The zoom is a
  display-only parameter, but it was being sent to the synth as an ordinary one, and its index is
  the same as `note 1`'s.

## 0.14.0 — 2026-08-08

*Never published: 0.14.0 was prepared but no binary went out, so everything below reaches
people for the first time in 0.15.0.*

### Changed

- **Paste and Add Module hand you the modules on the pointer** (#42, #36), the way the original
  editor does: instead of placing anything, they show the modules as outlines that follow the
  cursor, and the click that follows puts them down. `Escape` or a right-click calls it off.
  Because the click chooses the spot, it chooses the area too, so the same gesture pastes from
  Poly into Common, or into another slot's window, and the clipboard is now shared by the whole
  editor rather than kept per area. That closes the rest of what was reported: copies landing far
  away, no way to cross between the two areas, and no way to paste into Common at all. Dragging
  from the module browser is unchanged, since a drag already ends where you release it.

  Adding a module from the keyboard stays as quick as it was: `Enter`, a few letters, `Enter` to
  pick it, `Enter` again to drop it where the pointer already is. The mouse is only needed to put
  the module somewhere else. The outlines also appear the moment the command is given, rather than
  waiting for the mouse to move, which had left the `+` cursor showing with nothing attached to it.

- **Whatever is in the way moves down instead of being buried** (#36). Dropping a module on top of
  another one used to leave the older module hidden underneath, with no sign it was still there.
  Now the modules below shift down their column to make room, and anything they run into shifts
  down too. Undo puts the whole column back.

- **Paste and Duplicate can be undone**, which they could not before: both created their modules
  outside the undo history, so `Ctrl+Z` after either one did nothing. They now go through the same
  undoable insert the snippet browser uses.

- **Knobs start out answering vertical movement**, which is how the original editor behaves and
  what most people reach for first. Only the default changes: whatever you have chosen under
  **Ctrl+, > Knob Control** is left alone.
- **Circular knob control reads the dial, rather than counting turns.** Grab a knob at the point
  marked 100 and it goes to 100, instead of turning up by 100 from wherever it was. The angle is
  measured around the knob's centre over the same -135 to +135 degree arc the pointer is drawn
  with, so the spot you touch is the value you get, and the response no longer speeds up near the
  point you grabbed and crawls far from it. A knob does not move until the drag has actually
  moved, so a plain click leaves it alone and a double-click still just restores the default.

### Added

- **The Drum Synthesizer's factory presets ship with the editor** (#33): all 29 of Clavia's own,
  from Kick 1 to Perc 6. They sit in a **Factory** group, folded away by default in the Inspector
  and behind a **Factory** submenu on the module's right-click menu, so the presets you saved
  yourself stay where you can reach them. Factory presets cannot be renamed or deleted, and never
  touch your own preset files.
- **The overlay readouts are on the View menu** as well as on their function keys (#44), under
  **View > Overlays**, ticked to show which one is open. They had been on `F5` and `F7`-`F10`
  only, which is easy to miss: the request that prompted this was for a whole-patch module cost
  readout, which `F10` had been giving since 0.13.0.

### Fixed

- **Cut, Copy, Paste and Duplicate are on the Edit menu** (#42), where anyone would look for them.
  They have always been on the keyboard and on a module's right-click menu, and nowhere else.

- **Saving a selection as a snippet no longer overwrites the clipboard.** It read the selection
  through the clipboard, so anything copied earlier was quietly replaced.

- **A long-lived patch can no longer run out of module slots when inserting a snippet.** Snippet
  insertion numbered new modules one past the highest in use, and the number is stored in seven
  bits, so enough add-and-delete cycles pushed it past 127 and the insert failed. It now reuses
  the lowest free number, which is what adding a single module already did.

- **On macOS, showing and hiding a slot moves to `Cmd+Alt+1`-`Cmd+Alt+4`** (#49). macOS keeps
  `Cmd+Shift+3` and `Cmd+Shift+4` for its own screen capture and never passes them on, so two of
  the four slots could not be toggled from the keyboard at all. Nothing changes on Windows or
  Linux, where `Ctrl+Shift+1`-`Ctrl+Shift+4` works and is already familiar.

- **The slave LFOs no longer carry arrow buttons they never had** (#48). The arrows ran through
  LFOSlvA's Mono button and over the bottom edge of LFOSlvC and LFOSlvE. The original editor puts
  them only on the slave oscillators and the sine bank; on the LFOs and the two random generators
  the ratio is set with the knob beside the display, which is how it has always worked here too,
  so nothing loses a control.

- **The Drum Synthesizer's filter type was labelled the wrong way round.** HP and LP were
  swapped, so picking LP sent the synth the value it reads as HP: the label said one thing and
  the module played the other. Clavia's own factory presets settle it (their filter values are
  LP, BP, HP in that order), and every patch built or loaded now reads correctly.
- **A new Drum Synthesizer comes up the way the original's does**, with its own default settings
  rather than a middle value in every knob. Its preset box names the preset the module's settings
  match, as the original editor does, and reads `none` when they match nothing: before, it named
  the first preset in the list whatever the module was set to. Opening a patch no longer carries
  preset names over from the patch that was in the slot before it.

- **The editor no longer corrupts its own memory as it closes.** Both browser panels let their
  tree view outlive the item it was displaying, and JUCE writes to that item as the view goes
  away, so every session ended by writing into memory that had just been freed. It aborted on
  exit, which was invisible unless you had started the editor from a terminal, but a stray write
  like that can land anywhere, so it was worth chasing down.

- **The morph knobs follow the knob-control setting** (#47). They had always read vertical
  movement and nothing else, whatever the editor was set to, because the header bar carried its
  own copy of the knob-dragging code. There is one copy now, shared with the module knobs.
- **Turning a knob is no longer stopped by the edge of the desktop** (#46). The pointer is hidden
  while you turn, as in the original editor, and comes back on the knob when you let go, so a
  sweep covers the whole range wherever the knob sits on screen. This applies to module knobs and
  sliders as well as to the morph knobs, which suffered worst: they sit at the top of the window,
  a few pixels from the top of the screen.
- **Accented and typographic characters no longer come out as garbage** (#43). The slot chooser
  showed `Local (editor only â€ don't upload)` on macOS, and the same fault ran much deeper: every
  quotation mark in the module help text was mangled too, because JUCE decodes a plain C++ string
  literal as Latin-1 rather than UTF-8. All of the editor's own text is now plain ASCII, and the
  build fails if a non-ASCII character creeps back into a literal.

## 0.13.0 — 2026-08-02

- **The four slots now live inside the main window**, as sub-windows in the work area, the way
  the original Clavia editor and Nomad arranged patches. The per-slot pop-out OS windows are
  gone: they got lost behind other windows, could not be arranged, and meant every feature
  touching the canvas had to be written twice, once for the main window and once for a pop-out.
  There is one canvas now, wired once per slot.

  Open slots **tile themselves**, the way a tiling window manager does: one fills the work
  area, two split it down the middle, three go in thirds, four go 2x2, and the layout re-flows
  as you open and close them. **Ctrl+Shift+1..4** shows or hides a slot (so does right-clicking
  its row in the slot bar), **Ctrl+1..4** still switches to a slot and opens it if it was
  closed, and **F11** blows the focused slot up to the whole area and back again for a closer
  look, and each sub-window has a maximise button next to its close button that does the same.
  Dragging or resizing a sub-window leaves the windows where you put them from then on;
  **View > Slots > Tile Slots** re-flows them.

  The inspector, header bar, browsers and status bar stay shared and follow whichever slot has
  focus. Telling the synth which slot you moved to is now coalesced, so walking focus across
  four windows no longer sprays slot messages down the MIDI cable, and a front-panel slot press
  will not steal focus in the middle of a cable drag. Dragging a module out of the browser
  works into any sub-window, which never worked in the pop-outs.

  Which slot sits in which tile is yours to change: **Ctrl+Shift+** an arrow moves the focused
  slot to the neighbouring tile, so you can put the patch you are working on where you want it
  without closing and reopening anything. **View > Slots > Rotate Slots** shifts them all round
  at once. The
  sub-windows slide to their new places rather than jumping; turn that off with **Animate Slot
  Tiling** in Editor Options if you prefer it instant. F11 and the other transitions now start
  promptly and decelerate into place over 120 ms instead of hesitating and stopping abruptly.

  The focused sub-window is edged in the theme's primary colour (automatically changed to a
  light contrast when that primary is dark), so with several tiled
  you can always see which one you are editing; it stays out of the way when a single window
  fills the area, where there is nothing to tell apart. Its title carries the LOCAL badge when
  that slot's patch is not in sync with the synth. The inspector picks up whichever module that slot had
  selected instead of going blank, since each canvas keeps its selection while it sits in the
  background. Clicking a tiled sub-window also leaves keyboard focus on the clicked canvas, so
  its zoom and editing shortcuts keep working with two or more slots open.

  Which slots you had open, which one had focus, and how they were arranged all come back
  when you reopen the editor. Connecting to the Nord then lines the work area up with the slots
  the synth actually has enabled, once: after that the windows are yours alone, and pressing
  slot buttons on the panel never closes one.

  F11 now animates the real focused window instead of stretching a bitmap snapshot of it, so
  modules, cables and text remain correctly rendered throughout the transition. Multi-window
  re-tiling keeps the cheaper snapshot path because several canvases can move at once.

- **The application's own text is larger across the board.** Panels, browsers, the inspector,
  the header bar, the status bar and every dialog were each given their sizes by hand and had
  drifted small next to the rest of the desktop. They now share one scale, which lifts them
  together and keeps their relative weights intact. Module bodies on the canvas are deliberately
  untouched: their text sits inside a fixed grid that comes from the hardware.

- **Fixed: the macro captions were painted in their own macro colour**, which made green M2
  unreadable on the light Nord Classic chrome and left the four reading as separate things.
  M1 to M4 above the morph dials, and the Macro 1..4 headers in the Inspector, now use the
  theme's text colour: light on the dark themes, dark on Nord Classic. The dials and the colour
  stripes still carry the colour, which is what identifies a macro in the first place.

- **Load a synth patch into a slot you name.** Double-clicking a patch in the Synth browser
  still loads it into the slot you are on; right-clicking now offers **Load to Slot A..D**, so
  with several sub-windows open you can pull a patch into a particular one without leaving the
  slot you are working in first.

- **Removed the "Recycle Windows" editor option**, which has never done anything: it was
  saved, loaded and drawn as a checkbox, and nothing ever read it.

- **Fixed: "Press Enter to add modules" could pile up on itself** on an empty canvas. The hint
  was centred on whatever rectangle was being repainted rather than on the canvas, so a partial
  repaint left a copy behind at its own position.

## 0.12.0 — 2026-08-01

- **macOS builds run on High Sierra again**: the package claimed Catalina as its minimum,
  which left older Intel Macs out for no technical reason, since the editor uses nothing
  newer and the vendored JUCE goes back further still. Release builds now target macOS 10.13,
  the oldest the current toolchain can deploy to, and packaging verifies both the bundle's
  minimum version and the Intel binary's own, so the metadata cannot drift back unnoticed.

- **Parameter values read out on hover and on F5** (issue #32). Resting the cursor on a knob,
  slider, button or display box shows its value in a hint box, in the parameter's own units,
  so a cutoff reads "440 Hz" rather than "64". **F5** does the same for the whole patch at
  once: it existed already but only drew parameters assigned to a morph group, and showed the
  raw morph range ("+34") instead of a value, so the readout the original editor gives for a
  whole patch was in practice a morph inspector. A morphed parameter reads out the span the
  morph sweeps it across, matching the original's "46Hz-2.30kHz". **F7** is unchanged, since
  it is about morph assignments. Both remain toggles rather than hold-to-show. Dragging a
  control reads its value out straight away, with no hover delay, so you can see where a knob
  lands while you turn it. **Double-clicking a module** reads out what it costs the DSP, which
  is the last thing issue #31 was missing, and **F10** does the same for every module at once,
  which the original editor has no equivalent of and which is what you want when hunting for
  something to cut in a patch that is over budget. **F8** and **F9** complete the original
  editor's readouts, showing knob assignments and MIDI CC assignments over the parameters they
  are attached to.

- **The Filter Bank's input, output and bypass are back inside the module** (issue #35): its
  artwork was drawn 120px tall against a module that is 7 grid rows, or 105px, so the bottom
  row of controls fell outside the body. The row is rearranged rather than the module made
  taller, which would have overlapped whatever sat below it in existing patches: Min/Max/Rnd
  move to the left end, and the jacks and bypass take the right, with room between them. A
  sweep of all 110 modules found this was the only one whose controls escaped its body, plus
  a 1px groupbox hairline poking out of the Spectral Oscillator, also corrected.

- **Two sequencer fixes** (issue #34). **The arrow buttons step both ways again**: the four
  sequencer modules draw their arrows as a left/right pair, but the click was always split
  top/bottom, so which way the value moved depended on whether the upper or lower half of an
  arrow was hit, and both arrows appeared to do the same thing. Landscape arrow pairs are now
  split on x. Only the sequencers were affected; the other 50 arrow pairs in the editor are
  stacked and were always correct. **Clr now clears the steps rather than the sequencer**: it
  reset every parameter to its minimum, which took the step count down to 1 and the loop and
  transport settings with it. It now empties only the per-step values, the same set Rnd
  randomises, so Note Sequencer A and B, the Event Sequencer and the Control Sequencer all
  keep their step count, loop and transport settings when a pattern is cleared.

- **Per-module DSP cost is visible again** (issue #31): every module's share of the DSP
  budget now shows where you choose a module and where you inspect one. It appears next to
  each entry in the right-click Add Module menu ("Audio In (2.2%)"), in the module browser,
  on every Quick Add row, and on the Inspector's header for the selected module. The figure
  is rounded to two significant figures exactly as the original Clavia editor prints it, so
  a patch optimised against the hardware editor reads the same numbers here: all seven values
  quoted in the issue reproduce to the digit. Fixed alongside it, the Load meter was left
  showing the previous patch's cost after any edit that did not come from the canvas, since
  the shared repaint path redrew the meter without recomputing it; the MCP bridge and the
  Mutator both hit that.

- **Module presets are now a library, shown in the Inspector**: selecting a module puts a
  **Presets** section under its assignments, listing every preset for that module type with an
  x on each to delete it and a **Save current settings** button that captures the module as it
  stands. Recalling one is a single undo step rather than one per parameter. The same list is
  also on the module's own right-click menu as a **Preset** submenu, with a check mark on the
  one in use; it used to be reachable only by right-clicking the small preset display box, and
  even there it could delete but not recall.

  Underneath, presets are no longer specific to the DrumSynth: a preset is any module's named
  parameter snapshot, so enabling them for the sequencers or anything else costs no code. They
  live in a new **Presets** folder in the patch library, next to Patches, Snippets and Banks,
  as one `.pchp` pack per module type. The format is plain text, commented and hand-editable,
  since transcribing the original editor's own presets is done by hand. Values are keyed by
  parameter rather than by position, so a preset written with two lines in it sets those two
  parameters and leaves the rest of the module alone. Presets saved by earlier versions are
  migrated into the new library on first run.

- **About box** (About > About Animatek NME): version and build date, a "Copy version" button
  that puts the version, OS and JUCE build on the clipboard for bug reports, and the credits.
  The credits live in `data/credits.txt` and cover the original nmedit/Nomad developers, the
  people filing hardware-tested bug reports, and the Patreon backers.

- **Module DSP costs rebuilt from Clavia's own figures**: the per-module `cycles` table
  came from nmedit, where 47 of the 109 values fall outside the rounding interval of the
  figures the original Clavia editor prints in its insert-module menu, nearly all of them
  too high. That is why a full patch read just over 100%: Nocticore's MorgBass02 summed to
  exactly 100.50%, matching his report. Since Clavia shows only two significant figures,
  each published figure defines an interval; searching for a total DSP budget consistent
  with all 109 intervals at once yields a single answer under 12000, namely 3148 units, so
  one unit is 0.0318%. That pins the exact integer cost of 46 modules, and the remaining 63
  (mostly heavy ones, where two significant figures are coarse) take the interval midpoint.
  MorgBass02 now reads 100.03% and SY-1 RndBlips1 97.73%. Source screenshots are in
  `Implementaciones/Consumo módulos/`; issue #18.

- **The main window can hide its side panels** (issue #38): `Ctrl+I` was only wired in the
  pop-out slot windows, so it did nothing in the main window. It now collapses the left
  inspector column there too, and `Ctrl+Shift+I` collapses the right patch browser, handing
  the width to the canvas. Each panel remembers the width it was dragged to. The slot bar
  goes with the left column; slots stay reachable through `Ctrl+1`..`Ctrl+4`. Both are in
  the View menu with check marks.

- **Replacing a patch in a slot no longer crashes the editor**: creating an empty patch or
  loading a file into a slot that held a patch with knob or MIDI CC assignments killed the
  app outright (`SIGSEGV` in `Module::getContainerIndex` with `this == nullptr`). The detach
  block in `MainComponent::replacePatchInSlot` exists precisely to drop the editor surfaces
  that cache pointers into the outgoing `Patch`, but it called
  `InspectorPanel::clearModule()`, which re-arms the assignments list with `currentPatch`
  instead of releasing it. The old patch was then freed by `slotPatches[slot] = std::move(patch)`
  and, two lines later, `clearSnapshots()` → `resetMorphAB()` → `refreshMorphUi()` walked that
  freed object: `buildHwFromPatch()` read the stale `knobAssignments`, asked the
  half-destroyed container for a module index, and dereferenced one of the already-nulled
  `unique_ptr` slots. Both `ModuleContainer::getModuleByIndex` overloads now skip null
  entries rather than dereferencing them, which is what stops the crash, and
  `InspectorPanel::setPatch(nullptr)` genuinely detaches the assignments list (it used to
  fall through its `p != nullptr` guard and leave the pointer dangling). Reproduced through
  the MCP bridge's `create_patch` against a slot holding an assignment-carrying patch, and
  verified fixed against that same sequence. Note this makes the crash unreachable without
  removing the underlying use-after-free: `replacePatchInSlot` still detaches via
  `clearModule()`, which re-arms the assignments list with the outgoing patch, so
  `buildHwFromPatch()` still reads freed memory — it just no longer dereferences a null
  module. See the roadmap entry for the remaining half.

- **Manual brought up to date with 0.10/0.11**: the user manual still described
  the editor as of 0.9.0. It now covers the Inspector and its hardware knob map,
  the Voices control and the PVA/E load meters, slot pop-out windows (live synth
  updates, per-window Randomize/Save, `Ctrl+I`), the slot chooser and **Local**
  option when opening a patch plus the **LOCAL** badge, background prefetch and
  instant slot switching, undoable module rename, the Nord Classic theme and
  theme-aware chrome, and the disk browser's PCH2 filter. A new chapter 9
  documents the MCP bridge. Shortcuts were corrected (`Ctrl+,` for Editor
  Options) and extended (slot right-click/`Ctrl+click`, slot-window
  Randomize/Save), in the manual and in the in-app Help → Keyboard Shortcuts
  dialog alike. `mcp-bridge/README.md` gained the `rename_module`, `save_patch`
  and `store_to_bank` tools added in 0.11.0.

## 0.11.0 — 2026-07-24

- **Slot windows now track live synth updates and support Randomize/Save (issue #22)**:
  a popped-out slot window used to be edit-only — turning a physical knob (or moving a
  meter/light) on the front panel animated the main window's canvas but never the slot
  window's, even when it showed the very slot being touched, and Randomize/Save silently did
  nothing there. Now the live fan-out from the synth (parameter values, morph knobs, lights
  and meters) reaches the focused slot's own window too, and Ctrl+R / Ctrl+Shift+R (Randomize
  simple/Gaussian) and Ctrl+S / Ctrl+Shift+S (Save / Save As) act on that window's slot,
  honouring its own module selection. The top settings bar (macros, CPU/voice meters) stays
  main-window-only, matching the original Nomad editor.

- **Rapid Voices changes no longer corrupt the synth slot (issue #28)**: each voice
  increment re-uploads the whole patch, and pressing the Voices arrows quickly fired
  overlapping uploads — a second `uploadPatch()` clobbered the first's in-flight section/ACK
  state, the SysEx sections interleaved, and the synth's slot ended up corrupt (patch read
  back as name "Error" with 0 modules) after a `sc=0x7e code=6` warning. The voice-change
  upload is now debounced and coalesced: rapid presses collapse into a single upload for the
  final voice count, and a new upload never starts while one is still in flight.

- **Renaming a module is now undoable (issue #23)**: renaming a module — from the canvas
  context menu, the Inspector name field, or a slot window — previously changed the title
  outside the undo system (the callback only logged), so Ctrl+Z couldn't take it back. There
  is now a `RenameModuleAction`; all three rename paths go through it, in the main window and
  slot windows alike. A new MCP `rename_module` tool exposes the same undoable operation to
  bridge clients (existing modules could be created with a name but never renamed). The name
  lives in the patch/editor and reaches the synth on the next full patch upload.

- **MCP clients can now save a patch to disk (issue #23)**: a patch built through the bridge
  lived only in memory — there was no way to persist it without going to the UI by hand. A
  new MCP `save_patch` tool writes a slot's patch (and its `.var` sidecar) to a `.pch`;
  absolute paths are used as-is, relative paths resolve inside the configured patches folder,
  a missing extension defaults to `.pch`, and parent folders are created as needed.

- **MCP clients can store a patch to a synth bank (issue #23)**: a new `store_to_bank` tool
  (bank 1-9, position 1-99) uploads a slot's patch to the synth and writes it to the bank
  once the upload is ACKed, so an assistant-built patch can be persisted to the hardware, not
  just to disk. Requires a connected synth with its patch list loaded.

- **Slot chooser when opening a patch, with a Local option (issue #21)**: opening a `.pch`
  used to silently target the active slot and, when connected, always upload — so there was
  no way to just look at a patch without overwriting the synth's current slot, and no way to
  load into a slot you hadn't visited. Opening a patch (File > Open and both preset browsers)
  now shows a chooser listing A/B/C/D with the patch currently in each slot, defaulting to
  the active one, plus a **Local** option that loads into the editor only without uploading.
  Slots whose editor patch is not known to match the synth — loaded Local, or
  loaded/built while disconnected — carry a **LOCAL** badge in the slot bar; the badge clears
  once the patch is uploaded to, or fetched from, the synth.

- **Front-panel Voices arrows now reach the synth (issue #25)**: clicking the Voices
  up/down arrows in the header bar updated the on-screen number but sent nothing to the
  synth, so the voice count never actually changed — only Ctrl+P Patch Settings worked. The
  header bar's `voiceChangeCallback` was defined but never wired up. It now re-uploads the
  patch (the G1 stores the voice count in the patch header, so a re-upload is how the change
  propagates), matching the Patch Settings path, for both the main window and slot windows.

- **Windows build fixed (issue #24)**: the MCP-bridge "Copy" button's revert timer in the
  Editor Options dialog used a lambda init-capture initialised by a function-style cast
  (`SafePointer<...> (this)`), which MSVC refused to parse — Clang and GCC accepted it, so
  only the Windows build broke, with a cascade of C2440/C2119/C2512/C2660 errors. The
  `SafePointer` is now hoisted to a local before the `callAfterDelay`, matching every other
  call site in the codebase.

- **Patch Mutator no longer wrecks pitch and cutoff**: mutating or randomizing a patch
  slammed oscillator frequency, slave detune, filter cutoff and some LFO rates down to
  almost nothing — a filter at 88 could land on 1, silencing the patch, from a setting whose
  range should have moved it by about 23. Those parameters share an internal index with the
  hidden "display units" setting, whose range is 0–2, and the mutator was reading its limits
  by mistake. Present since the Mutator shipped in 0.7.0; Mutate and Randomize are affected,
  Interpolate and Cross are not.

- **MCP bridge: usable from a client that isn't sitting on the source tree**: the browsing
  tools returned far more than a client could hold — a library listing came to 185 KB, and a
  large patch 109 KB — and the connector names needed for cabling were only obtainable by
  dumping every connector of all 110 module types. There is now
  `describe_module_type` for a single type, `list_module_types` is compact by default with a
  category filter, and `list_modules` omits the `morph:` duplicates, reports each module's
  connectors, and accepts a `container_index` filter so a caller can read the patch
  structure first and ask for detail only where it matters. A new `mutate_patch` exposes the
  editor's own Mutator as one undoable, throttled step instead of a burst of individual
  parameter writes.

## 0.10.0 — 2026-07-23

- **Editing one slot is no longer blocked by another slot's transfer**: a patch upload
  held back parameter edits for *every* slot until it finished, and a patch fetch discarded
  them outright — so with a slot window open, turning a knob in slot A while slot B was
  uploading or downloading did nothing, or was silently swallowed. Only the slot actually
  transferring is held now. A related fix stops an upload or fetch acknowledgement meant for
  a background slot from overwriting the focused slot's patch identifier, which could send
  subsequent edits against the wrong patch. Verified on hardware, including a patch running
  at 100% DSP load with two slot windows open.

- **Calmer, consistent controls across every theme**: ordinary buttons, pressed labels,
  menu highlights, combo arrows, toggles and editable values now use neutral palette roles
  instead of unrelated green, orange or red accents. Patch Settings, Synth Settings,
  Editor Options, MIDI Settings, Store to Bank and bank-transfer dialogs now share the same
  button treatment; their section dividers are derived from the real control bounds so they
  no longer cross labels or fields. Editor Options also follows the standard `Ctrl+,`
  shortcut, and Inspector text is refreshed correctly when switching between light and dark
  themes.

- **Hardware knob-assignment map in the Inspector**: a compact four-panel, 18-LED diagram
  mirrors the physical Nord Modular knob layout beside the Assignments heading. Assigned
  knobs glow a bright lamp green and free knobs retain the hardware's dark-green unlit-lens
  colour, so both states read correctly on light and dark themes alike; the map updates
  immediately after edits and undo/redo. The Knob Floater's assignment lamps match.
  Morph-knob pointers now choose black or white against each knob's actual fill colour, while
  the Disk browser's oversized text filters have become compact vector-icon toggles that fit
  the narrow embedded panel.

- **New "Nord Classic" theme**: a light, warm-grey theme echoing the look of the original
  Clavia Nord Modular editor — flat grey module bodies (light `#bfbfbf`) over a darker
  lavender-grey canvas, black labels, grey knobs, indigo LCD-style value readouts and the
  classic signal-cable colours, all sampled from the original editor. (The previous "Classic"
  theme, which used Nomad's own colours, is now named **"Nomad"**; the little-used "Frost"
  theme has been removed.)

- **Subtle canvas grain texture on every theme**: a very light, seamless procedural grain
  is now drawn over the patch canvas, giving it a soft paper feel instead of a flat fill —
  most noticeable on Nord Classic but applied to all themes.

- **Chrome text is now theme-aware**: labels across the header, status bar, slot list,
  inspector (knob/CC/morph rows) and the module browser used hard-coded light greys that
  were unreadable on a light theme; they now follow the palette, so text stays legible in
  both light and dark themes. The empty-canvas "Press Enter to add modules" hint was fixed
  the same way. Settings-dialog titles/section headers (MIDI, Synth, Editor Options, Patch)
  drop the yellow accent for plain adaptive text — the bold weight already carries them — and
  the MIDI dialog's Connect/Disconnect button and status text now use themed colours instead
  of a hard-coded dark red/green. The header's morph (macro) knobs are filled with their
  group colour and outlined in a theme-aware ink so they read on any background, and the
  inspector gained a right-edge divider so adjacent modules don't blend into it.

- **Add-module search pops up at the mouse, not on another monitor**: on a multi-monitor
  setup the Quick-Add popup (Enter / double-click on the canvas) was clamped to the primary
  display, so it jumped to the wrong screen; it now opens on whichever monitor the mouse is on.

- **The menu bar follows the active theme**: File/Edit/… kept the colours of whichever theme
  was loaded first; it now repaints with the current theme when you switch.

- **Disk browser: hide legacy 2.10 patches**: a new **PCH2** toggle in the Disk browser's
  filter row hides legacy `.pch2` (2.10) patches, so your list can show only current patches.

- **DSP load shown with one decimal**: the Load meters (PVA / Σ) now read to one decimal
  place — e.g. `47.6%` — matching the original Nord Modular editor. The figure is a
  client-side estimate (the synth doesn't report its own load), so the previous whole-number
  rounding could nudge a 99.5%-cycle patch up to a misleading `100%`.

- **Theme menu checkmark follows the active theme**: switching themes (View menu, Ctrl+T or
  Editor Options) now moves the checkmark in the Theme submenu to the theme actually in use;
  on macOS the native menu previously kept the tick on the initially-selected theme.

- **MCP bridge — drive the editor from an AI assistant**: the standalone editor can now
  expose a local control channel that lets an MCP client (Claude Code, Claude Desktop,
  OpenCode…) work the patch as if it were you at the canvas — adding and moving modules,
  connecting and cutting cables, setting parameters, creating patches and opening them
  from your preset library. Everything goes through the normal undo system, so an
  assistant's edits are reviewable and undoable exactly like your own.

  It is **off by default** — no port is opened unless you ask for it. Enable it under
  *Editor Options → MCP Bridge*, where the panel also shows whether the bridge is
  listening and gives you the exact command to register it with your client.
  It listens on `127.0.0.1` only, is off the wire entirely when the toggle is off, and
  can be compiled out completely with `-DNME_MCP_BRIDGE=OFF`. The bridge is
  standalone-app-only — it is deliberately not built into the plugin, where several
  instances would contend for the same port.

- **Sequencer step numbers line up with their steps**: the 1–16 labels above the
  sequencer rows were drawn from a fixed left edge into an oversized box, so they
  drifted out of alignment with the LEDs below them. Labels can now carry their own
  size and centring, and the sequencer numbers are centred over their own step.

- **Reversed vertical selectors show the right labels**: on blocks whose selector is
  drawn bottom-to-top (LFOA/LFOB among others), the theme numbers its entries the
  opposite way round from the parameter value, so the displayed label could belong to
  a different setting than the one selected. Labels are now keyed by document order.

- **Patches with heavy editing no longer run out of module slots**: module indices are
  stored in seven bits, but new modules always took "highest existing index + 1", so a
  long session of adding and deleting modules could walk that counter past 127 and start
  producing patches the synth would reject. New modules now reuse the lowest free index,
  so add/delete cycles are no longer bounded by how many modules you ever created.

## 0.9.0 — 2026-07-21

- **Collapsible inspector in slot pop-out windows**: a slot's own window can now hide
  its Inspector panel (morph/knob/MIDI-CC assignments) to give the canvas the full
  width of the window — click the thin arrow strip at the canvas's left edge, or press
  `Ctrl+I` while the window is focused, to toggle it back and forth.

- **Post-release code review fixes** (found during a review pass right after 0.8.2's
  work): a stale internal flag could let a real patch fetch get mistaken for an
  abandoned background prefetch and corrupted; opening a `.pch` file while viewing a
  slot that didn't have hardware focus could silently upload it to the wrong physical
  slot; a queued batch of parameter changes for one slot (e.g. a Mutator audition in a
  background window) could be wiped out by an unrelated fetch on a different slot;
  morph keyboard (velocity/note) assignment could target the wrong slot; and importing
  a legacy 2.10 patch with a morph keyboard assignment set could silently corrupt that
  assignment (an over-broad string match also caught it, not just the intended output
  routing fix).

## 0.8.2 — 2026-07-20

- **Pop-out windows for editing 2+ slots at once**: right-click a slot row in the slot
  bar to open that slot's patch in its own window — cables, modules, parameters, morph/
  knob/MIDI-CC assignment, rename and undo/redo all work independently there, alongside
  the main window's A–D tabs (which keep working exactly as before). Edits made in a
  background slot's window land correctly even without hardware focus — confirmed on
  real hardware that the synth accepts a parameter/cable edit addressed to a
  non-focused slot. When the synth's own front-panel focus changes to a slot that has
  a window open, that window is brought forward and its title marked "- Focused",
  mirroring the original Nomad editor's highlighted title bar for the focused patch.

- **Background-prefetch every enabled slot on connect**: as soon as the editor learns
  which of the 4 slots are actually populated on the synth, it downloads their patches
  in the background (one at a time, same as the original Nomad editor), not just the
  focused one. Switching to any of them for the first time after connecting is now
  instant instead of triggering a 13-section fetch. A genuine slot activation (pressing
  a slot button on the rack) always takes priority over this background work.

- **Fixed the preset browser only showing the first few banks on startup**: connecting
  starts an 891-patch name fetch, but the synth's slot-activation notification (which
  triggers loading the current patch) arrives a moment later and aborted the name fetch
  partway through — commonly leaving only banks 1–6 populated until the user manually
  hit refresh. The name fetch now resumes automatically once the interrupting patch
  load finishes, instead of silently staying partial.

- **Console log now marks each patch load** with a `===== LOAD PATCH: slot=X source=... =====`
  line (synth fetch, bank load, or disk file), making it easy to isolate one load's log
  lines when copying console output between patches for a bug report.

- **Fixed large patches losing cables and modules on Linux** (root cause behind #15's
  hidden cables on complex patches): JUCE 8's ALSA MIDI input feeds each ~256-byte
  sequencer event straight to its MIDI-2.0 (UMP) conversion layer, which only handles
  complete messages — a SysEx patch section bigger than one chunk was silently
  truncated after the first chunk. Real patches routinely exceed this: a 65-cable
  CableDump section is delivered in several ALSA chunks, and only the first ~57 cables
  ever reached the parser, with no error reported to the user. Patched the vendored
  JUCE submodule (`packaging/patches/juce-alsa-sysex-reassembly.patch`, auto-applied by
  CMake) to reassemble chunked SysEx into a single message before decoding.

- **Instant slot switching**: changing between slots A–D no longer re-downloads the
  patch from the synth when the editor already holds a model that matches the
  synth-side content (delivered by a complete fetch or a finished upload). The model
  is still re-fetched when the patch in the slot genuinely changes on the synth
  (program change, bank load) and on reconnect.

- **Reliable patch fetches from a busy synth** (#15): a rack running at 99–100% DSP
  load answers patch-download requests slowly; the editor used to time out and
  silently keep a partial patch — cables and parameters went missing, editing desynced
  the rack, and saving produced broken .pch files with invalid cable nets. The editor
  now re-requests only the missing sections (up to two retries), drops duplicated data
  from slow replies, and shows a clear warning if the load is still incomplete. The
  bank-backup watchdog was extended to cover the retry window.

- **Morph highlighting on every control type** (#16): 4-1 selector switches, toggles,
  increment buttons and sliders assigned to a morph group now show the group color in
  the patch area — colored fill on the selected segment plus a thicker border — the
  same way knobs already did.

- **Legacy 2.10 patches now play out of outputs 1/2** (#14 follow-up): the old 2.10
  format stores output destinations 1-based, so importing them verbatim routed every
  legacy patch to outputs 3/4 and they appeared silent. Destinations are remapped on
  import; all 857 known factory patches load with the correct 1/2 routing.

- **Windows**: the MSVC runtime is now statically linked, so the app no longer requires
  the Visual C++ Redistributable 2015–2022 (x64/x86) to be installed on a fresh Windows
  machine.

## 0.8.1 — 2026-07-04

- **Chained input→input cables**, matching the original editor: drag from a connected
  input to another input to daisy-chain a net (e.g. OscA1 Pitch → OscA2 Pitch, or
  2 Outputs L → R). The one-output-per-net hardware rule is enforced during drag and on
  drop. Fixed the binary patch decoder, which misread chained cables fetched from the
  synth (the type bit belongs to the source end; the destination is always an input),
  and the serializer, which stripped the chain on upload.

- **Rendering performance pass**: light/meter SysEx messages that re-send unchanged
  values no longer wake the UI; when values do change, only the affected modules'
  rectangles are repainted instead of the whole canvas; cable painting uses a
  connector→module map built once per paint and skips cables outside the repaint
  region. Large patches render dramatically faster and idle CPU drops to near zero.

## 0.8.0 — 2026-07-04

- Saving a patch now writes the **current** values of custom module controls (sequencer
  events, clock-divider displays) instead of the values captured when the patch was
  loaded — edits made to sequencer steps since loading are no longer reverted in the
  saved .pch file.

- Custom control values are applied after the whole patch is parsed (file loads and
  synth fetches), so a CustomDump section arriving before its ModuleDump is no longer
  silently dropped.

- Legacy 2.10 patches: decoded the `Ih` cable field correctly — bit 6 distinguishes an
  output source from a daisy-chained input source. Chained cables (about 5% of all
  cables in real 2.10 patch libraries) previously connected to the wrong connector.

- Track the synth patch id per slot. A patch fetch, upload or `NewPatchInSlot`
  notification for a background slot no longer overwrites the focused slot's patch id,
  and queued structural edits are stamped with the pid of the slot they were built for —
  preventing cross-slot contamination when several slots are in use.

- **Fixed slot handling to match the hardware's two-level slot model.** The synth
  distinguishes *enabled* slots (fixed LED, several can be on at once) from the single
  *selected* slot (blinking LED). A plain click now reproduces the panel's slot-button
  rule: the newly selected slot is always enabled, the slot being left turns off unless
  it was pinned, and pinned slots stay on. Ctrl+click enables/disables a slot without
  selecting it (`SlotsSelected` with the full 4-slot mask), like Shift+button on the
  panel and Ctrl+click in the original 3.3 editor.
  Previously the editor rewrote the enable mask with a single bit on every slot change,
  silently disabling every other enabled slot. The editor now tracks the real enable
  mask (from `SlotsSelected` notifications and the extended synth settings on connect),
  never sends a mask before the synth has reported its actual state, and the initial
  patch fetch targets the really selected slot instead of always slot A.

- The slot bar now shows a hardware-style LED per slot: fixed = enabled, blinking =
  selected, off = disabled.

- Patches fetched for a background slot (for example a `NewPatchInSlot` notification from
  a non-focused slot) no longer hijack the editor's current slot — parameter edits keep
  going to the slot you are working on.

- Updated the application icon to the new Animatek artwork from
  `Implementaciones/icon.png`, wired through the JUCE app/plugin icon metadata, bundled
  binary resources, and runtime window/taskbar icon.

- Fixed patch data loading issues reported in GitHub issues #13 and #14: synth/file
  `CustomDump` values are now applied to custom module controls (sequencer events,
  clock-divider displays, etc.), and legacy Nord Modular `2.10` `.pch` files with
  `[Module N]` sections now load their modules, positions, names, parameters, and input
  cables instead of opening as empty patches. Legacy module rows are normalized per column
  so the old compact coordinates do not stack modules on top of each other in the modern
  canvas.

- Fixed the real-time meter channel ordering used by VU indicators (#12). Meter values
  are stored in wire order (even slot = channel B, odd = channel A) exactly like NOMAD's
  LightProcessor, and the per-light channel choice happens at render time: a stereo
  module's left meter reads channel A and its right meter reads channel B, while modules
  with a single light — sequencer step led-arrays and gain-reduction meters — read
  channel B. This fixes both the swapped VU channels and erratic sequencer step LEDs.

- The disk preset browser now marks legacy Nord Modular `2.10` patches with a distinct
  purple `PCH2` tag so they can be distinguished from modern `.pch` files at a glance.

- Legacy `2.10` detection is now shared between the file loader and the preset browser
  (both look for the `Version=Nord Modular patch 2.10` header line), so a modern patch
  whose notes mention `[Module` text is no longer misrouted to the legacy loader. The
  browser also sniffs files lazily as rows become visible instead of reading every file
  during the library scan, keeping large libraries snappy.

- Fixed overlapping dB scale digits on the Audio In module: the renderer no longer draws
  its synthetic meter scale when the classic theme already ships printed scale labels
  between the meters. Modules without printed scales (PolyAreaIn, Expander, Compressor)
  keep the synthetic scale.

## 0.7.0 — 2026-06-20

- **Hardened Mutator/variation parameter delivery across patch transitions.** Pending
  parameter changes are now invalidated before slot switches, patch requests, bank loads,
  full uploads, and disconnects, with a context generation as a defensive backstop.
  Interpolations stop before the active slot or patch changes, preventing their next timer
  tick from applying old module indices to a different patch. Parameter edits made during a
  full upload wait and coalesce until it completes; edits are suppressed during patch fetches
  so they cannot interleave with the request stream.

- Added a **Wireframe modules** mode — toggle in Editor Options → Behaviour, in View →
  Wireframe Modules, or with **Ctrl+W** (persisted, works with any color theme). When on, the
  canvas draws module frames, group boxes, knob bodies, text displays and icon boxes as
  outlines only — the grid shows through — while cables, LEDs, meters and labels keep their
  colors so the patch stays readable. Each module gets a crisp outline; morph-group color
  moves to the knob ring so assignments stay visible. On Classic-style themes (where the dark
  module text would vanish) the outline/labels use each module's own color, so module types
  stay distinct. (Buttons, sliders and curve "screens" keep their fills for now since they
  encode state/values.)

- Reworked the **color theme set** (13 total, cycled with `Ctrl+T` or in View → Theme), with
  **Nord** as the new default: Classic, Dark, Deep Dark, Tokyo Night, Gruvbox Dark, Dracula,
  **Nord**, plus six **Bitwig community themes** — **Ghosty**, **Frost** (light/frost),
  **Magnetic Revival**, **MothWig** (teal night), **Macchiato** (Catppuccin Macchiato), and
  **Cubitwig**. The Bitwig palettes are distilled from each theme's Bitwig Theme Editor file
  (Berikai/awesome-bitwig-themes): the window background seeds a tinted 5-step ramp and the
  Bitwig "Panel" accent slots map onto our cable/accent colors. The theme menu uses a wider id
  range, so more themes can be added freely. Opening Editor Options no longer resets the
  canvas theme.

- The preset browser **type pills** (Patch / Snippet / Bank) now use three different color
  families — Patch = cool blue, Snippet = green, Bank = warm orange — so they no longer blur
  together (Patch/Snippet were near-identical text colors, and Patch/Bank were both warm).
  Added a cool `accentInfo` color to every theme palette to drive the Patch pill; all three
  pills follow the active color theme.

- Added the **SysEx Monitor** floater (View menu, `Ctrl+9`): a live hex log of MIDI SysEx
  traffic to and from the synth (TX/RX with relative timestamps and byte counts). Built for
  diagnosing protocol issues in release builds with no console and on macOS/Windows. Toggles
  for Enable, TX/RX filtering, and Auto-scroll, plus Clear and Copy. Capture and polling run
  only while the window is open and enabled — when closed it costs nothing (the capture hook
  in the MIDI path is a single atomic check when disabled). Captures every inbound SysEx,
  even non-Nord frames, so unexpected traffic is visible too.

- Added a **Send speed** selector in Editor Options (synth parameter throughput): Safe
  (~160/s), Balanced (~400/s, default), Fast (~800/s), and Maximum (~1600/s). Higher is more
  responsive for the Mutator but riskier on big patches; the setting applies immediately
  without restarting and persists across sessions.

- **Fixed the synth dropping the connection when mutating large patches.** Applying a
  Mutator/Randomize snapshot or an interpolation used to spawn a fresh throttled send chain
  per apply with nothing cancelling the previous one, so auditioning several children or
  mutating repeatedly on a big patch stacked parallel chains (~1000 SysEx/s) and overran the
  G1 until it stopped responding. Parameter delivery now goes through a single coalescing
  queue keyed by parameter, so a newer value for a parameter overwrites the pending one
  instead of piling up — no overlapping chains, smoother interpolations, and rapid auditions
  discard intermediate values.

- **Improved the Patch Mutator's musical results** using the papers Clavia's design drew on
  (Karl Sims 1991; Palle Dahlstedt 2004):
  - Mutation now uses a **Gaussian distribution** (small changes far more likely than large
    ones) instead of uniform random offsets, and the default knobs match Sims' recommended
    values (probability 0.20 / range 0.40).
  - **Oscillator pitch mutations snap to musical intervals** (5th, octave, etc.) rather than
    arbitrary values, preserving the harmonic ratios that make FM/modular patches usable.
  - **Cross** has a new **independent per-gene** mode (Seq/Ind toggle) alongside the original
    sequential crossover.
  - The **1/2/4 Output modules are never mutated** (they set overall volume and routing, not
    timbre), even with Solo active. Parameter-less modules were already left untouched.

- Updated the **About → Animatek NME Website** menu link to the current
  `https://animatek.net/animatek-nme-eng/` page.

- The 8 header snapshots are now full **Patch Variations** (G2-style): they capture all
  parameter values plus the four morph knobs, persist in a `<patch>.var` sidecar file next
  to the `.pch` (which stays 100% compatible with the original editors), and reload when the
  patch is opened. Right-click a variation for **Copy to 1-8** and **Init (default values)**
  alongside the existing interpolation-time menu. Live parameter edits write through into
  the active variation, and switching slots now restores the variation button states
  (previously they appeared empty after a slot change).

- Added the **Patch Mutator** (View menu, `Ctrl+8`, or the `MUT` header button) — an
  interactive-evolution sound breeder modeled on the Nord Modular G2's Patch Mutator:
  - **Mother + 6 Children + Father** boxes with chromosome-graph previews, plus a 24-slot
    **Temporary Storage** and a **Variations row** mirroring the header variations
    (drag any sound onto a variation to store it).
  - Operations: **Mutate** (probability/range knobs, linked G2-style), **Randomize**,
    **Interpolate**, and **Cross** (crossover probability knob). Generation knobs are drawn
    like the canvas module knobs with their percentage readout above.
  - Clicking a sound **auditions it on the synth** (throttled parameter deltas); the
    **Audition selector** (Instant/0.5s/1s/2s/5s/10s) morphs smoothly to the clicked sound
    using the snapshot interpolation engine.
  - **Quick Locks** with Solo per category (OscFreq, OscFine, Envelope, SeqValue, SeqEvent,
    Delays, Effects), derived from the module descriptors.
  - Right-click any module on the canvas for **Exclude from Mutation** (red frame while the
    mutator is open; saved in the `.var` sidecar). `Parameter` locks are respected too.
  - G2 keyboard map inside the window: `1-8` focus, `O/T` to Mother/Father, `E/U` mutate,
    `N` randomize, `I` interpolate, `X` cross, `S` to temp storage, Shift+drag interpolates
    two sounds, Ctrl+drag crosses them.

- Added **`Ctrl+5..9` shortcuts to toggle the floaters** (Knob, Keyboard, Patch Notes,
  Patch Mutator, SysEx Monitor). The shortcuts — including `Ctrl+1..4` slot switching — now
  also work while a floater window has keyboard focus, so pressing the same shortcut again
  closes the floater. Fixed `Ctrl+8` never matching on Linux: X11 delivers it as the legacy
  DEL control character (0x7F) instead of the digit.

- **Lighter floater handling.** Floater windows are now plain windows: they come to front
  when opened but no longer stay glued in front or re-raise on every click. The previous
  always-on-top / per-click re-raise made context menus and right-clicks feel sluggish
  (`toFront` and always-on-top are costly on Linux compositors). Floaters can now fall behind
  the editor like normal windows.

### Known limitations

- The desktop editor remains the supported product; VST3/CLAP targets are experimental.
- Patch variations and mutation exclusions live in a `.var` sidecar. Keep it next to the
  corresponding `.pch` when moving a patch if those extras should travel with it.
- Balanced is the recommended synth send speed. Fast and Maximum depend on the MIDI interface
  and patch size and may be less reliable on some setups.
- MIDI notes stuck upstream of the PC port cannot be cleared by the editor; use the synth's
  front-panel panic function.

## 0.6.0 — 2026-06-11

- Added **CI binary builds** (`.github/workflows/build-binaries.yml`): a manually
  triggered GitHub Actions workflow builds Release binaries for Linux, Windows, and
  macOS (universal arm64+x86_64, ad-hoc signed) and uploads them as short-lived
  artifacts, optionally wrapped in a password-protected zip (`ARTIFACT_PASSWORD`
  secret). Each package ships a platform README covering Gatekeeper/SmartScreen
  first-launch steps. Binaries are distributed through Patreon — no public GitHub
  Releases.

- **Connector I/O audit** (results in `MODULE_CHECKLIST.md`): all 382 themed connectors
  map 1:1 to the module descriptors and input-circle/output-square shapes are derived from
  the descriptors, so direction is correct across all 110 modules. Fixed 43 jacks whose
  theme color disagreed with their signal (e.g. the ADSR gate jack was audio-red): jacks
  are now colored from the descriptor's signal type, always matching the cables plugged
  into them.
- Added `RELEASE_CHECKLIST.md`: repeatable release checklist (version bumps, build
  targets, no-synth smoke tests, hardware tests, packaging, post-release).

- **Keyboard shortcuts audit**: added `Ctrl+A` (select all in section), `Ctrl+X` (cut),
  `Escape` (clear selection), arrow keys (nudge selected modules one grid cell, undoable),
  `Ctrl+Shift+S` (Save As), and `Ctrl+1..4` (switch slot A-D). The `S` shake-cables key the
  View menu advertised was never implemented — now it is. Full reference in
  [manual/07-shortcuts.md](../manual/07-shortcuts.md) and in-app under **Help → Keyboard Shortcuts**.
- Fixed switching slots from the editor (slot bar or `Ctrl+1..4`) not loading the slot's
  patch: the immediate patch request raced the slot-command ACKs (the SlotsSelected ACK was
  mistaken for the patch-request ACK and the fetch derailed). The editor now lets the
  synth's SlotActivated echo trigger the load — the same path as front-panel slot changes —
  with a delayed fallback request if no echo arrives.

- Added **module search tags**: all 110 modules carry hand-written synonyms (lp, hp, vca,
  s&h, glide, bitcrush, wah, acid, arpeggio, sidechain...) searched by Quick Add and the
  module browser filter. Quick Add results are now ranked by relevance (name prefix >
  name > full name > category/tags) instead of flat category order.
- **Double-click on empty canvas** now opens the Quick Add popup (same as Enter);
  double-clicking a module does not.
- **Quick Add is now fully mouse-driven**: hover highlights, click adds the module,
  clicking outside dismisses, and the mouse wheel scrolls the full module list (with a
  scrollbar indicator). Arrow keys scroll the view too.
- **Quick Add favorites**: click the star on a row to pin a module as favorite (gold
  star). Favorites are listed first — also ahead of equal-relevance search results —
  and persist across sessions.

- Added the **Patch Notes Floater** (View menu): free-text notes for the active slot's patch
  in a resizable window (monospaced — original patches often carry ASCII tables). Notes are
  saved into the `.pch` `[Notes]` section and round-trip through load/save. Note this is a
  Nomad/nmedit extension: the original Clavia editor ignores the section and never persists
  its own notes, so ours survive where the original's did not.
- The main window now remembers its size, position, and maximized state across sessions,
  and is clamped back on-screen if the monitor layout changed. Floaters are restored to the
  display they were last on instead of being forced onto the primary monitor, and resizable
  floaters also remember their size.

- Added the **Knob Floater** (View menu): live overview of the 18 assignable hardware knobs
  plus Pedal, On/Off switch, and After touch, with assignment LEDs and module/parameter
  labels. Knobs are interactive — dragging one edits the assigned parameter (with undo and
  synth sync, morph assignments included), and right-click moves an assignment to a free
  knob slot. Follows hardware knob turns, canvas edits, undo/redo, slot switches, and
  patch loads in real time.
- Added the **Keyboard Floater** (View menu): virtual keyboard that plays the synth through
  the editor protocol (the PC port ignores regular MIDI notes), with octave navigation, a
  DRONE latch mode, and a REPEAT pulse mode with Rate (100-500 ms) and Gate (20-400 ms)
  sliders — one short note per tick while a key is held or a drone note is latched. Note
  on/off encoding (Note command sc=0x56: `{onOff, note}`, 0=on 1=off) was captured from the
  original Clavia editor and is verified against hardware. Stuck notes coming from the
  synth's own MIDI IN cannot be released through the PC port (NoteEvent is incoming-only
  and channel messages are ignored) — use the front-panel panic for those.
- Fixed synth error 5 ("no slot focused") on patch-modification commands sent after the
  synth bumped its patch id: every plain ACK now resyncs the editor's pid, mirroring the
  original editor's ActivePidListener.
- Both floaters remember position and open state across sessions.
- Fixed wrong wire indices for the special knob targets: Pedal, After touch, and On/Off
  switch are indices 19, 20, and 22 in the protocol and patch format (18 and 21 are unused),
  but the assignment menus sent 18-20 — so "Pedal" assignments from the editor never
  responded to the real expression pedal. All knob menus and the inspector now use the
  correct indices.

- Added **Save Bank to Disk** (Device menu): saves every non-empty patch of a synth bank as
  `NN - Name.pch` files into a chosen folder, with progress, per-patch failure reporting,
  cancellation, and a selectable temp slot used as the transfer buffer.
- Added **Send Bank to Synth** (Device menu): uploads a folder of `.pch` files (sorted by name)
  into a destination bank at positions 1-N, with an explicit overwrite warning, progress,
  cancellation, and a clean stop on the first upload failure.
- Added **Backup All Banks to Library** (Device menu): mirrors all 9 synth banks into
  `Banks/Bank1`-`Banks/Bank9` inside the preset library (next to `Patches/` and `Snippets/`).
  Existing `.pch` files in those folders are replaced so each folder exactly reflects the synth.
- Added a **Banks** filter to the disk preset browser. Bank backups are listed as
  `BankN/NN - Name`, searchable, and double-click loads them like any patch.
- Fixed bank sends failing on upload: each patch upload now focuses the temp slot first
  (`SlotsSelected`/`SlotActivated` + settle delay, same as the single-file disk upload path),
  and the next upload waits for the previous `StorePatch` ACK to drain so it is not
  discarded when the upload clears the ACK queue.
- Added **Send Controller Snapshot** (Device menu): asks the synth to transmit the current
  values of all MIDI-CC-assigned parameters of the active patch as Control Change messages
  on its **DIN MIDI OUT** (not the PC port) — record it at the start of a sequencer track so
  playback initializes the patch state. Equivalent to the synth's front-panel CTRL SNAP SHOT
  menu. Read-only; verified against hardware.
- Fixed the editor going deaf ("lost connection") after changing banks/patches on the synth
  front panel: an unanswered patch request left the fetch state stuck forever, ignoring every
  later patch change. A 3 s watchdog now resets it.
- Fixed the synth freezing when loading a preset from the Synth browser while the patch list
  was still streaming: patch loads/fetches/uploads now cancel the in-flight list fetch first.
- Fixed garbled synth settings names (`????...`) and stalled patch loads: the heuristic
  SynthSettings decode no longer runs on packets that belong to a streaming patch fetch, so
  it can no longer swallow patch sections.
- Fixed patch list corruption: duplicate refreshes no longer interleave two response streams,
  a cancelled fetch gets a 400 ms cooldown before restarting, and 16-character patch names
  (which carry no null terminator) no longer merge with the following entries and shift every
  later bank position.
- Fixed Send Bank to Synth storing filename-derived names like "86 - DoubleSawPa": the
  "NN - " backup position prefix is stripped from patch names before upload.
- Added a patch-load progress bar to the status bar (sections received while fetching from
  the synth), with automatic hiding on completion or stall.
- Made verbose MIDI logging opt-in via the `NME_MIDI_LOG=1` environment variable. Hex-dumping
  every received SysEx and per-entry patch list logging noticeably slowed transfers in debug
  builds.
- Renamed the project from **Nomad2026** to **Animatek NME — Nord Modular Editor G1**.
  - New app name, window title, CMake targets, and binary name (`AnimatekNME`).
  - New plugin identifiers (manufacturer `Antk`, code `Nme1`, CLAP id `com.animatek.nme`). DAWs will
    see the experimental plugin as a new plugin.
  - Settings and drum presets stored under the old `Nomad2026` name are migrated automatically.
  - Added a Clavia non-affiliation notice (Nord Modular is a trademark of Clavia DMI AB).

## 0.5.7

- Fixed Linux/JUCE MIDI device discovery.
  - Forced ALSA sequencer client mode to legacy MIDI 1.0 so hardware MIDI ports remain visible on systems with UMP support.
  - Preloads the ALSA endpoint cache so MIDI inputs/outputs appear immediately in the editor.
  - Sends bytestream MIDI to legacy/proxy ALSA ports instead of incorrectly using UMP output.
- Fixed slow startup and the X11 `BadLength` warning caused by the oversized app icon.
  - The window icon is now downscaled before being passed to X11.
- Improved JUCE build robustness on filesystems without executable bits.
  - Skips the `juceaide` runtime test only when the failure indicates a non-executable filesystem.
- Fixed Vocoder monitor switch instability (#10).
  - Shows the off state explicitly instead of displaying `Mon` for both positions.
  - Keeps binary switches and level controls out of parameter randomization so the monitor switch does not appear to toggle unexpectedly.
- Continued patch upload and sync reliability work.
  - Added upload ACK timeouts and short inter-section delays.
  - Added clearer upload section diagnostics.
  - Kept full-patch uploads in the original 16-section Java order for better firmware compatibility.
  - Treats `NewPatchInSlot` as an ACK-compatible reply for structural edit messages.
- Fixed `.pch` loading/upload to hardware slots (#1).
  - Focuses the active synth slot before uploading a patch opened from disk.
  - Reports disk patch upload progress and completion in the status bar.
- Fixed `.pch` serialization for newly created patches.
  - Always writes the expected empty morph, keyboard, knob, and MIDI control sections.
  - Matches the PDL2 7-bit `MasterOsc.kbt` field so the `ParameterDump` no longer shifts and the synth does not reject fresh patches with `ERROR`.

## 0.5.6

- Added integrated disk preset browser.
  - `Ctrl+B` opens the right panel on the `Disk` tab.
  - Searches local patches and snippets.
  - Filters by `All`, `Patches`, and `Snippets`.
  - Recursively scans `.pch` files.
  - Double-click loads patches into the current slot.
  - Double-click or drag imports snippets into the canvas.
- Added configurable user preset library root in Editor Options.
  - Creates `Patches/` and `Snippets/` subfolders automatically.
  - Keeps full patches separate from reusable snippets.
- Split the right browser into `Synth` and `Disk` tabs.
- Improved snippet workflow for reusable modular building blocks.
- Improved contextual module help from `F1`.
- Added dark-mode app icon.
- Improved plugin and UI stability.
  - Improved VST3 plugin configuration for DAW recognition.
  - Fixed VST3 close crash.
  - Moved more hardcoded colors into `ColorScheme`.
  - Improved bank operations and snippet synchronization.
  - Fixed duplicate/incorrect cable cases in copy, paste, duplicate, and snippet import.
- Improved patch loading, serialization, and SysEx reliability.
  - Better cable detection and normalization when importing `.pch` files.
  - Duplicate connection prevention in the patch model.
  - Clearer patch upload logs.
  - ACK timeouts to prevent indefinite upload hangs.
  - Short upload delays so the Nord Modular can keep up.
  - Split `ParameterDump` uploads by module for better synth compatibility.
  - MIDI queue handles `NewPatchInSlot` responses during upload.

## 0.5.5

- Improved synth patch browser reliability.
- Fixed double-click patch loading into the active A/B/C/D slot.
- Added stale load protection.
- Fixed bank copy, move, delete, and store operations using the wrong selected slot/bank/position.
- Hardened snippet import/export.
  - `.pch` snippets sync incrementally.
  - Connector direction is preserved.
  - Singleton modules such as `KeyboardPatch` and `MIDIGlobal` are filtered.
- Cleaned up Device menu by removing the confusing manual "Upload to Active Slot" command.

## 0.5.2

- Refined module display formatting.
  - MasterOsc, OscA/B, FormantOsc, FilterA/B now show useful Hz/kHz values.
  - LfoB square waveform renders vertical transitions correctly.
  - Phaser center-frequency knob now drives text and display position.
  - Sample&Hold trig connector uses logic signal color.
- Improved multi-option buttons so clicks jump directly to the clicked segment.
- Added sequencer random buttons for EventSeq and NoteSeqA.
- Added KeyQuantizer scale presets.
- Completed major visual passes for oscillator/LFO, envelope, filter/EQ/vocoder, and sequencer modules.

## Earlier Milestones

- Native JUCE/C++ app setup with CMake.
- MIDI SysEx protocol implementation and synth connection manager.
- Patch retrieval, parsing, serialization, upload, and `.pch` file I/O.
- Module browser, patch canvas, inspector, status bar, and main layout.
- Pixel-oriented module rendering using classic theme data.
- Real-time VU meters, LEDs, parameters, morphs, hardware knob assignments, and MIDI CC assignments.
- Patch Settings and Synth Settings dialogs.
- Synth patch browser with bank operations.
- Multi-slot support for A/B/C/D.
- Undo/redo system for patch editing.
- QuickAdd, multi-selection, copy/paste, duplicate, cable tools, zoom, randomize, initialize, parameter locks, and snapshots.
- Help system and About/Help links.
