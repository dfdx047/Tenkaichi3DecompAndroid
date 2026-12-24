# Dragon Rage 1.2.3

**Hotfix for DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios): definitive Story Mode crash fix (all 83 episodes including the Dragon Ball Super Saga), complete Beta 5 file-addressing audit, HD portrait buffer fixes across all menus, and full custom-grid icons.**
Installs cleanly over **1.2.2**, **1.2.1**, **1.2.0**, and earlier versions without uninstalling: all saves, settings, controls, mods, HD texture packs, and imported games stay intact.

## Fixes — DBSBT: Versão Brasileira (Beta 5 — `libbtbr.so`)
- **Dragon History (Story Mode) fully fixed (zero crash)**:
  - Fixed addressing for all **83 Beta 5 story slots** (including the **16 new Dragon Ball Super episodes** in Saga 7), porting exact offsets from `SLBR_220.78` and `BOOT/DBSP.BIN`: `.gsc` scripts (`0x1E0..0x232`), PT-BR dialogue text (`0x233..0x285`), lip-sync data (`0x286..0x2D8`), large episode images (`0x2D9..0x32B`), and PT-BR voice lines (`0x0D48`).
  - Updated per-saga episode counts (`{6, 8, 9, 10, 16, 10, 8, 16}`), saga outros (`HistOutro`), reward splitting (`HistResult`), and unlock popups (`GetWin_Setup`), with bounds checks on `charaBits`/`stageBits` in save data.
- **File-ID collision removed & HD portrait buffers expanded across all menus**:
  - Removed the legacy `0x2F9..0x398` intercept in `btbr_patches.c` that collided with Saga 4–7 episode images (`0x2FA..0x32B`).
  - All 13 portrait menus (Duel, Team, Tournaments, Survival, Ultimate Battle, Sim Dragon, Evolution Z, Data Center, Character Reference, and Selection Bar) now call `Btbr_PortraitFile()` directly with expanded `0x20000`/`0x28000` buffers for Beta 5 HD portraits up to `0x18000` bytes.
- **PT-BR character voices & full `PAK3BR4` roster icons**:
  - `PortGame_VoiceLine` now always routes to the PT-BR dubbed bank (`0xCC32`, avoiding zeroed JP slots at `0x8D4E`) with safe `PAK3BR2` bounds.
  - Unlocked roster chip icons for all 74 extra `PAK3BR4` characters in the custom character select (`port_charsel.c`) and Replay menu (`menu_za_d.c`).
- **Zero regressions in BT3, BT4 Online, or BT2**: all changes are strictly isolated behind `#ifdef DRAGONRAGE_BTBR`.

---

# Dragon Rage 1.2.2

**New 4th official slot: _Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira (Beta 5 — MaxBound Studios)_, full MPEG-2 P-frame movie decoder, Mesa Turnip driver fix (Adreno 610–830 / Android 15+), locked 30 FPS on Adreno 610, and critical touch-control fixes.**
Installs cleanly over **1.2.1**, **1.2.0**, **1.1.x**, **1.0.x**, **0.9.0**, and **0.8.x** without uninstalling: all saves, settings, controls, mods, HD texture packs, and imported games stay intact.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/launcher_picker_btbr.jpg" alt="Dragon Rage 1.2.2 launcher with 4 slots including DBS: Budokai Tenkaichi BR" width="38%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/launcher_btbr_home.jpg" alt="Dedicated DBSBT: Versão Brasileira (MaxBound Studios Beta 5) home screen" width="38%">
</p>

You need your own disc image (`.iso`) for each game:
- **Budokai Tenkaichi 3**: USA release, `SLUS-21678`.
- **Budokai Tenkaichi 4**: Team BT4's mod, **Beta 14 Rev2**, in **English or Spanish** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: USA release, `SLUS-21441`.
- **DBS: Budokai Tenkaichi — Versão Brasileira**: **MaxBound Studios** mod, **Beta 5** (`SLBR_220.78`).

---

## DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios) — Dedicated `libbtbr.so` Engine
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_press_start.jpg" alt="DBSBT Versão Brasileira Beta 5 title screen running at 60 FPS" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_charsel_new.jpg" alt="Modern character select screen running DBSBT Beta 5 at 60 FPS" width="49%">
</p>

