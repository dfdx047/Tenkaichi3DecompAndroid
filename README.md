<p align="center">
  <img src="android/art/banner.png" alt="Dragon Rage" width="100%">
</p>

<p align="center">
  <b>Four native Dragon Ball Budokai Tenkaichi games in one Android arm64 app (BT3, DBSBT Versão Brasileira Beta 5, BT4 and BT2).</b><br>
  An Android port built upon <a href="https://github.com/z3xox/Tenkaichi3Decomp">Tenkaichi3Decomp</a>, <a href="https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp">BT4decomp</a>, and BT2 Recomp.
</p>

<p align="center">
  <b>🇺🇸 English</b> · <a href="README.pt.md">🇧🇷 Português</a> · <a href="README.es.md">🇦🇷 Español</a>
</p>

<p align="center">
  <a href="../../releases/tag/android-v1.3.0"><img alt="Release" src="https://img.shields.io/github/v/release/dfdx047/Tenkaichi3DecompAndroid?label=release&color=ff8a1f"></a>
  <a href="../../releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/dfdx047/Tenkaichi3DecompAndroid/total?label=downloads&color=2eb85c"></a>
  <a href="../../actions/workflows/android.yml"><img alt="Android build" src="https://github.com/dfdx047/Tenkaichi3DecompAndroid/actions/workflows/android.yml/badge.svg"></a>
  <img alt="Platform" src="https://img.shields.io/badge/platform-Android%2010--17%20%C2%B7%20arm64%20%C2%B7%2016KB-1e4fa8">
  <a href="https://discord.gg/6XXxT547Qx"><img alt="Discord" src="https://img.shields.io/badge/Discord-join-5865F2?logo=discord&logoColor=white"></a>
  <a href="https://www.youtube.com/@DFDX47"><img alt="YouTube" src="https://img.shields.io/badge/YouTube-@DFDX47-ff0000?logo=youtube&logoColor=white"></a>
  <a href="https://ko-fi.com/dfdx047"><img alt="Ko-fi" src="https://img.shields.io/badge/Ko--fi-support-29abe0?logo=kofi&logoColor=white"></a>
</p>

---

> [!IMPORTANT]
> **Status (v1.3.0):** Four native Budokai Tenkaichi engines in a single Android `arm64-v8a` APK (16 KB ELF page-aligned for Android 15–17). Installs cleanly over previous versions (`1.2.x` / `1.1.x` / `1.0.x` / `0.9.x` / `0.8.x`) while preserving all saves, settings, mods, texture packs, and imported discs. Full release notes: [`docs/GITHUB_RELEASE_NOTES.md`](docs/GITHUB_RELEASE_NOTES.md).

This repository distributes **no game data or copyrighted assets**. You must provide your own legally obtained disc image (`.iso` or `.chd`) on your device; nothing is downloaded or uploaded.

---

## Gallery (v1.3.0)

| 4-Game Launcher (BT3 / BT4 / BT2 / BTBR Beta 5) | DragonRage Creation Studio 3D |
| :---: | :---: |
| ![4-Game Launcher](docs/images/v1.3.0/06_launcher_4_games.png) | ![DragonRage Creation Studio 3D](docs/images/v1.3.0/01_studio_3d.png) |

| New 3D Character & Stage Select | Complete Remaster + Sparking! ZERO Camera + Native HD HUD |
| :---: | :---: |
| ![New 3D Character Select](docs/images/v1.3.0/02_new_select_sparking_cam.png) | ![Complete Remaster and Native HD HUD](docs/images/v1.3.0/03_remaster_hd_hud.png) |

| Trilingual Direct Boot Online (Dragon Net) | 3D Render Scale vs. Native HD UI/HUD Settings |
| :---: | :---: |
| ![Trilingual Online Lobby](docs/images/v1.3.0/04_online_multigame.png) | ![3D Scale and Native HD UI Settings](docs/images/v1.3.0/05_settings_hd_ui.png) |

---

## Four Native Games in One App

Dragon Rage is **not a PS2 emulator**: it runs native `arm64-v8a` code compiled from the decompilations and recompilations with modern Vulkan / OpenGL ES 3.2 rendering, low-latency audio, custom input, and online netcode.

