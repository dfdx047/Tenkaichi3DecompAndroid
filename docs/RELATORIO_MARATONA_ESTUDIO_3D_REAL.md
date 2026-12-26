# Relatório Final — Maratona Estúdio 3D Real + Correção de Freezes + Auditoria BT3 / BT4 / BTBR

**Data:** 2026-12-26  
**Branch:** `main` (somente commits locais — **sem `git push`**)  
**Baseline preservada:** `cce0db70` (Remaster + GPU Passada 2 + Turnip v27 + `interp=1` + 60 FPS)  
**Bancada Validada:**
- **Retroid Pocket 5 (RP5):** `192.168.1.89:5555` (Adreno 650 / Turnip v27, `1920×1080`)
- **Anbernic RG Cube:** `192.168.1.184:5555` (Mali-G57, `720×720`)

---

## 1. Substituição do Preview Falso e da Aura de Cilindro pelo Pipeline Real do Motor / *Z Warriors*

### 1.1 Personagens (`Etapa 2` — commit `7dfbd570`)
- **Problema anterior:** `studio_preview_jni.cpp` renderizava personagens estáticos em **T-pose** com uma **aura falsa de cilindro/cone giratório (`auraVbo`)** e tintura simplificada diferente do combate real.
- **Solução definitiva:**
  - **100% removido** o cilindro falso (`auraVbo`).
  - Criada a ponte nativa [`android/app/src/main/cpp/studio_paint_bridge.c`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/android/app/src/main/cpp/studio_paint_bridge.c), que faz `#include` direto de `port/src/plat_warrior_parts.inc`, `port/src/plat_warrior_paint.inc` e `port/src/plat_studio_paint.inc`, executando **o mesmo `wp_compose()` (12 peças + 7 proporções) e o mesmo `warrior_studio_paint()` (CLUT/rampas cel-shading PS2)** do motor de batalha — garantindo fidelidade 100% bit-a-bit entre Preview 3D e luta real.
  - Implementado decodificador real de **animação esqueletal PS2** (`Bpe_Decode` + `Quat_Unpack` + `Quat_ToMtx` + `BtlObjPose_CalcMatrices` + skinning VU1 de dois ossos `mix(boneB*(p-pivotB), boneA*(p-pivotA), weight)`) carregando clipes reais dos `.pak` (`0x181` Combate, `0x37` Carregar Ki, `0x6B` Ataque, `0x114` Especial, `0x182` Vitória) — **ZERO T-pose**.
  - Implementado **Sistema Real de Aura Tenkaichi**: lê texturas comuns de FX da ISO (`file ID 3`) e renderiza chamas de Ki com shader cônico anime (`uKind=0`), faíscas ascendentes (`uKind=1`), arcos elétricos 3D SSJ2/3 (`uKind=2`) e anel de onda de Ki no solo, reagindo em tempo real a 8 estilos, cor customizada e intensidade `0..200%`. Na `Etapa 4`, `StudioStorage.kt` passou a sincronizar automaticamente `auraStyle` → `aurafrom=` no `warrior.txt`.
  - Adicionado suporte completo à tabela nativa do **BT4** (`pzs4us1/00003.bin`, 250 lutadores, modelos e animações `id - 0xD48` em `pzs4us2/%05d.bin`) e trajes `1p..10p` + dano `0..3` no **BTBR Beta 5**.

