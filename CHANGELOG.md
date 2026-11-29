# Dragon Rage 1.1.0

**Major update for all three native games (Budokai Tenkaichi 3, 4 and 2) on Android arm64.**
Installs cleanly over 1.0.2, 1.0.1 and 1.0.0 without uninstalling: all saves, settings, controls and imported games stay.

You need your own disc image (`.iso`) for each game:
- **Budokai Tenkaichi 3**: USA release, `SLUS-21678`.
- **Budokai Tenkaichi 4**: Team BT4's mod, **Beta 14 Rev2**, in **English or Spanish** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: USA release, `SLUS-21441`.

## Redesigned Game Selector & Launcher Experience
- **New animated diagonal game selector** adapted for both **landscape and portrait** screens, featuring high-res character art (Goku SSJ for BT3, Goku UI for BT4, Future Trunks for BT2) and the **4-Star Dragon Ball 360° intro sweep**.
  - Default uses the lightweight interactive diagonal cut (**V3**), with **V1 (Anime cascade)** and **V2 (Compact cards morphing into diagonal cuts)** triggering as rare surprise intros (also selectable manually in Settings).
- **Subtle minimalist ambient music & UI SFX per game**: unique original themes for the Game Selector, BT3, BT4 (Ultra Instinct aura) and BT2 (classic 2000s Trunks fusion groove) with smooth crossfades, crisp low-latency SFX, independent volume/mute sliders, and automatic pause when launching a game.
- **Full physical controller navigation across the entire launcher** (every screen, tab, dialog and submenu of BT3, BT4 and BT2):
  - **D-Pad & Left Stick** (with configurable deadzone & smooth repeat), **L1/R1** tab switching, **START** quick-play, **SELECT** switch game, **Standard (A/✕)** or **Nintendo (B)** confirm/back layout, and a sleek auto-hiding **controller hint bar**.
  - Choose between **Automatic**, **Touch only**, or **Controller only** right from Controls, Settings, or the quick pill on the welcome screen.

## Redesigned Compact In-Game Side Menu (`START + SELECT` / Back)
- Minimalist themed side drawer for **BT3, BT4 and BT2** occupying a compact left strip instead of covering the whole screen.
- **`START + SELECT` fixed**: now always opens/closes the new compact side drawer across all 3 games (legacy ImGui settings overlay trigger removed on Android).
- Expanded with all launcher options, clear subtitles, and explicit **Restart** badges (EN/PT/ES) for options that require reopening the game.
- **ZeroFG (2x / 3x / 4x offline frame generation)** now supported and toggleable in-game across **all 3 games (BT3, BT4 and BT2)**.
- **Unlock All** directly accessible from the in-game overlay across all 3 games.

## Physical Gamepad Remapping (P1 & P2 Local Multiplayer) + Hotkeys
- Full physical controller remapping for **Player 1 and Player 2** (plus P3/P4 on BT3/BT4 Tag Team) across **BT3, BT4 and BT2**, with accurate localized PS2 control hints (adapted for BT2's differences), **PS2/Xbox** and **Nintendo** presets, deadzones, vibration, and live remapping inside the game without restarting.
- **BT2 native 2-player local support**: connecting a second Bluetooth/USB controller automatically enables DualShock 2 Port 2.
- **Deterministic hotkeys**: bind optional single-button shortcuts for Side Menu, FPS Counter, Fast Forward (offline), Touch Pad Toggle, and Quick Exit (double-press).

## Performance & Weak-Device Optimization (Target 30 FPS Stable)
- **Automatic GPU tier configuration on first launch** + one-tap quick profiles (**Auto / Ultra Light / Balanced / Quality**) across all 3 games so entry-level chips (such as Snapdragon 665 / Adreno 610 and Mali GPUs) hit stable 30 FPS out of the box.
- **Frame Skip removed** from launcher and in-game menus (forced off across all 3 engines to eliminate choppy pacing and input lag).
- **0.5x and 0.75x internal resolution** added across BT3, BT4 and BT2 for fillrate-limited entry-level GPUs.
- **Vulkan disk pipeline cache** (`vk_pipelines.*.bin`) enabled for both BT3 and BT4, drastically reducing shader compile stutters and startup times.
- **TBDR render-pass optimization** across BT3, BT4 and BT2 (avoids closing Vulkan render passes on skipped DATE/aux/table passes) + **LRU texture cache eviction** in BT3 and BT4.
- **BT2 CPU/VIF/IPU acceleration**: direct RAM access + native `memcpy` in generated code, whole V4-32 quadword VIF1 copy, and 2.4× faster IPU video decoding (-14% to -20% CPU frame time measured on Mi A3).
- **Auto-revert crashing custom GPU drivers**: if a custom Vulkan driver crashes before frame 0, it is automatically disabled on the next launch with a clear warning.

## New Modes, Fixes & Online (Full 1.0.2-Regulus Integration)
- **Z Warriors in BT3 (Fighter Editor + Z Warriors Online)**: create, customize, paint and battle online with custom warriors, including the new animated Shin name screen (direct touch + phone keyboard), Granola Mod save fix, and gamepad/touch navigation.
- **New Scouter Stage Select in BT3** (1v1 & Team Battle): animated opening, spinning column, target lock-on tracker, and music list on Square.
- **Redesigned BT3 Tag Team Menu + 2v2 Quick Match**: animated arena, Goku film, tilted plaques, *CAUTION!* BGM, direct entry in BT3's main menu, and 2v2 Quick Match queue on Dragon Net.
- **Upgraded Dragon Net**: animated Raditz screen, new profile page (Square opens full rankings), BT3 30s timeout for unresponsive paired rivals, and proximity-first matchmaking.
- **Upgraded BT4 Online & Character Select**: redesigned character select with large portraits, entrance smoke, depth-grouped team preview and closer camera; compact upper-right Ranked medal, Quick Match radar, 10 profile achievements, rematch disconnect fix, and desynced Ranked ending without point penalty.
- **BT2 upgraded to latest BT2-Recomp (`f04a804`) + 21 paraLLEl-GS patches + BT2 Online fix**:
  - **BT2 Online synced Duel start (`d8325913`)**: online matches start directly on the Duel screen in lockstep on both devices without menu desyncs, with each player's own HUD/view.
  - **New BT2 options integrated into the compact side drawer**: separate **Voices** volume, **Second controller** toggle, **Button-mash beam struggles** (Square/Cross), **Fast loading**, **Quick start**, **Low input lag**, **HD outline** and **Light depth of field**.
  - Boots directly from the disc image with PCSX2-accurate integer IDCT movies.
- **Mod Manager 2 + Lua Script Mods** in BT3 (`Mods → Scripts`) with built-in examples and Photo/Capture support.
- **Logs & Usability**: scrollable error/crash log dialogs, fixed log export (no longer writes empty files rejected by Discord), and BT3 menu tap support even with touch controls hidden.
- **CI / Release workflow**: hardened `android.yml` & `android-beta.yml` to build release separately from `-PsideBySide` and verify all 3 engines (`libbt3.so`, `libbt4dec.so`, `libbt2.so`) before creating releases.
