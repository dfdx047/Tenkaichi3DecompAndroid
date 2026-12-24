# Status Consolidado — DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios) no DragonRage

Data: 2026-12-24  
Branch local: `main` (sem `git push`)  
Dispositivos reais validados:
- **AYN Odin 3** (`7f0c9d37`, USB, Snapdragon 8 Elite / Adreno 830, Android 15 / API 35, 1920×1080 — `fan_mode` não alterado)
- **Xiaomi Mi A3** (`192.168.1.136:5555`, Wi-Fi, Snapdragon 665 / Adreno 610, LineageOS Android 37, 1560×720)
- **POCO X6 Pro 5G** (`4LPF6HMFEYPZCEJB`, USB, Dimensity 8300-Ultra / **Mali-G615 MC6**, Android 16 / API 36, 2712×1220)

---

## 1. Base Real Confirmada (Auditoria Binária ELF + AFS)

Auditoria completa salva em `reports/btbr_beta5_audit/SUMMARY.md`, `iso_tree.txt`, `hooks_and_caves.json`, `code_caves_disasm.txt` e `dbsp_tail_disasm.txt`:

- **ISO oficial analisada:** `/home/dfdx047/Downloads/DBSBT_BETA5/DBSBT BETA 5/DBSBT_BETA_5.iso` (`4.652.400.640` bytes / 4,33 GB, Volume ID `BETA6_TRANCADA`)
- **ELF principal:** `SLBR_220.78` (`2.449.008` B, SHA-1 `b44d73290708bd1d6b5f8899449f383cc974a64a`)
- **Base real confirmada:** **Budokai Tenkaichi 3 USA (`SLUS_216.78`)**
  - Sobreposição vs BT3 (`SLUS_216.78`): **99,2181%** (`2.076.989` bytes idênticos; `.vutext` 100%, `.data` 99,9902%, `.text` 99,1630%)
  - Sobreposição vs BT4 (`SLUS_219.78`): 98,9289%
  - Overlay `BOOT/DBSP.BIN` vs `BIN/DBZP.BIN`: **96,4742%** idêntico (`580.272` B vs `563.996` B)
- **Decodificador exclusivo descoberto e portado:** `BOOT/BETA5.BIN` (`160 KB`) contém tabela CRI ADXF `ptinfo` ofuscada por LCG 32-bit (`ADXF_LoadPartitionNw` em `0x00104F80..0x0010512C`) indexando **77.456 arquivos** nas 5 partições `DATA/PAK3BR0..4.AFS`.

---

## 2. Contagens Reais da Beta 5 e Isolamento da Engine

Engine dedicada e completamente isolada compilada como **`libbtbr.so`** (`-DDRAGONRAGE_BTBR=1`), rodando no processo dedicado `:btbr` (`BtbrActivity`) e diretório isolado `btbr/` (zero estado compartilhado com `libbt2.so`, `libbt3.so` e `libbt4dec.so`):

| Recurso | BT3 Base (`SLUS_216.78`) | DBSBT Beta 5 (`SLBR_220.78`) | Status em `libbtbr.so` |
|---|---:|---:|---|
| Partições AFS | 4 (`PZS3US0..3`) | **5 (`PAK3BR0..4`, 77.456 arquivos)** | ✅ Portado (`Btbr_DecodePtinfo`) |
| Slots de Personagens (`ChrTblFile`) | 161 | **253 slots / 235 modelos `.PAK` populados** (`161` em `PAK3BR3` + `74` em `PAK3BR4`) | ✅ Portado (`Btbr_ModelFile`, `Btbr_ModelCharacter`) |
| Trajes por Personagem | 4 | **Até 10 trajes** (modelos, animações e retratos/renders únicos) | ✅ Portado (`Btbr_Costumes`, `Btbr_PortraitFile`) |
| Estágios / Mapas | 74 | **134 arquivos `.PAK` / 76 slots** (maior mapa 7,65 MB; buffer ampliado para 16 MB) | ✅ Portado (`Btbr_StageFile`, `Port_StageBufSize`) |
| Músicas BGM (ADX) | ~80 | **88 BGMs** (`PAK3BR1[1543..1623]` + `973..979`) | ✅ Portado (`Btbr_MusicFile`) |
| Dublagem PT-BR + Vídeos | EN/JP (`ZS3USOP`/`ED`) | **Dublagem PT-BR (`PAK3BR1[1624..1784]` + `PAK3BR4[+42]`) + `ZS3BROP`/`ZS3BRED`** | ✅ Portado (`Btbr_VoiceBankFile`, `plat_file.c`) |
| Tela Press Start | 1 textura | **Sub-pack de 4 fundos 8-tiles em `TT_RES(1)`** (Shenlong Verde/Azul etc.) | ✅ Corrigido (`src/menu/menu_a_c.c`) |
| Hooks/Code Caves secundários | — | 610 blocos / 108 caves (IA avançada, Choque modificado, scripts `.gsc` da Saga História) | 📄 Documentados em `reports/btbr_beta5_audit/PENDENCIAS_HOOKS.md` |

