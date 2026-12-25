# Relatório Final Consolidado — GT3 Revisited Delta, Estúdio de Criação Multi-Jogo, Anti-Cheat Online & APK Release

**Projeto:** Dragon Rage (`main`)  
**Data:** 25/12/2026  
**Bancada ADB exclusiva utilizada:**
- **Anbernic RG Cube** (`192.168.1.184:5555`) — Unisoc T820 / Arm Mali-G57 MC4 (`v1.r40p0`), tela 1:1 `720×720`
- **Retroid Pocket 5** (`192.168.1.89:5555`) — Snapdragon 865 / Adreno 650 (Turnip `Mesa 27.0.0-devel` + OpenGL ES 3.2 `V@0746.0`), tela 16:9 `1920×1080`

**Proteção de commits anteriores confirmada:**
- **`40608be2`** (BTBR Beta 5 Áudio/Vozes PT-BR, pan estéreo sem clipping, `ADXT_GetStat`, fade monofônico, guarda trajes 8/9, `talkTbl`, nomes UTF-16LE, 10 trajes e 76 estágios) — **100% preservado, 0 regressões**.
- **`eb703b49`** (GPU Passada 2: `gsfast.frag` FP16 Early-Z, fix Early-Z BT4, Fast Post-FX 0,5×, coalescência de draws, DRS 0.75x–1.0x, `bt3_gl_progcache.bin` e preset 60 FPS Low-End) — **100% preservado e superado**.
- **BT2 (`libbt2.so` recomp)** — **100% intacto** (zero alterações em código nativo `bt2/` nem exposição do Estúdio no BT2).

---

## 1. Fase 1 — Delta Final *GT3 Revisited* (Android) + Validação em Gameplay
**Commit local:** `43782648`  
**Evidências:** `dumps/update_completo/fase1_gt3_delta/`

### Complementos implementados em BT3 (`libbt3.so`), BT4 (`libbt4dec.so`) e BTBR (`libbtbr.so`)
1. **Memória de DRS (`dynamic_start`):** salva automaticamente a escala estável (`gsScale4`) ao sair da luta ou ir para segundo plano (`GsGpu_DrsFlush`) e restaura no boot seguinte sem engasgos iniciais (resetada ao alterar resolução/preset manualmente).
2. **Cache Persistente de Pipelines Vulkan `DRVKPC2` + Warm-up:** cabeçalho v2 em `loader.c` valida `vendorID + deviceID + driverVersion + pipelineCacheUUID + hash(deviceName)` + checksum FNV-1a (invalidação automática segura ao alternar Vendor ↔ Mesa Turnip), somado ao pré-aquecimento de `+8` pipelines comuns (`gsfast.frag` bit 30, `gsnz`, 2D UI) em `pipelines_preload()`.
3. **Cadência Real do Painel Android (`60 Hz` vs `Max Hz`) + Governador Térmico Leve:** `GameActivity.applyPreferredRefreshRate(fps, zeroFgActive)` solicita **60 Hz real** quando `ZeroFG` está desligado (alvo ≤ 60 FPS) e **taxa máxima suportada** quando `ZeroFG` está ligado; `GsAdpf_ThermalLevel()` alimenta `GsGpu_DrsTick()` com antecipação térmica suave (`warm` / `hot`).
4. **Gestão de RAM/Staging + SPU2 Low-End (`spu_fast`) + Flight Recorder `VK_ERROR_DEVICE_LOST`:** `staging_trim()` libera buffers de upload/vídeo ociosos entre lutas e ao entrar nos menus; `spu_fast` reduz carga de CPU da thread de efeitos sonoros mantendo 100% intactas as correções de dublagem de `40608be2`; ring buffer circular *signal-safe* (`64` entradas) despeja diagnóstico em `vk_device_lost.log` se um driver mobile falhar com `VK_ERROR_DEVICE_LOST`.

