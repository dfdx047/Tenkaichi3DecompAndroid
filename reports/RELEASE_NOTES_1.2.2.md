<p align="center">
  <b>🇧🇷 Português</b> · <a href="#-english">🇺🇸 English</a> · <a href="#-español">🇪🇸 Español</a>
</p>

# Dragon Rage 1.2.2

**Novo 4º slot oficial: _Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira (Beta 5 — MaxBound Studios)_, decodificador MPEG-2 completo (P-frames), correção dos drivers Mesa Turnip (Adreno 610–830 / Android 15+), 30 FPS no Adreno 610 e melhorias críticas nos controles touch.**
Instala diretamente por cima da **1.2.1**, **1.2.0**, **1.1.x**, **1.0.x**, **0.9.0** e **0.8.x** sem desinstalar: todos os saves, ajustes, controles, mods, texturas HD e jogos importados permanecem intactos.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/launcher_picker_btbr.jpg" alt="Nova launcher do Dragon Rage 1.2.2 com os 4 jogos incluindo DBS: Budokai Tenkaichi BR" width="38%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/launcher_btbr_home.jpg" alt="Tela inicial isolada do DBSBT: Versão Brasileira (MaxBound Studios Beta 5)" width="38%">
</p>

Você precisa da sua própria imagem de disco (`.iso`) de cada jogo:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod da Team BT4, **Beta 14 Rev2**, em **inglês ou espanhol** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.
- **DBS: Budokai Tenkaichi — Versão Brasileira**: mod da **MaxBound Studios**, **Beta 5** (`SLBR_220.78`).

---

## DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios) — Engine Dedicada `libbtbr.so`
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_press_start.jpg" alt="Tela título DBSBT Versão Brasileira Beta 5 completa a 60 FPS" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_charsel_new.jpg" alt="Nova tela de seleção de personagens rodando DBSBT Beta 5 a 60 FPS" width="49%">
</p>

- **Novo 4º slot oficial totalmente isolado na Launcher (`BTBR`)**: roda em processo próprio (`:btbr`), engine nativa dedicada (`libbtbr.so`, compilada com `-DDRAGONRAGE_BTBR=1`) e diretório isolado (`btbr/` para ISO, memory card, texturas HD, mods e configurações) — **zero impacto ou regressão no BT3, BT4 Online e BT2**.
- **Suporte nativo à arquitetura Beta 5 (`SLBR_220.78`)**: decodificador LCG `BETA5-PTINFO` (`BOOT/BETA5.BIN`), roteamento completo dos 5 arquivos AFS (`PAK3BR0..4.AFS`), **253 slots de personagens** (235 lutadores), até **10 trajes**, **134 cenários**, **88 BGMs ADX** e vozes dubladas em PT-BR.
- **Extrator de ISO e Verificador oficial não-bloqueante**: extrai `BOOT/` + `DATA/` automaticamente e reconhece a assinatura oficial Beta 5 (`SLBR_220.78`), alertando caso o usuário selecione ISOs de BT2/BT3/BT4 sem nunca travar a importação.
- **Correção completa de telas, HUDs e visualizadores no Beta 5**:
  - Tela de título (`Pressione o botão START`) renderizada por inteiro sem cortes (`TT_RES(1)` sub-pack de 4 fundos).
  - Retratos corrigidos na tela de seleção (Clássica, Nova e BT3 Rebuild), HUD Sparking! ZERO, HUD BT3 Rebuild e Enciclopédia/Referência de Personagens (`menu_h_b.c`).
  - Preview 3D de todos os **134 cenários** na tela de seleção (`view_a_d.c` via `Btbr_StageFile`).
- **Correção genérica para todos os Ultimates, transformações e objetos de cena do Beta 5**: remapeados todos os **44 objetos extras do BT3** (`0x0D1C..0x0D47` → `-0x622`, como o Punho do Dragão do Goku SSJ3, Shenlong e Esferas do Dragão) + **15 novos objetos extras da Beta 5** (`0x0726..0x0734` e `0x3224..0x325E` em `btl_obj.c` / `battle_load.c`), eliminando erros de arquivo não encontrado (`03355.bin`, `70003.bin`, etc.) durante ataques supremos e cenas especiais.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_story_ptbr.jpg" alt="Modo Dragon Ball História em PT-BR no DBSBT Beta 5 com Turnip" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_battle_ssj3_poco.jpg" alt="Goku Super Saiyajin 3 em MAX POWER no Poco X6 Pro sem erros" width="49%">
</p>

