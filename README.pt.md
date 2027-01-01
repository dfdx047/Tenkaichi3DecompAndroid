<p align="center">
  <img src="android/art/banner.png" alt="Dragon Rage" width="100%">
</p>

<p align="center">
  <b>Quatro jogos nativos de Dragon Ball Budokai Tenkaichi em um único app Android arm64 (BT3, DBSBT Versão Brasileira Beta 5, BT4 e BT2).</b><br>
  Um port para Android construído sobre <a href="https://github.com/z3xox/Tenkaichi3Decomp">Tenkaichi3Decomp</a>, <a href="https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp">BT4decomp</a> e BT2 Recomp.
</p>

<p align="center">
  <a href="README.md">🇺🇸 English</a> · <b>🇧🇷 Português</b> · <a href="README.es.md">🇦🇷 Español</a>
</p>

<p align="center">
  <a href="../../releases/tag/android-v1.3.0"><img alt="Release" src="https://img.shields.io/github/v/release/dfdx047/Tenkaichi3DecompAndroid?label=release&color=ff8a1f"></a>
  <a href="../../releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/dfdx047/Tenkaichi3DecompAndroid/total?label=downloads&color=2eb85c"></a>
  <a href="../../actions/workflows/android.yml"><img alt="Android build" src="https://github.com/dfdx047/Tenkaichi3DecompAndroid/actions/workflows/android.yml/badge.svg"></a>
  <img alt="Platform" src="https://img.shields.io/badge/platform-Android%2010--17%20%C2%B7%20arm64%20%C2%B7%2016KB-1e4fa8">
  <a href="https://discord.gg/6XXxT547Qx"><img alt="Discord" src="https://img.shields.io/badge/Discord-entrar-5865F2?logo=discord&logoColor=white"></a>
  <a href="https://www.youtube.com/@DFDX47"><img alt="YouTube" src="https://img.shields.io/badge/YouTube-@DFDX47-ff0000?logo=youtube&logoColor=white"></a>
  <a href="https://ko-fi.com/dfdx047"><img alt="Ko-fi" src="https://img.shields.io/badge/Ko--fi-apoiar-29abe0?logo=kofi&logoColor=white"></a>
</p>

---

> [!IMPORTANT]
> **Status (v1.3.0):** Quatro motores nativos de Budokai Tenkaichi em um único APK Android `arm64-v8a` (alinhamento ELF 16 KB para Android 15–17). Instala por cima das versões anteriores (`1.2.x` / `1.1.x` / `1.0.x` / `0.9.x` / `0.8.x`) preservando saves, ajustes, mods, pacotes de texturas e discos importados. Notas completas da versão: [`docs/GITHUB_RELEASE_NOTES.md`](docs/GITHUB_RELEASE_NOTES.md).

Este repositório **não distribui nenhum dado do jogo nem arquivos protegidos por direitos autorais**. Você precisa da sua própria cópia legal em `.iso` ou `.chd` no aparelho; nada é baixado nem enviado.

---

## Galeria (v1.3.0)

| Launcher 4 Jogos (BT3 / BT4 / BT2 / BTBR Beta 5) | DragonRage Creation Studio 3D |
| :---: | :---: |
| ![Launcher 4 Jogos](docs/images/v1.3.0/06_launcher_4_games.png) | ![DragonRage Creation Studio 3D](docs/images/v1.3.0/01_studio_3d.png) |

| Novas Seleções 3D (Personagens e Mapas) | Remaster Completo + Câmera Sparking! ZERO + HUD HD Nativo |
| :---: | :---: |
| ![Nova Seleção 3D](docs/images/v1.3.0/02_new_select_sparking_cam.png) | ![Remaster Completo e HUD HD Nativo](docs/images/v1.3.0/03_remaster_hd_hud.png) |

| Online Trilíngue com Direct Boot (Dragon Net) | Escala 3D separada de HUD e Menus em HD Nativo |
| :---: | :---: |
| ![Online Trilíngue](docs/images/v1.3.0/04_online_multigame.png) | ![Configurações de Escala 3D e HUD HD Nativo](docs/images/v1.3.0/05_settings_hd_ui.png) |

---

## Quatro Jogos Nativos em Um Só App

O Dragon Rage **não é um emulador de PS2**: ele executa código `arm64-v8a` nativo compilado a partir das descompilações e recompilações com renderização moderna em Vulkan / OpenGL ES 3.2, áudio de baixa latência, controles customizáveis e netcode online.

