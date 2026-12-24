# Dragon Rage 1.2.3

**Hotfix para DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios): corrección definitiva del cierre en el Modo Historia (los 83 episodios incluida la Saga Dragon Ball Super), auditoría completa de direccionamiento de archivos de Beta 5, buffers de retratos HD en todos los menús e iconos completos en la selección.**
Se instala directamente encima de **1.2.2**, **1.2.1**, **1.2.0** y anteriores sin desinstalar: se conservan todas las partidas guardadas, ajustes, controles, mods, packs de texturas HD y juegos importados.

## Correcciones — DBSBT: Versão Brasileira (Beta 5 — `libbtbr.so`)
- **Modo Historia Dragon Ball 100 % funcional (cero cierres)**:
  - Corregido el direccionamiento de los **83 espacios de episodios** de Beta 5 (incluidos los **16 nuevos episodios de Dragon Ball Super** en la Saga 7), portando los desplazamientos exactos de `SLBR_220.78` y `BOOT/DBSP.BIN`: scripts `.gsc` (`0x1E0..0x232`), textos/subtítulos (`0x233..0x285`), sincronización labial (`0x286..0x2D8`), imágenes grandes de episodios (`0x2D9..0x32B`) y voces (`0x0D48`).
  - Actualizados los conteos por saga (`{6, 8, 9, 10, 16, 10, 8, 16}`), escenas finales (`HistOutro`), reparto de recompensas (`HistResult`) y ventanas de desbloqueo (`GetWin_Setup`), con validación de límites en `charaBits`/`stageBits` del guardado.
- **Eliminación de colisión de IDs y buffers de retratos HD corregidos en todos los menús**:
  - Eliminada la intercepción genérica `0x2F9..0x398` en `btbr_patches.c` que chocaba con las imágenes de las Sagas 4–7 (`0x2FA..0x32B`).
  - Los 13 menús de retratos (Duelo, Equipo, Torneos, Supervivencia, Batalla Definitiva, Sim Dragon, Evolución Z, Centro de Datos, Referencia de Personajes y Barra de Selección) llaman ahora directamente a `Btbr_PortraitFile()` con buffers ampliados (`0x20000`/`0x28000`) para retratos HD de hasta `0x18000` bytes.
- **Voces PT-BR e iconos completos del plantel extra (`PAK3BR4`)**:
  - `PortGame_VoiceLine` fuerza el banco doblado (`0xCC32`, evitando los espacios japoneses vacíos en `0x8D4E`) con límites seguros en `PAK3BR2`.
  - Habilitados los iconos pequeños de los 74 personajes extra de `PAK3BR4` en la selección personalizada (`port_charsel.c`) y el menú de Repeticiones (`menu_za_d.c`).
- **Cero regresiones en BT3, BT4 Online y BT2**: todos los cambios permanecen aislados bajo `#ifdef DRAGONRAGE_BTBR`.

---

# Dragon Rage 1.2.2

**Nuevo 4.º espacio oficial: _Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira (Beta 5 — MaxBound Studios)_, decodificador MPEG-2 completo (P-frames), corrección de drivers Mesa Turnip (Adreno 610–830 / Android 15+), 30 FPS estables en Adreno 610 y mejoras clave en controles táctiles.**
Se instala directamente encima de **1.2.1**, **1.2.0**, **1.1.x**, **1.0.x**, **0.9.0** y **0.8.x** sin desinstalar: se conservan todas las partidas guardadas, ajustes, controles, mods, packs de texturas HD y juegos importados.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/launcher_picker_btbr.jpg" alt="Nuevo launcher de Dragon Rage 1.2.2 con los 4 juegos incluyendo DBS: Budokai Tenkaichi BR" width="38%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/launcher_btbr_home.jpg" alt="Pantalla inicial dedicada para DBSBT: Versão Brasileira (MaxBound Studios Beta 5)" width="38%">
</p>

Necesitas tu propia imagen de disco (`.iso`) de cada juego:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod de Team BT4, **Beta 14 Rev2**, en **inglés o español** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.
- **DBS: Budokai Tenkaichi — Versão Brasileira**: mod de **MaxBound Studios**, **Beta 5** (`SLBR_220.78`).

---

## DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios) — Motor Dedicado `libbtbr.so`
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_press_start.jpg" alt="Pantalla de título DBSBT Versão Brasileira Beta 5 completa a 60 FPS" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_charsel_new.jpg" alt="Nueva pantalla de selección de personajes en DBSBT Beta 5 a 60 FPS" width="49%">
</p>