## Decodificador de Vídeo MPEG-2 Completo (P-Frames)
- **Abertura e encerramento fluidos sem travamentos**: implementado decodificador completo de **P-frames ISO/IEC 13818-2** em `plat_mpeg2.c` (compensação de movimento Frame + Field, DCT Frame + Field, tabelas B-9/B-10 e buffers de referência duplos), corrigindo vídeos que congelavam ou travavam em ISOs com P-frames como `ZS3BROP.PSS` / `ZS3BRED.PSS` (validado contra `ffmpeg` com **67,63 dB** de PSNR médio).

## Controles Touch: Transformação (`R3`) e Troca Automática no Pause
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_battle_poco_zfg4x.jpg" alt="Goku Super Saiyajin transformado pelo botão R3 touch a 105 FPS com ZeroFG 4x e FSR1" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.2/btbr_pause_touch_dpad.jpg" alt="Menu de pausa J1 PAUSA alternando automaticamente o layout touch para D-pad" width="49%">
</p>

- **Botão touch `R3` (Transformação/Fusão) corrigido**:
  - Desbloqueadas todas as transformações e fusões extras do Beta 5 em `BattleSide_IsCharaUsable()`.
  - Reposicionado `R3` padrão para `x = 0.935` (longe da borda do gesto de voltar do Android 15/16/HyperOS), adicionada exclusão de gestos do sistema (`systemGestureExclusionRects`) nos controles de borda e bloqueio contra deslizamento acidental no toque.
- **Troca automática para layout de Menu (D-pad) ao pausar**: `nativePlayerTeamSize()` agora detecta `BATTLE_FLAG_PAUSE_MENU` em tempo real e o polling foi acelerado para `150 ms` (~300 ms para alternar de Combate → D-pad no `J1 PAUSA` e retornar automaticamente ao retomar a luta).

## Drivers Mesa Turnip (Adreno 610–830 / Android 15+) & Desempenho em GPUs de Entrada
- **Correção crítica dos drivers Mesa Turnip (Gen6, Gen7 e Gen8 / Adreno 830)**: corrigida a inicialização WSI SDL3 no Android 15+ (`libadrenotools` + carregamento correto do driver customizado sem cair no driver stock ou fechar o jogo), validada em **AYN Odin 3 (Adreno 830, Turnip Gen8 V41 — 60/120 FPS)** e **Xiaomi Mi A3 (Adreno 610, Turnip Mesa 26)** também em **BT3** e **BT4**.
- **30 FPS travados no Adreno 610 (ex.: Xiaomi Mi A3)**: perfil automático para GPUs **Adreno 600–612** agora seleciona **OpenGL ES 3.2 + 1x (`512×448`) + `dr_lite` + efeitos pesados desligados**, entregando **30,0 FPS (100%)** constantes em combate real.
- **ZeroFG 4x + AMD FSR 1 + Snapdragon GSR + Câmera SZ + HUD Rebuild**: validados no **AYN Odin 3** (**120 FPS**) e **POCO X6 Pro 5G / Mali-G615** (**105–119 FPS** em 2x + ZeroFG 4x + FSR 1).

---

<a id="-english"></a>

# 🇺🇸 English

**New 4th official slot: _Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira (Beta 5 — MaxBound Studios)_, full MPEG-2 P-frame movie decoder, Mesa Turnip driver fix (Adreno 610–830 / Android 15+), locked 30 FPS on Adreno 610, and critical touch-control fixes.**
Installs cleanly over **1.2.1**, **1.2.0**, **1.1.x**, **1.0.x**, **0.9.0**, and **0.8.x** without uninstalling: all saves, settings, controls, mods, HD texture packs, and imported games stay intact.

You need your own disc image (`.iso`) for each game:
- **Budokai Tenkaichi 3**: USA release, `SLUS-21678`.
- **Budokai Tenkaichi 4**: Team BT4's mod, **Beta 14 Rev2**, in **English or Spanish** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: USA release, `SLUS-21441`.
- **DBS: Budokai Tenkaichi — Versão Brasileira**: **MaxBound Studios** mod, **Beta 5** (`SLBR_220.78`).

## DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios) — Dedicated `libbtbr.so` Engine
- **New 4th fully isolated official slot (`BTBR`)**: runs in its own process (`:btbr`), dedicated native engine (`libbtbr.so`, built with `-DDRAGONRAGE_BTBR=1`), and isolated storage (`btbr/` for ISO, memory card, HD textures, mods, and settings) — **zero regressions to BT3, BT4 Online, or BT2**.
- **Native Beta 5 (`SLBR_220.78`) disc architecture support**: `BETA5-PTINFO` LCG table decoder (`BOOT/BETA5.BIN`), full 5-archive AFS routing (`PAK3BR0..4.AFS`), **253 character slots** (235 fighters), up to **10 costumes**, **134 stages**, **88 ADX BGMs**, and PT-BR dubbed voice banks.
- **Non-blocking ISO extractor & official Beta 5 verifier**: extracts `BOOT/` + `DATA/` automatically, recognizes the official Beta 5 signature (`SLBR_220.78`), and warns if a BT2/BT3/BT4 disc is selected without ever blocking installation.
- **Full Beta 5 UI, HUD & preview fixes**: full-frame title screen (`Press START`) without cropping, fixed portraits across all character-select styles, modern HUDs, and Character Reference (`menu_h_b.c`), plus working 3D stage previews for all **134 stages** (`view_a_d.c`).
- **Generic fix for all Beta 5 Ultimates, transformations & scene objects**: remapped all **44 legacy BT3 extra objects** (`0x0D1C..0x0D47` → `-0x622`, including Goku SSJ3's Dragon Fist, Shenlong, and Dragon Balls) + **15 new Beta 5 extra objects** (`0x0726..0x0734` and `0x3224..0x325E` in `btl_obj.c` / `battle_load.c`), eliminating missing-file errors (`03355.bin`, `70003.bin`, etc.) during ultimates and cutscenes.

## Full MPEG-2 Video Decoder (P-Frame Support)
- **Smooth opening & ending movies**: implemented full **ISO/IEC 13818-2 P-frame decoding** in `plat_mpeg2.c` (Frame + Field motion compensation, Frame + Field DCT, VLC tables B-9/B-10, and dual reference planes), fixing frozen/stuttering cutscenes in P-frame movies like `ZS3BROP.PSS` / `ZS3BRED.PSS` (verified against `ffmpeg` at **67.63 dB** average Y-PSNR).

## Touch Controls: Transformation (`R3`) & Automatic Pause Layout Switch
- **Fixed touch `R3` transformation/fusion**: unlocked all extra Beta 5 forms/fusions in `BattleSide_IsCharaUsable()`, moved default `R3` clear of Android 15/16 edge-back gestures (`x = 0.935`), added `systemGestureExclusionRects` on edge buttons, and prevented accidental slide-off.
- **Automatic Combat ↔ Menu (D-pad) switch on Pause**: `nativePlayerTeamSize()` now detects `BATTLE_FLAG_PAUSE_MENU` live and polling interval was reduced to `150 ms` (~300 ms to switch to D-pad on pause and restore combat controls on resume).

## Mesa Turnip Drivers (Adreno 610–830 / Android 15+) & Entry-Level GPU Performance
- **Critical Mesa Turnip fix (Gen6, Gen7 & Gen8 / Adreno 830)**: fixed SDL3 Vulkan WSI initialization on Android 15+ so custom Turnip drivers load cleanly without falling back or crashing — verified on **AYN Odin 3 (Adreno 830, Turnip Gen8 V41 — 60/120 FPS)** and **Xiaomi Mi A3 (Adreno 610, Turnip Mesa 26)** across **BTBR, BT3, and BT4**.
- **Locked 30 FPS on Adreno 610 (e.g., Xiaomi Mi A3)**: Auto GPU profile for **Adreno 600–612** now defaults to **OpenGL ES 3.2 + 1x (`512×448`) + `dr_lite` + heavy effects off**, delivering locked **30.0 FPS (100%)** in real battles.
- **ZeroFG 4x + AMD FSR 1 + Snapdragon GSR + SZ Camera + Rebuild HUD**: verified on **AYN Odin 3** (**120 FPS**) and **POCO X6 Pro 5G / Mali-G615** (**105–119 FPS** at 2x + ZeroFG 4x + FSR 1).

---

<a id="-español"></a>

# 🇪🇸 Español

**Nuevo 4.º espacio oficial: _Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira (Beta 5 — MaxBound Studios)_, decodificador MPEG-2 completo (P-frames), corrección de drivers Mesa Turnip (Adreno 610–830 / Android 15+), 30 FPS estables en Adreno 610 y mejoras clave en controles táctiles.**
Se instala directamente encima de **1.2.1**, **1.2.0**, **1.1.x**, **1.0.x**, **0.9.0** y **0.8.x** sin desinstalar: se conservan todas las partidas guardadas, ajustes, controles, mods, packs de texturas HD y juegos importados.

Necesitas tu propia imagen de disco (`.iso`) de cada juego:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod de Team BT4, **Beta 14 Rev2**, en **inglés o español** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.
- **DBS: Budokai Tenkaichi — Versão Brasileira**: mod de **MaxBound Studios**, **Beta 5** (`SLBR_220.78`).

## DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios) — Motor Dedicado `libbtbr.so`
- **Nuevo 4.º espacio oficial totalmente aislado (`BTBR`)**: se ejecuta en su propio proceso (`:btbr`), motor nativo dedicado (`libbtbr.so`, compilado con `-DDRAGONRAGE_BTBR=1`) y carpeta aislada (`btbr/` para ISO, memory card, texturas HD, mods y ajustes) — **cero impacto o regresiones en BT3, BT4 Online y BT2**.
- **Soporte nativo de la arquitectura Beta 5 (`SLBR_220.78`)**: decodificador LCG `BETA5-PTINFO` (`BOOT/BETA5.BIN`), enrutamiento completo de los 5 archivos AFS (`PAK3BR0..4.AFS`), **253 espacios de personajes** (235 luchadores), hasta **10 trajes**, **134 escenarios**, **88 músicas ADX** y voces dobladas en portugués brasileño.
- **Extractor de ISO y verificador oficial no bloqueante**: extrae `BOOT/` + `DATA/` automáticamente, reconoce la firma oficial Beta 5 (`SLBR_220.78`) y avisa si el usuario elige ISOs de BT2/BT3/BT4 sin bloquear jamás la importación.
- **Corrección integral de pantallas, HUDs y vistas previas en Beta 5**: pantalla de título completa sin recortes, retratos corregidos en todos los estilos de selección, HUDs modernos y Referencia de Personajes (`menu_h_b.c`), además de vista previa 3D para los **134 escenarios** (`view_a_d.c`).
- **Corrección genérica para todos los Ultimates, transformaciones y objetos de escena de Beta 5**: remapeados los **44 objetos extra de BT3** (`0x0D1C..0x0D47` → `-0x622`, como el Puño del Dragón de Goku SSJ3, Shenlong y las Esferas del Dragón) + **15 nuevos objetos extra de Beta 5** (`0x0726..0x0734` y `0x3224..0x325E` en `btl_obj.c` / `battle_load.c`), eliminando errores de archivo no encontrado (`03355.bin`, `70003.bin`, etc.) en ataques definitivos y escenas especiales.

## Decodificador de Vídeo MPEG-2 Completo (P-Frames)
- **Introducción y final fluidos sin bloqueos**: implementado el decodificador completo de **P-frames ISO/IEC 13818-2** en `plat_mpeg2.c` (compensación de movimiento Frame + Field, DCT Frame + Field, tablas B-9/B-10 y doble buffer de referencia), corrigiendo los vídeos congelados en ISOs con P-frames como `ZS3BROP.PSS` / `ZS3BRED.PSS` (verificado frente a `ffmpeg` con **67,63 dB** de PSNR medio).

## Controles Táctiles: Transformación (`R3`) y Cambio Automático en Pausa
- **Botón táctil `R3` (Transformación/Fusión) corregido**: desbloqueadas todas las transformaciones y fusiones adicionales de Beta 5 en `BattleSide_IsCharaUsable()`, botón `R3` reposicionado fuera de los gestos laterales de Android 15/16 (`x = 0.935`), exclusión de gestos del sistema (`systemGestureExclusionRects`) y protección contra deslizamiento accidental.
- **Cambio automático a diseño de Menú (D-pad) al pausar**: `nativePlayerTeamSize()` ahora detecta `BATTLE_FLAG_PAUSE_MENU` en tiempo real y el sondeo se redujo a `150 ms` (~300 ms para pasar a D-pad en pausa y volver a combate al reanudar).

## Drivers Mesa Turnip (Adreno 610–830 / Android 15+) y Rendimiento en GPUs Básicas
- **Corrección crítica de drivers Mesa Turnip (Gen6, Gen7 y Gen8 / Adreno 830)**: corregida la inicialización WSI de SDL3 en Android 15+ para cargar correctamente los drivers Turnip sin cierres ni retroceso al driver stock — verificado en **AYN Odin 3 (Adreno 830, Turnip Gen8 V41 — 60/120 FPS)** y **Xiaomi Mi A3 (Adreno 610, Turnip Mesa 26)** también en **BT3** y **BT4**.
- **30 FPS estables en Adreno 610 (ej. Xiaomi Mi A3)**: el perfil automático para **Adreno 600–612** ahora elige **OpenGL ES 3.2 + 1x (`512×448`) + `dr_lite` + efectos pesados desactivados**, logrando **30,0 FPS (100%)** constantes en combate real.
- **ZeroFG 4x + AMD FSR 1 + Snapdragon GSR + Cámara SZ + HUD Rebuild**: validados en **AYN Odin 3** (**120 FPS**) y **POCO X6 Pro 5G / Mali-G615** (**105–119 FPS** a 2x + ZeroFG 4x + FSR 1).

---

### Checksum (SHA-256)
```text
0f9526bf15430c9041e4970889e0b2e9843db9c6baf4ebf80bbe0e20c80ba281  DragonRage-1.2.2.apk
```
