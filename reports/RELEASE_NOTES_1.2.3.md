<p align="center">
  <b>🇧🇷 Português</b> · <a href="#-english">🇺🇸 English</a> · <a href="#-español">🇪🇸 Español</a>
</p>

# Dragon Rage 1.2.3

**Hotfix focado no _Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira (Beta 5 — MaxBound Studios)_: correção definitiva do crash no Modo História (todos os 83 episódios incluindo a Saga Dragon Ball Super), auditoria completa de endereçamento de arquivos da Beta 5, correção de buffers de retratos HD em todos os menus e ícones completos na tela de seleção.**
Instala diretamente por cima da **1.2.2**, **1.2.1**, **1.2.0** e anteriores sem desinstalar: todos os saves, ajustes, controles, mods, texturas HD e jogos importados permanecem intactos.

## Correções — DBSBT: Versão Brasileira (Beta 5 — `libbtbr.so`)
- **Modo Dragon Ball História 100% funcional (zero crash)**:
  - Corrigido o endereçamento dos **83 slots de episódios** da Beta 5 (incluindo os **16 novos episódios de Dragon Ball Super** na Saga 7), portando os offsets reais de `SLBR_220.78` e `BOOT/DBSP.BIN`: scripts `.gsc` (`0x1E0..0x232`), textos/legendas PT-BR (`0x233..0x285`), lip-sync (`0x286..0x2D8`), imagens grandes dos episódios (`0x2D9..0x32B`) e tabela de vozes PT-BR (`0x0D48`).
  - Atualizadas as contagens por saga (`{6, 8, 9, 10, 16, 10, 8, 16}`), diálogos de encerramento (`HistOutro`), divisão de recompensas (`HistResult`) e janela de desbloqueios (`GetWin_Setup`), com proteção contra escrita fora dos limites de `charaBits`/`stageBits` no save.
- **Remoção de conflito de IDs e buffers de retratos HD corrigidos em todos os menus**:
  - Removido o redirecionamento genérico `0x2F9..0x398` em `btbr_patches.c` que colidia com as imagens das Sagas 4–7 (`0x2FA..0x32B`).
  - Todos os 13 menus de retrato (Duelo, Equipe, Torneios, Sobrevivência, Batalha Suprema, Sim Dragon, Evolução Z, Centro de Dados, Enciclopédia e Barra de Seleção) agora chamam `Btbr_PortraitFile()` diretamente e utilizam buffers ampliados (`0x20000`/`0x28000`) para suportar retratos HD da Beta 5 de até `0x18000` bytes sem estouro de memória.
- **Vozes PT-BR e ícones completos do elenco extra (`PAK3BR4`)**:
  - `PortGame_VoiceLine` passa a forçar o banco dublado em PT-BR (`0xCC32`, evitando os slots japoneses zerados em `0x8D4E`) com limite seguro para `PAK3BR2`.
  - Liberados os ícones pequenos dos 74 personagens de `PAK3BR4` na seleção customizada (`port_charsel.c`) e no menu de Replay (`menu_za_d.c`).
- **Zero regressão no BT3, BT4 Online e BT2**: todas as alterações permanecem isoladas sob `#ifdef DRAGONRAGE_BTBR`.

**SHA-256 (`DragonRage-1.2.3.apk`):** `510660ca16e4c2c0d01c4ca7bce0370559562b158726427d1eee38f50989c8c1`

---

<a id="-english"></a>

# 🇺🇸 English — Dragon Rage 1.2.3

**Hotfix for _Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira (Beta 5 — MaxBound Studios)_: definitive Story Mode crash fix (all 83 episodes including the Dragon Ball Super Saga), complete Beta 5 file-addressing audit, HD portrait buffer fixes across all menus, and full custom-grid icons.**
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

**SHA-256 (`DragonRage-1.2.3.apk`):** `510660ca16e4c2c0d01c4ca7bce0370559562b158726427d1eee38f50989c8c1`

---

<a id="-español"></a>

# 🇪🇸 Español — Dragon Rage 1.2.3

**Hotfix para _Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira (Beta 5 — MaxBound Studios)_: corrección definitiva del cierre en el Modo Historia (los 83 episodios incluida la Saga Dragon Ball Super), auditoría completa de direccionamiento de archivos de Beta 5, buffers de retratos HD en todos los menús e iconos completos en la selección.**
Se instala directamente encima de **1.2.2**, **1.2.1**, **1.2.0** y anteriores sin desinstalar: se conservan todas las partidas guardadas, ajustes, controles, mods, packs de texturas HD y juegos importados.

## Correcciones — DBSBT: Versão Brasileira (Beta 5 — `libbtbr.so`)
- **Modo Historia Dragon Ball 100 % funcional (cero cierres)**:
  - Corregido el direccionamiento de los **83 espacios de episodios** de Beta 5 (incluidos los **16 nuevos episodios de Dragon Ball Super** en la Saga 7), portando los desplazamientos exactos de `SLBR_220.78` y `BOOT/DBSP.BIN`: scripts `.gsc` (`0x1E0..0x232`), textos/subtítulos (`0x233..0x285`), sincronización labial (`0x286..0x2D8`), imágenes grandes de episodios (`0x2D9..0x32B`) y voces (`0x0D48`).
  - Actualizados los conteos por saga (`{6, 8, 9, 10, 16, 10, 8, 16}`), escenas finales (`HistOutro`), reparto de recompensas (`HistResult`) y ventanas de desbloqueo (`GetWin_Setup`), con validación de límites en `charaBits`/`stageBits` del guardado.
- **Eliminación de colisión de IDs y buffers de retratos HD corregidos en todos los menús**:
  - Eliminada la intercepción genérica `0x2F9..0x398` en `btbr_patches.c` que chocaba con las imágenes de las Sagas 4–7 (`0x2FA..0x32B`).
  - Los 13 menús de retratos (Duelo, Equipo, Torneos, Supervivencia, Batalla Definitiva, Sim Dragon, Evolución Z, Centro de Datos, Referencia de Personajes y Barra de Selección) llaman ahora directamente a `Btbr_PortraitFile()` con buffers ampliados (`0x20000`/`0x28000`) para retratos HD de hasta `0x18000` bytes.
- **Voces PT-BR e iconos completos del plantel extra (`PAK3BR4`)**:
  - `PortGame_VoiceLine` fuerza el banco doblado (`0xCC32`, evitando los espacios japoneses vacíos en `0x8D4E`) con límites seguros en `PAK3BR2`.
  - Habilitados los iconos pequeños de los 74 personajes extra de `PAK3BR4` en la selección personalizada (`port_charsel.c`) y el menú de Repeticiones (`menu_za_d.c`).
- **Cero regresiones en BT3, BT4 Online y BT2**: todos los cambios permanecen aislados bajo `#ifdef DRAGONRAGE_BTBR`.

**SHA-256 (`DragonRage-1.2.3.apk`):** `510660ca16e4c2c0d01c4ca7bce0370559562b158726427d1eee38f50989c8c1`
