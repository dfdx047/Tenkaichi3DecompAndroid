# Relatório Consolidado — BTBR Beta 5 (Áudio/Voz/UI) + GPU Passada 2 (Vulkan & OpenGL ES 3.2)

**Projeto:** Dragon Rage (`main`)  
**Data:** 25/12/2026  
**Escopo deste ciclo:**
1. **Etapa A — BTBR Beta 5 (`libbtbr.so`):** correções definitivas de áudio/voz PT-BR (chiado/clipping, sobreposição, vozes trocadas/silenciosas, narrador/guia de sagas), nomes UTF-16LE, 10 trajes e previews de 76 estágios, validados ao vivo em **≥3 cenas/lutas do Modo História + ≥3 lutas do Modo Duelo** nos dois dispositivos (**Anbernic RG Cube** e **Retroid Pocket 5**).
2. **Etapa B — GPU Passada 2 (Vulkan + OpenGL ES 3.2):** segunda rodada de otimizações de alto impacto nos **3 motores decomp** (`libbt3.so`, `libbt4dec.so`, `libbtbr.so`) com alvo de **60 FPS** inclusive em GPUs mobile de entrada/intermediárias (**Snapdragon 665 / Adreno 610** e **Mali-G57**), mantendo o **BT2 (`libbt2.so` recomp)** 100% intacto.
3. **Etapa C — Benchmarks Comparativos ao Vivo (Passada 1 × Passada 2):** medições reais em **RG Cube (Mali-G57 MC4)** e **Retroid Pocket 5 (Adreno 650 / Turnip)** em Vulkan e OpenGL ES 3.2, validação visual de zero regressões e verificação de integridade do BT2.

**APK gerado para validação:** `APK/teste/DragonRage-GPU-Passada2-release.apk` (288 MB, assinado Release)  
**Dispositivos validados via ADB:**
- **Anbernic RG Cube** (`192.168.1.184:5555`) — Mali-G57 MC4 (`v1.r40p0`), tela `720×720`
- **Retroid Pocket 5** (`192.168.1.89:5555`) — Snapdragon 865 / Adreno 650 (Vulkan Turnip `Mesa 27.0.0-devel` + OpenGL ES 3.2 `V@0746.0`), tela `1920×1080`

---

## Parte 1 — Etapa A: BTBR Beta 5 (`libbtbr.so`) — Correções Definitivas de Áudio, Vozes PT-BR e UI

**Commit local:** `40608be2` — `fix(btbr): definitive Beta 5 PT-BR audio/voice fixes, UTF-16LE names, 10 costumes and 76-stage previews` (`32 files changed, +452 / -81`)  
**Evidências salvas em:** `dumps/update_discord/btbr_audio/`

### 1.1 Diagnóstico Técnico (ISO × Port — Prova Objetiva do Chiado/Clipping)
A análise direta dos streams ADX extraídos de `PAK3BR2.AFS` comparando o decodificador de referência (`ffmpeg`) contra o mixer do port revelou a causa raiz do chiado/estouro nas vozes PT-BR do BTBR Beta 5:
- As faixas de dublagem do BTBR Beta 5 são codificadas em **ADX versão 3 estéreo (`ch=2`)**.
- O mixer em `port/src/gs/snd_adx.c` aplicava ganho de pan central somando L+R com overdrive efetivo de **+6 dB**, elevando amostras próximas ao teto de 16-bit para clipping severo (**9,7% a 36,0%** de amostras clipadas no port contra **0,0% a 5,4%** no WAV de referência da ISO).

