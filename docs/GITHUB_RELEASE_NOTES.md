# Dragon Rage 1.3.0

**APK:** `DragonRage-1.3.0.apk` (289.3 MB)  
**Version Code:** `10300` (`arm64-v8a`, 16 KB ELF page-aligned for Android 15+)  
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

O **Dragon Rage 1.3.0** é a maior atualização já lançada para o projeto. Foram quase **2 meses dedicados principalmente ao Estúdio de Criação 3D**, somados ao Modo Remaster Completo, separação de Resolução 3D vs. HUD/Menus em HD Nativo, Multiplayer Local 2P, suporte completo aos 4 jogos (incluindo DBS: Budokai Tenkaichi BR Beta 5), Online trilíngue com Direct Boot e Anti-Cheat, e uma nova camada de otimização automática de GPU.

### Nota de Transparência (Desenvolvedor Solo)
O Dragon Rage é desenvolvido por uma única pessoa. Como a versão 1.3.0 altera profundamente o launcher, o Estúdio 3D e os 4 motores nativos (`BT3`, `BTBR`, `BT4` e `BT2`), ainda podem existir bugs pontuais ou comportamentos específicos em certas GPUs/aparelhos. Caso encontre algum problema, reporte informando o modelo do aparelho, a GPU/driver, o jogo e como reproduzir para que possa ser corrigido nas próximas atualizações.

### Principais Novidades desde a 1.2.3

#### Estúdio de Criação 3D (BT3, BT4 e BTBR)
- **Visualização 3D Real Interativa (Personagens e Mapas)**: renderização em tempo real com animação esquelética PS2, rotação 360°, zoom/pinça, poses de combate (Combate, Ki, Ataque, Especial, Vitória, Dano), aura Tenkaichi real e prévia 3D de cenários e músicas (BGM).
- **Paridade Completa com Z Warriors**: edição de 12 peças de corpo, 4 camadas extras, 8 proporções, recoloração CLUT nativa de PS2 (`WC_SKIN`), atributos, Z-Items, 8 animações, 4 transformações, 3 fusões, Laboratório de Técnicas e suporte bidirecional a `warrior.txt`.
- **Importador de Mods em 1 Clique**: importe personagens e addons diretamente de arquivos `ISO`, `CHD`, `AFS`, `PAK`, `ZIP`, `7Z` e `RAR` com prévia 3D ao vivo e pipeline isolado por jogo (`BT3 | BT4 | BTBR`).
- **Testar no Jogo em 1 Toque**: inicia direto no Modo Treino (sem passar pela tela Press START) e permite voltar ao Estúdio em seguida.
- **Esfera Guia (Onboarding Interativo)** e acesso direto via deslize ou `L1/R1` na tela inicial dos 4 jogos.
- **Retratos de HUD transparentes** (PNG/JPG com canal alfa sincronizados com a luta).

#### Resolução 3D Separada do HUD e Menus em HD Nativo (Todos os 4 Jogos)
- Nova arquitetura de renderização que separa a **Resolução 3D interna** (`0.5x` a `3x+`) da camada de **HUD, barras de vida, retratos, fontes e menus em HD Nativo**.
- Funciona em **Vulkan**, **OpenGL ES 3.2**, **ZeroFG 2x/3x/4x** (interpolação roda apenas no 3D puro sem borrar a HUD) e **PauseFrame**.
- Opção ao vivo **HUD e Menus sempre em HD Nativo** ativada por padrão em BT3, BTBR, BT4 e BT2.