- **Nuevo 4.º espacio oficial totalmente aislado (`BTBR`)**: se ejecuta en su propio proceso (`:btbr`), motor nativo dedicado (`libbtbr.so`, compilado con `-DDRAGONRAGE_BTBR=1`) y carpeta aislada (`btbr/` para ISO, memory card, texturas HD, mods y ajustes) — **cero impacto o regresiones en BT3, BT4 Online y BT2**.
- **Soporte nativo de la arquitectura Beta 5 (`SLBR_220.78`)**: decodificador LCG `BETA5-PTINFO` (`BOOT/BETA5.BIN`), enrutamiento completo de los 5 archivos AFS (`PAK3BR0..4.AFS`), **253 espacios de personajes** (235 luchadores), hasta **10 trajes**, **134 escenarios**, **88 músicas ADX** y voces dobladas en portugués brasileño.
- **Extractor de ISO y verificador oficial no bloqueante**: extrae `BOOT/` + `DATA/` automáticamente, reconoce la firma oficial Beta 5 (`SLBR_220.78`) y avisa si el usuario elige ISOs de BT2/BT3/BT4 sin bloquear jamás la importación.
- **Corrección integral de pantallas, HUDs y vistas previas en Beta 5**:
  - Pantalla de título (`Presiona START`) completa sin recortes (`TT_RES(1)` sub-pack de 4 fondos).
  - Retratos corregidos en selección de personajes (Clásica, Nueva y BT3 Rebuild), HUD Sparking! ZERO, HUD BT3 Rebuild y Referencia de Personajes (`menu_h_b.c`).
  - Vista previa 3D funcional para los **134 escenarios** (`view_a_d.c` mediante `Btbr_StageFile`).
- **Corrección genérica para todos los Ultimates, transformaciones y objetos de escena de Beta 5**: remapeados los **44 objetos extra de BT3** (`0x0D1C..0x0D47` → `-0x622`, como el Puño del Dragón de Goku SSJ3, Shenlong y las Esferas del Dragón) + **15 nuevos objetos extra de Beta 5** (`0x0726..0x0734` y `0x3224..0x325E` en `btl_obj.c` / `battle_load.c`), eliminando errores de archivo no encontrado (`03355.bin`, `70003.bin`, etc.) en ataques definitivos y escenas especiales.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_story_ptbr.jpg" alt="Modo Historia Dragon Ball en DBSBT Beta 5 con Mesa Turnip a 60 FPS" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_battle_ssj3_poco.jpg" alt="Goku Super Saiyajin 3 en MAX POWER funcionando sin errores en Poco X6 Pro" width="49%">
</p>

## Decodificador de Vídeo MPEG-2 Completo (P-Frames)
- **Introducción y final fluidos sin bloqueos**: implementado el decodificador completo de **P-frames ISO/IEC 13818-2** en `plat_mpeg2.c` (compensación de movimiento Frame + Field, DCT Frame + Field, tablas B-9/B-10 y doble buffer de referencia), corrigiendo los vídeos congelados en ISOs con P-frames como `ZS3BROP.PSS` / `ZS3BRED.PSS` (verificado frente a `ffmpeg` con **67,63 dB** de PSNR medio).

## Controles Táctiles: Transformación (`R3`) y Cambio Automático en Pausa
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_battle_poco_zfg4x.jpg" alt="Goku Super Saiyajin transformado con el botón táctil R3 a 105 FPS con ZeroFG 4x y FSR1" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_pause_touch_dpad.jpg" alt="Menú de pausa cambiando automáticamente el diseño táctil a D-pad" width="49%">
</p>

- **Botón táctil `R3` (Transformación/Fusión) corregido**:
  - Desbloqueadas todas las transformaciones y fusiones adicionales de Beta 5 en `BattleSide_IsCharaUsable()`.
  - Reposicionado `R3` por defecto a `x = 0.935` (fuera de la zona de gesto atrás de Android 15/16/HyperOS), añadida exclusión de gestos del sistema (`systemGestureExclusionRects`) en los controles de borde y protección contra deslizamiento accidental.
- **Cambio automático a diseño de Menú (D-pad) al pausar**: `nativePlayerTeamSize()` ahora detecta `BATTLE_FLAG_PAUSE_MENU` en tiempo real y el sondeo se redujo a `150 ms` (~300 ms para pasar a D-pad en pausa y volver a combate al reanudar).

## Drivers Mesa Turnip (Adreno 610–830 / Android 15+) y Rendimiento en GPUs Básicas
- **Corrección crítica de drivers Mesa Turnip (Gen6, Gen7 y Gen8 / Adreno 830)**: corregida la inicialización WSI de SDL3 en Android 15+ para cargar correctamente los drivers Turnip sin cierres ni retroceso al driver stock — verificado en **AYN Odin 3 (Adreno 830, Turnip Gen8 V41 — 60/120 FPS)** y **Xiaomi Mi A3 (Adreno 610, Turnip Mesa 26)** también en **BT3** y **BT4**.
- **30 FPS estables en Adreno 610 (ej. Xiaomi Mi A3)**: el perfil automático para **Adreno 600–612** ahora elige **OpenGL ES 3.2 + 1x (`512×448`) + `dr_lite` + efectos pesados desactivados**, logrando **30,0 FPS (100%)** constantes en combate real.
- **ZeroFG 4x + AMD FSR 1 + Snapdragon GSR + Cámara SZ + HUD Rebuild**: validados en **AYN Odin 3** (**120 FPS**) y **POCO X6 Pro 5G / Mali-G615** (**105–119 FPS** a 2x + ZeroFG 4x + FSR 1).