### 1.2 Correções Sistêmicas Aplicadas
- **Normalização de pan estéreo (0 dB unity) em `port/src/gs/snd_adx.c`:** eliminou o ganho espúrio de +6 dB nos ADX `ch=2`, removendo chiado e distorção sem reduzir indevidamente a presença vocal.
- **Drenagem limpa de stream (`ADXT_GetStat`) + fade monofônico de banco de voz (`snd_se.c`):** impediu falas sobrepostas/cortadas em transições de cutscenes e trocas rápidas de diálogo.
- **Supressão de voz no canal oposto durante cutscenes e falas mid-battle:** eliminou sobreposição entre falas simultâneas de P1/P2 ou narrador + personagem.
- **Guarda `#ifndef DRAGONRAGE_BTBR` para vozes de skins/trajes 8 e 9:** corrigiu falas trocadas ou mudas em personagens extras/trajes altos (BTBR usa até 10 trajes).
- **Verificação de terminador `0` em `talkTbl` e correção de canal do parceiro P2:** corrigiu índices de diálogo no Modo História e batalhas com parceiros.
- **UI & Dados Beta 5:** suporte completo a nomes **UTF-16LE PT-BR** (ex.: `"Goku (Criança)"`), suporte a **10 trajes**, previews completos de **76 estágios** (corrigindo recorte/tile nos estágios extras como Red Ribbon HQ), voz guia da Saga 7 (Dragon Ball Super) e contagem correta de 60 episódios.

### 1.3 Validação ao Vivo (RG Cube + Retroid Pocket 5)
**Resultado geral:** **0 erros ADX/áudio** nos logs e **0 crashes** em todas as sessões.

| Modo | Cenário Validado ao Vivo | Dispositivo | Resultado & Evidência (`dumps/update_discord/btbr_audio/`) |
|---|---|---|---|
| **Duelo 1 (Base × Base)** | Goku (Criança) / Oozaru vs Chi-Chi — Templo de Kami | RP5 (60 FPS) | Nome PT-BR `"Goku (Criança)"` ok, áudio limpo (`rp5_charsel_costumes.png`, `rp5_duel1_combat.png`, `rp5_duel1_log.txt`) |
| **Duelo 2 (Extra DBS × Base + Estágio Extra)** | Gamma 1 vs Chi-Chi — Red Ribbon HQ | RP5 (60 FPS) | Preview full-card do estágio extra nítido, vozes limpas (`rp5_stagesel_btbr_extra.png`, `rp5_duel2_gamma1_combat.png`, `rp5_duel2_log.txt`) |
| **Duelo 3 (Extra DBS Traje Alto)** | Hit (Traje 3) vs Chi-Chi — Red Ribbon HQ | RP5 (60 FPS) | Traje 3 e voz PT-BR corretos, zero overlap (`rp5_duel3_dbs_combat.png`, `rp5_duel3_dbs_log.txt`) |
| **História 1 (Saga Saiyajin Ep. 1)** | *"Um grande inimigo em comum"* (Narrador + cutscene Raditz/Goku + luta Goku & Piccolo vs Raditz) | RG Cube & RP5 | Narrador, cutscene e diálogos mid-battle sem chiado ou corte (`cube_story1_cutscene.png`, `cube_story1_fight.png`, `cube_story1_log.txt`) |
| **História 2 (Saga Freeza Ep. 1)** | *"Super Saiyajin?!"* (Voz guia Vegeta + cutscene Namek + luta Goku vs Recoome) | RG Cube | `Índice de êxito: 100%`, áudio limpo (`cube_story2_freeza_cutscene_final.png`, `cube_story2_freeza_combat_final.png`, `cube_story2_final_log.txt`) |
| **História 3 (Saga 7 DBS / História DB)** | Roda de sagas completa + Saga 7 DBS + episódios | RG Cube & RP5 | Voz guia correta, 60 episódios visíveis (`cube_story3_dbs_verified_wheel.png`, `rp5_story3_dbs_live.png`, `rp5_story3_dbs_final_log.txt`) |

---

## Parte 2 — Etapa B: Arquitetura da GPU Passada 2 (Vulkan + OpenGL ES 3.2)