#### Modo Remaster Completo (BT3, BTBR e BT4)
- **4 Estilos de Arte**: Original PS2, Kakarot, Sparking! ZERO e Mangá.
- **Presets Escaláveis + Controle Manual Total**: Clássico PS2, Remaster Leve, Remaster Ultra e Personalizado (100% visual e seguro no Online, sem desync).
- **Texturas HD Anime Automáticas (2x / 4x)** com 100% de prioridade para Texture Packs instalados pelo usuário, além de Mipmaps e Filtragem Anisotrópica `8x/16x`.
- **Skybox Remasterizado** (debanding, horizonte atmosférico, nuvens, sol, luar e estrelas), **Água Viva** (ondulações, reflexo de céu/Ki e espuma), **Sombras de Contato / SSAO**, **16 Luzes Dinâmicas de Ki**, **Remaster Noturno dedicado**, **Brisa de Vento 3D**, **Tempestade no Ki Máximo**, **Destruição e Explosões em 3 níveis**, **Bloom emissivo** e **SGSR/CAS** endurecido para Mali.

#### Multiplayer Local 2P (Todos os 4 Jogos)
- Suporte real a **2 controles físicos** (inclusive controles idênticos, agora identificados separadamente como `#1` e `#2` e fixados por `SDL_JoystickID`) e modo **Toque P1 + Controle P2**.
- Eliminado o vazamento de teclas do controle P2 para o P1 no Android (`SDLActivity` / `GameActivity`) e adicionada configuração rápida de 2P Local diretamente no menu de Controles do Launcher e do Menu Rápido em jogo.

#### Novas Seleções, Câmera Sparking! ZERO e Widescreen Nativo
- **Novas telas de Seleção de Personagens e Mapas** com alternância livre para o estilo clássico.
- **Câmera Sparking! ZERO**: câmera ampla de batalha preservando lock-on e ataques especiais.
- **Widescreen e Proporções Nativas**: `Tela`, `1:1`, `16:10`, `16:9`, `20:9`, `21:9` e `32:9` com UI Compose 100% adaptada.
- Opção **Iniciar com Traje Danificado** desde o primeiro frame em BT3, BT4 e BTBR.

#### 4 Jogos, DBS: Budokai Tenkaichi BR Beta 5 e CHD Nativo
- **Suporte nativo a imagens CHD** no Launcher e nos 4 motores (`BT3`, `BTBR`, `BT4` e `BT2`).
- **DBS: Budokai Tenkaichi BR Beta 5 (MaxBound Studios)** com motor dedicado (`libbtbr.so`), áudios/vozes PT-BR corrigidos, 253 personagens, 10 trajes, 76 cenários com prévia, nomes UTF-16LE, os 3 minigames de loading da `SLBR_220.78` (doces do Buu, Goku na Nuvem Voadora e Kuririn entregando leite) e blindagem de rushes/grabs.

#### Online Trilíngue, Direct Boot e Anti-Cheat
- **Localização Online 100% trilíngue (PT-BR / EN / ES)** unificada nos 4 jogos.
- **Direct Boot Online**: botão `Jogar Online · Dragon Net` na tela inicial entra direto no menu Online.
- **Anti-Cheat obrigatório** em partidas Ranqueadas e Públicas + salas privadas com opção de mods validados por hash.
- **Ranqueada com W.O. / ELO**, **Jogos de Cell Online** com vida persistente, **Tag Team Online**, **Crossplay** (Android + Switch / PC) e música instrumental de lobby com opção de silenciar.

#### GPU Auto, Mini-Benchmark, DRS, ZeroFG 2.0 e Drivers por Jogo
- **Detecção automática de GPU corrigida** (Turnip/Adreno 5xx-9xx, Mali-G52/G57/G68/G720, Xclipse, PowerVR) e perfis rápidos alinhados (`Auto`, `60 FPS Low-End`, `Ultra Leve`, `Equilibrado`, `Qualidade`).
- **Mini-Benchmark de GPU**, **DRS (Resolução Dinâmica)** ao vivo sem sobrescrever a escala salva pelo usuário, **FP16 Fast Post-FX**, **Cache binário de shaders (Vulkan DRVKPC2 + GL)**, **Flight Recorder** para diagnóstico de `VK_ERROR_DEVICE_LOST` e **Drivers Vulkan customizados por jogo**.

### Guia de Configurações Recomendadas por GPU