### Medições ao vivo em gameplay (Fase 1)
| Dispositivo | Motor / Backend | Resultado Medido | Observações |
|---|---|---|---|
| **Retroid Pocket 5** | **BT3 Vulkan (2× 1080p)** | **`60 FPS · 100%`** (`58,4–59,9 pictures/s`, `draws 0,78 ms`, `presenting 0,57 ms`) | Logcat confirmou `display: target 60fps (zeroFg=false) -> mode 1 at 60.0 Hz` |
| **Retroid Pocket 5** | **BT4 (`libbt4dec.so`) Vulkan (2× 1080p)** | **`60 FPS · 100%`** (`58,9 pictures/s`, `draws 0,93 ms`, `11,3 passes`) | Warm-up `+8` eliminou queda transitória de 1ª luta (antes 42–52,9 FPS) |
| **Retroid Pocket 5** | **BTBR OpenGL ES 3.2** | **`100%` (`59,9–60,0 blanks/s`)** | `spu2 low-end interpolation: on`, áudio limpo |
| **Anbernic RG Cube** | **BTBR Vulkan (`60 FPS Low-End`)** | **`53,4 pictures/s` (`97%` speed, `draws 1,05 ms`, `10,5 passes`)** | Cache `DRVKPC2` 421 KB carregado em `2 ms`; `97 (+8 warmup)` pipelines em `40 ms` |
| **Anbernic RG Cube** | **BT3 OpenGL ES 3.2 (`60 FPS Low-End`)** | **`54 FPS · 100%`** (`38°C`, `CPU 15%`) | Cache binário `24 loaded, 0 compiled`, zero artefatos |

---

## 2. Fase 2 — UI Blindada do Estúdio de Criação (Touch + Controle Físico)
**Commit local:** `e73dbe9f`  
**Evidências:** `dumps/update_completo/fase2_estudio_ui/` (todas as 7 abas em `720×720` RG Cube e `1920×1080` Split View RP5)

### Checklist validado nos dois formatos de tela
- [x] **Identidade visual fiel à launcher:** grafite escuro, vidro fosco, acentos laranja/âmbar Dragon Ball (`Dbz.SaiyanGold`) e foco destacado ciano/dourado (`gamepadFocusRing`).
- [x] **Zero texto cortado (`...`) ou sobreposto:** Split View responsivo em 16:9 (`screenWidthDp >= 720`, largura relaxada para `1280.dp` no Estúdio) e layout vertical compacto com abas roláveis auto-centralizadas (`LaunchedEffect(activeTab)`) em `720×720` (RG Cube).
- [x] **Sliders Anti-Trava (`AntiTrapSlider`):** aplicado em todo o Estúdio e integrado ao `StepSlider` global (Gráficos, Configurações, Controles, Mods e BT2). `←`/`→` ajusta em passos limpos com SFX e **`↑`/`↓` libera imediatamente o foco** via `focusManager.moveFocus(Up/Down)` (`Slider` interno com `canFocus = false` para nunca sequestrar o D-Pad mantendo arraste touch suave).
- [x] **Navegação determinística por controle físico:** `L1`/`R1` (`ctl.subTabHandler`) alterna entre as 7 abas do Estúdio (`Personagens`, `Combos`, `Poderes`, `Vozes`, `Animações`, `Mapas`, `Pacotes`) sem saltar acidentalmente para abas da launcher; `A` confirma; `B` volta um nível sem fechar o app.

---

## 3. Fase 3 — Motor do Estúdio de Criação Multi-Jogo (Modo Addon — BT3, BT4 e BTBR)
**Commit local:** `5fd2ae98` (+ ajuste de IDs exatos & `pak3br1` em `28a5b4c2`)