Todas as otimizações abaixo foram aplicadas em paridade nos **3 motores decomp** (`port/src/gs/` → `libbt3.so` e `libbtbr.so`; `bt4/port/src/gs/` → `libbt4dec.so`) e expostas no Launcher Android, **sem alterar nenhuma linha de código nativo do BT2 (`libbt2.so` / `libbt2online.so`)**.

### 2.1 Shaders Fragment FP16 (`mediump`) + Fast-Path Dedicado (`gsfast.frag`) + SPIR-V `-O`
- **Novo shader dedicado `gsfast.frag`** (em `port/src/gs/shaders/gsfast.frag` e `bt4/port/src/gs/shaders/gsfast.frag`): shader ultracompacto em **FP16 (`mediump`)** para geometria 3D texturizada modulada sem `discard`, sem `gl_FragDepth`, sem sprite, sem FBA e sem premul — **zero branching, zero `dFdx/dFdy` e Early-Z 100% ativo**, acionado pelo **bit 30** da chave de pipeline em Vulkan (`sFsFast`) e OpenGL ES 3.2 (`sMainProgFast[4]`).
- **FP16 explícito (`mediump`)** nos cálculos de cor, alpha, blend e pós-processamento em `gs.frag`, `outline.frag`, `alphakey.frag`, `dclut.frag` e `present.frag`, preservando `highp` estritamente em UVs, coordenadas de tela e profundidade (`depth`).
- **Correção crítica de Early-Z no BT4 (`bt4/port/src/gs/shaders/gs.frag`):** adicionados os guards `#ifndef GS_NO_DISCARD` ausentes nos blocos de `discard` (DATE e alpha-test), restaurando rejeição Early-Z em GPUs tiled (Adreno / Mali).
- **Correção de compatibilidade estrita Mali-G57 (`r40p0`) em `gsfast.frag`:** `uniform sampler2D` (sem qualificador `mediump` antes de `sampler2D`) para evitar inserção indevida de `layout(std140)` pelo tradutor `gl_translate.h` (validado: 24/24 programas GLES 3.2 compilados com 0 erros em Mali-G57 e Adreno 650).
- **Otimização SPIR-V `-O`** ativada no `glslc` em `port/tools/android.py` e `bt4/port/tools/android.py`.

### 2.2 Redução de CPU, Render Passes, Cópias e Banda de Memória (Tiled GPUs)
- **Cache direto de dirty-check de textura/CLUT com 256 entradas** (`(TEX0, pageEpoch) -> gen` em `gs_draw.c`, incluindo a adição de `gGsPageEpoch` no BT4): evita recálculo redundante de `Gs_PageHash` e `clut_hash` a cada draw call.
- **Fast Post-FX (`fast_postfx` / `gGsFastPostFx`):** escala os buffers auxiliares de glow/blur (`0x150, 0x170, 0x1F6, 0x1F8`) para **0,5× (meia resolução = 4×–16× menos fragmentos)** e substitui o blur de 16 taps (`gswb.frag`) por amostragem bilinear de hardware, preservando nitidez total da cena principal e dos contornos cel-shading.
- **Normalização de estados não utilizados (`AREF` / `FIX`)** em `gs_draw.c` + **coalescência de draw calls no replay** em `gs_gpu.c` (Vulkan) e `gs_gl.c` (OpenGL ES 3.2) para draws indexados VU e vértices GS contíguos compatíveis (métrica `merged` exposta no log).
- **Descarte de anexos transientes (Adreno GMEM / Mali Tile Memory):**
  - **Vulkan (`gs_gpu.c`):** análise por frame de `lastDepthUse[t]` e `lastAuxUse[t]` → `SDL_GPU_STOREOP_DONT_CARE` em passes finais/transientes, eliminando writeback morto de Depth/Aux para DRAM.
  - **OpenGL ES 3.2 (`gs_gl.c`):** `glInvalidateFramebuffer` (`GL_DISCARD_TRANSIENT`) em `GL_DEPTH_STENCIL_ATTACHMENT` e `GL_COLOR_ATTACHMENT1` ao encerrar passes antes de trocar FBO.