---

# Dragon Rage 1.2.1

**Actualización enfocada en estabilidad Online, CrossPlay PC ↔ Android (BT3 y BT4 R5.2) y correcciones críticas posteriores a la 1.2.0.**
Se instala directamente encima de **1.2.0**, **1.1.x**, **1.0.x**, **0.9.0** y **0.8.x** sin desinstalar: se conservan todas las partidas guardadas, ajustes, controles, mods, packs de texturas HD y juegos importados.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_crossplay_hub.jpg" alt="Pantalla CrossPlay PC vs Android de BT4 en Dragon Rage 1.2.1" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_crossplay_lobby_pc.jpg" alt="Lobby CrossPlay BT4 conectado al PC oficial R5.4 con 0 desync" width="49%">
</p>

Necesitas tu propia imagen de disco (`.iso`) de cada juego:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod de Team BT4, **Beta 14 Rev2**, en **inglés o español** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.

---

## BT4 Online R5.2 y CrossPlay PC ↔ Android (PR #12 + Correcciones de Red)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_tagteam_2v2.jpg" alt="BT4 Tag Team 2v2 Online sincronizado con 0 desync" width="66%">
</p>

- **Integración completa de BT4 Android CrossPlay PC (R5.2)** con protocolo (`family=BT4-B14-Rev2-balance-r3.1`, `protocol=54540009`) y fingerprint idénticos al **BT4 PC oficial (R5.4)** — validado en combates reales PC Host × Android Invitado y Android Host × PC Invitado a **114% de velocidad** con **0 desync**.
- **Corrección crítica de enrutamiento en BT4 CrossPlay (`UPDATE_REQUIRED`)**: corregido `supabase_discovery()` en Android para dirigir salas, lobbies y colas CrossPlay (`X*****`) al servidor dedicado `bt4-crossplay` en lugar de la puerta exclusiva de PC, añadiendo además soporte para `"members"` en `json_watchers()` (lobbies de hasta 8 jugadores + espectadores) y lectura correcta de la cola `"pc"`.
- **Corrección de `"The matchmaking service could not be reached"` en BT4**: invertida la prioridad de failover para consultar primero el servidor activo (`bt4-casual`) antes del espejo caído (`duckdns.org`), abriendo Salas Privadas, Partida Rápida, Tag Team 2v2 y Torneos Online de 32 jugadores en menos de 1 segundo.
- **Soporte de certificados TLS/CA en Android 14+ (Conscrypt)**: configurado `CURLOPT_CAPATH` en `/apex/com.android.conscrypt/cacerts` (con respaldo en `/system/etc/security/cacerts`) en `supabase_signal.cpp` y `curl_ws_io.h`, eliminando fallos silenciosos de TLS en dispositivos Android 14/15/16/17.
- **Sincronía de transformaciones de Goku frente a PC**: empaquetados los **56 archivos** de `tbo/goku-costumes/` + recursos R5.2 (`bars/fill.png`, `bars/trim.png`, traducciones e interfaz) dentro del APK.
- **Textos largos en BT4 Online**: añadido respaldo automático (`cap / 2`) en `tbo_text.c` para evitar que textos traducidos extensos desaparezcan al superar el límite de 4096 px de textura.

## BT3 Online, CrossPlay PC ↔ Android, Ranked y Corrección de Desconexión Fantasma
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_crossplay_online.jpg" alt="BT3 CrossPlay Android + PC con salas desbloqueadas" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_ranked_fixed.jpg" alt="BT3 Ranked con etiquetas y guía corregidas" width="49%">
</p>

- **Salas CrossPlay de BT3 (Android + PC) desbloqueadas**: eliminados los bloqueos preventivos de clave local en `Crear Sala` y `Unirse a Sala` (`ANDROID + PC`), permitiendo jugar directamente contra **Tenkaichi3Decomp oficial de PC (v0.1.39.6)** tanto de Host como de Invitado (**0 desync**, `delay 1`, `rollback 8`).
- **Corrección del menú Ranked de BT3 (etiquetas desplazadas +1)**: corregido `label[RK_COUNT]` en `port_tbo_look.inc` que desplazaba todas las opciones de Ranked (pulsar *Buscar Rival* abría *Ranking* y ocultaba *Actualizar Perfil*) y añadido reintento inmediato al abrir Ranked (`net_dragon.c`).
- **Corrección de texto invisible en BT3 Ranked ("Cómo Funciona")**: añadido respaldo automático `cap / 2` en `port/src/gs/tbo_text.c` cuando `MenuText_LineMeasure()` supera los 4096 px.
- **Corrección de la desconexión fantasma en `blank 1` en partidas consecutivas**: limpiados `sGone`, `sGoneNote` y `sEndedThere` en `Port_NetLeave()` y protegido `Port_NetInit()` (`port/src/gs/net.c`), evitando que la segunda partida online se corte al instante con *"El otro jugador abandonó la partida"*.

