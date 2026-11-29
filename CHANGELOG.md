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