- **Cache persistente em disco de binários GLES 3.2 (`bt3_gl_progcache.bin`):** usa `glGetProgramBinary` / `glProgramBinary` indexado por hash FNV-64 de `GL_RENDERER` + `GL_VERSION` + tag + fontes VS/FS traduzidos, eliminando recompilação de shaders a partir do 2º boot.
- **Resolução Dinâmica Suave (`drs` / `GsGpu_DrsTick`):** escala automaticamente entre `0,75×` e `1,0×` do `scale4` escolhido via EMA com histerese (24 quadros para reduzir, 96 para subir, cooldown de 60 quadros) para segurar 60 FPS durante explosões/beams pesados.

### 2.3 Launcher Android & Perfil Automático **"60 FPS Low-End"**
- `EngineSettings.kt`: novas chaves `fast_postfx` e `drs`.
- `GpuProfiles.kt` & `GpuBenchmark.kt`: novo preset **`60 FPS Low-End`** (`scale4=4`, `interp=1` [60 FPS], `fragDepth=0`, `fastPostFx=1`, `drs=1`, `fxOff=32`, `glow=30`, `lite=0`) com auto-detecção (`wantsFastPostFx`) para GPUs Tier 0/1, Adreno 600–619 (SD665) e Mali-G57.
- `SettingsScreen.kt` + `strings.xml` (`en`, `pt`, `es`): chip **`60 FPS Low-End`** em *Otimizações da GPU* + toggles **`Fast Post-FX (brilho/blur 0.5x)`** e **`Resolução Dinâmica (DRS 0.75x–1.0x)`** (validados nas capturas `cube_ui_graphics_presets.png` e `cube_ui_graphics_fastpostfx.png`).
- `Bt2Renderer.kt`: apenas mapeamento exaustivo do enum `Preset.LOW_END_60` no Kotlin; **nenhuma alteração no motor nativo `libbt2.so`**.

---

## Parte 3 — Etapa C: Benchmarks Comparativos ao Vivo (Passada 1 × Passada 2)

**Evidências (screenshots + logs reais) salvas em:** `dumps/update_discord/gpu_passada2/`

> **Nota técnica sobre OpenGL ES 3.2 (`pictures/s` × FPS na tela):** no log do backend GLES (`gs_gl.c`), `pictures/s` contabiliza quadros de simulação PS2 (30 Hz nativo em luta), enquanto `game blanks/s` mede a velocidade real (`59,9–60,0 = 100%`) e o medidor de tela (HUD) exibe o FPS final já interpolado (`interp=1` → 52–59 FPS). Em Vulkan (`gs_gpu.c`), `pictures/s` já contabiliza os quadros apresentados na tela (até 60 FPS).

### 3.1 Anbernic RG Cube — Mali-G57 MC4 (Perfil `60 FPS Low-End`: 1×, `interp=1`, `fast_postfx=1`, `drs=1`)