| Jogo | Disco / Build Suportado | Motor Nativo | Destaques |
| :--- | :--- | :--- | :--- |
| **Dragon Ball Z: Budokai Tenkaichi 3** | USA `SLUS-21678` (`.iso` / `.chd`) | `libbt3.so` | Dragon Net Online, Tag Team 2v2, mods Lua, Creation Studio 3D, Remaster Completo, ZeroFG |
| **Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira Beta 5 (`BTBR`)** | `SLBR-220.78` (`.iso` / `.chd`) | `libbtbr.so` | 253 slots, até 10 trajes, 76 arenas, dublagem PT-BR, Online dedicado (`v=6055`), Creation Studio 3D, Remaster Completo |
| **Dragon Ball Z: Budokai Tenkaichi 4** | Team BT4 **Beta 14 Rev2** EN/ES (`SLUS-219.78`, `.iso` / `.chd`) | `libbt4dec.so` | Baseado no [BT4decomp](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp), Tenkaichi Budokai Online, CrossPlay, Creation Studio 3D, Remaster Completo |
| **Dragon Ball Z: Budokai Tenkaichi 2** | USA `SLUS-21441` (`.iso` / `.chd`) | `libbt2.so` | Vulkan Rápido + `paraLLEl-GS`, HUD em HD Nativo, Multiplayer Local 2P, Online 1P vs 2P, ZeroFG |

---

## Destaques da v1.3.0

### DragonRage Creation Studio 3D (`BT3`, `BT4`, `BTBR`)
- **Criação Visual em 3D em Tempo Real (Personagens e Mapas):** viewport 3D interativo com animação esquelética PS2 real, giro 360°, zoom por pinça/gatilhos, poses de combate (*Combate*, *Ki*, *Ataque*, *Especial*, *Vitória*, *Dano*), aura Tenkaichi autêntica e prévia 3D de mapas e BGMs.
- **Customização Completa de Visual e Golpes:** 12 peças do corpo + 4 camadas extras + 8 proporções + cores CLUT nativas de PS2, **Technique Lab** (golpes, combos e especiais), vozes customizadas, transformações, fusões e suporte bidirecional a `warrior.txt`.
- **Importador Nativo 1-Clique por Streaming:** importe personagens e mods direto de `.iso`, `.chd`, `.afs`, `.pak`, `.zip`, `.7z`, `.rar` e `.drmod` sem precisar de aplicativos externos.
- **Integração com a HUD e Teste Instantâneo:** gera retrato 3D RGBA transparente + nome próprio na HUD de batalha e entra direto no Treino pelo botão **Testar no Jogo**.

### Separação de Escala 3D (`Render Scale`) vs. Interface/HUD em HD Nativo (`ui_native_res`)
- Controle a **Resolução 3D interna** (`0.5x` a `3x+`) de forma totalmente independente enquanto **barras de vida, retratos, fontes e menus permanecem nítidos na resolução nativa da tela** nos 4 jogos.
- Compatível com **Vulkan**, **OpenGL ES 3.2**, **ZeroFG 2x/3x/4x** (interpolação roda apenas no 3D puro sem borrar a HUD) e **PauseFrame**.
- Permite jogar com 3D em `0.5x`–`1x` em celulares modestos com ótimo FPS mantendo toda a interface e textos em HD Nativo.

### Modo Remaster Completo, Câmera & HUDs Modernas
- **Estilos de Arte e Presets Escaláveis:** *Original PS2*, *Kakarot*, *Sparking! ZERO* e *Mangá*, com presets *Clássico PS2*, *Remaster Leve*, *Remaster Ultra* e controle manual completo (100% visual e seguro no Online, sem desync).
- **Recursos Visuais Avançados:** texturas HD Anime automáticas 2x/4x (dando sempre 100% de prioridade aos Texture Packs instalados), **Living Water**, **Vento 3D**, **Skybox Remaster**, **Sombras de Contato / SSAO**, 16 luzes dinâmicas de Ki, Remaster Noturno dedicado e bloom emissivo.
- **Geração de Quadros e Fluidez:** **ZeroFG 2x/3x/4x** e **Movimento Suave 60/120 FPS** (offline).
- **Câmera, Seleções e HUDs Modernas:** Câmera **Sparking! ZERO**, Seleções 3D (**Novo 3D**, **BT3 Rebuild** e **Mapas 3D Cinema**) e 3 estilos de HUD (**Original PS2**, **Sparking! ZERO** e **BT3 Rebuild**).

### Online Completo e Localizado (PT-BR / EN / ES)
- **Dragon Net** (redes isoladas para BT3 e BTBR `v=6055`), **Tenkaichi Budokai Online** (BT4) e **CrossPlay** (PC ↔ Android / Switch).
- **Lobbies de 8 jogadores**, **Tag Team 2v2**, **Ranked (Elo + W.O.)**, **Jogos de Cell Online** (vida persistente) e **Espectadores**.
- **Atalho de Boot Direto pro Online:** abre direto no menu Online a partir do Launcher com elenco 100% liberado na sessão.
- **Anti-Cheat Determinístico:** validação obrigatória na Ranqueada e em salas Públicas, com salas privadas compatíveis com criações do Estúdio verificadas por hash.