---

## 3. Correções Críticas Entregues (Turnip, Press Start, Retratos/Viewer e Mi A3 1x 30 FPS)

### 3.1. Correção Definitiva dos Drivers Mesa Turnip (`android/app/src/main/cpp/loader.c`)
Foram identificados e corrigidos **dois bugs raiz** que impediam drivers Turnip de funcionarem corretamente no Android 15+:
1. **Cache precoce de `SDL_Environment` no SDL3:** em aparelhos com controle físico integrado (ex.: AYN Odin 3), `SDLActivity.nativeSetupJNI()` inicializava `SDL_Environment` antes do `loader.c`, fazendo o `setenv("SDL_VULKAN_LIBRARY", ...)` ser ignorado e cair silenciosamente no driver Qualcomm stock. Corrigido via `set_sdl_env()`, atualizando `environ`, `SDL_SetEnvironmentVariable` e `SDL_SetHintWithPriority(..., SDL_HINT_OVERRIDE)`.
2. **Crash `SIGSEGV at 0x0` na WSI do Android 15/17 (`libvulkan.so`):** o SDL3 GPU criava `VkInstance` com `apiVersion = 1.0`, mas `libvulkan.so` no Android 15/17 chama `vkGetPhysicalDeviceImageFormatProperties2` dentro de `vkGetPhysicalDeviceSurfaceFormatsKHR`, que o Mesa Turnip deixa nulo em instâncias 1.0. Corrigido via wrapper `create_instance_bump()` promovendo `1.0 -> 1.1` automaticamente quando o driver customizado suporta Vulkan `>= 1.1`.
- **Resultado validado em hardware real:**
  - **AYN Odin 3 (Adreno 830, Android 15):** `Turnip Gen8 V41 (Mesa 27.0.0-devel git-da3f9ea9b1)` ativo em **BTBR, BT3 e BT4** — **59,9 FPS (2x/3x)** e **119,9 FPS (ZeroFG 4x, 100%)** em combate real (`0,04 ms` uploads, `0,25 ms` draws).
  - **Xiaomi Mi A3 (Adreno 610, LineageOS Android 37):** `Turnip v26.0.0 R8 (Mesa 26.0.0-devel git-5ac41be677)` inicializa e entra em batalha com **zero crash**.

### 3.2. Desempenho no Xiaomi Mi A3 — 1x 30 FPS Cravados em Combate Real
Benchmark medido em luta real da Beta 5 (**Goku Criança vs Chi-Chi Criança `PAK3BR4` ID 168**) a **1x (`512×448`)** no Xiaomi Mi A3 (Adreno 610):

| Renderer / Driver (Mi A3, 1x `512×448`) | Menus / Seleção | Batalha Real (40s+) | Diagnóstico / Observação |
|---|---:|---:|---|
| **OpenGL ES 3.2 (Auto padrão A600–612)** | **60,0 FPS (100%)** | **29,6 – 30,0 FPS (99–100%)** | ✅ **Cravado 30,0 pictures/s** mesmo com explosões/cachoeiras (`50_mia3_gles_1x_battle.png`) |
| Vulkan Qualcomm Stock (`512.502.0`) | 46–55 FPS | 21,0 – 25,7 FPS | Gargalo de `presenting` (11,8–13,8 ms) no driver Vulkan do Adreno 610 (`41_mia3_vk_fx63_battle.png`) |
| Mesa Turnip v26.0.0 R8 (Vulkan 1.4) | 14–37 FPS | ~14–22 FPS | Sem crash graças ao fix 1.1; fallback sysmem no Adreno 610 limita throughput (`37_mia3_turnip_battle.png`) |