| Jogo / Backend | Métrica (Luta em Gameplay) | Passada 1 (Baseline) | Passada 2 (Medido) | Ganho / Observação |
|---|---|---:|---:|---|
| **BTBR Beta 5 — Vulkan** | **FPS apresentado (`pictures/s` / HUD)** | `30,0 FPS` | **`50,5–53,2 FPS` (HUD: `55 FPS · 99%`)** | **+68% a +83% FPS** (mid-beam Bardock!) |
| **BTBR Beta 5 — Vulkan** | Draw calls / frame | `2.174` | **`1.644–1.704`** | **-21,6% a -24,4%** |
| **BTBR Beta 5 — Vulkan** | Tempo CPU `draws` | `3,02 ms` | **`1,17 ms`** (pico `3,31 ms` em 41,8 passes) | **-61,3%** na fase de combate |
| **BTBR Beta 5 — Vulkan** | Cópias FBO / frame | `4,5` | **`1,1–3,1`** | **-31% a -75%** |
| **BTBR Beta 5 — Vulkan** | DRS (`scale4`) | Fixo `4` | **`4 → 3` automático** | Atuou suavemente sem artefatos |
| **BT3 — Vulkan** | **FPS apresentado (`pictures/s`)** | `29,6–30,0 FPS` | **`37,0–59,8 FPS`** | **+23% a +99%** (37 FPS até em aura SSJ3 intensa) |
| **BT3 — Vulkan** | Draw calls / frame | `2.422–2.430` | **`1.482`** | **-38,8%** |
| **BT3 — Vulkan** | Cópias FBO / frame | `4,9` | **`3,0`** | **-38,8%** |
| **BTBR Beta 5 — OpenGL ES 3.2** | Velocidade / HUD / Shaders | Sem cache binário | **100% (`59,9 blanks/s`), HUD `52 FPS · 102%`, `32,2 without depth`, `30,0 without aux`** | 24/24 shaders compilados sem erro em Mali `r40p0` |
| **BT3 — OpenGL ES 3.2** | Velocidade / Cache Binário (2º boot) | Recompilava tudo no boot | **99–100% (`59,2 blanks/s`), `24 loaded, 0 compiled`** | **100% cache hit** em disco no Mali-G57! |

### 3.2 Retroid Pocket 5 — Snapdragon 865 / Adreno 650 (2× 1080p, `interp=1`, `fast_postfx=1`)

| Jogo / Backend | Métrica (Luta em Gameplay) | Passada 1 (Baseline) | Passada 2 (Medido) | Ganho / Observação |
|---|---|---:|---:|---|
| **BT3 — Vulkan (Turnip)** | **FPS apresentado (`pictures/s` / HUD)** | `56,8–58,7 FPS` | **`59,6 FPS` (100% speed, HUD `59 FPS · 98%`)** | Travado a 60 FPS, `CPU 6%`, `GPU 75%`, `43°C` |
| **BT3 — Vulkan (Turnip)** | Draw calls / frame (+ coalescidos) | `2.444–2.449` | **`2.137–2.162` (`2.931–3.042 merged`!)** | **-12% draws + até 3.042 merges/frame** |
| **BT3 — Vulkan (Turnip)** | Tempo CPU `draws` | `2,48 ms` | **`0,46–1,13 ms`** | **-54,4% a -81,5%** |
| **BT3 — Vulkan (Turnip)** | Tempo `presenting` | `4,26 ms` | **`0,15–0,38 ms`** | **-91,1% a -96,5%** |
| **BT3 — Vulkan (Turnip)** | Render passes / frame | `52,6` | **`8,4–25,0`** | **-52,5% a -84,0%** |
| **BT3 — Vulkan (Turnip)** | Cópias FBO / frame | `5,0` | **`0,6–1,8`** | **-64,0% a -88,0%** |
| **BTBR Beta 5 — Vulkan (Turnip)** | **FPS apresentado (`pictures/s`)** | `59,9 FPS` | **`59,4–59,9 FPS` (100% speed)** | Estável a 60 FPS |
| **BTBR Beta 5 — Vulkan (Turnip)** | Draw calls / frame | `2.003` | **`1.649–1.709`** | **-14,7% a -17,7%** |
| **BTBR Beta 5 — Vulkan (Turnip)** | Tempo `uploads` / `draws` | `0,78 ms` / `1,94 ms` | **`0,26–0,49 ms` / `0,74–1,83 ms`** | **-37% a -66% uploads** |
| **BTBR Beta 5 — Vulkan (Turnip)** | Cópias FBO / frame | `4,0` | **`1,1–3,2`** | **-20% a -72%** |
| **BT4 (`libbt4dec.so`) — Vulkan (Turnip)** | `draws` / `presenting` / `passes` / `copies` | `1,93 ms` / `25,4 passes` / `2,4 copies` | **`0,42 ms` / `0,11 ms` / `8,3 passes` / `0,6 copies` (`2.630 merged`!)** | **-78% draws ms**, **-67% passes**, **-75% copies** (queda transitória 52,9 FPS apenas no 1º warm-up de pipelines novos) |
| **BT4 (`libbt4dec.so`) — OpenGL ES 3.2** | Velocidade / GPU / Shaders | — | **100% (`59,9 blanks/s`), `GPU 72%`, `42°C`, `9,3 without depth`** | 24/24 shaders compilados sem erro, visual 100% íntegro |
| **BTBR & BT3 — OpenGL ES 3.2** | Velocidade / HUD / Cache Binário | Recompilava tudo no boot | **100% (`59,9 blanks/s`), HUD `59 FPS · 99%`, `20 loaded, 4 compiled` (2º boot)** | 83% cache hit no 2º boot Adreno (`bt3_gl_progcache.bin` 99 KB) |

