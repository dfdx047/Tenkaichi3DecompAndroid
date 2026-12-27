# Dragon Rage 1.3.0

**APK:** `DragonRage-1.3.0.apk` (289.3 MB)  
**Version Code:** `10300` (`arm64-v8a`, 16 KB ELF page-aligned for Android 15–17)  
**SHA-256:** `d98843db5f9c401691eb21b717be56dcfdb8e2671f8bb88ac04bffcb4077efa5`

---

## Galeria / Gallery / Galería (v1.3.0)

| 4-Game Launcher (BT3 / BT4 / BT2 / BTBR Beta 5) | Dragon Rage Creation Studio 3D |
| :---: | :---: |
| ![4-Game Launcher](https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/v1.3.0/06_launcher_4_games.png) | ![Creation Studio 3D](https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/v1.3.0/01_studio_3d.png) |

| New Character & Stage Select | Complete Remaster + Sparking! ZERO Camera + Native HD HUD |
| :---: | :---: |
| ![New Character Select](https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/v1.3.0/02_new_select_sparking_cam.png) | ![Complete Remaster and Native HD HUD](https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/v1.3.0/03_remaster_hd_hud.png) |

| Trilingual Direct Boot Online (Dragon Net) | 3D Render Scale vs. Native HD UI/HUD Settings |
| :---: | :---: |
| ![Trilingual Online Lobby](https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/v1.3.0/04_online_multigame.png) | ![3D Scale and Native HD UI Settings](https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/v1.3.0/05_settings_hd_ui.png) |

---

## 🇧🇷 Português

O **Dragon Rage 1.3.0** é a maior atualização já publicada neste port Android. Foram quase **2 meses dedicados ao DragonRage Creation Studio 3D**, somados ao motor dedicado e modo Online próprio do **BTBR (DBSBT: Versão Brasileira Beta 5)**, ao Modo Remaster Completo, à separação entre Escala 3D (`Render Scale`) e HUD/Menus em HD Nativo, ao Multiplayer Local 2P, ao Online trilíngue com Direct Boot e Anti-Cheat, e a melhorias profundas de GPU e drivers por jogo.

### Nota de Transparência e Créditos
O **Dragon Rage** é construído sobre o trabalho incrível dos desenvolvedores originais do projeto base e das descompilações/recompilações (**Tenkaichi3Decomp / Dragon Rage PC e Android upstream**, **BT4 Decomp / NauTaro**, **BT2 Recomp** e colaboradores como **z3xox**, **Regulus CiberSec**, **Androidxxt01**, **jllacchua**, **victorgonl** e **tehmufti**), além das equipes criadoras dos mods originais (**Team BT4** no *Budokai Tenkaichi 4* e a equipe do **DBSBT: Versão Brasileira**).

Neste port, a integração e o motor completo do **BTBR (*DBSBT: Versão Brasileira Beta 5* + seu modo Online próprio)** e o **DragonRage Creation Studio 3D** (em desenvolvimento há cerca de 2 meses), junto das adaptações mobile desta versão, foram implementados e testados **sozinho por `dfdx047`**. Por esse motivo, **essas novidades do `BTBR` e do `DragonRage Studio` ainda podem conter bugs ou erros pontuais**. Caso encontre algum problema, por favor teste e envie seu relatório usando **Depuração → Enviar log / Salvar log** no app junto com o modelo do aparelho e GPU para que possamos corrigir rapidamente.

### Principais Novidades desde a 1.2.3