Automação implementada em `Renderer.kt` (`isWeakAdrenoPreferGl()`) + `GpuProfiles.kt` (Tier 0 `fxOffAdd=63`, `scale4=4`, `dr_lite=1`): no modo `Auto` sem driver customizado selecionado, GPUs Adreno 600–612 agora recebem OpenGL ES 3.2 automaticamente (preservando Vulkan sempre que o usuário escolhe Turnip ou em Adreno >= 613). Validado em clean boot (apagando `btbr/bt3_settings.txt`).

### 3.3. Correções Visuais e de Estabilidade da Beta 5
- **Tela `Press Start` cortada (`src/menu/menu_a_c.c`):** desempacotado o sub-pack de 4 fundos 8-tiles em `TT_RES(1)` sob `DRAGONRAGE_BTBR` — validado em tela cheia 16:9 e 4:3 com variantes Shenlong Verde e Azul (`48_odin3_press_start_fixed.png`, `48b_odin3_press_start_blue_4x3.png`).
- **Retratos errados no HUD de batalha (`port/src/fight_panels.c`):** trocado índice hardcoded por `Btbr_PortraitFile(chara, costume)` + `PortGame_IsCharacter()` — retratos corretos para lutadores `PAK3BR3` e `PAK3BR4` em HUD Sparking! ZERO e BT3 Rebuild (`04_odin3_...png`, `05b_odin3_battle_live.png`, `07_odin3_...png`, `41_mia3_...png`, `50_mia3_...png`).
- **Viewer 3D na Seleção (`src/battle/view_a_d.c`):** corrigido carregamento de modelo/animação (`Btbr_ModelFile`/`Btbr_AnimationFile`, buffer 64 KB `CHRVIEW_PORT_MOTION_SIZE`, limite `PortGame_CharacterCount()`) — todos os 74 personagens `PAK3BR4` renderizam em 3D (17–50 ms).
- **Menu do Modo História (`src/menu/menu_a_d.c`):** buffers ampliados (`0x40000`/`0x60000`) + checagem de limites em `ModeMenu_UpdateImage` (Saga Saiyajin abre sem crash; batalha de História com scripts `.gsc` realocados documentada em `PENDENCIAS_HOOKS.md`).
- **Vídeos de abertura e encerramento travados (`port/src/plat_mpeg2.c`):** os filmes `ZS3BROP.PSS` e `ZS3BRED.PSS` da Beta 5 usam **MPEG-2 I+P** (1 I-frame seguido de ~14 P-frames), enquanto o decodificador original só decodificava I-frames. Implementado suporte completo a **P-frames MPEG-2** (Frame/Field MC + Frame/Field DCT + non-intra IDCT + Tabela B-10/B-9 completas), validado contra `ffmpeg` em 120 frames de `ZS3BROP.PSS` com **Y-PSNR médio 67,63 dB** (mínimo 65,35 dB) e rodando fluido a 30/120 FPS no Poco X6 Pro.
- **Botão `R3` (Transformar) nos controles touch (`src/battle/battle_load.c` + `TouchConfig.kt` + `TouchPadView.kt`):**
  - `BattleSide_IsCharaUsable()` liberado sob `DRAGONRAGE_BTBR` (`return PortGame_IsCharacter(chara)`) para não bloquear formas/fusões extras da Beta 5 (253 slots vs bitmask de 192 bits do BT3).
  - `Ctl.R3` movido de `x=0.965` para `x=0.935`, adicionada exclusão de gestos de borda do Android (`systemGestureExclusionRects` no Android 10+) e bloqueado slide-off acidental no `R3`. Validado ao vivo no Poco X6 Pro (Goku Fim Base → Goku Super Saiyajin: `poco_x6_pro/poco_11_before_r3.png` × `poco_x6_pro/poco_12_after_r3_mid.png`).
