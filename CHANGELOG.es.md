# Dragon Rage 1.1.0

**Gran actualización para los tres juegos nativos (Budokai Tenkaichi 3, 4 y 2) en Android arm64.**
Se instala encima de 1.0.2, 1.0.1 y 1.0.0 sin desinstalar: se conservan todas las partidas guardadas, ajustes, controles y juegos importados.

Necesitas tu propia imagen de disco (`.iso`) de cada juego:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod de Team BT4, **Beta 14 Rev2**, en **inglés o español** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.

## Nuevo Selector de Juegos & Experiencia del Launcher
- **Nueva pantalla de selección animada con cortes diagonales**, adaptada a **horizontal y vertical**, con arte HD (Goku SSJ en BT3, Goku UI en BT4, Trunks del Futuro en BT2) e introducción con la **Esfera de 4 Estrellas girando 360°**.
  - Usa por defecto el corte diagonal interactivo ligero (**V3**), con **V1 (Cascada Anime)** y **V2 (Cartas → Corte Diagonal)** como **eventos raros** (también elegibles manualmente en Ajustes).
- **Música ambiental sutil y efectos minimalistas por juego**: tema propio para Selección, BT3, BT4 (aura Ultra Instinto) y BT2 (estilo clásico Trunks/años 2000) con crossfade suave, efectos de baja latencia, volumen/silencio independiente y pausa automática al abrir el juego.
- **Soporte total de controles físicos en todo el launcher** (todas las pantallas, pestañas, diálogos y submenús de BT3, BT4 y BT2):
  - **Cruceta y Stick Izquierdo** (con zona muerta ajustable), **L1/R1** para cambiar pestañas, **START** para iniciar juego directo, **SELECT** para cambiar de juego, diseño **Estándar (A/✕)** o **Nintendo (B)** y guía minimalista de botones.
  - Modos **Automático**, **Solo táctil** o **Solo control** personalizables en Controles, Ajustes o desde el acceso rápido superior.

## Nuevo Menú Lateral Compacto In-Game (`START + SELECT` / Atrás)
- Panel lateral minimalista con el tema de cada juego (**BT3, BT4 y BT2**) sin tapar toda la pantalla.
- **`START + SELECT` corregido**: ahora abre y cierra siempre el nuevo menú lateral compacto en los 3 juegos.
- Ampliado con todas las opciones del launcher, subtítulos claros e insignia **`Reiniciar`** (ES/PT/EN) en las opciones que requieren reabrir el juego.
- **ZeroFG (generación de cuadros 2x / 3x / 4x offline)** ahora disponible en los **3 juegos (BT3, BT4 y BT2)**.
- **Desbloquear todo** accesible directamente desde el menú lateral in-game en los 3 juegos.

## Mapeo de Controles Físicos (Multijugador Local P1 y P2) + Hotkeys
- Remapeo completo para **Jugador 1 y Jugador 2** (y P3/P4 en Tag Team de BT3/BT4) en **BT3, BT4 y BT2**, con descripciones precisas de PS2 adaptadas al BT2, perfiles **PS2/Xbox** y **Nintendo**, zona muerta, vibración y aplicación en vivo sin reiniciar.
- **Soporte local nativo de 2 jugadores en BT2**: conectar un segundo mando Bluetooth/USB habilita automáticamente el Puerto 2.
- **Hotkeys determinísticas**: atajos opcionales de un botón para Menú Lateral, FPS, Cámara Rápida (offline), Control Táctil y Salida Rápida.

## Rendimiento & Optimización para Equipos de Entrada (30 FPS Estables)
- **Perfil automático de GPU al primer inicio** + perfiles rápidos en 1 toque (**Auto / Ultra Ligero / Equilibrado / Calidad**) en los 3 juegos.
- **Saltar cuadros (Frame Skip) eliminado** del launcher y menús in-game (desactivado en los 3 motores).
- **Resoluciones internas `0.5x` y `0.75x`** añadidas en BT3, BT4 y BT2 para GPUs modestas.
- **Caché de pipelines Vulkan en disco** (`vk_pipelines.*.bin`) en BT3 y BT4 + **optimización de render passes TBDR (Mali/Adreno)** en BT3, BT4 y BT2 + **caché de texturas LRU** en BT3 y BT4.
- **Aceleración de CPU/VIF/IPU en BT2**: acceso directo a RAM + `memcpy` nativo, copia V4-32 completa en VIF1 y decodificación IPU 2.4× más rápida.
- **Reversión automática de drivers personalizados con crash** antes del frame 0.

## Nuevos Modos, Correcciones & Online (integración completa de 1.0.2-Regulus)
- **Z Warriors en BT3 (Editor + Z Warriors Online)**: crea, personaliza, pinta y lucha en línea con guerreros personalizados, con la nueva pantalla animada de nombre de Shin, corrección de guardado para mods como Granola Mod y navegación por mando/toque.
- **Nueva Selección de Escenarios Scouter en BT3** (1v1 y Combate en Equipo): apertura animada, columna giratoria, rastreador con fijación de objetivo y lista de música con Cuadrado.
- **Nuevo Menú Tag Team en BT3 + Partida Rápida 2v2**: arena animada, video de Goku, placas inclinadas, música *CAUTION!*, acceso directo en el menú principal de BT3 y cola 2v2 en Dragon Net.
- **Dragon Net actualizado**: animaciones nuevas de la pantalla de Raditz, nueva página de perfil (Cuadrado abre el ranking completo), timeout de 30s en BT3 para rival sin respuesta y emparejamiento regional.
- **BT4 Online & Selección de Personajes renovados**: nueva selección con retratos grandes, humo en la entrada, equipo agrupado en profundidad y cámara más cercana; medalla compacta en la esquina superior derecha, radar en Partida Rápida, 10 logros en el perfil, corrección de revancha y clasificatoria desincronizada sin pérdida de puntos.
- **BT2 actualizado con BT2-Recomp (`f04a804`) + 21 parches de paraLLEl-GS + corrección de BT2 Online**:
  - **BT2 Online sincronizado (`d8325913`)**: las partidas en línea inician directo en la pantalla de Duelo sincronizadas en ambos dispositivos (sin bloqueos en el menú), con vista propia para cada jugador.
  - **Nuevas opciones de BT2 en el menú lateral compacto**: volumen independiente de **Voces**, **Segundo control**, **Choque de poderes con botones** (Cuadrado/X), **Carga rápida**, **Inicio rápido**, **Menor latencia de imagen**, **Contorno HD** y **Desenfoque leve**.
  - Arranca directo desde el disco con videos IDCT fieles a PCSX2.
- **Gestor de Mods 2 + Mods Lua** en BT3 (`Mods → Scripts`) con ejemplos incluidos y modo Foto/Captura.
- **Logs & Estabilidad**: desplazamiento (scroll) en diálogos de error/crash, exportación de logs corregida (ya no genera archivos vacíos que Discord rechaza) y toque en menús de BT3 activo incluso con controles ocultos.
- **Workflows de compilación corregidos (`android.yml` / `android-beta.yml`)**: build de release separado de `-PsideBySide` y verificación obligatoria de los **3 motores** (`libbt3.so`, `libbt4dec.so`, `libbt2.so`) antes de generar cualquier draft release.
