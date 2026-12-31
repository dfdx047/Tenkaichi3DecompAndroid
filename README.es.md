<p align="center">
  <img src="android/art/banner.png" alt="Dragon Rage" width="100%">
</p>

<p align="center">
  <b>Cuatro juegos nativos de Dragon Ball Budokai Tenkaichi en una sola app Android arm64 (BT3, DBSBT Versão Brasileira Beta 5, BT4 y BT2).</b><br>
  Un port para Android construido sobre <a href="https://github.com/z3xox/Tenkaichi3Decomp">Tenkaichi3Decomp</a>, <a href="https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp">BT4decomp</a> y BT2 Recomp.
</p>

<p align="center">
  <a href="README.md">🇺🇸 English</a> · <a href="README.pt.md">🇧🇷 Português</a> · <b>🇦🇷 Español</b>
</p>

<p align="center">
  <a href="../../releases/tag/android-v1.3.0"><img alt="Release" src="https://img.shields.io/github/v/release/dfdx047/Tenkaichi3DecompAndroid?label=release&color=ff8a1f"></a>
  <a href="../../releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/dfdx047/Tenkaichi3DecompAndroid/total?label=downloads&color=2eb85c"></a>
  <a href="../../actions/workflows/android.yml"><img alt="Android build" src="https://github.com/dfdx047/Tenkaichi3DecompAndroid/actions/workflows/android.yml/badge.svg"></a>
  <img alt="Platform" src="https://img.shields.io/badge/platform-Android%2010--17%20%C2%B7%20arm64%20%C2%B7%2016KB-1e4fa8">
  <a href="https://discord.gg/6XXxT547Qx"><img alt="Discord" src="https://img.shields.io/badge/Discord-unirse-5865F2?logo=discord&logoColor=white"></a>
  <a href="https://www.youtube.com/@DFDX47"><img alt="YouTube" src="https://img.shields.io/badge/YouTube-@DFDX47-ff0000?logo=youtube&logoColor=white"></a>
  <a href="https://ko-fi.com/dfdx047"><img alt="Ko-fi" src="https://img.shields.io/badge/Ko--fi-apoyar-29abe0?logo=kofi&logoColor=white"></a>
</p>

---

> [!IMPORTANT]
> **Estado (v1.3.0):** Cuatro motores nativos de Budokai Tenkaichi en un solo APK Android `arm64-v8a` (alineación ELF 16 KB para Android 15–17). Se instala sobre versiones anteriores (`1.2.x` / `1.1.x` / `1.0.x` / `0.9.x` / `0.8.x`) conservando partidas guardadas, ajustes, mods, packs de texturas y discos importados. Notas completas de la versión: [`docs/GITHUB_RELEASE_NOTES.md`](docs/GITHUB_RELEASE_NOTES.md).

Este repositorio **no distribuye datos de juegos ni archivos protegidos por derechos de autor**. Necesitás tu propia copia legal en `.iso` o `.chd` en tu dispositivo; no se descarga ni sube nada.

---

## Galería (v1.3.0)

| Launcher 4 Juegos (BT3 / BT4 / BT2 / BTBR Beta 5) | DragonRage Creation Studio 3D |
| :---: | :---: |
| ![Launcher 4 Juegos](docs/images/v1.3.0/06_launcher_4_games.png) | ![DragonRage Creation Studio 3D](docs/images/v1.3.0/01_studio_3d.png) |

| Nuevas Selecciones 3D (Personajes y Mapas) | Remaster Completo + Cámara Sparking! ZERO + HUD HD Nativo |
| :---: | :---: |
| ![Nueva Selección 3D](docs/images/v1.3.0/02_new_select_sparking_cam.png) | ![Remaster Completo y HUD HD Nativo](docs/images/v1.3.0/03_remaster_hd_hud.png) |

| Online Trilingüe con Direct Boot (Dragon Net) | Escala 3D separada del HUD y Menús en HD Nativo |
| :---: | :---: |
| ![Online Trilingüe](docs/images/v1.3.0/04_online_multigame.png) | ![Configuración de Escala 3D y HUD HD Nativo](docs/images/v1.3.0/05_settings_hd_ui.png) |

---

## Cuatro Juegos Nativos en Una Sola App

Dragon Rage **no es un emulador de PS2**: ejecuta código `arm64-v8a` nativo compilado desde las descompilaciones y recompilaciones con renderizado moderno en Vulkan / OpenGL ES 3.2, audio de baja latencia, controles personalizables y netcode online.