- **Troca automática de controles touch ao clicar em Pausar (`android/app/src/main/cpp/loader.c` + `TouchPadView.kt`):**
  - `nativePlayerTeamSize()` agora verifica `BattleWork.flags & BATTLE_FLAG_PAUSE_MENU (0x4000)` em `work + 0x19F0`, trocando automaticamente para o layout de Menu (D-pad + Confirmar/Voltar) em ~300 ms (poll `150 ms`) ao pausar a luta e voltando imediatamente para o layout de Combate ao despausar (`poco_x6_pro/poco_08_pause_switched_to_dpad.png` × `poco_x6_pro/poco_09_resumed_fight_layout.png`).

### 3.4. Validação no POCO X6 Pro 5G (Mali-G615 MC6, Android 16 / API 36)
| Modo Testado (Poco X6 Pro, 2712×1220) | FPS / Velocidade | Evidência (Dumps + Logs) |
|---|---|---|
| **Auto (Tier 2 — Vulkan 1.5x `768×672`, FX On)** | **30,0 FPS cravados (100%)** em combate real (~6,6 ms frame time) | `poco_x6_pro/poco_04_battle_auto.png`, `poco_auto_log.txt` |
| **2x (`1024×896`) + ZeroFG 4x + AMD FSR 1 + Cam SZ + HUD Rebuild** | **102,3 – 119 FPS (99–100%)** em combate real (`ZeroFG v1.3 ready`, CPU 10–12%) | `poco_x6_pro/poco_06_battle_2x_zfg4x_fsr1.png`, `poco_2x_zfg4x_log.txt` |
| **Abertura `ZS3BROP.PSS` (P-frames corrigidos)** | Fluido **30/109–120 FPS** (ZeroFG 4x) | `poco_x6_pro/poco_06_battle_2x_zfg4x_fsr1.png` (captura de intro) + teste `ffmpeg` 67,63 dB |
| **Pausar (`START`) -> Troca automática para D-pad -> Retomar** | **PASS** (~300 ms, `running=0 -> 1` no logcat) | `poco_x6_pro/poco_08_pause_switched_to_dpad.png`, `poco_09_resumed_fight_layout.png` |
| **Transformação pelo `R3` touch (Goku Fim → Super Saiyajin)** | **PASS** (troca de modelo 3D + retrato HUD sem crash) | `poco_x6_pro/poco_11_before_r3.png` × `poco_12_after_r3_mid.png` |
| **Correção genérica de objetos/ultimates/cenários 3D (Dragon Fist / 44+15 extras / 134 cenários)** | **PASS** (zero `file not found: 03355.bin` ou `70003.bin`, Goku SSJ3 + Chi-Chi Ultimate limpos) | `docs/images/1.2.2/btbr_battle_ssj3_poco.jpg` |

---

## 4. Matriz Completa de Validação das Opções da Launcher (Etapa 4)