| Categoria de GPU | Exemplos | API | Escala 3D | HUD HD Nativo | Remaster | ZeroFG / Extras |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Topo de linha (Snapdragon)** | Adreno 650, 660, 730, 740, 750, 830 | Vulkan (ou Turnip) | `2x` a `3x` | Ligado | Remaster Leve ou Ultra | ZeroFG 2x opcional (60/120 FPS), Aniso 16x |
| **Intermediário / Portáteis** | Mali-G57 MC4 (RG Cube), Mali-G68, Mali-G710/G720, Adreno 640/642 | Vulkan | `1x` a `1.5x` | Ligado | Remaster Leve | Fast Post-FX ligado, DRS opcional |
| **Entrada / Baixo consumo** | Adreno 610 (Mi A3), Adreno 619, Mali-G52, PowerVR | Auto (GLES no Adreno 610) | `0.75x` a `1x` | Ligado | Clássico PS2 | Perfil `Auto` ou `60 FPS Low-End`, Fast Post-FX ligado |

> **Dica:** Comece sempre pelo perfil **Auto (Ideal)** na aba Gráficos. Em aparelhos mais fracos, baixar a **Resolução 3D interna** para `0.75x` libera bastante FPS enquanto a opção **HUD e Menus sempre em HD Nativo** mantém textos, retratos e barras perfeitamente nítidos.

---

## 🇺🇸 English

**Dragon Rage 1.3.0** is the biggest release in the project's history. It brings nearly **2 months of work focused on the 3D Creation Studio**, alongside the Complete Remaster Mode, separate 3D Render Scale vs. Native HD UI/HUD across all 4 engines, fixed 2P Local Multiplayer, full DBS: Budokai Tenkaichi BR Beta 5 support, trilingual Online with Direct Boot & Anti-Cheat, native CHD support, and overhauled automatic GPU tuning.

### Solo Developer Transparency Note
Dragon Rage is built and maintained by a solo developer. Because 1.3.0 touches almost the entire launcher, the 3D Studio, and all 4 native engines (`BT3`, `BTBR`, `BT4`, `BT2`), edge-case bugs or GPU-specific quirks may still exist. Please test and report issues with your device model, GPU/driver, game slot, and reproduction steps so they can be fixed quickly.

### Major Highlights Since 1.2.3

#### 3D Creation Studio (BT3, BT4, BTBR)
- **Real Interactive 3D Viewport (Characters & Stages)**: real-time PS2 skeletal animations, 360° orbit, zoom, combat poses (Combat, Ki, Attack, Special, Victory, Damage), authentic Tenkaichi aura, and live 3D stage & BGM preview.
- **Full Z Warriors Parity**: 12 body parts, 4 extra layers, 8 body proportions, native PS2 CLUT (`WC_SKIN`) recoloring, stats/Z-Items, 8 animations, 4 transformations, 3 fusions, full Technique Lab, and bidirectional `warrior.txt` support.
- **1-Click Mod Importer**: import modded fighters/addons directly from `ISO`, `CHD`, `AFS`, `PAK`, `ZIP`, `7Z`, and `RAR` with live 3D preview and isolated per-game pipelines (`BT3 | BT4 | BTBR`).
- **1-Tap Test in Game**: jumps straight into Training Mode (skipping Press START) with one-tap return to the Studio, plus interactive 7-step onboarding and transparent PNG/JPG HUD portraits.

#### Separate 3D Render Scale vs. Native HD UI/HUD (All 4 Games)
- Renders the 3D world at your chosen **3D Internal Resolution** (`0.5x` to `3x+`) while keeping **health bars, portraits, fonts, and menus crisp at Native HD**.
- Works across **Vulkan**, **OpenGL ES 3.2**, **ZeroFG 2x/3x/4x** (frame generation runs cleanly on pure 3D without smearing the HUD), and **PauseFrame**.
- Live toggle **Always render HUD & Menus in Native HD** enabled by default in BT3, BTBR, BT4, and BT2.

