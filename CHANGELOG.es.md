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
  - **4 temas exclusivos en bucle perfecto con crossfade suave**: tema heroico de la **Esfera de 4 Estrellas / Shenlong** en el Selector, **J-Rock de combate PS2** en BT3, **épico orquestal/synth Ultra Instinto** en BT4 y **Jazz-Rock Fusion clásico de 2006** en BT2.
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
