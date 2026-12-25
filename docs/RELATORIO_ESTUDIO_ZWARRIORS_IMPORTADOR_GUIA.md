# Relatório Final — DragonRage Studio Definitivo (Acesso Direto, Seletor Isolado, Paridade 100% *Z Warriors*, Importador 1-Clique e Esfera Guia Trilíngue)

## 1. Resumo Executivo
Todas as entregas do ciclo definitivo do **DragonRage Studio** foram implementadas na branch `main` (sem `git push`), compiladas no **APK Release oficial assinado** e validadas ao vivo no **Retroid Pocket 5** (`1920×1080`, 16:9) e no **Anbernic RG Cube** (`720×720`, 1:1) nos **3 idiomas (PT-BR, EN e ES)**, com **scripts Lua desativados no RP5** para comprovação visual 100% limpa do motor nativo.

- **APK Release Oficial Assinado:** `APK/versao-jogavel/DragonRage-Estudio-GT3-Release.apk` (`289 MB`)
- **Bibliotecas Nativas Verificadas (`unzip -l`):** `libbt2.so` (`58,5 MB`, intocada), `libbt2online.so`, `libbt3.so` (`22,0 MB`), `libbt4dec.so` (`29,1 MB` + `assets/bt4dec/` sincronizado), `libbtbr.so` (`21,9 MB` + `assets/btbr/` sincronizado), `libstudiopreview.so` (`2,85 MB`), `libdrchd.so`, `libSDL3.so`, `libmain.so`, `libdatachannel.so`, `libtexfast.so`.
- **Mapa de Paridade 100% *Z Warriors*:** `docs/Z_WARRIORS_PARITY_MAP.md`

---

## 2. Commits Locais na Branch `main` (Sem `git push`)
1. `4eb8ff4a` — **Etapa 1:** Acesso direto ao DragonRage Studio pela Tela Inicial dos 4 jogos (`HorizontalPager` touch swipe + pílula `Jogos • Studio ▸` + `L1`/`R1` no controle físico, sem conflito com órbita 3D 360° nem com abas internas `L1`/`R1` do Estúdio).
2. `e4a8dfb2` — **Etapa 2:** Seletor dedicado de Jogo-Alvo (`BT3 | BT4 | BTBR`, BT2 isolado) na barra superior + card de seleção na primeira entrada com indicador de status da ISO/CHD e isolamento completo por jogo.
3. `dbe627ba` — **Etapa 3 (Importador 1-Clique):** Importador nativo de personagens modificados (`ISO / CHD / AFS / PAK / ZIP / 7Z / RAR / DRMOD`) com streaming ISO9660/`libchdr` (zero extração de 4 GB), filtro automático de heróis (`277 / 36290` no `PZS3US1.AFS`), prévia 3D ao vivo (`libstudiopreview.so`), captura de retrato 3D em 1 toque, atualização atômica de `enabled.txt` + `roster.txt`, limpeza automática de `.pak` de staging e correção de inicialização em `warrior_build` (`port/src/plat_mods.c` e `bt4/port/src/plat_mods.c`).
4. `ed41128b` — **Etapa 4 (Esfera Guia):** Onboarding interativo em 7 passos (`StudioGuideOverlay.kt`) reutilizando `MiniDragonBallMascot`, disparo automático 1× (`studio_guide_seen_v1`), reabertura pelo ícone `✦` no topo do Estúdio, transição automática Home → Estúdio no passo 2→3, suporte completo a touch e controle (`A` Próximo, `X`/`←` Voltar, `B`/`Start` Pular) e 100% XML trilíngue (PT-BR, EN, ES).
5. `ba7f4a2b` — **Paridade 100% *Z Warriors*:** Auditoria completa do código-fonte (`port_zw.c`, `plat_mods.c`, `zw_recipe.c`), mapa `docs/Z_WARRIORS_PARITY_MAP.md`, sub-abas organizadas em `StudioZWarriorsPanels.kt` (`Identidade`, `Peças (12)` + `4 Camadas Extras`, `Proporções` 8 sliders, `Cores & Luz`, `Estilo & Stats / 4 Z-Items`, `Animações (8)`, `Formas (4) & Fusões (3)`, `Poderes & Technique Lab` completo em 5 slots, gerenciador de mods em 1 toque e leitura/gravação bidirecional de `warrior.txt` sem perda de chaves).

---

## 3. Validação Real em Hardware (RP5 + RG Cube)