#### DragonRage Creation Studio 3D (BT3, BT4 e BTBR)
- **Visualização 3D Real Interativa (Personagens e Mapas)**: renderização em tempo real com animação esquelética PS2, rotação 360°, zoom/pinça, poses de combate (Combate, Ki, Ataque, Especial, Vitória, Dano), aura Tenkaichi real e prévia 3D de cenários e músicas (BGM).
- **Paridade Completa com Z Warriors**: edição de 12 peças de corpo, 4 camadas extras, 8 proporções, recoloração CLUT nativa de PS2 (`WC_SKIN`), atributos, Z-Items, 8 animações, 4 transformações, 3 fusões, *Technique Lab* (golpes e especiais), vozes customizadas e suporte bidirecional a `warrior.txt`.
- **Importador de Mods em 1 Clique (Streaming Nativo)**: importe personagens e addons diretamente de `ISO`, `CHD`, `AFS`, `PAK`, `ZIP`, `7Z`, `RAR` e `.drmod` sem apps externos, com prévia 3D ao vivo e pipeline isolado por jogo (`BT3 | BT4 | BTBR`).
- **Testar no Jogo em 1 Toque**: inicia direto no Modo Treino (sem passar pela tela Press START) e permite voltar ao Estúdio em seguida.
- **Esfera Guia (Onboarding Interativo)**, acesso direto via deslize ou `L1/R1` na tela inicial dos 4 jogos e **retratos 3D RGBA transparentes + nome próprio na HUD**.

#### Resolução 3D Separada do HUD e Menus em HD Nativo (Todos os 4 Jogos)
- Nova arquitetura de renderização que separa a **Resolução 3D interna** (`0.5x` a `3x+`) da camada de **HUD, barras de vida, retratos, fontes e menus em HD Nativo**.
- Funciona em **Vulkan**, **OpenGL ES 3.2**, **ZeroFG 2x/3x/4x** (interpolação roda apenas no 3D puro sem borrar a HUD) e **PauseFrame**.
- Opção ao vivo **HUD e Menus sempre em HD Nativo** (`ui_native_res`) ativada por padrão em BT3, BTBR, BT4 e BT2.

#### Modo Remaster Completo (BT3, BTBR e BT4)
- **4 Estilos de Arte**: Original PS2, Kakarot, Sparking! ZERO e Mangá.
- **Presets Escaláveis + Controle Manual Total**: Clássico PS2, Remaster Leve, Remaster Ultra e Personalizado (100% visual e seguro no Online, sem desync).
- **Texturas HD Anime Automáticas (2x / 4x)** com 100% de prioridade para Texture Packs instalados pelo usuário, além de Mipmaps e Filtragem Anisotrópica `8x/16x`.
- **Skybox Remasterizado** (debanding, horizonte atmosférico, nuvens, sol, luar e estrelas), **Água Viva** (*Living Water* com ondulações, reflexo de céu/Ki e espuma), **Sombras de Contato / SSAO**, **16 Luzes Dinâmicas de Ki**, **Remaster Noturno dedicado**, **Brisa de Vento 3D**, **Tempestade no Ki Máximo**, **Destruição e Explosões em 3 níveis**, **Bloom emissivo** e **SGSR/CAS** endurecido para Mali.

#### Multiplayer Local 2P (Todos os 4 Jogos)
- Suporte real a **2 controles físicos independentes** (inclusive modelos Bluetooth idênticos, agora diferenciados como `#1` e `#2` e fixados por `SDL_JoystickID`) e modo **Toque P1 + Controle Físico P2**.
- Eliminado o vazamento de teclas do controle P2 para o P1 no Android (`SDLActivity` / `GameActivity`) e adicionada configuração rápida de 2P Local no menu de Controles do Launcher e no Menu Rápido em jogo.

#### Novas Seleções, Câmera Sparking! ZERO e Widescreen Nativo
- **Novas telas de Seleção de Personagens e Mapas** (*Novo 3D*, *BT3 Rebuild* e *Mapas 3D Cinema*) com alternância livre para o estilo clássico.
- **Câmera Sparking! ZERO**: câmera ampla de batalha preservando lock-on e ataques especiais.
- **Widescreen e Proporções Nativas**: `Tela`, `1:1`, `16:10`, `16:9`, `20:9`, `21:9` e `32:9` com interface 100% Jetpack Compose adaptada.
- Opção **Iniciar com Traje Danificado** desde o primeiro frame em BT3, BT4 e BTBR.