| Juego | Disco / Build Soportado | Motor Nativo | Destacados |
| :--- | :--- | :--- | :--- |
| **Dragon Ball Z: Budokai Tenkaichi 3** | USA `SLUS-21678` (`.iso` / `.chd`) | `libbt3.so` | Dragon Net Online, Tag Team 2v2, mods Lua, Creation Studio 3D, Remaster Completo, ZeroFG |
| **Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira Beta 5 (`BTBR`)** | `SLBR-220.78` (`.iso` / `.chd`) | `libbtbr.so` | 253 slots, hasta 10 trajes, 76 arenas, doblaje PT-BR, Online dedicado (`v=6055`), Creation Studio 3D, Remaster Completo |
| **Dragon Ball Z: Budokai Tenkaichi 4** | Team BT4 **Beta 14 Rev2** EN/ES (`SLUS-219.78`, `.iso` / `.chd`) | `libbt4dec.so` | Basado en [BT4decomp](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp), Tenkaichi Budokai Online, CrossPlay, Creation Studio 3D, Remaster Completo |
| **Dragon Ball Z: Budokai Tenkaichi 2** | USA `SLUS-21441` (`.iso` / `.chd`) | `libbt2.so` | Vulkan Rápido + `paraLLEl-GS`, HUD en HD Nativo, Multijugador Local 2P, Online 1P vs 2P, ZeroFG |

---

## Novedades de la v1.3.0

### DragonRage Creation Studio 3D (`BT3`, `BT4`, `BTBR`)
- **Creación Visual en 3D en Tiempo Real (Personajes y Mapas):** visor 3D interactivo con animación esquelética PS2 real, giro 360°, zoom táctil/gatillos, poses de combate (*Combate*, *Ki*, *Ataque*, *Especial*, *Victoria*, *Daño*), aura Tenkaichi auténtica y vista previa 3D de mapas y música (BGM).
- **Personalización Total de Aspecto y Técnicas:** 12 piezas de cuerpo + 4 capas extra + 8 proporciones + colores CLUT nativos de PS2, **Technique Lab** (golpes, combos y especiales), voces personalizadas, transformaciones, fusiones y soporte bidireccional para `warrior.txt`.
- **Importador Nativo en 1 Clic por Streaming:** importá personajes y mods directamente desde `.iso`, `.chd`, `.afs`, `.pak`, `.zip`, `.7z`, `.rar` y `.drmod` sin apps externas.
- **Integración con el HUD y Prueba Instantánea:** genera retrato 3D RGBA transparente + nombre propio en el HUD de batalla y entra directo a Entrenamiento con el botón **Probar en el juego**.

### Separación de Escala 3D (`Render Scale`) vs. Interfaz/HUD en HD Nativo (`ui_native_res`)
- Ajustá la **Resolución 3D interna** (`0.5x` a `3x+`) de forma independiente mientras **barras de vida, retratos, fuentes y menús se mantienen nítidos en la resolución nativa de pantalla** en los 4 juegos.
- Funciona en **Vulkan**, **OpenGL ES 3.2**, **ZeroFG 2x/3x/4x** (la interpolación se aplica solo al 3D sin emborronar el HUD) y **Pausa**.
- Permite jugar con 3D en `0.5x`–`1x` en celulares modestos logrando muy buenos FPS mientras toda la interfaz y los textos quedan en HD Nativo.

### Modo Remaster Completo, Cámara y HUDs Modernos
- **Estilos de Arte y Presets Escalables:** *Original PS2*, *Kakarot*, *Sparking! ZERO* y *Manga*, con presets *Clásico PS2*, *Remaster Ligero*, *Remaster Ultra* y control manual total (100% visual y seguro en Online, sin desync).
- **Gráficos Modernos:** texturas HD Anime automáticas 2x/4x (respetando siempre al 100% los Texture Packs instalados), **Living Water**, **Viento 3D**, **Skybox Remaster**, **Sombras de Contacto / SSAO**, 16 luces dinámicas de Ki, Remaster Nocturno dedicado y bloom emisivo.
- **Generación de Cuadros y Fluidez:** **ZeroFG 2x/3x/4x** y **Movimiento Suave 60/120 FPS** (offline).
- **Cámara, Selecciones y Estilos de HUD:** Cámara **Sparking! ZERO**, Selecciones 3D (**Nuevo 3D**, **BT3 Rebuild** y **Mapas 3D Cinema**) y 3 estilos de HUD (**Original PS2**, **Sparking! ZERO** y **BT3 Rebuild**).

### Online Completo y Localizado (PT-BR / EN / ES)
- **Dragon Net** (redes aisladas para BT3 y BTBR `v=6055`), **Tenkaichi Budokai Online** (BT4) y **CrossPlay** (PC ↔ Android / Switch).
- **Lobbies de 8 jugadores**, **Tag Team 2v2**, **Ranked (Elo + W.O.)**, **Juegos de Cell Online** (vida persistente) y **Espectadores**.
- **Acceso Directo al Online (Direct Boot):** abre directo el menú Online desde el Launcher con el plantel 100% desbloqueado para la sesión.
- **Anti-Cheat Determinístico:** validación obligatoria en Clasificatoria y Públicas, con salas privadas compatibles con creaciones del Estudio verificadas por hash.

