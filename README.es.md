<p align="center">
  <img src="android/art/banner.png" alt="Dragon Rage" width="100%">
</p>

<p align="center">
  <b>Dragon Ball Z: Budokai Tenkaichi 3, 4 y 2, corriendo de forma nativa en Android.</b><br>
  Un port para Android de <a href="https://github.com/z3xox/Tenkaichi3Decomp">Tenkaichi3Decomp</a>, el port nativo para PC construido sobre la decompilación de BT3.
</p>

<p align="center">
  <a href="README.md">English</a> · <a href="README.pt.md">Português</a> · <b>Español</b>
</p>

<p align="center">
  <a href="../../releases"><img alt="Release" src="https://img.shields.io/github/v/release/dfdx047/Tenkaichi3DecompAndroid?label=release&color=ff8a1f"></a>
  <a href="../../releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/dfdx047/Tenkaichi3DecompAndroid/total?label=downloads&color=2eb85c"></a>
  <a href="../../actions/workflows/android.yml"><img alt="Android build" src="https://github.com/dfdx047/Tenkaichi3DecompAndroid/actions/workflows/android.yml/badge.svg"></a>
  <img alt="Platform" src="https://img.shields.io/badge/platform-Android%2010%2B%20·%20arm64-1e4fa8">
  <a href="https://discord.gg/6XXxT547Qx"><img alt="Discord" src="https://img.shields.io/badge/Discord-join-5865F2?logo=discord&logoColor=white"></a>
  <a href="https://www.youtube.com/@DFDX47"><img alt="YouTube" src="https://img.shields.io/badge/YouTube-@DFDX47-ff0000?logo=youtube&logoColor=white"></a>
  <a href="https://ko-fi.com/dfdx047"><img alt="Ko-fi" src="https://img.shields.io/badge/Ko--fi-support-29abe0?logo=kofi&logoColor=white"></a>
</p>

---

> [!IMPORTANT]
> **Estado (1.2.0): tres juegos Dragon Ball Z Budokai Tenkaichi nativos en una sola app Android arm64.**
> Incluye un **extractor nativo ARM64 NEON + Hardware CRC32** para texturas HD en **`.rar` (RAR4/RAR5), `.zip` y `.zip.001 + .002`** con reanudación automática, validación final y botón **Borrar todas las texturas**, **medidor de rendimiento/FPS unificado, personalizable, arrastrable y sincronizado con el tema del launcher (Estándar o Material You)** en los 3 juegos, **estado real de servidores online + jugadores en línea** (BT3, BT4 y BT2), **CrossPlay PC ↔ Android**, nuevas **barras de vida (Original / Sparking! ZERO / BT3 Rebuild)**, **Selección de Personajes Rebuild** y **Selección de Escenarios Cinema**, **pestaña Mods independiente en BT4 + carpeta [`lua_scripts/`](lua_scripts/) + conversor de música CRI ADX**, **ZeroFG v1.3 + Movimiento Suave**, **pestaña Drivers con alerta de fallback** y **RetroAchievements**. Se instala encima de 1.1.x / 1.0.x / 0.9.0 / 0.8.x conservando partidas, ajustes e ISOs. Disponible en **Español, Portugués e Inglés**. Consulta el [CHANGELOG completo](CHANGELOG.es.md).

Este repositorio **no contiene ningún dato del juego**. Necesitas tu propia copia de cada juego en `.iso`: **BT3 de EE. UU.
(SLUS-21678)**, **BT2 de EE. UU. (SLUS-21441)** y **el mod BT4 de Team BT4, Beta 14 Rev2 (SLUS-219.78), en inglés o español**. La app lee el
archivo en tu dispositivo; no se descarga ni se sube nada.

## Qué es

El port para PC no es un emulador: es el propio código del juego, decompilado y compilado para PC, con una nueva capa de
renderizado, sonido y controles por debajo. Dragon Rage lleva eso a Android, junto con BT4 y BT2 recompilados:

| Parte | Dónde | Estado |
|---|---|---|
| **App launcher** (Kotlin, Jetpack Compose, Material 3; español, portugués e inglés) | [`android/`](android) | ✅ Listo (perfil automático por GPU + presets rápidos) |
| **Budokai Tenkaichi 3** (nativo arm64 `libbt3.so`) | `src/`, `include/`, `port/` | ✅ Dragon Net Online, Tag Team, mods Lua, ZeroFG |
| **Budokai Tenkaichi 4** (BT4decomp, [decompilación de NauTaro](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp) como `libbt4dec.so`) | `bt4/` | ✅ Selección 3D, Dragon Net Online, ZeroFG |
| **Budokai Tenkaichi 2** (recompilado como `libbt2.so`) | `bt2/` | ✅ Vulkan Rápido + paraLLEl-GS, 2P local, Online 1P vs 2P, ZeroFG |

## Novedades de la 1.1.0

<p align="center"><img src="docs/images/1.1/selector_landscape.jpg" alt="Nuevo selector diagonal animado de Dragon Rage 1.1.0 (horizontal)" width="96%"></p>