| Game | Disc / Build Supported | Native Engine | Highlights |
| :--- | :--- | :--- | :--- |
| **Dragon Ball Z: Budokai Tenkaichi 3** | USA `SLUS-21678` (`.iso` / `.chd`) | `libbt3.so` | Dragon Net Online, Tag Team 2v2, Lua mods, Creation Studio 3D, Complete Remaster, ZeroFG |
| **Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira Beta 5 (`BTBR`)** | `SLBR-220.78` (`.iso` / `.chd`) | `libbtbr.so` | 253 character slots, up to 10 costumes, 76 arenas, PT-BR dubbing, isolated Online (`v=6055`), Creation Studio 3D, Complete Remaster |
| **Dragon Ball Z: Budokai Tenkaichi 4** | Team BT4 **Beta 14 Rev2** EN/ES (`SLUS-219.78`, `.iso` / `.chd`) | `libbt4dec.so` | Based on [BT4decomp](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp), Tenkaichi Budokai Online, CrossPlay, Creation Studio 3D, Complete Remaster |
| **Dragon Ball Z: Budokai Tenkaichi 2** | USA `SLUS-21441` (`.iso` / `.chd`) | `libbt2.so` | Fast Vulkan + `paraLLEl-GS`, Native HD UI, 2P Local Multiplayer, Online 1P vs 2P, ZeroFG |

---

## v1.3.0 Highlights

### DragonRage Creation Studio 3D (`BT3`, `BT4`, `BTBR`)
- **Real-Time 3D Character & Stage Editor:** Interactive 3D viewport with real PS2 skeletal animation, 360° orbit, pinch/trigger zoom, combat poses (*Combat*, *Ki*, *Attack*, *Special*, *Victory*, *Damage*), authentic Tenkaichi aura, and live 3D stage & BGM previews.
- **Full Visual & Moveset Customization:** 12 body parts, 4 extra layers, 8 body proportions, native PS2 CLUT recoloring, **Technique Lab** (combos, blasts, and ultimates), custom voices, transformations, fusions, and bidirectional `warrior.txt` support.
- **1-Click Streaming Mod Importer:** Import modded fighters and addons directly from `.iso`, `.chd`, `.afs`, `.pak`, `.zip`, `.7z`, `.rar`, and `.drmod` without any external extraction apps.
- **HUD Integration & Instant Testing:** Generates transparent 3D RGBA HUD portraits + custom in-battle names, and jumps straight into Training Mode with the **Test in Game** button.

### Separate 3D Render Scale vs. Native HD UI/HUD (`ui_native_res`)
- Independently scale the 3D world (`0.5x` to `3x+`) while rendering **health bars, portraits, fonts, and menus at native screen resolution** across all 4 games.
- Works seamlessly on **Vulkan**, **OpenGL ES 3.2**, **ZeroFG 2x/3x/4x** (frame generation runs purely on 3D without smearing the HUD), and **PauseFrame**.
- Lets entry-level devices run 3D at `0.5x`–`1x` for smooth FPS while keeping every menu and battle HUD element crystal clear.

### Complete Remaster Mode, Modern Camera & HUDs
- **Art Styles & Scalable Presets:** *Original PS2*, *Kakarot*, *Sparking! ZERO*, and *Manga* styles, with *Classic PS2*, *Remaster Light*, *Remaster Ultra*, and full manual toggles (100% visual and safe for Online play with zero desync).
- **Modern Graphics Features:** Automatic 2x/4x HD Anime textures (always giving 100% priority to user Texture Packs), **Living Water**, **3D Wind Breeze**, **Skybox Remaster**, **Contact Shadows / SSAO**, 16 dynamic Ki lights, dedicated Night Map Remaster, and emissive bloom.
- **Frame Generation & Smoothness:** **ZeroFG 2x/3x/4x** and **Smooth Motion 60/120 FPS** (offline).
- **Modern Camera, Selectors & HUD Styles:** **Sparking! ZERO Battle Camera**, **New 3D**, **BT3 Rebuild**, and **3D Cinema Stage** selectors, plus 3 HUD styles (*Original PS2*, *Sparking! ZERO*, and *BT3 Rebuild*).