### Multijugador Local 2P Real (Los 4 Juegos)
- Soporte para **2 controles físicos independientes** (incluso modelos Bluetooth idénticos, diferenciados como `#1` y `#2` y fijados por `SDL_JoystickID`) y modo **Táctil P1 + Control Físico P2** en BT3, BTBR, BT4 y BT2.
- Configuración 2P en vivo disponible tanto en Controles del Launcher como en el Menú Rápido dentro de la partida.

### Launcher, Drivers y Herramientas de Rendimiento
- **Interfaz 100% Jetpack Compose:** adaptada para pantallas **16:9**, **Ultrawide (20:9 / 21:9)** y **1:1**, con navegación completa por control físico y controles táctiles **Touch Pro**.
- **Drivers Vulkan Aislados por Juego:** cargá drivers **Turnip / Qualcomm Adreno** (`libadrenotools`) y **PanVK / Mali** de forma independiente por juego, con reversión automática ante fallos.
- **Extractor Nativo ARM64 NEON de Texture Packs HD:** extracción integrada de `.zip`, `.rar`, `.7z` y archivos divididos `.zip.001+.002` sin apps externas.
- **Perfil Auto de GPU, Mini-Benchmark y DRS en Vivo:** detección automática de GPU, Mini-Benchmark integrado, Resolución Dinámica (DRS) sin sobrescribir tu escala guardada y caché persistente de shaders Vulkan (`DRVKPC2`) y GL.

---

## Requisitos, Instalación y Actualización

### Requisitos
- **Android 10 a Android 17** (`arm64-v8a`, 64 bits; alineación ELF 16 KB).
- GPU con **Vulkan 1.1+** u **OpenGL ES 3.2**.
- Tus propias imágenes `.iso` o `.chd` obtenidas legalmente de los juegos que quieras importar.

### Cómo Instalar o Actualizar (Conservando Partidas)
1. Descargá `DragonRage-1.3.0.apk` desde el [último lanzamiento](../../releases/latest) e instalalo.
2. Al instalar sobre cualquier versión anterior se conservan automáticamente **partidas/memory cards, ajustes, mods, creaciones del Estudio, packs de texturas y juegos importados** — no hace falta desinstalar.
3. Abrí la tarjeta del juego elegido y seleccioná tu archivo `.iso` o `.chd` para importarlo.