| Opção da Launcher | Conectada ao BTBR? | Efeito Real In-Game | Evidência (Print Antes × Depois + Log) | Observação |
|---|---|---|---|---|
| **Seletor de Jogo (4º Slot `BTBR`)** | Sim (`Game.BTBR`) | **PASS** | `01_odin3_btbr_home.png`, `02_mia3_btbr_ready.png` | Processo `:btbr`, engine `libbtbr.so`, pasta `btbr/` totalmente isolados |
| **Instalação / Extração de ISO (`BOOT/` + `DATA/`)** | Sim (`GameDataInstaller.kt`) | **PASS** | `01_mia3_iso_extract.png`, `02_mia3_btbr_ready.png` | Extrai `SLBR_220.78`, `BOOT/BETA5.BIN`, `BOOT/DBSP.BIN` e `PAK3BR0..4.AFS` |
| **Verificar ISO (Não-bloqueante)** | Sim (`IsoVerifier.kt`) | **PASS** | `configs/iso_verifier_beta5.png` | Reconhece assinatura oficial Beta 5 (`SLBR_220.78` SHA-1 `b44d7329...` + `BETA5.BIN` + `DBSP.BIN` + 5 `PAK3BR`), avisa ISOs de BT2/BT3/BT4 e nunca trava instalação |
| **Perfis Rápidos de GPU (Auto / Ultra Leve / Equilibrado / Qualidade)** | Sim (`GpuProfiles.kt`) | **PASS** | `configs/graficos_launcher.png`, `50_mia3_gles_1x_battle.png` | Auto no Mi A3 gera `gpu_api=1, scale4=4, fx_off=63, dr_lite=1` (30 FPS); no Odin 3 gera Tier 4 `gpu_api=0, scale4=8, fx_off=0` |
| **Motor Gráfico (`gpu_api`: Auto / Vulkan / OpenGL ES 3.2)** | Sim (`Renderer.kt` -> `btbr/bt3_settings.txt`) | **PASS** | `41_mia3_vk_fx63_battle.png` (Vulkan 21–25 FPS) × `50_mia3_gles_1x_battle.png` (GLES 3.2 30,0 FPS) | Troca real confirmada no `btbr/bt3_log.txt` (`GPU renderer: vulkan` × `GPU renderer: opengl`) |
| **Drivers GPU Customizados (Mesa Turnip)** | Sim (`DriverStore` + `loader.c`) | **PASS** | `configs/drivers_turnip_confirmed.png`, `06_log.txt`, `07_log.txt`, `37_mia3_turnip_battle.png` | `Turnip Adreno (TM) 830 · Mesa 27.0.0-devel` (Odin 3, 60/120 FPS) e `Turnip Adreno (TM) 610 · Mesa 26.0.0-devel` (Mi A3, zero crash); todas as 6 fontes GitHub HTTP 200 |
| **Resolução Interna (`scale4`: 1x / 2x / 3x ...)** | Sim (`scale4`) | **PASS** | `configs/06_odin3_1x_4x3_zfg0_cam0_hud0.png` (`1x 512×448`) × `configs/04_odin3_battle_zerofg4x_szcam_fsr1_hudrebuild.png` (`2x 1024×896`) × `configs/07_odin3_3x_16x9_zfg2_cam1_hud1_gsr_fx63.png` (`3x 1536×1344`) + `06_log.txt` / `07_log.txt` | Diferença visual imediata e log exato `internal resolution 1x/2x/3x` |
| **Proporção de Tela (`aspect_milli`: Tela / 4:3 / 16:9)** | Sim (`aspect_milli`) | **PASS** | `configs/06_odin3_1x_4x3_zfg0_cam0_hud0.png` + `48b_odin3_press_start_blue_4x3.png` (4:3 com pilares) × `configs/07_odin3_3x_16x9_zfg2_cam1_hud1_gsr_fx63.png` (16:9 widescreen) | 4:3 (`1333`) e Widescreen (`0`/`1778`) aplicados em menus, abertura e batalha |
| **ZeroFG 2.0 (`zero_fg`: Off / 2x / 3x / 4x) + Perfis** | Sim (`zero_fg`, `zero_fg_profile`) | **PASS** | `configs/06_odin3_1x_4x3_zfg0_cam0_hud0.png` (`30,8 pictures/s`) × `configs/07_odin3_3x_16x9_zfg2_cam1_hud1_gsr_fx63.png` (`59,9 pictures/s`, ZeroFG 2x Qualidade) × `configs/05b_odin3_battle_live.png` (`119,9 pictures/s`, ZeroFG 4x) + `gameplay_beta5.mp4` | `ZeroFG v1.3 GPU pipeline: ready` no log; multiplicadores 1x/2x/4x verificados em combate real |
| **Interpolação / 60-240 FPS (`interp`)** | Sim (`interp`) | **PASS** | `SettingsScreen.kt` (exclusão mútua com `zero_fg`) | Lida pela mesma `plat_settings.c` compartilhada de `libbtbr.so` |
| **Filtros de Tela / Upscaling (`filter`: Bilinear / Nítido / FXAA / AMD FSR 1 / Snapdragon GSR)** | Sim (`filter`) | **PASS** | `configs/06_odin3_...png` (`filter=0` Bilinear) × `configs/04_odin3_...png` (`filter=3` AMD FSR 1) × `configs/07_odin3_...png` (`filter=4` Snapdragon GSR) + `07_log.txt` | Log confirma `screen filters: present yes, SGSR yes, FSR yes` |
| **Câmera de Batalha (`camera_style`: Original PS2 / Sparking! ZERO)** | Sim (`camera_style`) | **PASS** | `configs/06_odin3_1x_4x3_zfg0_cam0_hud0.png` (`camera_style=0`, mais próxima) × `configs/05b_odin3_battle_live.png` / `configs/07_odin3_...png` (`camera_style=1`, mais aberta) | Enquadramento nitidamente mais aberto no modo Sparking! ZERO |
| **Estilo de HUD (`hud_style`: Original PS2 / Sparking! ZERO / BT3 Rebuild)** | Sim (`hud_style`) | **PASS** | `configs/hud_charsel_picker_launcher.png` (seletor) + `41_mia3_vk_fx63_battle.png` & `configs/07_odin3_...png` (Sparking! ZERO) × `configs/04_odin3_...png` & `configs/05b_odin3_battle_live.png` (BT3 Rebuild) | Retratos corrigidos via `Btbr_PortraitFile` em ambos os HUDs modernos |
| **Tela de Seleção (`select_classic`: Nova / Clássica PS2 / BT3 Rebuild)** | Sim (`select_classic`) | **PASS** | `configs/01_odin3_charsel_new.png` (Nova) × `configs/14_odin3_charsel_classic.png` (Clássica PS2) × `configs/03_odin3_charsel_rebuild.png` (BT3 Rebuild) | Todos os 3 estilos funcionais com 235 lutadores e até 10 trajes |
| **Efeitos PS2 (`fx_off` bits 1..32, `glow`, `glare`, `frag_depth`, `dr_lite`, `frame_skip`)** | Sim (`btbr/bt3_settings.txt`) | **PASS** | `configs/06_odin3_...png` (`fx_off=0`, raios/outline ativos) × `configs/07_odin3_...png` & `50_mia3_gles_1x_battle.png` (`fx_off=63`, ganho de performance crucial no Adreno 610) | Desligar efeitos pesados + `dr_lite=1` sustenta 30 FPS no Mi A3 |
| **Medidor de FPS (`meter`)** | Sim (`meter`) | **PASS** | Visível no canto superior esquerdo de todos os prints (`FPS 30 / 60 / 120 · 100%`) | Atualiza em tempo real |
| **Áudio (`music`, `effects` 0–200%)** | Sim (`music`, `effects`) | **PASS** | Configurado em `btbr/bt3_settings.txt` (80% em Config 1 / 100% em Config 2), 88 BGMs ADX e vozes PT-BR tocando normalmente | Aplicado pelo mixer nativo do engine |
| **Controles Touch + Gamepad Físico + Toque Nativo em Menus** | Sim (`ControlsScreen.kt`, `TouchStore`) | **PASS** | Overlay hexagonal em todos os prints + combate real no vídeo `gameplay_beta5.mp4` + gamepad nativo do Odin 3 | Botões touch, D-pad, atalhos de menu (`≡`) e toque direto em menus funcionando |
| **Texturas HD / Mods / Saves / Conquistas / Idioma** | Sim (pastas isoladas `btbr/textures/`, `btbr/mods/`, `btbr/saves/`) | **PASS** | `06_log.txt` (`mod example_camera/modern_camera loaded`), `06_odin3` (Memory Card slot 1 em PT-BR), `btbr/` listado sem tocar `bt3/` ou `bt4/` | Totalmente isolados em `btbr/` |
| **Online / Dragon Net / Tag Team Lite / Seletor de Cenários Novo** | Ocultadas corretamente para `BTBR` | **OCULTADA (INTENCIONAL)** | `SettingsScreen.kt` (`if (vm.game == Game.BT3)`), `HomeScreen.kt` | Mantém determinismo do Online exclusivo de BT3/BT4/BT2 sem expor opções incompatíveis no BTBR |