- **Nueva Pantalla de Selección Animada & Experiencia del Launcher**:
  - Cortes diagonales interactivos en **horizontal y vertical** con arte HD (Goku SSJ en BT3, Goku UI en BT4, Trunks del Futuro en BT2) y apertura 360° de la **Esfera del Dragón de 4 Estrellas**. El corte diagonal interactivo (**V3**) es el predeterminado, mientras **V1 (Cascada Anime)** y **V2 (Cartas → Corte Diagonal)** aparecen como **eventos raros** (también elegibles manualmente en Ajustes).
  - **Música sintetizada estilo Dragon Ball (Roland SC-55) por juego + efectos sonoros auténticos de DBZ**: tema propio para el Selector, BT3 (J-Rock de batalla PS2), BT4 (épico orquestal/synth Ultra Instinto) y BT2 (Jazz-Rock Fusion clásico de 2006) con crossfade suave, más efectos de **Scouter**, **Z-Vanish (teletransporte)**, **Z-Dash**, **chispa Super Saiyajin**, **Esfera del Dragón** e **ignición de Ki**, con volumen/silencio independiente y pausa automática al abrir el juego.
  - **Navegación completa con controles físicos en todo el launcher**: cruceta y stick izquierdo en todas las pantallas y diálogos, `L1/R1` para pestañas, `START` para jugar directo, `SELECT` para cambiar de juego, modos **Automático / Solo táctil / Solo control**, diseño Estándar o Nintendo e iconos de guía personalizables.

<p align="center">
  <img src="docs/images/1.1/ingame_drawer_bt3.jpg" alt="Nuevo menú lateral compacto de BT3 (Video y Perfil Rápido)" width="49%">
  <img src="docs/images/1.1/ingame_drawer_bt3_perf.jpg" alt="Nuevo menú lateral compacto de BT3 (Rendimiento y ZeroFG)" width="49%">
</p>

- **Nuevo Menú Lateral Minimalista In-Game (`START + SELECT` / Atrás)** en los 3 juegos: compacto, translúcido y con la paleta de cada juego (naranja en BT3, azul en BT4, verde Scouter en BT2), con opciones en vivo, insignia **`Reiniciar`** donde aplica, perfiles rápidos de GPU en 1 toque (*Auto / Ultra Ligero / Equilibrado / Calidad*), **ZeroFG (generación de cuadros 2x / 3x / 4x offline)** y **Desbloquear Todo** directo en el menú.
- **Mapeo de Controles Físicos (Multijugador Local P1 y P2) + Hotkeys** en los **3 juegos (BT3, BT4 y BT2)**: remapeo completo para 2 mandos simultáneos (y P3/P4 en Tag Team), perfiles PS2/Xbox y Nintendo, zona muerta, descripciones adaptadas para BT2, aplicación en vivo sin reiniciar y atajos determinísticos (Menú lateral, FPS, Cámara rápida offline, Control táctil, Salida rápida).

<p align="center">
  <img src="docs/images/1.1/controls_gamepad.jpg" alt="Configuración de navegación por mando físico y audio del launcher" width="49%">
  <img src="docs/images/1.1/ingame_drawer_bt2.jpg" alt="Nuevo menú lateral compacto de BT2 en tema verde Scouter" width="49%">
</p>

- **BT3 — Z Warriors, Selección de Escenarios Scouter, Tag Team & Mods Lua**:
  - **Z Warriors (Editor + Z Warriors Online)**: crea, pinta y pelea en línea con guerreros personalizados, con la nueva pantalla animada de nombre de Shin (toque + teclado del teléfono) y corrección de guardado para mods como Granola Mod.
  - **Nueva Selección de Escenarios Scouter** (1v1 y Combate en Equipo): apertura animada, columna giratoria, rastreador con fijación de objetivo y lista de música con Cuadrado.
  - **Nuevo Menú Tag Team + Partida Rápida 2v2**: acceso directo en el menú principal de BT3, arena animada, video de Goku, música *CAUTION!* y cola 2v2 en Dragon Net.
  - **Dragon Net actualizado**: animaciones nuevas de Raditz, nueva página de perfil (Cuadrado abre ranking completo), emparejamiento regional y timeout de 30s para rival sin respuesta.
  - **Gestor de Mods 2 + Mods Lua** (`Mods → Scripts`) seguros en línea y modo Foto/Captura.
- **BT4 — Selección de Personajes & Online renovados**: nuevo aspecto 3D con retratos grandes, humo en la entrada, equipo agrupado en profundidad y cámara más cercana; medalla compacta en la esquina superior derecha, radar en Partida Rápida, 10 logros en el perfil, corrección de revancha y clasificatoria desincronizada sin pérdida de puntos.
- **BT2 — Motor `BT2-Recomp` (`f04a804`) + 21 parches de `paraLLEl-GS` + BT2 Online corregido**:
  - **BT2 Online sincronizado**: la partida empieza directo en la pantalla de Duelo en ambos dispositivos juntos (sin bloqueos en el menú).
  - **8 nuevas opciones integradas en el menú de BT2**: volumen de **Voces**, **Segundo control**, **Choque de poderes con botones** (Cuadrado/X), **Carga rápida**, **Inicio rápido**, **Menor latencia de imagen**, **Contorno HD** y **Desenfoque leve**.
  - **Aceleración de CPU/VIF/IPU**: acceso directo a RAM + `memcpy` nativo, VIF1 V4-32 completo e IPU 2.4× más rápida.
- **Optimización real para equipos de entrada (30 FPS estables)**: perfil automático por GPU al primer inicio, resoluciones **`0.5x` y `0.75x`**, **Frame Skip eliminado** (menos tirones y menor latencia), **caché de pipelines Vulkan en disco** en BT3 y BT4, **reducción de render passes TBDR** (-52% en Mi A3), **evicción LRU de texturas**, reversión automática de drivers con crash, scroll en diálogos de error y exportación de logs corregida para Discord.

Changelogs completos en los 3 idiomas: [`CHANGELOG.es.md`](CHANGELOG.es.md) · [`CHANGELOG.pt.md`](CHANGELOG.pt.md) · [`CHANGELOG.md`](CHANGELOG.md).

## Novedades de la 1.0.2

- **Budokai Tenkaichi 4 con el BT4decomp**: la tarjeta del BT4 abre el [BT4decomp](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp), la decompilación del mod de
  Team BT4 hecha por **NauTaro** sobre Tenkaichi3Decomp, con el port Android de Dragon Rage. Reemplaza el motor anterior
  (el mod recompilado con el renderizador de ARMSX2).