#### Complete Remaster Mode (BT3, BTBR, BT4)
- **4 Art Styles**: Original PS2, Kakarot, Sparking! ZERO, and Manga.
- **Scalable Presets & Full Manual Toggles**: Classic PS2, Remaster Light, Remaster Ultra, and Custom — 100% visual and Online-safe (zero desync).
- **Automatic HD Anime Textures (2x/4x)** with 100% priority for installed HD Texture Packs, mipmaps, and `8x/16x` anisotropic filtering.
- **Remastered Skybox** (debanding, atmospheric horizon, clouds, sun/moon/stars), **Living Water** (ripples, sky/Ki reflections, shore foam), **Contact Shadows / SSAO**, **16 Dynamic Ki Lights**, dedicated **Night Map Remaster**, **3D Wind Breeze**, **Max Power Storm**, **3-tier Destruction & Explosions**, surgical **Emissive Bloom**, and Mali-hardened **SGSR/CAS**.

#### 2P Local Multiplayer (All 4 Games)
- Reliable **2 physical controllers** support (including identical controllers labeled `#1` and `#2` and pinned by `SDL_JoystickID`) plus **Touch P1 + Physical Pad P2** mode.
- Eliminated P2-to-P1 Android key leakage (`SDLActivity` / `GameActivity`) and added live 2P Local setup directly inside the Controls screen and in-game Quick Menu.

#### New Select Screens, Sparking! ZERO Camera & Native Widescreen
- Redesigned **New Character Select** and **New Stage Select** screens (toggleable back to Classic at any time).
- **Sparking! ZERO Battle Camera** for wide arena visibility while preserving lock-on and specials.
- Native `Screen`, `1:1`, `16:10`, `16:9`, `20:9`, `21:9`, and `32:9` aspect ratios, 100% Compose Android UI, and **Start Battle-Damaged** option.

#### 4 Games, DBS: Budokai Tenkaichi BR Beta 5 & Native CHD
- **Native CHD image support** in the Launcher and all 4 native engines (`BT3`, `BTBR`, `BT4`, `BT2`).
- **DBS: Budokai Tenkaichi BR Beta 5 (MaxBound Studios)** isolated engine (`libbtbr.so`) with fixed PT-BR voices/audio, 253 characters, 10 costumes, 76 stage previews, UTF-16LE names, all 3 `SLBR_220.78` loading minigames, and hardened rushes/grabs.

#### Trilingual Online, Direct Boot & Anti-Cheat
- **100% Trilingual Online UI (EN / PT-BR / ES)** across all 4 engines.
- **Direct Boot Online**: launch directly into Dragon Net Online from the Launcher home screen.
- **Mandatory Ranked & Public Anti-Cheat** + hash-matched custom mod private rooms, Ranked W.O./ELO, Online Cell Games persistent HP, Tag Team Online, Crossplay (Android + Switch / PC), and lobby BGM with mute toggle.

#### Auto GPU Profile, Benchmark, DRS, ZeroFG 2.0 & Per-Game Drivers
- Fixed GPU tier detection (Turnip/Adreno 5xx–9xx, Mali-G52/G57/G68/G720, Xclipse, PowerVR), aligned quick presets, GPU Mini-Benchmark, live **DRS (Dynamic Resolution Scaling)** without overwriting user scale, FP16 Fast Post-FX, persistent Vulkan (`DRVKPC2`) & GL binary shader caches, `VK_ERROR_DEVICE_LOST` flight recorder, and per-game custom GPU drivers.

### Recommended GPU Settings Guide

| GPU Tier | Examples | Graphics API | 3D Scale | Native HD UI | Remaster | ZeroFG / Extras |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **High-End (Snapdragon)** | Adreno 650, 660, 730, 740, 750, 830 | Vulkan (or Turnip) | `2x` – `3x` | ON | Remaster Light or Ultra | Optional ZeroFG 2x (60/120 FPS), 16x Aniso |
| **Mid-Range / Handhelds** | Mali-G57 MC4 (RG Cube), Mali-G68, Mali-G710/G720, Adreno 640/642 | Vulkan | `1x` – `1.5x` | ON | Remaster Light | Fast Post-FX ON, optional DRS |
| **Entry-Level** | Adreno 610 (Mi A3), Adreno 619, Mali-G52, PowerVR | Auto (GLES on Adreno 610) | `0.75x` – `1x` | ON | Classic PS2 | `Auto` or `60 FPS Low-End`, Fast Post-FX ON |