#### 4 Jogos, DBSBT: Versão Brasileira Beta 5 (`BTBR`) e CHD Nativo
- **Suporte nativo a imagens `.chd`** no Launcher e nos 4 motores (`BT3`, `BTBR`, `BT4` e `BT2`).
- **DBS: Budokai Tenkaichi — Versão Brasileira Beta 5 (`BTBR`)** com motor dedicado (`libbtbr.so`), Online próprio isolado (`v=6055`), áudios/vozes PT-BR corrigidos, 253 slots, até 10 trajes, 76 arenas com prévia, nomes UTF-16LE, os 3 minigames de loading da `SLBR_220.78` (doces do Buu, Goku na Nuvem Voadora e Kuririn entregando leite) e blindagem de rushes/grabs.

#### Online Trilíngue, Direct Boot e Anti-Cheat
- **Localização Online 100% trilíngue (PT-BR / EN / ES)** unificada nos 4 jogos.
- **Direct Boot Online**: atalho `Jogar Online · Dragon Net` entra direto no menu Online com elenco 100% liberado na sessão.
- **Anti-Cheat determinístico obrigatório** em partidas Ranqueadas e Públicas + salas privadas com validação por hash para criações do Estúdio.
- **Ranqueada com W.O. / ELO**, **Jogos de Cell Online** com vida persistente, **Tag Team 2v2 Online**, **Lobbies de 8 jogadores**, **Espectadores**, **CrossPlay** (Android + Switch / PC) e música instrumental de lobby com opção de silenciar.

#### GPU Auto, Mini-Benchmark, DRS, ZeroFG 2.0 e Drivers por Jogo
- **Detecção automática de GPU corrigida** (Turnip/Adreno 5xx–9xx, Mali-G52/G57/G68/G720, Xclipse, PowerVR) e perfis rápidos alinhados (`Auto`, `60 FPS Low-End`, `Ultra Leve`, `Equilibrado`, `Qualidade`).
- **Mini-Benchmark de GPU**, **DRS (Resolução Dinâmica)** ao vivo sem sobrescrever a escala salva pelo usuário, **FP16 Fast Post-FX**, **Cache binário de shaders (Vulkan DRVKPC2 + GL)**, **Flight Recorder** para diagnóstico de `VK_ERROR_DEVICE_LOST` e **Drivers Vulkan isolados por jogo** (Turnip/Qualcomm Adreno e PanVK/Mali).

### Guia de Configurações Recomendadas por GPU

| Categoria de GPU | Exemplos | API | Escala 3D | HUD HD Nativo | Remaster | ZeroFG / Extras |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Topo de linha (Snapdragon)** | Adreno 650, 660, 730, 740, 750, 830 | Vulkan (ou Turnip) | `2x` a `3x` | Ligado | Remaster Leve ou Ultra | ZeroFG 2x opcional (60/120 FPS), Aniso 16x |
| **Intermediário / Portáteis** | Mali-G57 MC4 (RG Cube), Mali-G68, Mali-G710/G720, Adreno 640/642 | Vulkan | `1x` a `1.5x` | Ligado | Remaster Leve | Fast Post-FX ligado, DRS opcional |
| **Entrada / Baixo consumo** | Adreno 610 (Mi A3), Adreno 619, Mali-G52, PowerVR | Auto (GLES no Adreno 610) | `0.5x` a `1x` | Ligado | Clássico PS2 | Perfil `Auto` ou `60 FPS Low-End`, Fast Post-FX ligado |

> **Dica:** Comece sempre pelo perfil **Auto (Ideal)** na aba Gráficos. Em aparelhos modestos, baixar a **Resolução 3D interna** para `0.75x` libera bastante FPS enquanto **HUD e Menus sempre em HD Nativo** mantém textos, retratos e barras perfeitamente nítidos.

---

## 🇺🇸 English

**Dragon Rage 1.3.0** is the largest update published for this Android port. It brings nearly **2 months of dedicated work on the DragonRage Creation Studio 3D**, alongside the dedicated **BTBR (DBSBT: Versão Brasileira Beta 5)** engine and isolated Online mode, Complete Remaster Mode, separate 3D Render Scale vs. Native HD UI/HUD across all 4 engines, fixed 2P Local Multiplayer, trilingual Online with Direct Boot & Anti-Cheat, native `.chd` support, and overhauled automatic GPU tuning.