- **New 4th fully isolated official slot (`BTBR`)**: runs in its own process (`:btbr`), dedicated native engine (`libbtbr.so`, built with `-DDRAGONRAGE_BTBR=1`), and isolated storage (`btbr/` for ISO, memory card, HD textures, mods, and settings) — **zero regressions to BT3, BT4 Online, or BT2**.
- **Native Beta 5 (`SLBR_220.78`) disc architecture support**: `BETA5-PTINFO` LCG table decoder (`BOOT/BETA5.BIN`), full 5-archive AFS routing (`PAK3BR0..4.AFS`), **253 character slots** (235 fighters), up to **10 costumes**, **134 stages**, **88 ADX BGMs**, and PT-BR dubbed voice banks.
- **Non-blocking ISO extractor & official Beta 5 verifier**: extracts `BOOT/` + `DATA/` automatically, recognizes the official Beta 5 signature (`SLBR_220.78`), and warns if a BT2/BT3/BT4 disc is selected without ever blocking installation.
- **Full Beta 5 UI, HUD & preview fixes**:
  - Full-frame title screen (`Press START`) without cropping (`TT_RES(1)` 4-background sub-pack).
  - Fixed portraits across Classic, New, and BT3 Rebuild character select, Sparking! ZERO HUD, BT3 Rebuild HUD, and Character Reference (`menu_h_b.c`).
  - Working 3D stage previews for all **134 stages** (`view_a_d.c` via `Btbr_StageFile`).