## Correcciones Críticas Post-1.2.0 (Crash 3D, Verificador ISO BT4 y Estado Online)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_stagesel_arena15.jpg" alt="Selección de Escenarios 3D de BT3 en Arena 15 (Tierra en Ruinas) sin cierres" width="66%">
</p>

- **Corrección de cierre (`SIGSEGV` en `EftStorm_DrawRain+0x3c`) en la Selección de Escenarios 3D de BT3**: añadidas comprobaciones de puntero nulo y límites de cámara en `src/battle/eft_g.c` (y `gEftStorm = NULL` en `EftStorm_Term()`), solucionando el cierre al pasar por el **escenario 15 (Tierra en Ruinas / tormenta y lluvia)**.
- **Corrección del falso aviso `"Versión modificada de BT4 detectada"`**: corregidas las constantes SHA-1 de BT4 EN y ES en `IsoVerifier.kt` para apuntar a `Bt4Installer.INDEX_SHA1_EN` y `Bt4Installer.INDEX_SHA1_ES`, verificando correctamente ISOs íntegras de BT4 Beta 14 Rev2 (116.686 archivos).
- **Estado Online del Launcher más rápido y fiable**: `OnlineStatus.kt` ahora consulta los servidores en paralelo (`coroutineScope` + `async`, tiempo límite 4s) priorizando los servidores activos antes del espejo caído `duckdns.org`.

---

# Dragon Rage 1.2.0

**Gran actualización de calidad de vida, rendimiento y funciones — para los tres juegos nativos (Budokai Tenkaichi 3, 4 y 2) en Android arm64.**
Se instala encima de 1.1.x, 1.0.x, 0.9.0 y 0.8.x sin desinstalar: se conservan todas las partidas guardadas, ajustes, controles, mods y juegos importados.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/rebuild_hud_perf_bt3.jpg" alt="HUD BT3 Rebuild y nuevo Medidor de Rendimiento Unificado Arrastrable en Dragon Rage 1.2.0" width="96%">
</p>

Necesitas tu propia imagen de disco (`.iso`) de cada juego:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod de Team BT4, **Beta 14 Rev2**, en **inglés o español** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.

---

## Extractor Nativo ARM64 NEON para Texturas HD (`.rar`, `.zip`, `.zip.001 + .002`) y Botón Borrar Todo
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/textures_neon_progress.jpg" alt="Extractor nativo ARM64 NEON con reanudación automática en BT4" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/textures_bt4_delete_all.jpg" alt="Pestaña Texturas con espacio libre y botón Borrar todas las texturas" width="49%">
</p>

- **Nuevo extractor nativo en C++ (`libtexfast.so`) con ARM64 NEON + CRC32 IEEE 802.3 por hardware + multihilo**: acelera drásticamente la instalación de packs HD pesados en Android (más de **300 MB/s** de descompresión en Snapdragon 865).
- **Soporte nativo directo para `.rar` (RAR4 y RAR5) y Split-ZIP (`.zip.001 + .zip.002`)**: importa el pack HD oficial de **BT3 (`.rar`, 18.704 texturas)** y el pack en 2 partes de **BT4 (`BT4-HD-Light-v1.0.zip.001 + .002`, 48.739 texturas)** directamente desde la app sin descomprimir afuera.
- **Reanudación automática segura ante cierres + validación final de integridad**: escritura atómica (`.part → rename`) para no corromper nunca archivos si sales a mitad de la extracción. Al reintentar, omite al instante los archivos íntegros (tamaño + cabecera `DDS`/`PNG`), repara solo los faltantes y valida todo antes de terminar.
- **Nuevo botón "Borrar todas las texturas"** arriba en la tarjeta de **Almacenamiento disponible** (BT3 y BT4), mostrando el espacio ocupado y eliminando con confirmación todos los packs instalados, extracciones incompletas y caché temporal.
- **Diseño reorganizado**: **Almacenamiento disponible** arriba → interruptor **Usar packs de texturas** debajo → descarga directa + guía clara para elegir las dos partes (`.001` + `.002`) en BT4 (se eliminaron los botones antiguos de URL manual).

## Medidor de Rendimiento / FPS Unificado, Personalizable, Arrastrable y con Tema (BT3, BT4 y BT2)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/perf_overlay_bt4_synced.jpg" alt="Medidor de Rendimiento en el tema Azul SSB y Violeta de BT4" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/perf_drawer_bt4.jpg" alt="Interruptores individuales del Medidor de Rendimiento en el menú in-game de BT4" width="49%">
</p>
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/perf_settings_bt2.jpg" alt="Personalización global del Medidor de Rendimiento en el launcher de BT2" width="66%">
</p>