- **Personagens Addon (`mods/<slug>/warrior.txt` + `studio.json` + retratos PNG/JPG alpha):**
  - Nunca substitui personagens originais; herda base estrutural válida (física, colisão, câmera e esqueleto) usando IDs numéricos exatos (`kName[]` 0-based) compatíveis com BT3, BT4 e BTBR.
  - Compila nativamente no motor: textura de traje danificado (`damage=1..3`), escala corporal (`bodyscale=50..200`), postura (`stance`), estilo (`style`), finalizadores (`finishers`), poderes nativos (`blast1_1..ultimate` com trava anti-Gigante em `StudioCatalog.isPowerCompatible`), cores customizadas de feixe/aura (`blast2_1colour`, `ultimatecolour`, `aura`), barras de Ki (20.000 unidades/barra), escala de FX e multiplicador de dano via Technique Lab (`lab_blast*`), cadeia de transformações (`form1..4`), retratos PNG com transparência preservada (`portrait_src.png`, `hd_0.png`, `hud_photo.raw`, `hud_photo_hd.raw`), keyframes de animação (`studio_anim.txt`) e gatilhos de voz customizada `.wav` (`PortStudio_PlayCustomVoice`).
  - **Trava obrigatória no BTBR:** `PortStudio_PlayCustomVoice(..., int isAddonSlot)` dispara **exclusivamente** para slots/trajes Addon (`addon_only=1`), preservando 100% dos trajes nativos `0..9` da Beta 5.
- **Mapas Addon (`stages/<slug>.studio.txt` + `.studio.json` + `.png` + `.unk` opcional):**
  - Registrados em `port/src/plat_stages.c` e `bt4/port/src/plat_stages.c` a partir de `PORT_STAGE_FIRST` (`0x24`, `0x25`, `0x26`...) sem substituir nenhum estágio do disco.
  - Redirecionamento `@disc:` em `plat_fcache.c` permite criar Mapas Addon válidos diretamente a partir de qualquer geometria base da ISO/CHD sem duplicar `.pak` gigantes; `src/battle/tag_stage.c` aplica `PortStages_StudioBoundsPct()` via `Port_TagStageScale()` para redimensionar geometria e paredes da arena.
- **Preview ao vivo + Botão "Testar no Jogo" (1 toque) + Pacotes portáteis `.drmod`/`.zip`:**
  - `GameActivity.kt` consome `studio_test_request.txt` (`BT3_STUDIO_CHAR`, `BT3_STUDIO_STAGE`, `BT3_STUDIO_DUMMY`, `BT3_STUDIO_INF_KI`), entrando direto na arena de teste com o personagem/mapa em edição e retornando à mesma aba do Estúdio ao sair.

---

## 4. Fase 4 — Proteção Anti-Cheat Obrigatória no Online
**Commit local:** `aee0edd6`  
**Evidências:** `dumps/update_completo/fase4_anticheat/`

- **Online Ranked e Online Público Padrão (TBO `Partida Rápida` / `Partida Ranqueada`, Dragon Net e `Match_Begin`):**
  - `Port_StudioAntiCheatStatus()` (em `port/src/plat_fprint.c` e `bt4/port/src/plat_fprint.c`) bloqueia automaticamente na UI (`ui_dragonnet.inc`), na entrada de fila (`Port_LobbyStartQuick`, `DrRanked_Search`) e na camada de protocolo (`Match_Begin`) qualquer cliente com Personagens Addon ativos, Mapas Addon ou tabelas de combate/dano/Ki/moveset modificadas.
  - **Prova ao vivo no Retroid Pocket 5:**
    `bt3: anticheat: BLOCKED Public Quick Match: ANTI-CHEAT: 1 personagem(ns) Addon/Estudio ativo(s) bloqueado(s) no Online Ranked/Publico (hash a1212a31). Desative no Estudio/Mods.`
    (Hash idêntico `A1212A31` exibido simultaneamente no card Anti-Cheat da aba `Pacotes` do Estúdio!)