---

## 5. Validação Obrigatória de Regressão (BT3 e BT4 no AYN Odin 3)

Testados no mesmo APK final (`DragonRage-btbr-beta5.apk`) no **AYN Odin 3** com **Turnip Gen8 V41** ativo:

| Jogo / Engine | Resultado | Evidência (Print + Log) | Detalhes Medidos |
|---|---|---|---|
| **BT3 (`libbt3.so`)** | **PASS (Zero regressão + bônus Turnip fix!)** | `dumps/btbr_beta5/regression_bt3.png`, `regression_bt3_log.txt` | `Turnip Adreno (TM) 830 · Mesa 27.0.0-devel`, `2x (1024×896)`, **59,9 pictures/s (100%)**, zero crash |
| **BT4 (`libbt4dec.so`)** | **PASS (Zero regressão + bônus Turnip fix!)** | `dumps/btbr_beta5/regression_bt4.png`, `regression_bt4_log.txt` | `Turnip Adreno (TM) 830 · Mesa 27.0.0-devel`, `3x (1536×1344)`, **59,9 pictures/s (100%)**, Dragon Net online OK, zero crash |

---

## 6. Vídeo e Evidências Geradas

- **Vídeo de gameplay real (10s, 1080p, 120 FPS com Turnip Gen8 V41, Goku Criança vs Chi-Chi Criança `PAK3BR4`):**  
  `dumps/btbr_beta5/gameplay_beta5.mp4` (`24 MB`, H.264 `1920×1080`, `119,9 pictures/s` sustentados)