### Full Trilingual Online (EN / PT-BR / ES)
- **Dragon Net** (isolated networks for BT3 and BTBR `v=6055`), **Tenkaichi Budokai Online** (BT4), and **PC ↔ Android / Switch CrossPlay**.
- **8-Player Lobbies**, **Tag Team 2v2**, **Ranked (Elo + W.O.)**, **Online Cell Games** (persistent HP), and **Spectators**.
- **Direct Boot Online:** One-tap launcher shortcut directly into the Online lobby with the full character roster unlocked for that session.
- **Deterministic Anti-Cheat:** Mandatory verification in Ranked and Public matches, with hash-matched custom Studio rooms available in private lobbies.

### Real 2P Local Multiplayer (All 4 Games)
- Supports **2 independent physical gamepads** (including identical Bluetooth controllers, individually listed as `#1` and `#2` and pinned by `SDL_JoystickID`) and **Touch P1 + Physical Gamepad P2** mode across BT3, BTBR, BT4, and BT2.
- Live 2P configuration available directly in both the Launcher Controls screen and the in-game Quick Menu.

### Launcher, Drivers & Performance Tooling
- **100% Jetpack Compose UI:** Responsive layouts tailored for **16:9**, **Ultrawide (20:9 / 21:9)**, and **1:1** square handhelds, with full physical controller navigation and **Touch Pro** customizable on-screen controls.
- **Per-Game Isolated Vulkan Drivers:** Load custom **Turnip / Qualcomm Adreno** (`libadrenotools`) and **PanVK / Mali** drivers independently per game, with automatic crash rollback.
- **Native ARM64 NEON Texture Pack Extractor:** Fast built-in extraction for `.zip`, `.rar`, `.7z`, and multi-part `.zip.001+.002` HD packs without external tools.
- **Auto GPU Profile, Mini-Benchmark & Live DRS:** Automatic tier detection, built-in GPU Mini-Benchmark, Dynamic Resolution Scaling (DRS) without overwriting your saved scale, and persistent Vulkan (`DRVKPC2`) / GL shader caches.

---

## Requirements, Install & Updating

### Requirements
- **Android 10 to Android 17** (`arm64-v8a`, 64-bit; 16 KB ELF page-aligned).
- **Vulkan 1.1+** or **OpenGL ES 3.2** GPU.
- Your own legally obtained `.iso` or `.chd` files for the games you wish to import.

### Installing or Updating (Keeps Saves)
1. Download `DragonRage-1.3.0.apk` from the [latest release](../../releases/latest) and install it.
2. Installing over any previous Dragon Rage version automatically preserves all **memory cards/saves, settings, mods, Studio creations, texture packs, and imported games** — no need to uninstall.
3. Open the game card you want and select your `.iso` or `.chd` file to import.