- **Beta 14 Rev2 en inglés o español**. La importación copia los archivos del juego (unos 5,7 GB) y comprueba cada uno;
  después se puede borrar la ISO. Si ya tenías el BT4 en la 1.0.0 o la 1.0.1, importa la ISO otra vez (el formato cambió;
  las partidas guardadas se mantienen).
- **Ajustes del BT4** iguales a los del BT3, con el movimiento suave; se quitaron la relación de aspecto y los 60 fps del motor anterior.
- **Tag Team en el BT4**: la Local Room (contra la CPU) funciona sin red; el online depende de que Dragon Net se habilite para esta versión.
- BT3 y BT2 iguales a los de la 1.0.1. Todos los cambios: [`CHANGELOG.es.md`](CHANGELOG.es.md).

La **1.0.1** trajo el Tag Team en línea estable (sala sin caídas, revancha solo del anfitrión, menú tras la partida, lobby
nuevo), rendimiento en BT3, Tag y BT2, y la tormenta del Full Power.

## Pantallas de la Interfaz (1.1.0)

<p align="center">
  <img src="docs/images/1.1/launcher_bt3_home.jpg" alt="Pantalla principal de BT3 con estado de Dragon Net en vivo" width="49%">
  <img src="docs/images/1.1/launcher_bt2_home.jpg" alt="Pantalla principal de BT2 en tema verde Scouter" width="49%">
</p>

Una app, tres juegos. Cada uno tiene su propia ISO, sus partidas guardadas, texturas y ajustes. La 1.1.0 se instala encima
de la 1.0.x, 0.9.0 y 0.8.x, sin desinstalar: las partidas guardadas, los ajustes, los controles y los juegos importados se
mantienen.

### Toque Pro

<p align="center"><img src="docs/images/touch-pro/01-dynamic-stick.png" alt="El stick dinámico: nace donde toca el pulgar, y el centro sigue al pulgar" width="70%"></p>

El control en pantalla rehecho para jugar sin control físico, sobre todo en línea. En **Controles > Toque Pro**, con una guía
**Cómo funciona** dentro de la app.

- **Perfiles listos**: Estándar, En línea competitivo, Relajado y Clásico (0.9), además de Zurdo, que refleja el diseño.
- **Stick dinámico** (también Fijo y Flotante), **zona muerta**, **inclinación total** y **8 direcciones**.
- **Área táctil** alrededor de cada botón, **deslizar entre todos los botones**, **toque alterna** para los botones que
  mantienes, **Mis perfiles**, vibración.
- Vale en BT3, en el Tag Team y en BT2. El diseño que ya tenías guardado se mantiene.

### Selección de personajes nueva

- Cuadrícula de luchadores, el luchador en 3D sobre un pedestal y pantalla dividida en azul y rojo, en todos los modos de BT3 y
  del Tag Team, offline y en línea.
- **Nueva o Clásica**: se elige la primera vez que abres el BT3 en la 1.0, y se puede cambiar después en Ajustes.

### Budokai Tenkaichi 2 solo con la ISO

- **El motor viene dentro de la app.** Ya no hay paquete de motor que importar; si tenías uno, se borra después de un aviso.
- **La ISO se queda donde está**: se lee en su lugar, sin copiarla. Solo los archivos pequeños quedan en la carpeta de la app.
- **Una ISO equivocada se rechaza**, con un mensaje que dice qué se encontró y en qué pestaña se instala.
- **Online Mode en el menú del juego**: crea una sala, entra con un código o usa la partida rápida. Ambos dispositivos abren directo en la pantalla de Duelo sincronizada y llegan juntos a la selección de personajes.

Probado entre un RG Cube y un Retroid Pocket 5: dos peleas (11.100 y 5.700 cuadros) al 100% y 30 imágenes por segundo en los dos, ninguna desincronización. Quien sale de la partida avisa al otro, que vuelve a Online Mode.

### Dragon Net Online

- **Pantallas nuevas en lugar de Dragon Net Battle**: partida rápida por región, Clasificatoria, entrada por código o dirección, perfil.
- **Lobbies de hasta ocho**: dos luchadores, seis espectadores, reglas en la página del lobby, revanchas y torneos.
- **Menos peticiones a los servidores**: nada en segundo plano, una espera creciente cuando el servidor rechaza y el mensaje "Servidor ocupado, inténtalo más tarde" en lugar de un fallo sin explicación.
- La música aleatoria ya no separa a los dos jugadores de una partida.