### 3.1 Esfera Guia nos 3 Idiomas (PT-BR / EN / ES — Zero Texto Cortado)
- **PT-BR (`dumps/estudio_onboarding/etapa5_guia_pt/`):** `rp5_step1.png`..`rp5_after_finish.png` e `cube_step1.png`..`cube_after_finish.png` — disparo automático na 1ª abertura, transição ao vivo Home → Estúdio 3D, beacons alinhados e 0 texto truncado (`...`).
- **EN (`dumps/estudio_onboarding/etapa5_guia_en/`):** `rp5_en_step1/6`, `cube_en_step6`, `rp5_studio_en.png` — validado via `cmd locale set-app-locales en-US` + reabertura pelo botão `✦`.
- **ES (`dumps/estudio_onboarding/etapa5_guia_es/`):** `cube_es_step1/6/7`, `rp5_studio_es.png` — mesmo o texto longo do Passo 6 + todas as 10 pílulas de formato (`.iso .chd .afs .pak .zip .7z .rar .drmod .png/.jpg .wav/.ogg`) cabem integralmente no **RG Cube (`720×720`)** sem corte.

### 3.2 Paridade 100% *Z Warriors* & Importador 1-Clique
- **Painéis no RP5 (`dumps/estudio_onboarding/etapa3_zwarriors_paridade/`):** `01_rp5_tab0_pecas12.png`, `02_rp5_tab0_proporcoes8.png`, `03_rp5_tab1_estilo_stats.png`, `04_rp5_tab1_formas_fusoes.png`, `05_rp5_tab2_techlab_top.png`, `06_rp5_tab2_techlab_sliders.png`, `07_rp5_tab6_mod_manager.png`, `08_rp5_bt3_live_combat_after_parity.png` (**60 FPS · 100%**, ZERO `#ffffffff` paint após fix de `memset`).
- **Importador 1-Clique (`dumps/estudio_onboarding/etapa3_importador_pak/`):** streaming real de `PZS3US1.AFS`, prévia 3D de `.pak` extraído sob demanda, instalação isolada em `mods/st_teen_gohan_c1_addon/imported_body.pak` e combate real em 60 FPS sem sobrescrever originais.

### 3.3 Regressão dos 4 Motores + Limpeza de Scripts Lua no RP5
- **Scripts Lua desativados no RP5:** `modern_hud=0`, `modern_camera=0`, `sparking_vfx=0` (`bt3_mods.txt`) e `hud_style=0`, `camera_style=0` (`bt3_settings.txt`) em BT3, BT4 e BTBR.
- **BT3 (`libbt3.so`):** **60 FPS · 100%** no Treino e no Modo Duelo (`dumps/estudio_onboarding/etapa3_zwarriors_paridade/08_rp5_bt3_live_combat_after_parity.png`).
- **BTBR Beta 5 (`libbtbr.so`):** isolamento verificado (`01_rp5_studio_btbr_isolated.png`) + combate real **60 FPS · 100% ("Lutem!")** (`02_rp5_btbr_live_combat.png`).
- **BT4 (`libbt4dec.so`):** isolamento verificado (`03_rp5_studio_bt4_isolated.png`) + combate real **99% speed** (`04_rp5_bt4_live_combat.png`), zero SIGSEGV com `assets/bt4dec/` sincronizado.
- **BT2 recomp (`libbt2.so`):** launcher e biblioteca `58,5 MB` 100% intactos (`05_rp5_bt2_home.png`, `06_rp5_bt2_boot_ok.png`; ISO de BT2 não configurada no RP5).

---

## 4. Vídeos Compactos Auditados (Personagem Completo & Mapa Completo: Estúdio → Treino → Modo Duelo)
Gravados ao vivo no **Retroid Pocket 5 (`1920×1080`)**, **sem scripts Lua**, **sem *Press START*** e **sem Attract Mode**, convertidos com `ffmpeg` (`960×540`, `30 FPS`, `libx264`, `yuv420p`, `+faststart`, `< 8 MB`) e auditados quadro a quadro:

1. **Personagem Completo (Criação → Captura 3D → Treino `7 Hits / 6 Hits 9000` → Modo Duelo Seleção Addons + Combate Ativo `5 Hits 1450`):**
   - Vídeo: `dumps/discord_videos/estudio_personagem_treino_duelo_discord.mp4` (`6,6 MB`)
   - Auditoria: `dumps/estudio_onboarding/video_audit/char_full/thumb_01..08.png`, `proof_treino_gohan_eclipse.png`, `proof_duel_charsel_addon.png`, `proof_duel_combat_active.png`.
2. **Mapa Completo (Criação `Arena Custom` / `Planeta Namek` Maquete 3D → Treino 60 FPS → Modo Duelo Seleção de Cenários exibindo `Arena Custom` e `Arena Caos (Addon)` + Combate Ativo 60 FPS):**
   - Vídeo: `dumps/discord_videos/estudio_mapa_treino_duelo_discord.mp4` (`4,3 MB`)
   - Auditoria: `dumps/estudio_onboarding/video_audit/map_full/thumb_01..08.png`, `proof_studio_map_3d.png`, `proof_map_treino_combat.png`, `proof_duel_combat_arena_custom.png`.