---

## 🇦🇷 Español

**Dragon Rage 1.3.0** es la actualización más grande en la historia del proyecto. Reúne casi **2 meses de trabajo dedicados al Estudio de Creación 3D**, junto con el Modo Remaster Completo, separación entre Escala 3D y HUD/Menús en HD Nativo en los 4 motores, Multijugador Local 2P corregido, soporte completo para DBS: Budokai Tenkaichi BR Beta 5, Online trilingüe con Direct Boot y Anti-Cheat, soporte CHD nativo y detección automática de GPU renovada.

### Nota de Transparencia (Desarrollador en Solitario)
Dragon Rage es desarrollado por una sola persona. Como la versión 1.3.0 renueva gran parte del launcher, el Estudio 3D y los 4 motores nativos (`BT3`, `BTBR`, `BT4` y `BT2`), todavía pueden aparecer errores puntuales o detalles específicos según el dispositivo o la GPU. Si encontrás algún problema, reportalo con el modelo de tu equipo, GPU/driver, juego y pasos para reproducirlo para poder corregirlo rápido.

### Principales Novedades desde 1.2.3

#### Estudio de Creación 3D (BT3, BT4 y BTBR)
- **Visor 3D Real Interactivo (Personajes y Mapas)**: animaciones esqueléticas PS2 en tiempo real, giro 360°, zoom, poses de combate (Combate, Ki, Ataque, Especial, Victoria, Daño), aura Tenkaichi real y vista previa 3D de escenarios y música (BGM).
- **Paridad Completa con Z Warriors**: 12 piezas de cuerpo, 4 capas extra, 8 proporciones, recoloreado CLUT nativo PS2 (`WC_SKIN`), atributos/Z-Items, 8 animaciones, 4 transformaciones, 3 fusiones, Laboratorio de Técnicas y soporte bidireccional para `warrior.txt`.
- **Importador de Mods en 1 Clic**: importá personajes y addons directamente desde `ISO`, `CHD`, `AFS`, `PAK`, `ZIP`, `7Z` y `RAR` con vista previa 3D en vivo y carpetas aisladas por juego (`BT3 | BT4 | BTBR`).
- **Probar en el Juego en 1 Toque**: entra directo a Entrenamiento (sin pasar por Press START) con regreso al Estudio, guía interactiva inicial y retratos transparentes en el HUD.

#### Escala 3D Separada del HUD y Menús en HD Nativo (Los 4 Juegos)
- Renderiza el mundo 3D en la **Resolución 3D interna** elegida (`0.5x` a `3x+`) mientras mantiene **barras de vida, retratos, fuentes y menús completamente nítidos en HD Nativo**.
- Funciona en **Vulkan**, **OpenGL ES 3.2**, **ZeroFG 2x/3x/4x** (sin emborronar el HUD) y **Pausa**.
- Interruptor en vivo **HUD y Menús siempre en HD Nativo** activado por defecto en BT3, BTBR, BT4 y BT2.

#### Modo Remaster Completo (BT3, BTBR y BT4)
- **4 Estilos de Arte**: Original PS2, Kakarot, Sparking! ZERO y Manga.
- **Presets Escalables y Control Manual Total**: Clásico PS2, Remaster Ligero, Remaster Ultra y Personalizado (100% visual y seguro en Online, sin desync).
- **Texturas HD Anime Automáticas (2x/4x)** respetando siempre al 100% los Texture Packs instalados, mipmaps y filtrado anisotrópico `8x/16x`.
- **Cielo Remasterizado**, **Agua Viva** con ondas y reflejos, **Sombras de Contacto / SSAO**, **16 Luces Dinámicas de Ki**, **Remaster Nocturno**, **Brisa 3D**, **Tormenta en Ki Máximo**, **Destrucción en 3 niveles**, **Bloom emisivo** y **SGSR/CAS** optimizado para Mali.