### Cómo Reportar Errores
Si encontrás algún bug o cierre inesperado (especialmente en el port de **BTBR** o en **DragonRage Creation Studio 3D**), abrí **Depuración → Enviar log / Guardar log** en la app y compartilo en [Discord](https://discord.gg/6XXxT547Qx) junto con el modelo de tu dispositivo, GPU/driver y juego.

---

## Tabla Recomendada de Configuración por CPU / GPU

Empezá siempre por el perfil **Auto (Ideal)** en **Gráficos**. Para ajustar más detalles, usá esta guía:

| Gama | Ejemplos de GPU / SoC | API Gráfica | Escala 3D (`Render Scale`) | HUD HD Nativo (`ui_native_res`) | Remaster | Extras |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Gama de Entrada** | Adreno 610 (Mi A3), Adreno 612/619, Mali-G52, PowerVR | Auto (OpenGL ES en Adreno 610) | `0.5x` – `1x` | Activado | Clásico PS2 | `Auto` o `60 FPS Low-End`, Fast Post-FX activado |
| **Gama Media / Portátiles** | Mali-G57 MC4 (RG Cube), Mali-G68, Mali-G710/G720, Adreno 640/642/720 | Vulkan | `1x` – `1.5x` | Activado | Remaster Ligero | Fast Post-FX activado, DRS opcional |
| **Gama Alta** | Adreno 650, 660, 730, 740, 750, 830 (Snapdragon 865 / 8 Gen 2 / 8 Gen 3 / 8 Elite) | Vulkan (o Turnip) | `2x` – `3x` | Activado | Remaster Ligero o Ultra | ZeroFG 2x opcional (60/120 FPS), Aniso 16x |

---

## Estructura de Archivos y Compilación

Todos los archivos se guardan en `Android/data/com.dfdx047.dragonrage/files/` con carpetas aisladas por juego (`gamedata/` para BT3, `btbr/` para BTBR Beta 5, `bt4/` para BT4 y `bt2/` para BT2).

```sh
sh port/tools/android_toolchain.sh     # Toolchain LLVM / NDK sysroot / SDL3 (primera vez)
python3 port/tools/android.py          # Compila libbt3.so (y libbtbr.so con target BTBR)
cd android && ./gradlew assembleRelease # Requiere JDK 17+ y Android SDK (compileSdk 35)
```

---

## Créditos y Agradecimientos

**Dragon Rage** existe gracias al trabajo conjunto de los desarrolladores originales de las descompilaciones/recompilaciones upstream, equipos de mods, colaboradores y mantenedores open-source:

- **[Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp)** por **z3xox** y colaboradores — la descompilación de BT3 y el port nativo para PC sobre los cuales se construye el proyecto.
- **[BT4decomp](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp)** por **NauTaro** — la descompilación del mod BT4 que impulsa el slot de Budokai Tenkaichi 4.
- **BT2 Recomp** y **Regulus CiberSec** — BT2 Recomp en Android, Dragon Net Online, Tag Team en Android y Online, Nueva Selección de Personajes, espectadores y lobbies.
- **Androidxxt01**, **jllacchua**, **victorgonl** — contribuciones al port de PC y a la app de Android.
- **tehmufti y colaboradores del Tag Team Mod** — creadores del Tag Team Mod.
- **Team BT4** — creadores del mod *Dragon Ball Z: Budokai Tenkaichi 4* (Beta 14 Rev2).
- **Equipo de DBSBT: Versão Brasileira** — creadores del mod *Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira* (Beta 5).
- **dfdx047** ([GitHub](https://github.com/dfdx047) · [YouTube](https://www.youtube.com/@DFDX47) · [Discord](https://discord.gg/6XXxT547Qx) · [Ko-fi](https://ko-fi.com/dfdx047)) — app/launcher Android e integración del port; **desarrollados y probados totalmente en solitario**: el motor completo y el modo Online dedicado de **BTBR (*DBSBT: Versão Brasileira Beta 5*)**, el **DragonRage Creation Studio 3D** (~2 meses de desarrollo) y las adaptaciones móviles de la v1.3.0. Como `BTBR` y `DragonRage Studio` fueron hechos y probados por una sola persona, cualquier error puede reportarse desde **Depuración → Enviar log**.
- **Arte:** **MarshallPunk** (presentador), **pluantoine** (iconos de botones, CC BY 4.0).
- **Drivers GPU y Bibliotecas Open-Source:** [Mr. Purple](https://github.com/MrPurple666/purple-turnip), [StevenMXZ](https://github.com/StevenMXZ/Adreno-Tools-Drivers), [K11MCH1](https://github.com/K11MCH1/AdrenoToolsDrivers), [libadrenotools](https://github.com/bylaws/libadrenotools) (BSD-2-Clause), **paraLLEl-GS**, [SDL3](https://libsdl.org) (zlib), [AMD FidelityFX Super Resolution 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR) (MIT), [Snapdragon Game Super Resolution](https://github.com/SnapdragonStudios/snapdragon-gsr) (BSD-3-Clause), [Apache Commons Compress](https://commons.apache.org/proper/commons-compress/) (Apache-2.0) y [Dear ImGui](https://github.com/ocornut/imgui) (MIT).

## Licencia y Aviso Legal

El código del port de PC (`port/` excepto `port/third_party/`) está licenciado bajo la [GNU Affero General Public License v3](LICENSE) (los commits anteriores siguen bajo [MIT](LICENSE-MIT)). Dragon Rage se distribuye bajo AGPL-3.0 con su código fuente completo; los archivos propios del launcher Android (`android/`) también se ofrecen bajo MIT. Las bibliotecas de terceros conservan sus propias licencias.

Este proyecto no está afiliado ni respaldado por los desarrolladores, editores o titulares de derechos originales de los juegos. Existe para preservación, estudio e interoperabilidad y no distribuye ningún archivo de juego. Dragon Ball y todos los nombres relacionados pertenecen a sus respectivos propietarios. Necesitás tu propia copia legal de cada juego.

## Cómo dar crédito

Si haces fork, redistribuyes o reutilizas código escrito por **DFD (dfdx047)** en este repositorio, conserva [LICENSE](LICENSE), [LICENSE-MIT](LICENSE-MIT), [NOTICE](NOTICE), los encabezados de copyright/SPDX en los archivos de autoría de **DFD (dfdx047)** y la atribución en la pantalla **Acerca de** (término adicional de la **Sección 7(b)** de la AGPLv3 solo para la parte de DFD (dfdx047) — consulta [NOTICE](NOTICE)), acreditando a **DFD (dfdx047)** ([https://github.com/dfdx047/Tenkaichi3DecompAndroid](https://github.com/dfdx047/Tenkaichi3DecompAndroid)) junto con **z3xox** (`Tenkaichi3Decomp`), **Regulus CiberSec** y todos los colaboradores.