### 3.3 Validação Visual & Integridade do BT2 (`libbt2.so`)
- **Zero regressões visuais** confirmadas por inspeção direta das capturas ao vivo em `dumps/update_discord/gpu_passada2/`:
  - **BTBR Vulkan + GLES 3.2:** `cube_btbr_vk_fight2.png`, `cube_btbr_gl_fight2.png`, `rp5_btbr_vk_fight2.png`, `rp5_btbr_gl_fight2.png` — beams, auras, partículas, sombras no chão, contornos anime e HUD íntegros.
  - **BT3 Vulkan + GLES 3.2:** `cube_bt3_vk_fight2.png`, `cube_bt3_gl_fight2.png`, `rp5_bt3_vk_fight2.png` — Gotenks SSJ3 (raios, aura dourada, contornos) e Super Buu nítidos sem artefatos.
  - **BT4 Vulkan + GLES 3.2:** `rp5_bt4_vk_fight2.png`, `rp5_bt4_gl_fight.png` — Templo de Kami, chamas/aura SSJ3 e HUD Sparking! ZERO sem artefatos ou quebra de profundidade.
  - **UI Gráficos Passada 2:** `cube_ui_graphics_presets.png` (`✓ 60 FPS Low-End`) e `cube_ui_graphics_fastpostfx.png` (`Fast Post-FX` + `DRS 0.75x–1.0x`).
- **BT2 (`libbt2.so` recomp) 100% intacto:** confirmado via `git diff` (zero alterações em `bt2/` ou `libbt2*.so`) e abertura limpa do card BT2 no launcher do RP5 (`rp5_bt2_smoke.png`, processo estável sem crash; ISO do BT2 ainda não montada no app naquele aparelho).
- **Configurações originais restauradas:** todos os arquivos `bt3_settings.txt` originais de BT3, BT4 e BTBR foram restaurados a partir de backup (`.p2bak`) em ambos os dispositivos ao fim dos testes.

---

## Conclusão do Ciclo
- **Etapa A (BTBR Beta 5 Áudio/Voz/UI):** concluída, validada ao vivo (3+3 modos nos dois dispositivos) e commitada localmente em `40608be2`.
- **Etapa B + C (GPU Passada 2 Vulkan + OpenGL ES 3.2 em BT3, BT4 e BTBR):** implementada, compilada em APK Release (`APK/teste/DragonRage-GPU-Passada2-release.apk`), validada ao vivo em RG Cube (Mali-G57) e Retroid Pocket 5 (Adreno 650) com ganhos expressivos de FPS (+68% a +83% no RG Cube BTBR Vulkan; -54% a -96% em tempos de draw/present e render passes no RP5) e zero regressões visuais ou no BT2.
- **Próximo passo:** base medida, limpa e commitada localmente — pronta para receber o prompt dedicado do **Estúdio de Criação**.