Probado: lobby entre los dos aparatos con ping de 10 a 14 ms y ningún rollback; 55 peleas seguidas en 580 s por conexión directa, sin ninguna desincronización. La Clasificatoria no se probó hasta el final y los espectadores necesitan un tercer aparato que no teníamos: mira los [problemas conocidos](#problemas-conocidos).

**Para que el online de BT3 funcione bien, usa la ISO del disco americano (SLUS-21678), sin modificar.** Una ISO modificada o de otra copia puede no emparejar o desincronizarse. La app lo avisa en la pantalla Inicio.

### Tag Team Mod

- Hasta 10 luchadores, con los modos y el Tag Team Online del mod de tehmufti y sus colaboradores, adaptados al móvil.
- **Tag Team en línea**: salas por código, cola **2 contra 2 en Partida Rápida** y espectadores; toda la sala juega al ritmo del anfitrión.
- **Gráficos ligeros**: opcional, disponible directo en la pantalla Inicio y el menú lateral.
- **Siempre disponible en el menú principal de BT3**, con su arena animada, video de Goku y música *CAUTION!*.

Probado en el Retroid Pocket 5: pelea 5 contra 5 al 100% y unas 30 imágenes por segundo. Los otros modos se abrieron, pero no se jugaron hasta el final.

### Budokai Tenkaichi 4

- **Escenario lejano corregido**: las montañas ya no salen en bloques de ruido de colores, y el desenfoque de distancia del juego funciona.
- **Renderizador por aparato**: un aparato débil o el modo Lite usa Dragon Rage; si ARMSX2 se queda por debajo de 27 actualizaciones por segundo durante 5 s en una pelea, el siguiente inicio usa Dragon Rage. Tu elección en Ajustes siempre vale.

### Correcciones a partir de los registros de los jugadores

Leímos 208 registros enviados por jugadores (485 ejecuciones, 84 modelos de aparato). Los 15 mayores problemas y el estado de cada uno están en [`docs/logs-1.0.md`](docs/logs-1.0.md).

<p align="center"><img src="docs/images/1.0/refused_pack.jpg" alt="Un paquete .7z rechazado con un mensaje claro" width="70%"></p>

- Menu font y rótulos ya no piden datos del juego que ya están en la ISO.
- Sin aviso falso de paquete de texturas con la carpeta vacía.
- Un archivo que falla al leerse: el juego dice el motivo, lo intenta de nuevo y la pelea continúa.
- Disco modificado: un tamaño negativo es un aviso claro, no "sin memoria".
- `.7z` y `.rar` se rechazan con un mensaje claro. Sin internet, buscar actualizaciones ya no aparece como fallo.
- El mando navega por el launcher de nuevo, en el RG Cube y el Retroid Pocket 5.

### Equipo y licencias en la app

<p align="center"><img src="docs/images/1.0/about.jpg" alt="La pantalla Acerca de, con el equipo y el botón Licencias" width="70%"></p>

## Números medidos: 1.1.0 (Equipos de Entrada) y línea base 0.9 → 1.0

### Mejoras reales medidas en la 1.1.0 — Xiaomi Mi A3 (Snapdragon 665 / Adreno 610, Gama de Entrada)

Medido en un teléfono real sin root (**Xiaomi Mi A3**, Adreno 610) comparando antes y después de las optimizaciones de la 1.1.0 (reducción de render passes TBDR, caché de pipelines Vulkan en disco, evicción LRU de texturas, acceso directo a RAM + `memcpy` nativo + VIF1 V4-32 + IPU 2.4× en BT2 y perfil automático de GPU):

| Juego y escenario (Mi A3 · Adreno 610) | Velocidad | Imágenes/s | Tiempo de driver / CPU | Render passes | Destacado de la 1.1.0 |
|---|---|---|---|---|---|
| **BT3** — Pelea 3D real (1x Vulkan, perfil Auto Entrada) | **100%** | **29,9 – 30,0 fps** | **2,26 ms → 0,95 ms** (-58% driver) | **57,4 → 27,7** (-52%) | 30 fps estables sin Frame Skip; 63 pipelines cargados desde disco en **42 ms** |
| **BT3** — Menús + 6 mods Lua activos (1x Vulkan) | **100%** | **60,1 fps** | **0,37 ms** (driver) | **1,0** | 0 copias por cuadro, 0 tirones de shaders |
| **BT2** — Renderizador Vulkan Rápido (1x) | **100%** | **30,00 flips/s** (`60,01 fields/s`) | **21,0 ms → 18,0 ms** (-14% a -20% CPU) | **1,0** | 0 copias, Carga Rápida al **151%** (`90,5 blanks/s`) |

> **¿Un móvil débil gana rendimiento en la 1.1.0?** **¡Sí!** A diferencia de la 1.0, la **1.1.0** reduce drásticamente la carga real en GPU y CPU: ~52% menos pasadas TBDR en combate en BT3/BT4/BT2, caché persistente de pipelines Vulkan en disco en BT3 y BT4, resoluciones internas `0.5x` y `0.75x`, evicción LRU en caché de texturas, perfil automático al primer inicio y aceleración de CPU/VIF/IPU en BT2.

### Línea base histórica (0.9.0 → 1.0 — RG Cube y Retroid Pocket 5)

Cómo medimos la línea base 0.9 → 1.0: la misma pelea grabada, con las mismas entradas, en los mismos aparatos. **RG Cube** es un Mali-G57 MC4. **Retroid Pocket 5** es un Adreno 650. **RG Cube limitado** es el mismo Cube limitado a un chip como el Mali-G52 MC1 (1 núcleo de GPU a 512 MHz, solo 4 núcleos pequeños de CPU a 1,85 GHz).

<p align="center"><img src="docs/images/1.0/perf_speed_es.svg" alt="Velocidad en las peleas: las tablas de abajo tienen los mismos números" width="100%"></p>

**Budokai Tenkaichi 3** (0.9.0 → 1.0)

| Aparato y perfil | Velocidad | Imágenes/s | Trabajo por cuadro (ms) | Dibujo (ms) | Peor cuadro (ms) | Pasadas | Copias |
|---|---|---|---|---|---|---|---|
| RG Cube, 1x, Vulkan | 100% → 100% | 30,0 → 30,0 | 18,1 → 17,0 | 3,66 → 2,75 | 22,5 → 21,9 | 55,0 → 55,0 | 10,5 → 10,5 |
| Retroid Pocket 5, 2x, Vulkan | 100% → 100% | 30,7 → 30,7 | 13,8 → 13,4 | 3,77 → 3,05 | 42,8 → 11,5 | 45,4 → 45,4 | 3,7 → 3,7 |
| Retroid Pocket 5, 2x, OpenGL ES | 100% → 100% | 30,7 → 30,7 | 14,2 → 14,4 | | | | |
| RG Cube limitado, 1x | 100% → 100% | 19,3 → 18,5 | 30,9 → 31,0 | 6,89 → 7,21 | 64,1 → 83,2 | 48,5 → 49,4 | 6,6 → 7,4 |
| RG Cube limitado, 1x, Lite | 100% → 100% | 20,0 → 19,5 | 28,3 → 28,3 | 7,08 → 7,16 | | 47,9 → 46,4 | 6,5 → 6,9 |

Solo en la 1.0: RG Cube en OpenGL ES, 100%, 30,0 imágenes/s, 18,6 ms. Retroid Pocket 5 con la CPU limitada a 2 núcleos grandes y 4 pequeños, como un Snapdragon 480+ (la GPU queda entera, porque este aparato no tiene root): 100%, 30,7 imágenes/s, 14,0 ms.

**Budokai Tenkaichi 4** (0.9.0 → 1.0)

| Aparato y renderizador | Actualizaciones/s | Tiempo del juego por cuadro (ms) | Dibujo (ms) |
|---|---|---|---|
| RG Cube, ARMSX2 | 28,9 → 29,6 | 21,8 → 22,5 | |
| RG Cube, Dragon Rage | 29,7 → 29,8 | 21,7 → 21,4 | 8,53 → 7,05 |
| Retroid Pocket 5, ARMSX2 | 30,0 → 30,0 | 17,0 → 16,3 | |
| Retroid Pocket 5, Dragon Rage | 30,0 → 30,0 | 14,2 → 14,8 | 6,04 → 4,89 |
| RG Cube limitado, ARMSX2 | 10,3 → 9,9 | 61,9 → 70,5 | |
| RG Cube limitado, Dragon Rage | 12,2 → 11,8 | 55,5 → 60,2 | 5,04 → 5,36 |

Solo en la 1.0: OpenGL ES en el renderizador Dragon Rage, RG Cube 29,6 y Retroid Pocket 5 30,0 actualizaciones/s. ARMSX2 a 60 fps en el Retroid Pocket 5: 44 imágenes/s con 34,7 actualizaciones/s (experimental, vuelve a 30 donde el aparato no aguanta). Retroid Pocket 5 con la CPU limitada como arriba: 30,0 actualizaciones/s en los dos renderizadores.

<p align="center"><img src="docs/images/1.0/perf_draw_es.svg" alt="Tiempo de dibujo por cuadro: las tablas de arriba tienen los mismos números" width="100%"></p>

**Budokai Tenkaichi 2** (solo en la 1.0, ya que antes pedía un paquete de motor aparte)

| Aparato | Velocidad | Imágenes/s | Cuadro típico (ms) | Cuadro más lento (ms) | Tirones |
|---|---|---|---|---|---|
| RG Cube | 100% | 30 | 33,3 | 40,8 | 0 |
| Retroid Pocket 5 | 100% | 30 | 33,3 | 35,1 | 0 |
| Xiaomi Mi A3 (1.1.0) | 100% | 30,0 | 18,0 (CPU) | 19,6 | 0 |

### Problemas conocidos

- **Tag Team Online**: el menú de modos del anfitrión, después de "Listo" en la sala, sale sin letras (visto en el Retroid Pocket 5, en portugués). Quien entra por código llega a la pelea.
- **BT3 en el Retroid Pocket 5 a 2x**: 5 de 10 cuadros de la demostración de apertura difieren de la 0.9.0. Causa aún sin encontrar; en el RG Cube son 0 de 11.
- **BT2 en línea**: no hay relay en el proceso de la pelea, así que quien solo conecta por relay puede no poder jugar.
- **Desincronización en Dragon Net**: hay correcciones, pero el problema aparece en registros de varias versiones y sigue abierto.
- **Clasificatoria**: a veces se queda en "Cargando perfil..." cuando el servidor no responde.
- **Quien solo juega BT2** no recibe el aviso de actualización de la app.
- La tarjeta del online en el launcher todavía dice "Dragon Net Battle".
- **BT4 (BT4decomp)**: el Tag Team en línea depende de que Dragon Net se habilite para la 1.0.2; la Local Room funciona.
- **Aún sin probar**: importación limpia de BT3 y BT4 en esta versión, Clasificatoria hasta el final, espectadores, Tag Team Online en todos los modos, el modo contra PC.

## La app

<table>
<tr><td><b>Inicio</b></td><td>Elige tu ISO. La app comprueba que sea la versión de EE. UU. (las mismas verificaciones SHA-1 que la instalación de PC; una imagen traducida o modificada también se instala, con una advertencia) y copia los datos del juego con la estructura que espera el motor. El botón <b>Jugar</b>, un <b>acceso directo para Jugar</b> en la pantalla de inicio, <b>cómo funciona el online</b> (y qué hacer cuando no conecta) y enlaces a YouTube, Discord, Ko-fi y GitHub.</td></tr>
<tr><td><b>Texturas</b></td><td>Importa un pack de texturas en <code>.zip</code>, descarga uno desde la propia app (de una lista mantenida en <a href="android/texture-packs.json"><code>android/texture-packs.json</code></a>, o de cualquier enlace directo a un <code>.zip</code>), o copia su carpeta en <code>textures/</code>. Los packs hechos para PCSX2 (<code>.dds</code> / <code>.png</code>) funcionan tal cual: los archivos <code>.dds</code> se descomprimen para las GPUs de los teléfonos, que no pueden leer DXT.</td></tr>
<tr><td><b>Mods</b></td><td>Mods de reemplazo de archivos en <code>.zip</code> (con orden de prioridad), escenarios extra (<code>.unk</code>) y canciones extra (<code>.adx</code>, o <code>.mp3</code>: las convierte el juego), con el nombre que aparece en los menús del juego editable.</td></tr>
<tr><td><b>Controles</b></td><td>El control en pantalla: el estilo <b>Dragón</b> (nuevo por defecto: botones redondos oscuros con iconos dorados, letras con los colores de Xbox, una Esfera del Dragón de tres estrellas como stick), el estilo <b>Cristal</b> de la 0.5 o el mando <b>clásico</b> de consola; una distribución hecha para este juego que cambia <b>sola</b> entre menús y peleas (modo historia incluido), letras de PlayStation, Xbox o Nintendo, editor de distribución, macros, opacidad, tamaño, vibración, un solo botón en los choques; <b>Toque Pro</b>: stick dinámico, zona muerta, área táctil, deslizar, toque alterna, perfiles y una guía.</td></tr>
<tr><td><b>Trucos</b></td><td><i>Desbloquear todo</i>: todos los personajes, escenarios, canciones y objetos, y Zeni al máximo (la función de depuración que los desarrolladores dejaron en el juego).</td></tr>
<tr><td><b>Drivers</b></td><td>Drivers Vulkan personalizados para GPUs Adreno (Snapdragon) mediante AdrenoTools: las últimas versiones de <b>Mr. Purple</b>, <b>StevenMXZ</b> y <b>K11MCH1</b> descargadas e instaladas con un toque, un <code>.zip</code> desde tus archivos, elegir, eliminar.</td></tr>
<tr><td><b>Depuración</b></td><td>Tu dispositivo y tu GPU con su <b>nivel</b>, los ajustes recomendados para ella, el <b>log de rendimiento</b> de la última sesión (velocidad en peleas y menús, cuadros por segundo; activado por defecto, sin un costo que se note) y <i>Guardar log en Descargas</i> para reportar bugs.</td></tr>
<tr><td><b>Ajustes</b></td><td>Renderizador (<b>Vulkan</b>, u <b>OpenGL ES</b> para drivers en los que Vulkan falla), resolución interna de <b>0.5x a 8x</b> (incluyendo <code>0.5x</code> y <code>0.75x</code> para móviles básicos), filtro de pantalla (bilineal, nítido, FXAA, AMD FSR 1, Snapdragon GSR), formato de imagen, <b>orientación de pantalla</b>, <b>profundidad precisa</b>, <b>ZeroFG (2x/3x/4x offline)</b>, movimiento suave (60 / 120 / 240), modo de presentación, efectos de PS2, volúmenes, <b>animación, audio y navegación por mando del launcher</b>, idioma, tema, Material You y <b>selección de personajes</b> (Nueva o Clásica).</td></tr>
<tr><td><b>En el juego</b></td><td>Nuevo <b>menú lateral compacto y minimalista</b> hecho para dedos y mandos, con el tema de cada juego (BT3, BT4 y BT2) y en tu idioma: Perfil Rápido, Video, Rendimiento (<b>ZeroFG</b>), Efectos, Audio, Interfaz/Mods Lua, Controles (Táctil + Remapeo P1/P2 + Hotkeys), <b>Desbloquear Todo</b> y <b>Salir a la app</b>, con insignia <code>Reiniciar</code> cuando aplica. Botón Atrás, <code>START + SELECT</code> o botón MENU.</td></tr>
</table>

<p align="center"><img src="docs/images/v0.6-controls-es.png" alt="Los controles en pantalla y lo que hace cada uno" width="90%"></p>

### Tu GPU, a 30 fps

La primera vez que se abre con una GPU conocida, la app identifica su nivel y aplica el perfil ideal automáticamente (también puedes alternar en 1 toque entre **Auto / Ultra Ligero / Equilibrado / Calidad** en el launcher o dentro del juego):

| Nivel | GPUs (ejemplos) | Ajustes por defecto (1.1.0) |
|---|---|---|
| Básica | Mali-G31/G51/G52/G57, Mali-T, Adreno 3xx–5xx y 610/612, PowerVR GE/GM | `0.75x`–`1x` (`0.5x` disponible), Modo Lite, profundidad precisa desactivada, brillo/desenfoque desactivados, caché Vulkan en disco activa (sin Frame Skip) |
| Débil | Mali-G68/G71/G72, Adreno 613–620 y 702–712, Xclipse 530/540, PowerVR BXM | `1x`, profundidad precisa desactivada, movimiento suave desactivado, desenfoque de movimiento desactivado |
| Intermedia | Mali-G76/G77/G78/G610/G615, Adreno 630–644 y serie 720, Maleoon | `1.5x`, profundidad precisa desactivada, movimiento suave desactivado |
| Potente | Mali-G710/G715/G720/G725, Adreno 650–699 y serie 730, Xclipse 920 | `2x`, ZeroFG 2x opcional |
| Gama alta | Adreno 740 y más nuevas (8 Gen 2, 8 Gen 3, 8 Elite), Immortalis, Mali-G925, Xclipse 940+ | `2x`, movimiento suave 60 o ZeroFG 2x/3x/4x |

### Instalación

Descarga `DragonRage-<version>.apk` desde la [última versión](../../releases/latest) e instálalo. Una versión nueva
se instala encima de la anterior y conserva tus datos del juego, ajustes y partidas guardadas; la 1.0.2 se instala
encima de la 1.0.x, de la 0.9.0 y de la 0.8.x, sin desinstalar. La app revisa GitHub al abrirse y te ofrece las versiones nuevas con su
changelog.

Para reportar un problema: *Depuración → Guardar log en Descargas*, y luego envía el archivo `DragonRage-log-….txt` (en [Discord](https://discord.gg/6XXxT547Qx), por ejemplo).

Para compilarlo tú mismo:

```sh
sh port/tools/android_toolchain.sh   # LLVM 21, the NDK's sysroot, SDL3 (once)
python3 port/tools/android.py        # the engine -> android/app/src/main/jniLibs (and its fonts and pictures -> assets)
sh .github/bt4dec-engine.sh            # BT4 (BT4decomp): libbt4dec.so and libdatachannel.so from the draft release bt4dec-engine
                                       # (built from the branch bt4dec-proto with blank data tables: no game data)
python3 bt2/android/build.py         # BT2, from your own disc (only with its files on this PC; nothing goes to git)
cd android && ./gradlew assembleRelease   # needs JDK 17+ and the Android SDK (compileSdk 35)
```

La biblioteca de BT2 se hace a partir del programa del juego: solo va dentro del APK compilado en tu PC, nunca al git. El
BT4decomp no lleva datos del juego: sus tablas van en blanco y se leen de tu ISO al importar.

### Dónde van los archivos

Todo vive en `Android/data/com.dfdx047.dragonrage/files/`, con **la misma estructura que usa el port para PC junto a
su ejecutable**:

```
gamedata/            the disc's files (disc/SLUS_216.78, disc/BIN/, disc/DATA/ with the AFS archives, .installed)
gamedata/mods/       replaced files (rebuilt by the app from modlib/)
textures/            active texture packs (any depth)      textures_off/   packs switched off
stages/  songs/      extra stages and songs (maps.txt / songs.txt hold the menu names)
saves/               memory card
fonts/  tbo/ui/      the menu fonts and the online screens' pictures (copied from the app)
bt3_settings.txt     engine settings (name=number lines)
bt3_log.txt          the game's log of its last run
modlib/              the app's mod library
```

Claves de Android en `bt3_settings.txt`: `dr_unlock_all`, `dr_renderer` (0 automático, 1 Vulkan, 2 OpenGL ES), `dr_orient`
(0 horizontal, 1 vertical, 2 automática), `dr_lang` (el idioma del menú dentro del juego), `dr_gpu_tier` (el nivel cuyos
ajustes se ofrecieron), `perf_log`, `frag_depth`. El control en pantalla está en `touch_controls.json`. Un archivo
opcional `match_url.txt` (una línea, `https://...`) indica otro servicio de matchmaking.

## Hoja de ruta

### Listo
- [x] Launcher: instalación desde la ISO con checksums, packs de texturas, mods, escenarios y canciones extra, trucos,
      todos los ajustes del motor, inglés / portugués / español
- [x] Motor para arm64, cargado en cualquier parte de los 4 GB bajos; el juego completo a toda velocidad en Snapdragon y
      Mali recientes
- [x] Táctil: un control hecho para este juego con distribución automática de menú / pelea, editor de distribución,
      macros, tres estilos (0.3–0.6)
- [x] Mali y GPUs débiles: Vulkan sin las funciones opcionales que le faltan a Mali, shaders sin `discard`, render
      targets pequeños; renderizador OpenGL ES 3.2 con un anillo de uniform buffers (0.5–0.6)
- [x] Juego online con códigos de sala y rollback, PC y Android juntos (0.4)
- [x] Packs de texturas HD (`.dds` descomprimidos en la CPU), un límite de memoria para la caché (0.5)
- [x] **0.6.0**: lo último del port para PC (pantallas de Tenkaichi Budokai Online, fuentes de menú y de combate, paneles
      de luchadores en los laterales, profundidad precisa, sombras planas con stencil, canciones en MP3, Pelear de nuevo
      en el modo historia), un nuevo menú dentro del juego para pantallas táctiles, niveles de GPU con ajustes
      recomendados, descarga de drivers, página de Depuración, orientación, español, el control Dragón, la distribución
      automática del modo historia corregida
- [x] **0.7.0**: la 0.1.36 del port de PC (online aceptado de nuevo), aviso del estado del online en el launcher,
      página Dragon Net Battle táctil, packs de texturas guardados en ASTC, comprobación de ISOs modificadas o incompletas y un aviso que explica por qué se
      cerró el juego
- [x] **0.7.1**: framebuffer fetch desactivado de nuevo (bloques negros y GPU congelada en Mali-G52 con OpenGL ES),
      aviso al elegir OpenGL ES en una Mali
- [x] **0.7.2**: packs de texturas en ASTC desactivados por defecto (experimental): las peleas vuelven al código de
      motor de la 0.6.0
- [x] **0.7.3**: la 0.1.37 del port de PC (online aceptado de nuevo, mensajes al empezar la partida, blending de la
      Solar Flare, catálogos de texto)
- [x] **0.8.0**: **Dragon Net**: online con el port de Nintendo Switch (DBT-NX) en un servicio propio (salas, partida
      rápida, Clasificatoria con Elo, chat general, jugadores en línea), sin depender de las versiones del port de PC;
      nueva pantalla Dragon Net Battle; online contra PC como opción (`port/dragonnet`, `docs/DRAGON_NET.md`)
- [x] **0.8.1**: Dragon Net en tres servidores (uno de reserva y la Clasificatoria aparte), menos peticiones a ellos
- [x] **0.9.0**: la 0.1.38.7 del port de PC; Budokai Tenkaichi 4 con el renderizador de ARMSX2 por defecto (shaders
      compilados de antemano), peleas a 60 fps (experimental, vuelve a 30 donde el dispositivo no las aguanta); el
      online se pausa con el HTTP 429 y avisa que el servidor está ocupado; el control clásico cabe en pantallas
      cuadradas; medida en un RG Cube y un Retroid Pocket 5 (`docs/release-0.9.0.md`)
- [x] **1.0.0**: Toque Pro; la selección de personajes nueva (Nueva o Clásica); BT2 solo con la ISO y BT2 en línea; Dragon
      Net Online con lobbies, espectadores y Clasificatoria (PC 0.1.39); Tag Team Mod como opción, con Tag Team en línea; se
      instala encima de la 0.9.0 y de la 0.8.x; escenario lejano de BT4 corregido y renderizador por aparato; correcciones a partir de 208 registros
      de jugadores; menos peticiones a los servidores; equipo y licencias en la app; mapa de cambios en `docs/changes/`
      (`docs/release-1.0.md`, en portugués)
- [x] **1.0.1**: Tag Team en línea estable (sala sin caídas, revancha solo del anfitrión, menú tras la partida, lobby
      nuevo); rendimiento en BT3, Tag y BT2; tormenta del Full Power; menos peticiones a Dragon Net
- [x] **1.0.2**: Budokai Tenkaichi 4 con el BT4decomp (NauTaro), Beta 14 Rev2 en inglés o español, importación comprobada
      archivo por archivo, ajustes del BT3 en el BT4
- [x] **1.1.0**: nuevo selector diagonal animado (V3 por defecto + V1/V2 raras), música sintetizada DBZ (Roland SC-55) y efectos de Scouter/Z-Vanish/Ki por juego, navegación total con controles físicos en el launcher, menú lateral compacto in-game (`START + SELECT`), ZeroFG (2x/3x/4x) y Desbloquear Todo en los 3 juegos, remapeo P1/P2 + hotkeys, Z Warriors + Z Warriors Online, selección de escenarios Scouter, Tag Team renovado + 2v2, BT4 Selección/Online renovados, BT2 actualizado (`BT2-Recomp f04a804` + 21 parches `paraLLEl-GS` + BT2 Online sincronizado), optimizaciones para móviles débiles (30 fps en Mi A3, TBDR, caché Vulkan en disco, `0.5x/0.75x`, LRU, sin Frame Skip)

### Lo que viene
- [ ] Más GPUs medidas para los niveles (¡envía tu log!)
- [ ] Imagen: filtrado anisotrópico, SMAA, más posprocesado
- [ ] Pausar el juego mientras la app está en segundo plano

## Estructura del repositorio

| Ruta | Contenido |
|---|---|
| `android/` | **Dragon Rage**, la app de Android (proyecto Gradle) |
| `src/`, `include/` | El código del juego, sacado de la decompilación; los cambios de PC están dentro de `#ifdef PORT` |
| `port/` | El port para PC: capa de plataforma, renderizador, sonido, controles, herramientas de compilación |
| `bt2/` | Budokai Tenkaichi 2 recompilado: runtime, plugin en línea, compilación para Android |
| `port/bt4/` | El motor anterior de Budokai Tenkaichi 4 (hasta la 1.0.1): ganchos, shim y compilación. El BT4decomp está en la rama `bt4dec-proto` |
| `docs/` | Notas sobre el juego y sobre el port para PC; [`docs/changes/`](docs/changes) es el mapa de lo que cambió, por área y por archivo |

## Equipo y créditos

- **[Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp)**, de **z3xox** y colaboradores: el port nativo de PC
  en el que se basa esto, y la decompilación debajo de él.
- **Dragon Rage** (app Android y port): [dfdx047](https://github.com/dfdx047) ·
  [YouTube](https://www.youtube.com/@DFDX47) · [Discord](https://discord.gg/6XXxT547Qx) · [Ko-fi](https://ko-fi.com/dfdx047)
- **Regulus CiberSec**: BT2 Recomp en Android, Dragon Net Online, Tag Team en Android y en línea, la selección de personajes
  nueva, espectadores y lobbies.
- **Androidxxt01**, **jllacchua**, **victorgonl**: contribuciones al port de PC y a la app.
- **tehmufti y los colaboradores de Tag Team Mod**: el Tag Team Mod.
- **Team BT4**: el mod Budokai Tenkaichi 4.
- **[NauTaro](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp)**: el BT4decomp, la decompilación del mod BT4 que corre en la tarjeta del BT4.
- Arte: **MarshallPunk** (el locutor), **pluantoine** (los botones, CC BY 4.0).
- Drivers de GPU de [Mr. Purple](https://github.com/MrPurple666/purple-turnip), [StevenMXZ](https://github.com/StevenMXZ/Adreno-Tools-Drivers)
  y [K11MCH1](https://github.com/K11MCH1/AdrenoToolsDrivers), cargados con [libadrenotools](https://github.com/bylaws/libadrenotools) (BSD-2-Clause).
- [AMD FidelityFX Super Resolution 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR) (MIT),
  [Snapdragon Game Super Resolution](https://github.com/SnapdragonStudios/snapdragon-gsr) (BSD-3-Clause), [SDL3](https://libsdl.org) (zlib), [Apache Commons Compress](https://commons.apache.org/proper/commons-compress/) (Apache-2.0),
  [Dear ImGui](https://github.com/ocornut/imgui) (MIT), las fuentes en `port/third_party/fonts` (cada una con su licencia).
- Hecho con ayuda de IA.

## Licencia

El código propio del port para PC (`port/`, excepto `port/third_party/`) está bajo la [GNU Affero General Public License,
versión 3](LICENSE) a partir del commit `06e4671` del port para PC (2026-10-14); el código anterior sigue disponible
bajo la [licencia MIT](LICENSE-MIT). Dragon Rage se construye sobre ese código, así que la app en su conjunto se
distribuye bajo la AGPL-3.0, con su código fuente completo aquí; los archivos propios de la app de Android (`android/`)
también se ofrecen bajo MIT. Las bibliotecas en `port/third_party/` y los shaders de FSR / GSR mantienen sus propias
licencias (en los archivos que los acompañan). El código del juego en `src/` e `include/` viene de la decompilación y
pertenece a los titulares de los derechos del juego.

## Aviso legal

Este proyecto no está afiliado ni respaldado por los desarrolladores, distribuidores ni titulares de los derechos del
juego. Existe con fines de preservación, estudio e interoperabilidad, y no distribuye ningún recurso del juego. Dragon
Ball y todos los nombres relacionados pertenecen a sus dueños. Necesitas tu propia copia del juego, obtenida legalmente.