- **Totalmente personalizable** con interruptores individuales para cada dato: **FPS y velocidad (%)**, **Uso de CPU (%)**, **Temperatura de CPU (°C)**, **Uso de GPU (%)**, **Temperatura de GPU (°C)**, **Nivel de batería (%)** y **Temperatura de batería (°C)**.
- **Arrastrable a cualquier esquina de la pantalla** durante la partida (con botón **Restablecer posición** en el launcher y en el menú in-game).
- **Sincronización global en tiempo real entre los 3 juegos (BT3, BT4 y BT2) y el Launcher**: cualquier cambio hecho dentro del juego se refleja automáticamente en el launcher y en los otros dos juegos.
- **Sigue automáticamente el tema del Launcher**: se adapta tanto al **tema estándar de cada juego** (Naranja/Oro BT3, Cian SSB/Violeta BT4, Verde Scouter BT2 — claro u oscuro) como a los colores dinámicos **Material You** (Android 12+).

## Estado Real del Servidor Online + Jugadores en Línea (BT3, BT4 y BT2) y CrossPlay
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/online_status_bt3.jpg" alt="Estado online en vivo en la pantalla de inicio de BT3" width="32%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/online_status_bt4.jpg" alt="Estado online en vivo y jugadores en línea en BT4" width="32%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/online_status_bt2.jpg" alt="Estado online global en vivo en la pantalla de inicio de BT2" width="32%">
</p>

- **Indicador visual en vivo en el inicio de los 3 juegos** (**`SERVIDOR ONLINE`** en verde / **`SERVIDOR OFFLINE`** en rojo) con el **número total global de jugadores online**.
- **CrossPlay PC ↔ Android** en BT3 y BT4 con traducción completa ES/PT-BR/EN, prevención de cierres por rollback/desync en la selección 3D frente a PC y **failover inmediato** en Dragon Net.
- **Nuevas pantallas Online**: **Tenkaichi Budokai Online (TBO)** renovado en BT3 (fondo Nido del Tiempo) y **BT4 Online** rediseñado (Planeta Vegeta + animación fluida de Bardock + Perfil limpio en ES/PT/EN).

## Nuevas Barras de Vida, Selección de Personajes Rebuild y Selección de Escenarios Cinema
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/hud_selector_launcher.jpg" alt="Selector visual de estilo de HUD y selección de personajes en el launcher" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/rebuild_charsel_costume.jpg" alt="Selección de personajes Rebuild con panel de Trajes sin tapar al luchador 3D" width="49%">
</p>
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/stagesel_cinema.jpg" alt="Selección de Escenarios Cinema estable a 60 FPS sin parpadeos" width="66%">
</p>

- **Selector visual de HUD en el Launcher**: elige entre **Original (PS2)**, **Sparking! ZERO** (barras inclinadas con retratos alineados) y **BT3 Rebuild** (temporizador hexagonal metálico, escala de Ki corregida, ondas de carga e indicador de progreso **SPARKING! / MAX POWER!**).
- **Selección de Personajes Rebuild corregida y optimizada (BT3 y BT4)**: íconos en alta resolución, 60 FPS estables sin cierres al explorar y **panel de Trajes / Personalización reposicionado** para no cubrir nunca al luchador 3D mientras cambias de ropa.
- **Selección de Escenarios Cinema / Arena 3D sin parpadeos**: caché de vistas previas ampliada (`4 → 8` ranuras) eliminando por completo bloqueos al desplazarse y miniaturas parpadeando o cambiándose.
- **Cámara Sparking! ZERO**, **ZeroFG v1.3** (con perfiles **Rendimiento / Equilibrado / Calidad**) y **Movimiento Suave (Interpolación 3D 60/120/240 FPS)** disponibles juntos en BT3, BT4 y BT2.

## Sistema Completo de Mods en BT3 y BT4 + `lua_scripts/` Oficiales + Conversor de Música
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/mods_bt4_scripts.jpg" alt="Nueva pestaña de Mods independiente en BT4 con guía de Scripts Lua y descarga desde GitHub" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/drivers_top_fallback.jpg" alt="Pestaña Drivers con driver activo arriba y alerta real de fallback" width="49%">
</p>