- **Salas Privadas / Custom (Não-Ranqueadas):**
  - Toggle explícito do host em `screen_create`: **`Permitir Custom (Sem ELO)`** (`net_allow_custom`).
  - `Port_StudioPackageHash()` é misturado ao `Port_DataFingerprint()` verificado no handshake `LNO_DATA` (`net_lobby.c`), exigindo pacote/hash idêntico nos dois jogadores para garantir zero desync.

---

## 5. Fase 5 — Prova Real 3 Personagens × 3 Mapas (Round-Trip + Gameplay)
**Commit local:** `28a5b4c2`  
**Evidências:** `dumps/update_completo/fase5_validacao_3x3/`

### 6 Pacotes Portáteis Exportados → Limpos → Reimportados (*Round-Trip* 100% íntegro)
- **Personagens Addon:**
  1. `st_goku_solar.drmod` (`40 KB`) — **Goku Solar (Addon)** (base `Goku (Med)` id `1`, traje danificado Nv.2, escala `105%`, aura `#F97316`, feixes `#F97316`/`#38BDF8`/`#FACC15`, Blast 2 `2 barras Ki`, dano `150%`, retrato PNG alpha, voz `.wav`)
  2. `st_vegeta_eclipse.drmod` (`41 KB`) — **Vegeta Eclipse (Addon)** (base `Vegeta (2nd Form)` id `34`, aura `#A855F7`, feixes `#A855F7`/`#EC4899`, Blast 2 `2 barras Ki`, Ultimate `3 barras Ki`, dano `140%`, retrato PNG alpha, voz `.wav`)
  3. `st_broly_caos.drmod` (`41 KB`) — **Broly Caos (Addon)** (base `Broly LSSJ` id `133`, traje danificado Nv.3, escala `115%`, aura `#22C55E`, feixe `#22C55E`, dano `160%`, retrato PNG alpha, voz `.wav`)
- **Mapas Addon:**
  1. `stage_st_templo_solar.drmod` (`12 KB`) — **Templo Solar (Addon)** (base `Templo de Kami`, Pôr do Sol, Brasas/Fogo, `#F97316`, limites `120%`)
  2. `stage_st_namek_noturno.drmod` (`13 KB`) — **Namek Noturno (Addon)** (base `Planeta Namek`, Noite Estrelada, Trovoada, `#38BDF8`, limites `130%`)
  3. `stage_st_arena_caos.drmod` (`12 KB`) — **Arena Caos (Addon)** (base `Jogos de Cell`, Tempestade Vermelha, `#EF4444`, limites `110%`)

### Resultados validados ao vivo nos 3 jogos (BT3, BT4 e BTBR)
- **BT3 (RP5 + RG Cube):** 3/3 personagens compilados nativamente com **0 erros** (`11–12 texturas rasgadas` de traje danificado em `Goku_1_3p_dmg.pak`/`4p_dmg.pak`, auras e feixes recoloridos em `st_goku_solar`, `st_vegeta_eclipse` e `st_broly_caos`) + 3/3 mapas Addon montados (`id=0x24`, `0x25`, `0x26`) + combate real a `57,4–60 FPS` no RP5 e `100%` no RG Cube.
- **BTBR Beta 5 (RP5 + RG Cube):** 3/3 mapas Addon montados via `@disc:pak3br1/` + combate real a `59,9 FPS` (`100%`) no RP5 e `53,4 FPS` (`97%`) no RG Cube com **0 erros de áudio/ADX** (dublagem PT-BR 100% limpa).
- **BT4 (`libbt4dec.so` — RP5):** combate real a `58,9–60 FPS` (`98%–100%`), zero crashes, zero artefatos.
- **BT2 (`libbt2.so` recomp):** 100% intacto e isolado.

---

## 6. Fase 6 — 2 Vídeos Compactos para Discord + APK Release Oficial

### Vídeos Passo a Passo Prontos para Anúncio no Discord
Gravados diretamente no **Retroid Pocket 5 (16:9)** e comprimidos com `ffmpeg` (`H.264`, `yuv420p`, `30 FPS`, `+faststart`, **alvo ≤ 8 MB / teto < 9,5 MB**), conferidos via `ffprobe` e inspeção visual de **6 thumbnails** (`dumps/discord_videos/thumbs/`):