### 1.2 Mapas (`Etapa 3` — commit `92424b36`)
- **Carregamento real nos 3 jogos:** BT3 (`pzs3us1/0x171+id`), BT4 (`pzs4us1/1522+id`) e BTBR Beta 5 (mapa de 4 buckets `{0x0171, 0x0569, 0x039F, 0x03A5}` cobrindo todos os 76 estágios, incluindo `Base Red Ribbon` estágio 59).
- **Atualização em tempo real no Preview 3D:** mapa base, tintura/iluminação, céu/skybox (`Dia`/`Pôr do Sol`/`Noite`/`Tempestade`/`Cósmico`), clima com partículas 3D, anel de limites (`Bounds %`), prévia sonora de BGM (`▶ Ouvir Prévia BGM` / `⏹ Parar`) e captura de miniatura real `320×180` direto do Preview 3D.
- **Fidelidade idêntica dentro do combate (0,00 ms de custo em FPS):**
  - Implementado `PortStages_ApplyStudioLook()` em [`port/src/plat_stages.c`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/port/src/plat_stages.c) (chamado em `src/battle/tag_stage.c` para BT3 e BTBR) e em [`bt4/port/src/plat_stages.c`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/bt4/port/src/plat_stages.c) (acionado no carregamento do estágio em [`bt4/port/src/plat_fcache.c`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/bt4/port/src/plat_fcache.c) para BT4 sem alterar fases originais).
  - Validado em log nos 3 motores: **BT3 (`51.495` verts)**, **BTBR (`51.495` verts)** e **BT4 (`20.278` verts)**, além de correção em [`port/src/gs/stage_scale.cpp`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/port/src/gs/stage_scale.cpp) liberando redução de arena (`70..99%`) e expansão (`110..180%`).

---

## 2. Causa Raiz e Correção do Freeze ao Clicar em "Sair" no Menu Lateral (`Etapa 1` — commit `ed2a89e8`)

- **Causa raiz:** Ao acionar `Sair` no Menu Lateral de `GameActivity.kt`, a thread principal Android disparava `pauseNativeThread()` e fechava a Activity enquanto o loop nativo SDL/Vulkan ainda aguardava `MenuBridge.open(true)` / sincronização de surface, causando deadlock de encerramento (tela travada ou preta).
- **Correção:** Em [`android/app/src/main/java/com/dfdx047/dragonrage/engine/GameActivity.kt`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/android/app/src/main/java/com/dfdx047/dragonrage/engine/GameActivity.kt) e [`android/app/src/main/java/com/dfdx047/dragonrage/MainActivity.kt`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/android/app/src/main/java/com/dfdx047/dragonrage/MainActivity.kt):
  - Introdução de flag atômica `quitting = AtomicBoolean`, bypass de `pauseNativeThread()` durante saída, fechamento explícito de `MenuBridge.open(false)` antes do teardown, watchdog daemon `dr-quit-watchdog` para encerramento garantido do processo nativo e retorno direto para o Estúdio via `EXTRA_RETURN_TO_STUDIO` / `EXTRA_STUDIO_GAME`.
- **Validação:** **5/5 ciclos consecutivos** (`Estúdio → Testar no Jogo → Menu Lateral → Sair → Estúdio`) em BT3, BT4 e BTBR no RP5 (`0,36–0,39 s` de retorno limpo, zero ANR/tela preta) + validado em todos os ciclos da Etapa 4 no RP5 e no RG Cube.

---

## 3. Causa Raiz e Proteção Genérica do Freeze no Agarrão / Rush do BTBR Beta 5 (`Etapa 1` — commit `ed2a89e8`)

- **Causa raiz:** Personagens novos da Beta 5 do BTBR (como Vegeta SSBE, Goku UI e Gogeta Blue) possuem sequências cinematográficas de Rush/Ultimate e agarrões cujas animações/clipes de retorno ou `stepFrame` podem ter comprimento zero ou perder o gatilho de saída de `timeStop`, deixando a máquina de estados presa indefinidamente com os personagens congelados.
- **Proteção genérica (não-específica a um único personagem):**
  - [`src/battle/btl_act_f.c`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/src/battle/btl_act_f.c): guarda de limites em `stepFrame` + watchdogs `#ifdef DRAGONRAGE_BTBR` em `SuperRushSequence` / `Finish` / `Caught`.
  - [`src/battle/btl_char_ctl_b.c`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/src/battle/btl_char_ctl_b.c): `BtlChange_ForceAbort` + watchdog de 180 frames para `timeStop`.
  - [`src/battle/btl_act_h_b.c`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/src/battle/btl_act_h_b.c): watchdogs de 240 frames em `Throw` / `Thrown` / `SlamThrow` / `SlamThrown`.
  - [`src/battle/bobj_a.c`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/src/battle/bobj_a.c): guarda para animações ausentes/zero-length na Beta 5 garantindo avanço da máquina de estados.