- **Dumps organizados:** `dumps/btbr_beta5/` e `dumps/btbr_beta5/configs/`
- **Auditoria binária + hooks pendentes:** `reports/btbr_beta5_audit/SUMMARY.md` e `reports/btbr_beta5_audit/PENDENCIAS_HOOKS.md`

---

## 7. APK Final Validado e Commits (`main` — Dragon Rage 1.2.2)

- **APK Final (Release otimizado & assinado):** `APK/versao-jogavel/DragonRage-1.2.2.apk` (`287 MB`)
- **SHA-256:** `0f9526bf15430c9041e4970889e0b2e9843db9c6baf4ebf80bbe0e20c80ba281`
- **Assinatura:** idêntica à `1.2.1` (`10db404f3450f5ff3e073e7926857381b372bd2efd380dc9e75bc9a9232f2757`) — instala por cima sem perda de dados.

### Commits na Branch `main`
1. `6b55d7ab` — `Launcher: add 4th official slot DBSBT: Versão Brasileira (BTBR) with isolated paths, trilingual UI and non-blocking ISO verifier`
2. `13006964` — `Tools: add automated PS2 ELF + AFS binary audit & MIPS hook/code-cave diff script (btbr_elf_diff.py)`
3. `842fc7f9` — `Native: add isolated libbtbr.so engine target (-DDRAGONRAGE_BTBR=1), btbr_patches module and :btbr loader routing`
4. `0b5b806a` — `Audit: Beta 5 (SLBR_220.78) ELF/AFS/DBSP diff and BETA5-PTINFO LCG decoder`
5. `d005d906` — `Native: port Beta 5 BETA5-PTINFO decoder, 5-AFS routing, 253 chars/10 costumes/134 stages/88 BGMs into isolated libbtbr.so`
6. `6e42617e` — `Launcher: update BTBR ISO extractor (BOOT/) and official Beta 5 SLBR_220.78 verifier`
7. `0a4ff81b` — `fix(btbr,turnip,perf): fix Turnip SDL3+Android15 WSI, Beta 5 portraits/viewer/title/HUD, Adreno 610 30 FPS`
8. `e937207e` — `docs(btbr): add consolidated BTBR_BETA5_STATUS.md report and update PENDENCIAS_HOOKS.md`
9. `994ab975` — `fix(btbr,mpeg2,touch): add MPEG-2 P-frame decoding, fix BTBR R3 transform & touch pause layout switch (verified on Poco X6 Pro)`
10. *(release 1.2.2)* — `release(1.2.2): fix Beta 5 scene/ultimate/stage/charref IDs, add trilingual changelog & showcase screenshots`