#### Multijugador Local 2P (Los 4 Juegos)
- Soporte estable para **2 controles físicos** (incluyendo controles idénticos diferenciados como `#1` y `#2` y fijados por `SDL_JoystickID`) y modo **Táctil P1 + Control P2**.
- Eliminada la filtración de teclas del control P2 hacia P1 en Android y agregada configuración directa de 2P Local en Controles y en el Menú Rápido en partida.

#### Nuevas Selecciones, Cámara Sparking! ZERO y Widescreen Nativo
- **Nuevas pantallas de Selección de Personajes y Mapas** (con opción de volver al estilo clásico).
- **Cámara Sparking! ZERO** con ángulo amplio de combate, proporciones nativas (`Pantalla`, `1:1`, `16:10`, `16:9`, `20:9`, `21:9`, `32:9`) e inicio con **Traje Dañado**.

#### 4 Juegos, DBS: Budokai Tenkaichi BR Beta 5 y CHD Nativo
- **Soporte nativo para imágenes CHD** en el Launcher y en los 4 motores (`BT3`, `BTBR`, `BT4` y `BT2`).
- **DBS: Budokai Tenkaichi BR Beta 5 (MaxBound Studios)** en motor aislado (`libbtbr.so`) con voces PT-BR corregidas, 253 personajes, 10 trajes, 76 escenarios con vista previa, los 3 minijuegos de carga de `SLBR_220.78` y correcciones de rushes/grabs.

#### Online Trilingüe, Direct Boot y Anti-Cheat
- **Online 100% Trilingüe (PT-BR / EN / ES)** en los 4 juegos, **Direct Boot** directo desde el inicio, **Anti-Cheat obligatorio** en Clasificatoria y Públicas, salas privadas con mods verificados por hash, Clasificatoria con W.O./ELO, Juegos de Cell Online, Tag Team Online y Crossplay.

#### Perfil Auto GPU, Mini-Benchmark, DRS, ZeroFG 2.0 y Drivers por Juego
- Detección automática de GPU corregida (Turnip/Adreno 5xx–9xx, Mali-G52/G57/G68/G720, Xclipse, PowerVR), Mini-Benchmark de GPU, **DRS (Resolución Dinámica)** en vivo sin sobrescribir tu escala guardada, FP16 Fast Post-FX, caché persistente de shaders Vulkan/GL y drivers Vulkan custom por juego.

### Guía de Configuración Recomendada por GPU

| Gama de GPU | Ejemplos | API Gráfica | Escala 3D | HUD HD Nativo | Remaster | ZeroFG / Extras |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Gama Alta (Snapdragon)** | Adreno 650, 660, 730, 740, 750, 830 | Vulkan (o Turnip) | `2x` – `3x` | Activado | Remaster Ligero o Ultra | ZeroFG 2x opcional (60/120 FPS), Aniso 16x |
| **Gama Media / Portátiles** | Mali-G57 MC4 (RG Cube), Mali-G68, Mali-G710/G720, Adreno 640/642 | Vulkan | `1x` – `1.5x` | Activado | Remaster Ligero | Fast Post-FX activado, DRS opcional |
| **Gama de Entrada** | Adreno 610 (Mi A3), Adreno 619, Mali-G52, PowerVR | Auto (GLES en Adreno 610) | `0.75x` – `1x` | Activado | Clásico PS2 | `Auto` o `60 FPS Low-End`, Fast Post-FX activado |

---

## Checksums / Verificação

```text
File:    DragonRage-1.3.0.apk
Size:    289.3 MB (303,305,365 bytes)
SHA-256: d98843db5f9c401691eb21b717be56dcfdb8e2671f8bb88ac04bffcb4077efa5
```