- **Validação:** Luta real COM vs COM de 60s no BTBR Beta 5 (**Goku Instinto Superior vs Gogeta SSJ Blue** na **Base Red Ribbon**, estágio 59) com múltiplos Rushes/Ultimates cinematográficos completos a **60 FPS (100%)**, zero travamentos.

---

## 4. Diagnóstico da Versão do `ZeroFG` (`Etapa 1`)

- Auditoria completa do histórico Git confirmou que [`port/src/gs/shaders/zerofg.frag`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/port/src/gs/shaders/zerofg.frag) (idêntico byte-a-byte a `bt4/port/src/gs/shaders/zerofg.frag`, commits `b37f3dec` e `6f5c362a`) **já é a versão mais nova e mais rápida** do repositório (*v1.3 Ultra-Fast GPU Optical-Flow* com HUD S.H.I.E.L.D., Motion R.A.N.G.E., Clean S.C.O.U.T. e 3 perfis). O commit antigo `35d60400` ("ZeroFG 2.0") é anterior. O shader foi mantido **100% intacto** para preservar o desempenho aprovado de `cce0db70`.

---

## 5. Resultados da Validação Opção por Opção (BT3, BT4 e BTBR), Regressão e APK Release Final

- **Auditoria detalhada item a item:** ver [`docs/AUDITORIA_OPCAO_POR_OPCAO_ESTUDIO.md`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/docs/AUDITORIA_OPCAO_POR_OPCAO_ESTUDIO.md).
- **Criação do zero via UI + Combate Real validados:**
  - **BT3:** `Kael BT3` (cabelo azul, gi vermelho, `aurafrom=52`, Super Armor `items=55`, Technique Lab 3/4 barras) + `Arena Audit BT3` (Planeta Namek + miniatura 3D de 85 KB) — **60 FPS (100%)** no RP5, **30 FPS (100%)** no RG Cube + slot `ADDON` confirmado na tela real de Seleção do Modo Duelo.
  - **BT4:** `Kael BT4` usando corpo exclusivo **`Beerus (BT4)` (id=71)** + `Arena Caos (Addon)` (`id=0x63`, `20.278` verts tinturados) — **56–60 FPS** no RP5, carregando Ki com aura ativa e retorno limpo pelo Menu Lateral → `Sair`.
  - **BTBR Beta 5:** `Kael BTBR` (`addon_only=1` preservando trajes `0..9` nativos) + suporte ao estágio exclusivo `Base Red Ribbon (Beta 5)` (59) e `Arena Caos (Addon)` (`id=0x4c`, `51.495` verts, `scale=110`) — **60 FPS (99–100%)** no RP5, **30 FPS (100%)** no RG Cube.
- **Verificação de Zero Regressão (`cce0db70..HEAD`):**
  - `git diff --stat cce0db70..HEAD -- port/src/gs/ bt4/port/src/gs/ android/app/src/main/jniLibs/arm64-v8a/libbt2.so` confirmou **apenas 1 linha alterada** (`port/src/gs/stage_scale.cpp`, para suportar limites `< 100%`). Todo o pipeline Remaster / GPU Passada 2 / `zerofg.frag` / Turnip v27 / `libbt2.so` permaneceu **100% intocado**.
- **APK Release Oficial Assinado:**
  - Salvo em [`APK/versao-jogavel/DragonRage-Studio-Real3D-Release.apk`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/APK/versao-jogavel/DragonRage-Studio-Real3D-Release.apk) e [`APK/versao-jogavel/DragonRage-Release.apk`](file:///home/dfdx047/AndroidStudioProjects/DragonRage/APK/versao-jogavel/DragonRage-Release.apk).
  - Bibliotecas `.so` verificadas via `unzip -l`: `libbt2.so` (`58,5 MB` intacta), `libbt2online.so`, `libbt3.so`, `libbt4dec.so`, `libbtbr.so`, `libstudiopreview.so` (estático C++), `libdrchd.so`, `libmain.so`, `libtexfast.so`, `libSDL3.so`, `libdatachannel.so`.
  - Instalado via `adb install -r` no **Retroid Pocket 5** e no **Anbernic RG Cube** com `Success` em ambos.