### Transparency Note & Credits
**Dragon Rage** is built upon the outstanding work of the original base-project, decompilation, and recompilation developers (**Tenkaichi3Decomp / Dragon Rage PC & Android upstream**, **BT4 Decomp / NauTaro**, **BT2 Recomp**, and contributors including **z3xox**, **Regulus CiberSec**, **Androidxxt01**, **jllacchua**, **victorgonl**, and **tehmufti**), as well as the teams behind the original mods (**Team BT4** for *Budokai Tenkaichi 4* and the **DBSBT: Versão Brasileira** team).

Within this Android port, the full **BTBR (*DBSBT: Versão Brasileira Beta 5* engine + its dedicated Online mode)** and the **DragonRage Creation Studio 3D** (built over ~2 months), along with the mobile adaptations in this release, were developed and tested **entirely solo by `dfdx047`**. Because of that, **these new `BTBR` and `DragonRage Studio` features may still contain bugs or edge cases**. Please test them and submit logs via **Debug → Save/Send log** in the app along with your device model and GPU so issues can be fixed quickly.

### Major Highlights Since 1.2.3

#### DragonRage Creation Studio 3D (BT3, BT4, BTBR)
- **Real Interactive 3D Viewport (Characters & Stages)**: real-time PS2 skeletal animations, 360° orbit, zoom, combat poses (Combat, Ki, Attack, Special, Victory, Damage), authentic Tenkaichi aura, and live 3D stage & BGM preview.
- **Full Z Warriors Parity**: 12 body parts, 4 extra layers, 8 body proportions, native PS2 CLUT (`WC_SKIN`) recoloring, stats/Z-Items, 8 animations, 4 transformations, 3 fusions, full *Technique Lab*, custom voices, and bidirectional `warrior.txt` support.
- **1-Click Streaming Mod Importer**: import fighters and addons directly from `.iso`, `.chd`, `.afs`, `.pak`, `.zip`, `.7z`, `.rar`, and `.drmod` without external apps, with live 3D preview and isolated per-game pipelines (`BT3 | BT4 | BTBR`).
- **1-Tap Test in Game**: jumps straight into Training Mode (skipping Press START) with one-tap return to the Studio, interactive 7-step onboarding, and transparent 3D RGBA HUD portraits + custom HUD names.

#### Separate 3D Render Scale vs. Native HD UI/HUD (All 4 Games)
- Renders the 3D world at your chosen **3D Internal Resolution** (`0.5x` to `3x+`) while keeping **health bars, portraits, fonts, and menus crisp at Native HD**.
- Works across **Vulkan**, **OpenGL ES 3.2**, **ZeroFG 2x/3x/4x** (frame generation runs cleanly on pure 3D without smearing the HUD), and **PauseFrame**.
- Live toggle **Always render HUD & Menus in Native HD** (`ui_native_res`) enabled by default in BT3, BTBR, BT4, and BT2.

#### Complete Remaster Mode (BT3, BTBR, BT4)
- **4 Art Styles**: Original PS2, Kakarot, Sparking! ZERO, and Manga.
- **Scalable Presets & Full Manual Toggles**: Classic PS2, Remaster Light, Remaster Ultra, and Custom — 100% visual and Online-safe (zero desync).
- **Automatic HD Anime Textures (2x/4x)** with 100% priority for installed HD Texture Packs, mipmaps, and `8x/16x` anisotropic filtering.
- **Remastered Skybox**, **Living Water** (ripples, sky/Ki reflections, shore foam), **Contact Shadows / SSAO**, **16 Dynamic Ki Lights**, dedicated **Night Map Remaster**, **3D Wind Breeze**, **Max Power Storm**, **3-tier Destruction & Explosions**, surgical **Emissive Bloom**, and Mali-hardened **SGSR/CAS**.

#### 2P Local Multiplayer (All 4 Games)
- Reliable **2 independent physical controllers** support (including identical Bluetooth models labeled `#1` and `#2` and pinned by `SDL_JoystickID`) plus **Touch P1 + Physical Pad P2** mode.
- Eliminated P2-to-P1 Android key leakage (`SDLActivity` / `GameActivity`) and added live 2P Local setup directly inside the Controls screen and in-game Quick Menu.