| Vídeo | Caminho | Resolução / FPS | Duração | Tamanho Exato | Status Discord |
|---|---|---|---:|---:|---|
| **1. Criação de Personagem + Gameplay** | `dumps/discord_videos/estudio_criacao_personagem_discord.mp4` | `960×540` @ `30 FPS` (`H.264`, `yuv420p`) | `46,0 s` | **`3,22 MB`** (`3.373.094 B`) | **Aprovado (≤ 8 MB, textos e combate nítidos)** |
| **2. Criação de Mapa + Gameplay** | `dumps/discord_videos/estudio_criacao_mapa_discord.mp4` | `960×540` @ `30 FPS` (`H.264`, `yuv420p`) | `42,0 s` | **`2,17 MB`** (`2.279.894 B`) | **Aprovado (≤ 8 MB, textos e combate nítidos)** |

### APK Release Oficial Assinado
- **Caminho:** `APK/versao-jogavel/DragonRage-Estudio-GT3-Release.apk` (`288 MB`, instalação por cima validada via `adb install -r` preservando saves/configs em ambos os aparelhos).
- **Bibliotecas nativas verificadas via `unzip -l`:**
  - `lib/arm64-v8a/libbt2.so` (`58,5 MB`) — BT2 recomp intacto
  - `lib/arm64-v8a/libbt2online.so` (`1,34 MB`)
  - `lib/arm64-v8a/libbt3.so` (`22,0 MB`)
  - `lib/arm64-v8a/libbt4dec.so` (`29,1 MB`)
  - `lib/arm64-v8a/libbtbr.so` (`21,9 MB`)
  - `lib/arm64-v8a/libSDL3.so` (`2,85 MB`)
  - `lib/arm64-v8a/libdatachannel.so` (`6,32 MB`)
  - `lib/arm64-v8a/libmain.so` (`1,29 MB`, incluindo suporte `.chd` + cache Vulkan `DRVKPC2`)

---

## 7. Histórico de Commits Locais na Branch `main` (Sem `git push`)
1. `40608be2` — `fix(btbr): definitive Beta 5 PT-BR audio/voice fixes, UTF-16LE names, 10 costumes and 76-stage previews`
2. `eb703b49` — `perf(gpu): Passada 2 Vulkan + OpenGL ES 3.2 (FP16 gsfast, Fast Post-FX, DRS, tile discard, GL binary cache) + benchmark report`
3. `43782648` — `perf(android): Fase 1 GT3 Revisited delta (DRS memory, DRVKPC2 cache + warmup, 60Hz/MaxHz panel, thermal governor, staging trim, SPU2 low-end, VK_ERROR_DEVICE_LOST flight recorder)`
4. `e73dbe9f` — `feat(studio-ui): Fase 2 Creation Studio UI (responsive Split View + 720x720, zero truncation, AntiTrapSlider & deterministic gamepad nav)`
5. `5fd2ae98` — `feat(studio-engine): Fase 3 multi-game Addon engine (BT3/BT4/BTBR warrior.txt Technique Lab, @disc Stage Addons + arena scaling, BTBR-safe custom voice, 1-tap Testar no Jogo)`
6. `aee0edd6` — `feat(anticheat): Fase 4 mandatory Online Ranked & Public anti-cheat + Private Custom Room hash-matched toggle (BT3/BT4/BTBR)`
7. `28a5b4c2` — `fix(studio): Fase 5 exact kName fighter IDs (BT3/BT4/BTBR) + BTBR pak3br1 warrior_src support (3x3 round-trip validated)`
8. *(Commit final desta fase)* — `docs(release): Fase 6 final consolidated report (GT3 delta, Creation Studio, Anti-Cheat, 3x3 validation, Discord videos & signed Release APK)`