- **Pestaña Mods ahora disponible también en BT4** (debajo de Texturas), 100% independiente de BT3, con soporte para **Personajes, Escenarios, Músicas, Scripts Lua y Archivos**.
- **Carpeta oficial [`lua_scripts/`](https://github.com/dfdx047/Tenkaichi3DecompAndroid/tree/main/lua_scripts) en GitHub + botón de descarga directa** en la pestaña **Scripts**, guías completas en cada pantalla de Mods (horizontal y vertical) y carga nativa de PNG para scripts en Android.
- **Conversor de música integrado (`.mp3`, `.wav`, `.m4a`, `.opus`, `.flac` → CRI ADX)** para instalar cualquier canción desde el celular sin pitidos continuos.

## Drivers, Toque Directo en Menús, RetroAchievements y Onboarding
- **Pestaña Drivers mejorada**: **Driver activo** y **Drivers descargados** movidos arriba, **activación automática al descargar** y **alerta en vivo de Fallback** si el driver personalizado no logra asumir la GPU y regresa al del sistema.
- **Toque nativo en los menús** (BT3 y BT4) + botón **Volver** en la esquina superior derecha (visible solo en menús, sin tapar la leyenda del mando).
- **RetroAchievements** (pestaña Logros + banner dorado in-game con sonido), **asistente Onboarding interactivo** (Snapdragon vs Mali) y notificaciones Android de actualización.
- **Verificador de ISO** y optimizaciones de GPU/VRAM/stencil recuperando el rendimiento estable en equipos de entrada y Snapdragon 865.

---

# Dragon Rage 1.1.0

**La mayor actualización de Dragon Rage hasta hoy — para los tres juegos nativos (Budokai Tenkaichi 3, 4 y 2) en Android arm64.**
Se instala encima de 1.0.2, 1.0.1, 1.0.0, 0.9.0 y 0.8.x sin desinstalar: se conservan todas las partidas guardadas, ajustes, controles y juegos importados.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/selector_landscape.jpg" alt="Nuevo selector diagonal de Dragon Rage 1.1.0 (horizontal)" width="96%">
</p>

Necesitas tu propia imagen de disco (`.iso`) de cada juego:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod de Team BT4, **Beta 14 Rev2**, en **inglés o español** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.

---

## Nuevo Selector de Juegos, Música Dragon Ball & Experiencia del Launcher
- **Nueva pantalla de selección animada con cortes diagonales**, adaptada a **horizontal y vertical**, con arte HD (Goku SSJ en BT3, Goku UI en BT4, Trunks del Futuro en BT2) e introducción 360° de la **Esfera del Dragón de 4 Estrellas**.
  - Usa por defecto el corte diagonal interactivo ligero (**V3**), con **V1 (Cascada Anime)** y **V2 (Cartas → Corte Diagonal)** como **eventos raros** (también elegibles manualmente en Ajustes).
- **Música sintetizada inspirada en Dragon Ball (Roland SC-55) por juego + efectos sonoros auténticos de DBZ**:
  - **4 temas exclusivos en bucle perfecto con crossfade suave**: tema heroico de la **Esfera de 4 Estrelas / Shenlong** en el Selector, **J-Rock de combate PS2** en BT3, **épico orquestral/synth Ultra Instinto** en BT4 y **Jazz-Rock Fusion clásico de 2006** en BT2.
  - **7 efectos sonoros icónicos de Dragon Ball**: pitido digital del **Scouter** al mover, fijación de Scouter + impacto de **Ki** al confirmar, **Z-Vanish (teletransporte)** al volver, **Z-Dash** al cambiar pestaña, **chispa eléctrica Super Saiyajin** al alternar, brillo místico de la **Esfera del Dragón** e **ignición de Aura / Ki** al iniciar el juego.
  - Controles independientes de volumen y silencio, pausando automáticamente al abrir un juego o pasar a segundo plano.
- **Soporte total de controles físicos en todo el launcher** (todas las pantallas, pestañas, diálogos y submenús de BT3, BT4 y BT2):
  - **Cruceta y Stick Izquierdo** (zona muerta ajustable y repetición suave), **L1/R1** para cambiar pestañas, **START** para iniciar directo, **SELECT** para cambiar de juego, diseño **Estándar (A/✕)** o **Nintendo (B)** y una **cápsula flotante translúcida** de guía de botones (Auto / PlayStation / Xbox / Nintendo) integrada a la estética del launcher sin cortar las tarjetas.
  - Modos **Automático**, **Solo táctil** o **Solo control** personalizables en Controles, Ajustes o en el acceso rápido superior.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/launcher_bt3_home.jpg" alt="Pantalla principal de BT3 con Dragon Net" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/launcher_bt2_home.jpg" alt="Pantalla principal de BT2 en tema verde Scouter" width="49%">
</p>

## Nuevo Menú Lateral Compacto In-Game (`START + SELECT` / Atrás)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/ingame_drawer_bt3.jpg" alt="Nuevo menú lateral compacto de BT3 (Video y Perfil Rápido)" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/ingame_drawer_bt3_perf.jpg" alt="Nuevo menú lateral compacto de BT3 (Rendimiento y ZeroFG)" width="49%">
</p>

- **Panel lateral minimalista y translúcido** con la paleta de cada juego (**naranja BT3, azul BT4 y verde Scouter BT2**), sin tapar toda la pantalla durante la pelea — ahora con **control completo por mando físico y táctil en modo automático** (tocar cambia al instante a táctil; pulsar un botón o mover el stick activa el foco, `L1/R1` cambia de pestaña, `◀/▶` ajusta deslizadores y `B/○` vuelve/cierra).
- **Perfiles gráficos rápidos con selección visual (`✓`) y sincronización real** (**Auto / Ultra Ligero / Equilibrado / Calidad**) en el launcher y en el menú lateral in-game de los 3 juegos — al elegir un perfil, la tarjeta se resalta en el color del juego y actualiza al instante resolución, renderizador y efectos inferiores (incluido **Desenfoque de movimiento** en BT3 y BT4).
- **`START + SELECT` corregido**: ahora abre y cierra siempre el nuevo menú lateral compacto en los 3 juegos (se retiró el disparador del antiguo ImGui en Android).
- Ampliado con todas las opciones del launcher, subtítulos claros e insignia **`Reiniciar`** (ES/PT/EN) donde se requiere reabrir el juego.
- **ZeroFG (generación de cuadros 2x / 3x / 4x offline)** disponible y ajustable en vivo desde el menú lateral en los **3 juegos (BT3, BT4 y BT2)**, con cambio automático de Hz y desactivación automática en línea.
- **Desbloquear Todo** accesible directamente desde el menú lateral in-game en los 3 juegos (con reinicio rápido en BT2).

## Mapeo de Controles Físicos (Multijugador Local P1 y P2) + Hotkeys
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/controls_gamepad.jpg" alt="Configuración de controles físicos y audio del launcher" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/ingame_drawer_bt2.jpg" alt="Menú lateral compacto de BT2" width="49%">
</p>

- Remapeo completo para **Jugador 1 y Jugador 2** (y P3/P4 en Tag Team de BT3/BT4) en **BT3, BT4 y BT2**, con descripciones precisas de PS2 adaptadas a BT2, perfiles **PS2/Xbox** y **Nintendo**, zona muerta, vibración y aplicación **en vivo** sin reiniciar.
- **Revisión profunda y correcciones de controles físicos + Stick Izquierdo (BT3, BT4 y BT2)**: entrega directa para mandos combinados (como Xbox / Odin 3), recuperación instantánea del foco de la superficie de juego y liberación de `START/SELECT`/hotkeys al abrir o cerrar menús laterales, protección antibloqueo de entrada (`600 ms`), reinicio automático de asientos al salir de **Tag Team** y navegación completa con **Cruceta y Stick Izquierdo** en Menú Principal, Tag Team, Selección de Personajes (1v1 y Equipos), Selección de Escenarios Scouter, Selección de Música y Dragon Net Online.
- **Corrección definitiva de `L1, R1, L2 y R2` en línea y partida (BT3, BT4 y BT2)**: umbral de gatillos `L2/R2` calibrado al estándar XInput (`~12%`), lectura combinada de eje analógico + botón digital `L2/R2` de Android en los 3 motores (eliminando pulsaciones rápidas perdidas en mandos como Odin 3 / Xbox / Bluetooth), entrega directa de botones y gatillos físicos a SDL sin pérdida de foco, corrección de máscara `SOURCE_JOYSTICK` + reconexión instantánea (*hotplug*) en `SDLControllerManager`, liberación limpia de `L1/R1` en el menú lateral y recuperación de foco tras el diálogo de sala de BT2 Online.
- **Soporte local nativo de 2 jugadores en BT2**: conecta dos mandos Bluetooth/USB o activa **Segundo control** para jugar P1 táctil + P2 en mando físico.
- **Hotkeys determinísticas**: atajos opcionales de un botón para **Menú Lateral**, **FPS**, **Cámara Rápida (offline)**, **Control Táctil** y **Salida Rápida (2 toques)**.

## BT3 — Z Warriors, Selección de Escenarios Scouter, Tag Team & Mods
- **Z Warriors (Editor + Z Warriors Online)**: crea, personaliza, pinta y lucha en línea con guerreros personalizados, con la nueva pantalla animada de nombre con **Shin** (toque directo, botón `Aa` y teclado del teléfono), navegación sin rebotes y corrección de guardado para mods como **Granola Mod**.
- **Nueva Selección de Escenarios Scouter** (**1v1** y **Combate en Equipo**): apertura animada con **visor Scouter y 35 tarjetas HD**, vista en movimiento, columna giratoria, rastreador con fijación de objetivo, navegación con Cruceta/Stick Izquierdo y lista de música con Cuadrado (reemplaza al antiguo `PortMapSel`).
- **Nuevo Menú Tag Team + Partida Rápida 2v2**: siempre disponible directo en el menú principal de BT3, con arena animada, video de Goku, placas inclinadas, música *CAUTION!*, soporte completo de controles físicos en todas las pantallas de Tag Team y cola 2v2 en Dragon Net.
- **Nuevo servidor Dragon Net (VPS dedicada + failover automático `VPS → A → B`)**: Partida Rápida, Salas por Código (con búsqueda cruzada automática entre servidores), Lobbies y Espectador ahora usan primero la nueva VPS (`dragonnetandroid.duckdns.org`) con respaldo automático en servidores A y B — reflejado también en el indicador del launcher.
- **Nuevo servidor Clasificatoria & Amistoso (`v6001`)**: identidad única firmada, **Clasificatoria 3v3 / Al mejor de 3 (BO3)**, selector de **31 banderas de países**, **Top 10 Mundial** con acceso directo desde el hub y diseño corregido (tabla + *"Tu posición"* sin superponerse a la caja de leyenda inferior), animaciones nuevas de **Raditz**, leyendas descriptivas completas en los **3 idiomas (ES/PT/EN)** en todos los menús de Dragon Net Online (incluyendo rótulos en portugués corregidos) y perfil renovado (`○` abre **Bandera** y `□` abre el **Ranking Completo**, sin conflicto de botones).
- **Gestor de Mods 2 + Mods Lua** (`Mods → Scripts`) con ejemplos incluidos seguros en línea (`modern_camera`, `modern_hud`, `modern_look`, `skill_list`) y **Modo Foto/Captura**.

## BT4 — Nueva Selección 3D & Online Renovado
- **Selección de Personajes renovada**: menús nítidos a resolución de pantalla, retratos grandes del disco, humo en la entrada, equipo agrupado en profundidad en *Ver equipo* y cámara más cercana.
- **BT4 Online actualizado + VPS dedicada para amistosos**: selector de VPS con **failover automático tras 3 fallos** en partidas amistosas (manteniendo la Clasificatoria D20 dedicada), pantallas nuevas de **Trunks**, radar en Partida Rápida, medalla compacta en la esquina superior derecha (se cierra con X), perfil con **10 logros**, últimas 10 peleas y luchadores más usados, corrección de desconexión en revancha y clasificatoria desincronizada sin pérdida de puntos.

## BT2 — Motor `BT2-Recomp` (`f04a804`), 21 Parches `paraLLEl-GS` & BT2 Online
- **Actualizado con `BT2-Recomp` de Oric (`f04a804`)** (manteniendo FPU/VU0 estables) + **21 parches de `paraLLEl-GS`** + shaders nativos, arrancando directo desde el disco con videos IDCT fieles a PCSX2.
- **BT2 Online en el nuevo servidor Amistoso (`v6001`) + inicio sincronizado**: emparejamiento unificado en el nuevo servidor compartido con long-polling, y la partida comienza directo en la **pantalla de Duelo sincronizada** en ambos dispositivos juntos (sin bloqueos en el menú), con vista propia para cada jugador.
- **8 nuevas opciones integradas al diseño minimalista del launcher y al menú lateral compacto de BT2** (sin menús superpuestos ni tarjetas duplicadas): volumen de **Voces**, **Segundo control** y **Choque de poderes con botones** (Cuadrado y X, unificados en la tarjeta de mando físico), **Carga rápida**, **Inicio rápido**, **Menor latencia de imagen**, **Contorno HD** y **Desenfoque leve**.

## Rendimiento & Optimización para Equipos de Entrada (30 FPS Estables)
- **Perfil automático de GPU al primer inicio** + perfiles rápidos en 1 toque (**Auto / Ultra Ligero / Equilibrado / Calidad**) en los 3 juegos.
- **Saltar cuadros (Frame Skip) eliminado** del launcher y menús in-game (desactivado en los 3 motores).
- **Resoluciones internas `0.5x` y `0.75x`** añadidas en BT3, BT4 y BT2 para GPUs modestas.
- **Caché de pipelines Vulkan en disco** (`vk_pipelines.*.bin`) en BT3 y BT4 — en Xiaomi Mi A3 (Adreno 610), carga **63 pipelines en 42 ms**.
- **Optimización de render passes TBDR (Mali/Adreno)** en BT3, BT4 y BT2 (**57,4 → 27,7 pasadas** y tiempo de driver **2,26 ms → 0,95 ms** en pelea 3D de BT3 en Mi A3, manteniendo **30,0 fps / 100%**) + **evicción LRU de texturas** en BT3 y BT4.
- **Aceleración de CPU/VIF/IPU en BT2**: acceso directo a RAM + `memcpy` nativo, copia V4-32 completa en VIF1 y decodificación IPU 2.4× más rápida (**21,0 ms → 18,0 ms**, -14% a -20% CPU en Mi A3; Carga Rápida al **151%**).
- **Reversión automática de drivers personalizados con crash** antes del frame 0.

## Correcciones & Compilación
- **Desplazamiento (scroll) en diálogos de error/crash** y **exportación de logs corregida** (ya no genera archivos vacíos que Discord rechaza).
- **Toque en menús de BT3** activo incluso con controles táctiles ocultos.
- **Workflows de compilación endurecidos (`android.yml` / `android-beta.yml`)**: build de release separado de `-PsideBySide` (garantizando `com.dfdx047.dragonrage`) y verificación obligatoria de los **3 motores** (`libbt3.so`, `libbt4dec.so`, `libbt2.so`) + bundles privados actualizados.