#### New Select Screens, Sparking! ZERO Camera & Native Widescreen
- Redesigned **New Character Select** and **New Stage Select** screens (*New 3D*, *BT3 Rebuild*, *3D Cinema Stages*) toggleable back to Classic at any time.
- **Sparking! ZERO Battle Camera**, native `Screen`, `1:1`, `16:10`, `16:9`, `20:9`, `21:9`, and `32:9` aspect ratios, 100% Jetpack Compose UI, and **Start Battle-Damaged** option.

#### 4 Games, DBSBT: Versão Brasileira Beta 5 (`BTBR`) & Native CHD
- **Native `.chd` image support** in the Launcher and all 4 native engines (`BT3`, `BTBR`, `BT4`, `BT2`).
- **DBS: Budokai Tenkaichi — Versão Brasileira Beta 5 (`BTBR`)** isolated engine (`libbtbr.so`) with dedicated Online (`v=6055`), fixed PT-BR voices/audio, 253 slots, up to 10 costumes, 76 arenas with previews, UTF-16LE names, all 3 `SLBR_220.78` loading minigames, and hardened rushes/grabs.

#### Trilingual Online, Direct Boot & Anti-Cheat
- **100% Trilingual Online UI (EN / PT-BR / ES)** across all 4 engines.
- **Direct Boot Online**: launch directly into Dragon Net Online from the Launcher with the full roster unlocked for the session.
- **Mandatory deterministic Anti-Cheat** in Ranked & Public matches + hash-matched custom mod private rooms, Ranked W.O./ELO, Online Cell Games persistent HP, 8-player Lobbies, Tag Team 2v2, Spectators, CrossPlay (Android + Switch / PC), and lobby BGM with mute toggle.

#### Auto GPU Profile, Benchmark, DRS, ZeroFG 2.0 & Per-Game Drivers
- Fixed GPU tier detection (Turnip/Adreno 5xx–9xx, Mali-G52/G57/G68/G720, Xclipse, PowerVR), aligned quick presets, GPU Mini-Benchmark, live **DRS (Dynamic Resolution Scaling)** without overwriting user scale, FP16 Fast Post-FX, persistent Vulkan (`DRVKPC2`) & GL binary shader caches, `VK_ERROR_DEVICE_LOST` flight recorder, and per-game isolated Vulkan drivers (Turnip/Qualcomm Adreno & PanVK/Mali).

### Recommended GPU Settings Guide

| GPU Tier | Examples | Graphics API | 3D Scale | Native HD UI | Remaster | ZeroFG / Extras |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **High-End (Snapdragon)** | Adreno 650, 660, 730, 740, 750, 830 | Vulkan (or Turnip) | `2x` – `3x` | ON | Remaster Light or Ultra | Optional ZeroFG 2x (60/120 FPS), 16x Aniso |
| **Mid-Range / Handhelds** | Mali-G57 MC4 (RG Cube), Mali-G68, Mali-G710/G720, Adreno 640/642 | Vulkan | `1x` – `1.5x` | ON | Remaster Light | Fast Post-FX ON, optional DRS |
| **Entry-Level** | Adreno 610 (Mi A3), Adreno 619, Mali-G52, PowerVR | Auto (GLES on Adreno 610) | `0.5x` – `1x` | ON | Classic PS2 | `Auto` or `60 FPS Low-End`, Fast Post-FX ON |

---

## 🇦🇷 Español

**Dragon Rage 1.3.0** es la actualización más grande publicada para este port de Android. Reúne casi **2 meses de trabajo dedicados al DragonRage Creation Studio 3D**, junto con el motor dedicado y Online propio de **BTBR (DBSBT: Versão Brasileira Beta 5)**, el Modo Remaster Completo, la separación entre Escala 3D (`Render Scale`) y HUD/Menús en HD Nativo en los 4 motores, Multijugador Local 2P corregido, Online trilingüe con Direct Boot y Anti-Cheat, soporte `.chd` nativo y detección automática de GPU renovada.