### Reporting Bugs
If you encounter a bug or crash (especially in the newly built **BTBR** port or **DragonRage Creation Studio 3D**), open **Debug → Send log / Save log** inside the app and share the log file on [Discord](https://discord.gg/6XXxT547Qx) along with your device model, GPU/driver, and game slot.

---

## Recommended Settings by CPU / GPU

Start with the **Auto (Ideal)** profile in **Graphics**. You can fine-tune further using the table below:

| Hardware Tier | Example GPUs / SoCs | Graphics API | 3D Render Scale | Native HD UI (`ui_native_res`) | Remaster | Extras |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Entry-Level** | Adreno 610 (Mi A3), Adreno 612/619, Mali-G52, PowerVR | Auto (OpenGL ES on Adreno 610) | `0.5x` – `1x` | ON | Classic PS2 | `Auto` or `60 FPS Low-End`, Fast Post-FX ON |
| **Mid-Range / Handhelds** | Mali-G57 MC4 (RG Cube), Mali-G68, Mali-G710/G720, Adreno 640/642/720 | Vulkan | `1x` – `1.5x` | ON | Remaster Light | Fast Post-FX ON, optional DRS |
| **High-End / Flagship** | Adreno 650, 660, 730, 740, 750, 830 (Snapdragon 865 / 8 Gen 2 / 8 Gen 3 / 8 Elite) | Vulkan (or Turnip) | `2x` – `3x` | ON | Remaster Light or Ultra | Optional ZeroFG 2x (60/120 FPS), 16x Aniso |

---

## Data Layout & Building from Source

All app data lives under `Android/data/com.dfdx047.dragonrage/files/` using isolated per-game slots (`gamedata/` for BT3, `btbr/` for BTBR Beta 5, `bt4/` for BT4, and `bt2/` for BT2).

```sh
sh port/tools/android_toolchain.sh     # LLVM / NDK sysroot / SDL3 toolchain (first time)
python3 port/tools/android.py          # Build libbt3.so (and libbtbr.so with BTBR target)
cd android && ./gradlew assembleRelease # Requires JDK 17+ and Android SDK (compileSdk 35)
```

---

## Credits & Acknowledgments

**Dragon Rage** exists thanks to the combined effort of upstream decompilation/recompilation authors, modding teams, contributors, and open-source maintainers:

- **[Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp)** by **z3xox** and contributors — the BT3 decompilation and native PC port that Dragon Rage is built on.
- **[BT4decomp](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp)** by **NauTaro** — the decompilation of the BT4 mod powering the Budokai Tenkaichi 4 slot.
- **BT2 Recomp** and **Regulus CiberSec** — BT2 Recomp on Android, Dragon Net Online, Tag Team on Android & Online, New Character Select, spectators, and lobbies.
- **Androidxxt01**, **jllacchua**, **victorgonl** — contributions to the PC port and Android app.
- **tehmufti & Tag Team Mod contributors** — the original Tag Team Mod.
- **Team BT4** — creators of the *Dragon Ball Z: Budokai Tenkaichi 4* mod (Beta 14 Rev2).
- **DBSBT: Versão Brasileira team** — creators of *Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira* (Beta 5).
- **dfdx047** ([GitHub](https://github.com/dfdx047) · [YouTube](https://www.youtube.com/@DFDX47) · [Discord](https://discord.gg/6XXxT547Qx) · [Ko-fi](https://ko-fi.com/dfdx047)) — Android app/launcher & port integration; **specifically developed and tested solo**: the full **BTBR (*DBSBT: Versão Brasileira Beta 5* engine + dedicated Online)** integration, the **DragonRage Creation Studio 3D** (~2 months of work), and the mobile adaptations in v1.3.0. Because `BTBR` and `DragonRage Studio` were implemented and tested by one person, please report any bugs via **Debug → Send log**.
- **Art:** **MarshallPunk** (announcer), **pluantoine** (button icons, CC BY 4.0).
- **GPU Drivers & Open-Source Libraries:** [Mr. Purple](https://github.com/MrPurple666/purple-turnip), [StevenMXZ](https://github.com/StevenMXZ/Adreno-Tools-Drivers), [K11MCH1](https://github.com/K11MCH1/AdrenoToolsDrivers), [libadrenotools](https://github.com/bylaws/libadrenotools) (BSD-2-Clause), **paraLLEl-GS**, [SDL3](https://libsdl.org) (zlib), [AMD FidelityFX Super Resolution 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR) (MIT), [Snapdragon Game Super Resolution](https://github.com/SnapdragonStudios/snapdragon-gsr) (BSD-3-Clause), [Apache Commons Compress](https://commons.apache.org/proper/commons-compress/) (Apache-2.0), and [Dear ImGui](https://github.com/ocornut/imgui) (MIT).

## How to Credit

If you fork, redistribute, or reuse code authored by **DFD (dfdx047)** from this repository, keep [LICENSE](LICENSE), [LICENSE-MIT](LICENSE-MIT), [NOTICE](NOTICE), the copyright/SPDX headers in files authored by **DFD (dfdx047)**, and the attribution in the **About** screen (AGPLv3 **Section 7(b)** additional term for DFD (dfdx047)'s contributions only — see [NOTICE](NOTICE)), crediting **DFD (dfdx047)** ([https://github.com/dfdx047/Tenkaichi3DecompAndroid](https://github.com/dfdx047/Tenkaichi3DecompAndroid)) alongside **z3xox** (`Tenkaichi3Decomp`), **Regulus CiberSec**, and all contributors.

## Licence & Legal

The PC port layer (`port/` excluding `port/third_party/`) is licensed under the [GNU Affero General Public License v3](LICENSE) (earlier commits remain under [MIT](LICENSE-MIT)). Dragon Rage is distributed under AGPL-3.0 with full source; Android launcher files (`android/`) are also offered under MIT. Third-party libraries retain their own licences.

This project is not affiliated with or endorsed by the original game developers, publishers, or rights holders. It is created for preservation, study, and interoperability and distributes no game assets. Dragon Ball and all related names belong to their respective owners. You must supply your own legally obtained copy of each game.