- **Generic fix for all Beta 5 Ultimates, transformations & scene objects**: remapped all **44 legacy BT3 extra objects** (`0x0D1C..0x0D47` → `-0x622`, including Goku SSJ3's Dragon Fist, Shenlong, and Dragon Balls) + **15 new Beta 5 extra objects** (`0x0726..0x0734` and `0x3224..0x325E` in `btl_obj.c` / `battle_load.c`), eliminating missing-file errors (`03355.bin`, `70003.bin`, etc.) during ultimates and cutscenes.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_story_ptbr.jpg" alt="Dragon History story mode in PT-BR running with Mesa Turnip at 60 FPS" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_battle_ssj3_poco.jpg" alt="Goku Super Saiyan 3 in MAX POWER running cleanly on Poco X6 Pro" width="49%">
</p>

## Full MPEG-2 Video Decoder (P-Frame Support)
- **Smooth opening & ending movies**: implemented full **ISO/IEC 13818-2 P-frame decoding** in `plat_mpeg2.c` (Frame + Field motion compensation, Frame + Field DCT, VLC tables B-9/B-10, and dual reference planes), fixing frozen/stuttering cutscenes in P-frame movies like `ZS3BROP.PSS` / `ZS3BRED.PSS` (verified against `ffmpeg` at **67.63 dB** average Y-PSNR).

## Touch Controls: Transformation (`R3`) & Automatic Pause Layout Switch
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_battle_poco_zfg4x.jpg" alt="Goku Super Saiyan transformed via touch R3 at 105 FPS with ZeroFG 4x and FSR1" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_pause_touch_dpad.jpg" alt="Pause menu automatically switching touch overlay to D-pad layout" width="49%">
</p>

- **Fixed touch `R3` transformation/fusion**:
  - Unlocked all extra Beta 5 forms/fusions in `BattleSide_IsCharaUsable()`.
  - Shifted default `R3` away from Android 15/16 edge-back gestures (`x = 0.935`), added `systemGestureExclusionRects` on edge buttons, and prevented accidental touch slide-off.
- **Automatic Combat ↔ Menu (D-pad) switch on Pause**: `nativePlayerTeamSize()` now detects `BATTLE_FLAG_PAUSE_MENU` live and polling interval was reduced to `150 ms` (~300 ms to switch to D-pad on pause and restore combat controls on resume).

## Mesa Turnip Drivers (Adreno 610–830 / Android 15+) & Entry-Level GPU Performance
- **Critical Mesa Turnip fix (Gen6, Gen7 & Gen8 / Adreno 830)**: fixed SDL3 Vulkan WSI initialization on Android 15+ so custom Turnip drivers load cleanly without falling back or crashing — verified on **AYN Odin 3 (Adreno 830, Turnip Gen8 V41 — 60/120 FPS)** and **Xiaomi Mi A3 (Adreno 610, Turnip Mesa 26)** across **BTBR, BT3, and BT4**.
- **Locked 30 FPS on Adreno 610 (e.g., Xiaomi Mi A3)**: Auto GPU profile for **Adreno 600–612** now defaults to **OpenGL ES 3.2 + 1x (`512×448`) + `dr_lite` + heavy effects off**, delivering locked **30.0 FPS (100%)** in real battles.
- **ZeroFG 4x + AMD FSR 1 + Snapdragon GSR + SZ Camera + Rebuild HUD**: verified on **AYN Odin 3** (**120 FPS**) and **POCO X6 Pro 5G / Mali-G615** (**105–119 FPS** at 2x + ZeroFG 4x + FSR 1).

---

# Dragon Rage 1.2.1

**Focused update for Online stability, PC ↔ Android CrossPlay (BT3 & BT4 R5.2), and critical post-1.2.0 bug fixes.**
Installs cleanly over **1.2.0**, **1.1.x**, **1.0.x**, **0.9.0**, and **0.8.x** without uninstalling: all saves, settings, controls, mods, HD texture packs, and imported games stay intact.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_crossplay_hub.jpg" alt="BT4 PC vs Android CrossPlay hub in Dragon Rage 1.2.1" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_crossplay_lobby_pc.jpg" alt="BT4 CrossPlay lobby connected to official PC R5.4 with 0 desync" width="49%">
</p>

You need your own disc image (`.iso`) for each game:
- **Budokai Tenkaichi 3**: USA release, `SLUS-21678`.
- **Budokai Tenkaichi 4**: Team BT4's mod, **Beta 14 Rev2**, in **English or Spanish** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: USA release, `SLUS-21441`.

---

## BT4 Online R5.2 & PC ↔ Android CrossPlay (PR #12 + Networking Fixes)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_tagteam_2v2.jpg" alt="BT4 Online 2v2 Tag Team synced with 0 desync" width="66%">
</p>

- **Full BT4 Android PC CrossPlay (R5.2) integration** matching the official **BT4 PC (R5.4)** protocol (`family=BT4-B14-Rev2-balance-r3.1`, `protocol=54540009`) and gameplay fingerprint — verified in real matches both PC Host × Android Guest and Android Host × PC Guest at **114% full speed** with **0 desync**.
- **Critical BT4 CrossPlay routing fix (`UPDATE_REQUIRED`)**: fixed `supabase_discovery()` on Android so CrossPlay rooms, lobbies, and queues (`X*****`) route directly to the dedicated `bt4-crossplay` service instead of the PC-only admission gateway, plus added `"members"` parsing in `json_watchers()` (8-player lobbies + spectators) and proper `"pc"` queue counting.
- **Fixed `"The matchmaking service could not be reached"` in BT4**: reordered failover priority so the live `bt4-casual` worker is tried before the offline `duckdns.org` mirror, opening Private Rooms, Quick Match, 2v2 Tag Team, and 32-player Online Tournaments in under 1 second.
- **Android 14+ Conscrypt TLS/CA certificate support**: configured `CURLOPT_CAPATH` to use `/apex/com.android.conscrypt/cacerts` (falling back to `/system/etc/security/cacerts`) in `supabase_signal.cpp` and `curl_ws_io.h`, preventing silent TLS failures on Android 14/15/16/17 devices.
- **Goku transformation sync against PC**: bundled all **56 `tbo/goku-costumes/` files** plus R5.2 assets (`bars/fill.png`, `bars/trim.png`, translations, and UI) in the APK.
- **Long translated text rendering in BT4 Online**: added automatic `cap / 2` fallback in `tbo_text.c` so long localized strings never vanish when exceeding the 4096 px texture width cap.

## BT3 Online, PC ↔ Android CrossPlay, Ranked & Ghost-Disconnect Fix
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_crossplay_online.jpg" alt="BT3 CrossPlay Android + PC rooms unlocked" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_ranked_fixed.jpg" alt="BT3 Ranked menu labels and translated help text fixed" width="49%">
</p>

- **BT3 CrossPlay (Android + PC) rooms unlocked**: removed preventive local key blocks on `Create Room` and `Join Room` (`ANDROID + PC`), enabling real matches against official **Tenkaichi3Decomp PC (v0.1.39.6)** both as Host and as Guest (**0 desync**, `delay 1`, `rollback 8`).
- **Fixed BT3 Ranked off-by-one menu labels**: corrected `label[RK_COUNT]` in `port_tbo_look.inc` where every Ranked menu entry was shifted by +1 (selecting *Search for a Rival* opened *Ranking* and hid *Update Profile*), and added instant profile retry on opening Ranked (`net_dragon.c`).
- **Fixed invisible long translated text in BT3 Ranked ("How It Works")**: added automatic `cap / 2` fallback in `port/src/gs/tbo_text.c` when `MenuText_LineMeasure()` exceeds the 4096 px texture width limit.
- **Fixed blank-1 ghost disconnect on consecutive online matches**: cleared stale `sGone`, `sGoneNote`, and `sEndedThere` in `Port_NetLeave()` and guarded `Port_NetInit()` (`port/src/gs/net.c`), preventing a second online match from ending immediately at `blank 1` with *"The other player left the match."*

## Critical Post-1.2.0 Fixes (3D Stage Crash, BT4 ISO Verifier & Online Status)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_stagesel_arena15.jpg" alt="BT3 3D Stage Select on Arena 15 (Ruined Earth) with zero crash" width="66%">
</p>

- **Fixed BT3 3D Stage Select crash (`SIGSEGV` in `EftStorm_DrawRain+0x3c`)**: added NULL pointer and camera view bounds guards in `src/battle/eft_g.c` (plus `gEftStorm = NULL` in `EftStorm_Term()`), eliminating crashes when browsing past **Arena 15 (Ruined Earth / storm & rain)**.
- **Fixed false `"Modified BT4 version detected"` warning**: fixed the BT4 EN and ES SHA-1 constants in `IsoVerifier.kt` to reference `Bt4Installer.INDEX_SHA1_EN` and `Bt4Installer.INDEX_SHA1_ES`, cleanly verifying genuine BT4 Beta 14 Rev2 ISOs (116,686 files).
- **Faster, more reliable Launcher Online Status**: `OnlineStatus.kt` now probes servers in parallel (`coroutineScope` + `async`, 4s timeout), checking active primary endpoints before the offline `duckdns.org` mirror.

---

# Dragon Rage 1.2.0

**Major quality-of-life, performance, and feature update — for all three native games (Budokai Tenkaichi 3, 4 and 2) on Android arm64.**
Installs cleanly over 1.1.x, 1.0.x, 0.9.0 and 0.8.x without uninstalling: all saves, settings, controls, mods and imported games stay intact.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/rebuild_hud_perf_bt3.jpg" alt="BT3 Rebuild HUD and Unified Draggable Performance Overlay in Dragon Rage 1.2.0" width="96%">
</p>

You need your own disc image (`.iso`) for each game:
- **Budokai Tenkaichi 3**: USA release, `SLUS-21678`.
- **Budokai Tenkaichi 4**: Team BT4's mod, **Beta 14 Rev2**, in **English or Spanish** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: USA release, `SLUS-21441`.

---

## Native ARM64 NEON HD Texture Extractor (`.rar`, `.zip`, `.zip.001 + .002`) & Delete All Button
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/textures_neon_progress.jpg" alt="Native ARM64 NEON texture extractor with crash-safe resume on BT4" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/textures_bt4_delete_all.jpg" alt="Textures screen with free storage and Delete All Textures button" width="49%">
</p>

- **New native C++ extractor (`libtexfast.so`) with ARM64 NEON + hardware IEEE 802.3 CRC32 + multi-threading**: dramatically speeds up massive HD texture pack installs on mobile (over **300 MB/s** decompression throughput on Snapdragon 865).
- **Direct native `.rar` (RAR4 & RAR5) and Split-ZIP (`.zip.001 + .zip.002`) support**: import the official **BT3 HD pack (`.rar`, 18,704 textures)** and the 2-part **BT4 pack (`BT4-HD-Light-v1.0.zip.001 + .002`, 48,739 textures)** directly inside Dragon Rage with no external unpacker needed.
- **Crash-safe automatic resume + final integrity verification**: atomic writes (`.part → rename`) ensure exiting mid-extraction never corrupts files. Re-selecting the archive skips already-valid textures (size + `DDS`/`PNG` header), repairs/extracts only missing entries, and runs a final integrity check before completing.
- **New "Delete all textures" button** right inside the **Available storage** card (BT3 & BT4), displaying total occupied space and wiping all installed packs, unfinished `.unpacking_*` folders, and temporary import cache after confirmation.
- **Streamlined Textures layout**: **Available storage** at the top → **Use texture packs** switch right below → official direct download + clear guide explaining multi-selection of `.zip.001 + .zip.002` in BT4 (removed legacy manual URL cards).

## Unified Customizable, Draggable & Theme-Synced Performance Overlay (BT3, BT4 & BT2)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/perf_overlay_bt4_synced.jpg" alt="Performance overlay synced to BT4 SSB Cyan and Violet theme" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/perf_drawer_bt4.jpg" alt="Individual Performance Overlay metric toggles inside the BT4 in-game drawer" width="49%">
</p>
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/perf_settings_bt2.jpg" alt="Global Performance Meter settings in the BT2 launcher" width="66%">
</p>

- **Fully customizable** with independent toggles for every metric: **FPS & game speed (%)**, **CPU usage (%)**, **CPU temperature (°C)**, **GPU usage (%)**, **GPU temperature (°C)**, **Battery level (%)**, and **Battery temperature (°C)**.
- **Freely draggable anywhere on screen** during gameplay (plus a 1-tap **Reset overlay position** button in both the launcher and in-game menu).
- **Real-time global multi-process sync across all 3 games (BT3, BT4 & BT2) and the Launcher**: toggling any metric or dragging the overlay in-game immediately updates the global settings shared by the launcher and all three engines.
- **Matches the active Launcher theme automatically**: adapts seamlessly to each game's **default Dark/Light theme** (BT3 Orange/Gold, BT4 SSB Cyan/Violet, BT2 Scouter Green) as well as **Android 12+ Material You** dynamic colors.

## Live Online Server Status + Global Player Count (BT3, BT4 & BT2) & CrossPlay
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/online_status_bt3.jpg" alt="Live online server status on BT3 Home" width="32%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/online_status_bt4.jpg" alt="Live online server status and player count on BT4 Home" width="32%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/online_status_bt2.jpg" alt="Live global online status on BT2 Home" width="32%">
</p>

- **Live status badge on all 3 Home screens** (green **`SERVER ONLINE`** / red **`SERVER OFFLINE`**) showing the **total global online player count** across reachable queues/rooms.
- **PC ↔ Android CrossPlay** in BT3 & BT4 with full EN/PT/ES localization, fixed 3D character-select rollback/desync crashes against PC, and **instant Dragon Net failover**.
- **Redesigned Online hubs**: updated **Tenkaichi Budokai Online (TBO)** in BT3 (Time Nest backdrop) and redesigned **BT4 Online** (Planet Vegeta + seamless Bardock loop + clean trilingual Profile screen).

## New Battle HUDs, Rebuild Character Select & Cinema Stage Select
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/hud_selector_launcher.jpg" alt="Visual HUD and Character Select style picker in the launcher" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/rebuild_charsel_costume.jpg" alt="Rebuild Character Select with Costume panel clear of the 3D fighter" width="49%">
</p>
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/stagesel_cinema.jpg" alt="Flicker-free 60 FPS Cinema Stage Select" width="66%">
</p>

- **Visual HUD style selector in the Launcher**: pick between **Original (PS2)**, **Sparking! ZERO** (angled bars with aligned character portraits), and **BT3 Rebuild** (metallic hex timer, fixed Ki scale, charge wave FX, and dedicated **SPARKING! / MAX POWER!** buildup indicator).
- **Fixed & optimized Rebuild Character Select (BT3 & BT4)**: crisp high-resolution roster icons, stable 60 FPS without crashes when browsing, and **repositioned Costume / Customization panel** so the 3D fighter model stays 100% visible while picking outfits.
- **Flicker-free Cinema / 3D Arena Stage Select**: expanded preview cache (`4 → 8` slots) completely eliminating scroll crashes and flashing/swapping stage thumbnails.
- **Sparking! ZERO battle camera**, **ZeroFG v1.3** (with **Performance / Balanced / Quality** profiles), and **Smooth Motion (3D 60/120/240 FPS interpolation)** all available side-by-side across BT3, BT4 and BT2.

## Full Mods System for BT3 & BT4 + Official `lua_scripts/` + Music Converter
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/mods_bt4_scripts.jpg" alt="Independent BT4 Mods screen with Lua Scripts guide and GitHub download button" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/drivers_top_fallback.jpg" alt="Redesigned Drivers screen with active driver at top and live fallback alert" width="49%">
</p>

- **Independent Mods tab now available in BT4 too** (right below Textures), kept completely separate from BT3, covering **Characters, Stages, Music, Lua Scripts, and Files**.
- **Official [`lua_scripts/`](https://github.com/dfdx047/Tenkaichi3DecompAndroid/tree/main/lua_scripts) repository folder + 1-tap download button** inside the **Scripts** tab, full interactive guides on every Mods screen (portrait & landscape), and fixed Android PNG loading for Lua mods.
- **Built-in audio converter (`.mp3`, `.wav`, `.m4a`, `.opus`, `.flac` → CRI ADX)** so any custom track can be installed straight from your phone without buzzing/beeping audio.

## Drivers, Direct Menu Touch, RetroAchievements & Onboarding
- **Upgraded Drivers screen**: **Active driver** and **Downloaded drivers** moved to the top, **automatic activation upon download**, and **live Fallback detection** alerting immediately if a custom GPU driver failed to load and fell back to the system driver.
- **Native touch navigation in menus** (BT3 & BT4) + top-right **Back** chip (visible only in menus, clear of controller hints).
- **RetroAchievements** (Achievements tab + golden in-game unlock banner with sound), **interactive Onboarding wizard** (Snapdragon vs Mali auto-profiling), and Android update notifications.
- **ISO integrity checker** plus GPU stability/VRAM/stencil optimizations restoring smooth performance across entry-level and Snapdragon 865 devices.

---

# Dragon Rage 1.1.0

**Largest Dragon Rage update yet — for all three native games (Budokai Tenkaichi 3, 4 and 2) on Android arm64.**
Installs cleanly over 1.0.2, 1.0.1, 1.0.0, 0.9.0 and 0.8.x without uninstalling: all saves, settings, controls and imported games stay intact.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/selector_landscape.jpg" alt="Redesigned Dragon Rage 1.1.0 diagonal game selector (landscape)" width="96%">
</p>

You need your own disc image (`.iso`) for each game:
- **Budokai Tenkaichi 3**: USA release, `SLUS-21678`.
- **Budokai Tenkaichi 4**: Team BT4's mod, **Beta 14 Rev2**, in **English or Spanish** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: USA release, `SLUS-21441`.

---

## Redesigned Game Selector, Dragon Ball Audio & Launcher Experience
- **New animated diagonal game selector** adapted for both **landscape and portrait** screens, featuring HD character art (Goku SSJ for BT3, Goku UI for BT4, Future Trunks for BT2) and a 360° **4-Star Dragon Ball** intro sweep.
  - Uses the lightweight interactive diagonal cut (**V3**) by default, with **V1 (Anime cascade)** and **V2 (Compact cards → Diagonal cuts)** triggering as **rare surprise intros** (also manually selectable in Settings).
- **Dragon Ball-inspired synthesized per-game BGM (Roland SC-55) & authentic DBZ UI SFX**:
  - **4 original seamless-loop themes with smooth crossfades**: heroic **4-Star Dragon Ball / Shenron** theme on the Selector, high-energy **PS2 J-Rock battle spirit** on BT3, **Ultra Instinct orchestral-synth epic** on BT4, and **2006 PS2 Jazz-Rock Fusion groove** on BT2.
  - **7 iconic Dragon Ball sound effects**: crisp digital **Scouter** cursor beep, Scouter target lock + **Ki burst** confirm, **Z-Vanish (Instant Transmission)** back swoosh, **Z-Dash** tab switch, **Super Saiyan electric spark** toggle, mystical **Dragon Ball chime**, and **Super Saiyan Aura / Ki ignition** launch sound.
  - Independent music & SFX volume/mute toggles, automatically pausing when launching a game or backgrounding the app.
- **Full physical controller navigation across the entire launcher** (every screen, tab, dialog and submenu of BT3, BT4 and BT2):
  - **D-Pad & Left Stick** (adjustable deadzone & smooth repeat), **L1/R1** tab switching, **START** quick-play, **SELECT** switch game, **Standard (A/✕)** or **Nintendo (B)** confirm layout, and a sleek **floating frosted-glass button hint capsule** (Auto / PlayStation / Xbox / Nintendo) that blends seamlessly with the launcher without clipping cards.
  - **Automatic**, **Touch only**, or **Controller only** modes selectable from Controls, Settings, or the quick pill on the welcome screen.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/launcher_bt3_home.jpg" alt="BT3 Home screen with live Dragon Net status" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/launcher_bt2_home.jpg" alt="BT2 Home screen in Scouter green theme" width="49%">
</p>

## Redesigned Compact In-Game Side Menu (`START + SELECT` / Back)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/ingame_drawer_bt3.jpg" alt="New compact BT3 in-game side drawer (Video and Quick Profile)" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/ingame_drawer_bt3_perf.jpg" alt="New compact BT3 in-game side drawer (Performance and ZeroFG)" width="49%">
</p>

- **Minimalist translucent side drawer** styled with each game's palette (**BT3 orange, BT4 blue, BT2 Scouter green**), occupying a sleek left strip instead of covering the entire fight — now with **full physical controller & touch navigation in automatic mode** (touching switches instantly to touch; pressing a button or moving a stick enables focus rings, `L1/R1` switches tabs, `◀/▶` adjusts sliders, and `B/○` goes back/closes).
- **Quick graphics profiles with clear active selection (`✓`) and live sync** (**Auto / Ultra Light / Balanced / Quality**) in both the launcher and in-game side drawer across all 3 games — tapping a card highlights it in the game's accent color and immediately updates resolution, renderer, and effects below (including **Motion blur** on BT3 and BT4).
- **`START + SELECT` fixed**: always opens and closes the new compact side drawer across all 3 games (legacy ImGui settings overlay trigger removed on Android).
- Expanded with all launcher options, clear subtitles, and explicit **`Restart`** badges (EN/PT/ES) where reopening is required.
- **ZeroFG (2x / 3x / 4x offline frame generation)** supported and toggleable live from the in-game drawer across **all 3 games (BT3, BT4 and BT2)**, with automatic high-refresh-rate switching and automatic disable in online play.
- **Unlock All** directly accessible from the in-game drawer across all 3 games (with instant reload prompt on BT2).

## Physical Gamepad Remapping (P1 & P2 Local Multiplayer) + Hotkeys
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/controls_gamepad.jpg" alt="Physical gamepad navigation and launcher audio settings" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/ingame_drawer_bt2.jpg" alt="Compact BT2 side drawer in Scouter green theme" width="49%">
</p>

- Full physical controller remapping for **Player 1 and Player 2** (plus P3/P4 in BT3/BT4 Tag Team) across **BT3, BT4 and BT2**, with accurate localized PS2 action names (adapted for BT2's differences), **PS2/Xbox** and **Nintendo** presets, per-player deadzone, rumble, and **live reload** without restarting.
- **Deep physical gamepad & Left Stick audit and fixes (BT3, BT4 and BT2)**: direct event delivery for composite controllers (such as Xbox / Odin 3), instant game-surface focus recovery and `START/SELECT`/hotkey release when opening or closing side overlays, `600 ms` anti-lockout input guard, automatic **Tag Team** seat reset on exit, and full **D-Pad + Left Stick** navigation across Main Menu, Tag Team, Character Select (1v1 & Team), Scouter Stage Select, Music Select, and Dragon Net Online.
- **Reliable `L1, R1, L2 & R2` physical shoulders/triggers in online & gameplay (BT3, BT4 and BT2)**: calibrated `L2/R2` trigger threshold to the XInput standard (`~12%`), combined analog axis + Android digital `L2/R2` button detection across all 3 engines (fixing dropped quick trigger taps on controllers like Odin 3 / Xbox / Bluetooth), direct physical button/trigger delivery to SDL without focus stealing, fixed `SOURCE_JOYSTICK` bitmask + instant hotplug refresh in `SDLControllerManager`, clean `L1/R1` release on side-drawer close, and automatic focus restoration after the BT2 Online room dialog.
- **Native 2-player local support in BT2**: connect two Bluetooth/USB pads or enable **Second controller** to play P1 on touch + P2 on a physical gamepad.
- **Deterministic hotkeys**: optional single-button shortcuts for **Side Menu**, **FPS Counter**, **Fast Forward (offline)**, **Touch Pad Toggle**, and **Quick Exit (double-press)**.

## BT3 — Z Warriors, Scouter Stage Select, Tag Team & Mods
- **Z Warriors (Fighter Editor + Z Warriors Online)**: create, customize, paint and battle online with custom warriors, featuring the new animated **Shin** name screen (direct touch, `Aa` key, and phone keyboard), bounce-free gamepad/touch navigation, and fixed saving for truncated-model mods (such as **Granola Mod**).
- **New Scouter Stage Select** (**1v1** and **Team Battle**): animated opening with **Scouter visor & 35 HD stage cards**, moving stage preview, spinning column, target lock-on tracker, full D-Pad/Left Stick navigation, and music list on Square (replaces the old `PortMapSel`).
- **Redesigned Tag Team Menu + 2v2 Quick Match**: always directly available in BT3's main menu, with animated arena, Goku film, tilted plaques, *CAUTION!* music, full physical controller support across every Tag Team screen, and 2v2 Quick Match queue on Dragon Net.
- **New Dragon Net server (dedicated VPS + automatic `VPS → A → B` failover)**: Quick Match, Room Codes (with automatic cross-server lookup), Lobbies, and Spectator now route through the new VPS (`dragonnetandroid.duckdns.org`) first with seamless Worker A/B failover — also reflected in the launcher's live status indicator.
- **New Ranked & Friendly server (`v6001`)**: single signed identity, **Ranked 3v3 / Best-of-3 (BO3)** series flow, **31 country flags** picker, **World Top 10** leaderboard opening directly from the hub with fixed non-overlapping layout (table + *"Your rank"* cleanly separated above the bottom legend box), animated **Raditz** screen, complete **trilingual (EN/PT/ES) descriptions** for every Dragon Net Online menu item (plus corrected Portuguese submenu labels), and redesigned profile page (`○` opens **Flag** and `□` opens **Full Ranking** with no button conflict).
- **Mod Manager 2 + Lua Script Mods** (`Mods → Scripts`) with built-in online-safe examples (`modern_camera`, `modern_hud`, `modern_look`, `skill_list`) plus **Photo/Capture mode**.

## BT4 — Redesigned 3D Character Select & Online
- **Upgraded Character Select**: crisp native-resolution menus, large disc portraits, entrance smoke, depth-grouped *View Team* formation, and closer camera.
- **Upgraded BT4 Online + dedicated VPS for friendly matches**: VPS selector with **automatic failover after 3 failures** for friendly play (keeping D20 Ranked dedicated), **Trunks** online screens, Quick Match radar, compact upper-right Ranked medal (dismissible with Cross), profile with **10 achievements**, last 10 battles & most-used fighters, rematch disconnect bug fix, and desynced Ranked matches ending without point penalty.

## BT2 — `BT2-Recomp` (`f04a804`), 21 `paraLLEl-GS` Patches & BT2 Online
- **Updated to Oric's `BT2-Recomp` (`f04a804`)** (keeping stable FPU/VU0) + **21 `paraLLEl-GS` patches** + native shaders, booting directly from the disc image with PCSX2-accurate integer IDCT movies.
- **BT2 Online on the new Friendly server (`v6001`) + synced Duel start**: unified matchmaking on the new shared server with long-polling, and both devices now launch directly into the **Duel screen in lockstep** without menu desyncs, each with its own player HUD/radar.
- **8 new BT2 options cleanly integrated into both the minimalist launcher and compact side drawer** (no overlapping legacy menus or duplicate cards): separate **Voices** volume, **Second controller** and **Button-mash beam struggles** (Square & Cross, unified inside the Physical Gamepad card), **Fast loading**, **Quick start**, **Low input lag**, **HD outline**, and **Light depth of field**.

## Performance & Weak-Device Optimization (Locked 30 FPS)
- **Automatic first-run GPU tier profile** + 1-tap quick profiles (**Auto / Ultra Light / Balanced / Quality**) across all 3 games.
- **Frame Skip removed** from launcher and in-game menus (forced off across all 3 engines to eliminate choppy pacing and input latency).
- **`0.5x` and `0.75x` internal resolution** added across BT3, BT4 and BT2 for fillrate-limited entry-level GPUs.
- **Vulkan disk pipeline cache** (`vk_pipelines.*.bin`) enabled for both BT3 and BT4 — on Xiaomi Mi A3 (Adreno 610), loads **63 cached pipelines in 42 ms**.
- **TBDR render-pass optimization (Mali/Adreno)** across BT3, BT4 and BT2 (**57.4 → 27.7 render passes** and driver time **2.26 ms → 0.95 ms** in a real 3D BT3 fight on Mi A3, locked at **30.0 fps / 100%**) + **LRU texture cache eviction** in BT3 & BT4.
- **BT2 CPU/VIF/IPU acceleration**: direct RAM access + native `memcpy` in generated code, whole V4-32 VIF1 quadword copy, and 2.4× faster IPU decoding (**21.0 ms → 18.0 ms**, -14% to -20% CPU frame time on Mi A3; Fast Loading at **151%**).
- **Auto-revert crashing custom GPU drivers**: if a custom Vulkan driver crashes before frame 0, it is automatically disabled on the next launch with a clear warning.

## Fixes & Build System
- **Scrollable error/crash log dialogs** and **fixed log export** (no longer writes empty files rejected by Discord).
- **BT3 menu touch tap support** remains active even when virtual controls are hidden.
- **Hardened CI / Release workflows (`android.yml` / `android-beta.yml`)**: release APK built separately from `-PsideBySide` (guaranteeing official `com.dfdx047.dragonrage` package ID) and mandatory verification of all **3 engines** (`libbt3.so`, `libbt4dec.so`, `libbt2.so`) + updated private engine bundles.
