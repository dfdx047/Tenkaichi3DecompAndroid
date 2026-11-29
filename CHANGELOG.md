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

## Fixes & Online Improvements
- **BT3 crash fix** in `PortMapSel_Draw` / `Sprite_DrawPicture` when stage preview texture is not ready.
- **Scrollable error/crash log dialogs** so full logs can always be read on phones.
- **Lua script mods** support in BT3 (`Mods → Scripts`) with built-in examples.
- **Online improvements**: BT4 Dragon Net online & new Trunks online UI, BT3 30s timeout for unresponsive paired rivals, BT4 desynced Ranked match ends without point penalty.
- **CI / Release workflow**: hardened `android.yml` & `android-beta.yml` to bundle and verify all 3 engines (`libbt3.so`, `libbt4dec.so`, `libbt2.so`) before creating releases.