### Multiplayer Local 2P Real (Todos os 4 Jogos)
- Suporte a **2 controles físicos independentes** (inclusive modelos Bluetooth idênticos, diferenciados como `#1` e `#2` e fixados por `SDL_JoystickID`) e modo **Toque P1 + Controle Físico P2** em BT3, BTBR, BT4 e BT2.
- Configuração 2P ao vivo disponível tanto na aba Controles do Launcher quanto no Menu Rápido dentro do jogo.

### Launcher, Drivers e Ferramentas de Desempenho
- **Interface 100% Jetpack Compose:** adaptada para telas **16:9**, **Ultrawide (20:9 / 21:9)** e **1:1**, com navegação completa por controle físico e controles na tela **Toque Pro**.
- **Drivers Vulkan Isolados por Jogo:** carregue drivers **Turnip / Qualcomm Adreno** (`libadrenotools`) e **PanVK / Mali** separadamente para cada jogo, com reversão automática em caso de falha.
- **Extrator Nativo ARM64 NEON de Texture Packs HD:** descompactação integrada de `.zip`, `.rar`, `.7z` e arquivos divididos `.zip.001+.002` sem apps externos.
- **Perfil Auto de GPU, Mini-Benchmark e DRS ao Vivo:** detecção automática de tier de GPU, Mini-Benchmark embutido, Resolução Dinâmica (DRS) sem sobrescrever sua escala salva e cache persistente de shaders Vulkan (`DRVKPC2`) e GL.

---

## Requisitos, Instalação e Atualização

### Requisitos
- **Android 10 ao Android 17** (`arm64-v8a`, 64 bits; alinhamento ELF 16 KB).
- GPU com **Vulkan 1.1+** ou **OpenGL ES 3.2**.
- Suas próprias imagens `.iso` ou `.chd` obtidas legalmente dos jogos que deseja importar.

### Como Instalar ou Atualizar (Preservando Saves)
1. Baixe o `DragonRage-1.3.0.apk` na [última release](../../releases/latest) e instale normalmente.
2. Instalar por cima de qualquer versão anterior preserva automaticamente **saves/memory cards, configurações, mods, criações do Estúdio, pacotes de texturas e jogos importados** — não precisa desinstalar.
3. Abra o card do jogo desejado e selecione o arquivo `.iso` ou `.chd` para importar.