### Nota de Transparencia y Créditos
**Dragon Rage** se construye sobre el increíble trabajo de los desarrolladores originales del proyecto base y de las descompilaciones/recompilaciones (**Tenkaichi3Decomp / Dragon Rage PC y Android upstream**, **BT4 Decomp / NauTaro**, **BT2 Recomp** y colaboradores como **z3xox**, **Regulus CiberSec**, **Androidxxt01**, **jllacchua**, **victorgonl** y **tehmufti**), además de los equipos creadores de los mods originales (**Team BT4** en *Budokai Tenkaichi 4* y el equipo de **DBSBT: Versão Brasileira**).

En este port, la integración y el motor completo de **BTBR (*DBSBT: Versão Brasileira Beta 5* + su modo Online propio)** y el **DragonRage Creation Studio 3D** (desarrollado durante ~2 meses), junto con las adaptaciones móviles de esta versión, fueron implementados y probados **totalmente en solitario por `dfdx047`**. Por eso, **estas novedades de `BTBR` y de `DragonRage Studio` todavía pueden contener errores o bugs puntuales**. Si encontrás algún problema, envianos el registro mediante **Depuración → Enviar/Guardar log** junto con tu modelo de dispositivo y GPU para solucionarlo rápido.

### Principales Novedades desde 1.2.3

#### DragonRage Creation Studio 3D (BT3, BT4 y BTBR)
- **Visor 3D Real Interactivo (Personajes y Mapas)**: animaciones esqueléticas PS2 en tiempo real, giro 360°, zoom, poses de combate (Combate, Ki, Ataque, Especial, Victoria, Daño), aura Tenkaichi real y vista previa 3D de escenarios y música (BGM).
- **Paridad Completa con Z Warriors**: 12 piezas de cuerpo, 4 capas extra, 8 proporciones, recoloreado CLUT nativo PS2 (`WC_SKIN`), atributos/Z-Items, 8 animaciones, 4 transformaciones, 3 fusiones, *Technique Lab*, voces personalizadas y soporte bidireccional para `warrior.txt`.
- **Importador de Mods en 1 Clic (Streaming Nativo)**: importá personajes y addons directamente desde `.iso`, `.chd`, `.afs`, `.pak`, `.zip`, `.7z`, `.rar` y `.drmod` sin apps externas, con vista previa 3D en vivo y carpetas aisladas por juego (`BT3 | BT4 | BTBR`).
- **Probar en el Juego en 1 Toque**: entra directo a Entrenamiento (sin pasar por Press START) con regreso al Estudio, guía interactiva inicial y retratos 3D RGBA transparentes + nombre propio en el HUD.

#### Escala 3D Separada del HUD y Menús en HD Nativo (Los 4 Juegos)
- Renderiza el mundo 3D en la **Resolución 3D interna** elegida (`0.5x` a `3x+`) mientras mantiene **barras de vida, retratos, fuentes y menús completamente nítidos en HD Nativo**.
- Funciona en **Vulkan**, **OpenGL ES 3.2**, **ZeroFG 2x/3x/4x** (sin emborronar el HUD) y **Pausa**.
- Interruptor en vivo **HUD y Menús siempre en HD Nativo** (`ui_native_res`) activado por defecto en BT3, BTBR, BT4 y BT2.

#### Modo Remaster Completo (BT3, BTBR y BT4)
- **4 Estilos de Arte**: Original PS2, Kakarot, Sparking! ZERO y Manga.
- **Presets Escalables y Control Manual Total**: Clásico PS2, Remaster Ligero, Remaster Ultra y Personalizado (100% visual y seguro en Online, sin desync).
- **Texturas HD Anime Automáticas (2x/4x)** respetando siempre al 100% los Texture Packs instalados, mipmaps y filtrado anisotrópico `8x/16x`.
- **Cielo Remasterizado**, **Agua Viva** (*Living Water*) con ondas y reflejos, **Sombras de Contacto / SSAO**, **16 Luces Dinámicas de Ki**, **Remaster Nocturno**, **Brisa 3D**, **Tormenta en Ki Máximo**, **Destrucción en 3 niveles**, **Bloom emisivo** y **SGSR/CAS** optimizado para Mali.