### Como Reportar Bugs
Caso encontre algum bug ou erro (especialmente no port do **BTBR** ou no **DragonRage Creation Studio 3D**), abra **Depuração → Enviar log / Salvar log** no app e envie o arquivo no [Discord](https://discord.gg/6XXxT547Qx) informando o modelo do aparelho, GPU/driver e o jogo utilizado.

---

## Tabela Recomendada de Configurações por CPU / GPU

Comece sempre pelo perfil **Auto (Ideal)** em **Gráficos**. Para ajuste fino, use a tabela abaixo:

| Categoria | Exemplos de GPU / SoC | API Gráfica | Escala 3D (`Render Scale`) | HUD HD Nativo (`ui_native_res`) | Remaster | Extras |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Entrada** | Adreno 610 (Mi A3), Adreno 612/619, Mali-G52, PowerVR | Auto (OpenGL ES no Adreno 610) | `0.5x` – `1x` | Ligado | Clássico PS2 | `Auto` ou `60 FPS Low-End`, Fast Post-FX ligado |
| **Intermediário / Portáteis** | Mali-G57 MC4 (RG Cube), Mali-G68, Mali-G710/G720, Adreno 640/642/720 | Vulkan | `1x` – `1.5x` | Ligado | Remaster Leve | Fast Post-FX ligado, DRS opcional |
| **Topo de Linha** | Adreno 650, 660, 730, 740, 750, 830 (Snapdragon 865 / 8 Gen 2 / 8 Gen 3 / 8 Elite) | Vulkan (ou Turnip) | `2x` – `3x` | Ligado | Remaster Leve ou Ultra | ZeroFG 2x opcional (60/120 FPS), Aniso 16x |

---

## Estrutura de Pastas e Compilação

Todos os arquivos ficam em `Android/data/com.dfdx047.dragonrage/files/` com slots isolados por jogo (`gamedata/` para BT3, `btbr/` para BTBR Beta 5, `bt4/` para BT4 e `bt2/` para BT2).

```sh
sh port/tools/android_toolchain.sh     # Toolchain LLVM / NDK sysroot / SDL3 (uma vez)
python3 port/tools/android.py          # Compila libbt3.so (e libbtbr.so com target BTBR)
cd android && ./gradlew assembleRelease # Requer JDK 17+ e Android SDK (compileSdk 35)
```

---

## Créditos e Agradecimentos

O **Dragon Rage** só existe graças ao trabalho conjunto dos desenvolvedores originais das descompilações/recompilações upstream, equipes de mods, colaboradores e mantenedores open-source:

- **[Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp)** por **z3xox** e colaboradores — a descompilação do BT3 e o port nativo para PC que servem de base ao projeto.
- **[BT4decomp](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp)** por **NauTaro** — a descompilação do mod BT4 que alimenta o slot do Budokai Tenkaichi 4.
- **BT2 Recomp** e **Regulus CiberSec** — BT2 Recomp no Android, Dragon Net Online, Tag Team no Android e Online, Nova Seleção de Personagens, espectadores e lobbies.
- **Androidxxt01**, **jllacchua**, **victorgonl** — contribuições ao port de PC e ao app Android.
- **tehmufti e colaboradores do Tag Team Mod** — autores do Tag Team Mod.
- **Team BT4** — criadores do mod *Dragon Ball Z: Budokai Tenkaichi 4* (Beta 14 Rev2).
- **Equipe do DBSBT: Versão Brasileira** — criadores do mod *Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira* (Beta 5).
- **dfdx047** ([GitHub](https://github.com/dfdx047) · [YouTube](https://www.youtube.com/@DFDX47) · [Discord](https://discord.gg/6XXxT547Qx) · [Ko-fi](https://ko-fi.com/dfdx047)) — app/launcher Android e integração do port; **desenvolvidos e testados inteiramente sozinho**: o motor completo e o modo Online dedicado do **BTBR (*DBSBT: Versão Brasileira Beta 5*)**, o **DragonRage Creation Studio 3D** (~2 meses de desenvolvimento) e as adaptações mobile da v1.3.0. Como `BTBR` e `DragonRage Studio` foram feitos e testados por uma única pessoa, qualquer bug pode ser reportado por **Depuração → Enviar log**.
- **Arte:** **MarshallPunk** (apresentador), **pluantoine** (ícones dos botões, CC BY 4.0).
- **Drivers GPU e Bibliotecas Open-Source:** [Mr. Purple](https://github.com/MrPurple666/purple-turnip), [StevenMXZ](https://github.com/StevenMXZ/Adreno-Tools-Drivers), [K11MCH1](https://github.com/K11MCH1/AdrenoToolsDrivers), [libadrenotools](https://github.com/bylaws/libadrenotools) (BSD-2-Clause), **paraLLEl-GS**, [SDL3](https://libsdl.org) (zlib), [AMD FidelityFX Super Resolution 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR) (MIT), [Snapdragon Game Super Resolution](https://github.com/SnapdragonStudios/snapdragon-gsr) (BSD-3-Clause), [Apache Commons Compress](https://commons.apache.org/proper/commons-compress/) (Apache-2.0) e [Dear ImGui](https://github.com/ocornut/imgui) (MIT).

## Licença e Aviso Legal

O código do port de PC (`port/` exceto `port/third_party/`) é licenciado sob a [GNU Affero General Public License v3](LICENSE) (commits anteriores permanecem sob [MIT](LICENSE-MIT)). O Dragon Rage é distribuído sob AGPL-3.0 com código-fonte completo; os arquivos próprios do launcher Android (`android/`) também são oferecidos sob MIT. Bibliotecas de terceiros mantêm suas licenças originais.

Este projeto não possui afiliação nem endosso dos desenvolvedores, publicadores ou detentores dos direitos originais dos jogos. Existe para fins de preservação, estudo e interoperabilidade, e não distribui nenhum asset de jogo. Dragon Ball e todos os nomes relacionados pertencem aos seus respectivos proprietários. É necessária a sua própria cópia legal de cada jogo.

## Como dar crédito

Se você fizer fork, redistribuir ou reutilizar código escrito por **DFD (dfdx047)** neste repositório, mantenha [LICENSE](LICENSE), [LICENSE-MIT](LICENSE-MIT), [NOTICE](NOTICE), os cabeçalhos de copyright/SPDX nos arquivos de autoria de **DFD (dfdx047)** e a atribuição na tela **Sobre** do app (termo adicional da **Seção 7(b)** da AGPLv3 apenas para a parte de DFD (dfdx047) — veja [NOTICE](NOTICE)), creditando **DFD (dfdx047)** ([https://github.com/dfdx047/Tenkaichi3DecompAndroid](https://github.com/dfdx047/Tenkaichi3DecompAndroid)) junto a **z3xox** (`Tenkaichi3Decomp`), **Regulus CiberSec** e todos os contribuidores.