#### Multijugador Local 2P (Los 4 Juegos)
- Soporte estable para **2 controles físicos independientes** (incluyendo modelos Bluetooth idénticos diferenciados como `#1` y `#2` y fijados por `SDL_JoystickID`) y modo **Táctil P1 + Control Físico P2**.
- Eliminada la filtración de teclas del control P2 hacia P1 en Android y agregada configuración directa de 2P Local en Controles y en el Menú Rápido en partida.

#### Nuevas Selecciones, Cámara Sparking! ZERO y Widescreen Nativo
- **Nuevas pantallas de Selección de Personajes y Mapas** (*Nuevo 3D*, *BT3 Rebuild* y *Mapas 3D Cinema*) con opción de volver al estilo clásico.
- **Cámara Sparking! ZERO** con ángulo amplio de combate, proporciones nativas (`Pantalla`, `1:1`, `16:10`, `16:9`, `20:9`, `21:9`, `32:9`), UI 100% Jetpack Compose e inicio con **Traje Dañado**.

#### 4 Juegos, DBSBT: Versão Brasileira Beta 5 (`BTBR`) y CHD Nativo
- **Soporte nativo para imágenes `.chd`** en el Launcher y en los 4 motores (`BT3`, `BTBR`, `BT4` y `BT2`).
- **DBS: Budokai Tenkaichi — Versão Brasileira Beta 5 (`BTBR`)** en motor aislado (`libbtbr.so`) con Online propio (`v=6055`), voces PT-BR corregidas, 253 slots, hasta 10 trajes, 76 arenas con vista previa, los 3 minijuegos de carga de `SLBR_220.78` y correcciones de rushes/grabs.

#### Online Trilingüe, Direct Boot y Anti-Cheat
- **Online 100% Trilingüe (PT-BR / EN / ES)** en los 4 juegos, **Direct Boot** directo al Online con plantel 100% desbloqueado en la sesión, **Anti-Cheat determinístico obligatorio** en Clasificatoria y Públicas, salas privadas con mods verificados por hash, Clasificatoria con W.O./ELO, Juegos de Cell Online, Lobbies de 8 jugadores, Tag Team 2v2, Espectadores y CrossPlay.

#### Perfil Auto GPU, Mini-Benchmark, DRS, ZeroFG 2.0 y Drivers por Juego
- Detección automática de GPU corregida (Turnip/Adreno 5xx–9xx, Mali-G52/G57/G68/G720, Xclipse, PowerVR), Mini-Benchmark de GPU, **DRS (Resolución Dinámica)** en vivo sin sobrescribir tu escala guardada, FP16 Fast Post-FX, caché persistente de shaders Vulkan/GL y drivers Vulkan aislados por juego (Turnip/Qualcomm Adreno y PanVK/Mali).

### Guía de Configuración Recomendada por GPU

| Gama de GPU | Ejemplos | API Gráfica | Escala 3D | HUD HD Nativo | Remaster | ZeroFG / Extras |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Gama Alta (Snapdragon)** | Adreno 650, 660, 730, 740, 750, 830 | Vulkan (o Turnip) | `2x` – `3x` | Activado | Remaster Ligero o Ultra | ZeroFG 2x opcional (60/120 FPS), Aniso 16x |
| **Gama Media / Portátiles** | Mali-G57 MC4 (RG Cube), Mali-G68, Mali-G710/G720, Adreno 640/642 | Vulkan | `1x` – `1.5x` | Activado | Remaster Ligero | Fast Post-FX activado, DRS opcional |
| **Gama de Entrada** | Adreno 610 (Mi A3), Adreno 619, Mali-G52, PowerVR | Auto (GLES en Adreno 610) | `0.5x` – `1x` | Activado | Clásico PS2 | `Auto` o `60 FPS Low-End`, Fast Post-FX activado |

---

## Checksums / Verificação

```text
File:    DragonRage-1.3.0.apk
Size:    289.3 MB (303,305,365 bytes)
SHA-256: d98843db5f9c401691eb21b717be56dcfdb8e2671f8bb88ac04bffcb4077efa5
```
