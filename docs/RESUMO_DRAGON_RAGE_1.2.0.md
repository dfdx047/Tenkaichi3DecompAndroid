# Resumo Completo — Dragon Rage 1.2.0 (`android-v1.2.0`)

**Data:** 19/12/2026  
**Repositório:** `https://github.com/dfdx047/Tenkaichi3DecompAndroid` (`main` @ `a1e3a936`)  
**Release Draft no GitHub:** `Dragon Rage 1.2.0` (`android-v1.2.0`, `isDraft: true`)  
**APK Final Compilado:** `APK/versao-jogavel/DragonRage-1.2.0.apk` (`165 MB`, `versionName = 1.2.0`, `versionCode = 10200`)  
**Dispositivos validados ao vivo:** Retroid Pocket 5 (SD865 / Adreno 650), POCO X6 Pro (Dimensity 8300 / Mali-G615), Xiaomi Mi A3 (SD665 / Adreno 610), AYN Thor e PTP-N49.

---

## 1. Base, Auditorias e Estabilidade dos 3 Motores (BT3, BT4 e BT2)
- **Merge completo da `Regulus-Beta-1.1.1` e PRs #9 / #10 / #11**, unificando as correções de auditoria do Discord e melhorias de estabilidade em BT3, BT4 e BT2.
- **Otimizações de GPU e memória:** melhoria de VRAM/stencil/AABB, correção de UAF/leaks, fallback seguro de Vulkan, restauração de desempenho no Xiaomi Mi A3 (30 FPS estáveis em 1x) e no Snapdragon 865 (60 FPS estáveis até 2.5x).
- **ZeroFG v1.3 + Movimento Suave (Interpolação 3D 60/120/240 FPS):**
  - ZeroFG atualizado para a **v1.3** (com perfis **Desempenho / Equilibrado / Qualidade** e otimização offscreen).
  - **Movimento Suave (interpolação 3D)** mantido lado a lado com o ZeroFG nos 3 jogos (**BT3, BT4 e BT2**), para o jogador escolher livremente o que preferir.
- **Remoção de limitações artificiais no RP5** e garantia de funcionamento pleno do **BT4** (`libbt4dec.so` + `assets/bt4dec/libbt3.so.{dat,rel,mem}`) e do **BT2** (`libbt2.so`) junto do **BT3** (`libbt3.so`).

---

## 2. Extrator Nativo ARM64 NEON para Texturas HD (`.rar`, `.zip`, `.zip.001 + .002`)
- **Nova biblioteca nativa C++ (`libtexfast.so` — `android/app/src/main/cpp/tex_extract.cpp`):**
  - Compilada com **`-O3 -march=armv8-a+simd+crc+crypto -DRAR_SMP`** incorporando `unrarsrc-7.1.5` oficial (RAR4 e RAR5 multi-thread) + extrator paralelo multi-thread para ZIP32/ZIP64 e Split-ZIP via `pread`.
  - **CRC32 IEEE 802.3 em hardware ARMv8** (`__crc32d`/`__crc32b`) e correção completa de drenagem do `zlib` (`inflate()`) para texturas `.dds` altamente comprimidas.
  - Regras `@Keep` e `proguard-rules.pro` garantindo compatibilidade total com R8/minificação no build release.
- **Suporte nativo aos packs oficiais sem app externo:**
  - **BT3 (`.rar` RAR5, 1,9 GB):** descomprimido a **304,3 MB/s** no RP5 — **18.704 texturas (`10,3 GB`)** validadas (`verified=18710 bad=0`) e funcionando in-game (`9.330+` texturas substituídas em luta).
  - **BT4 (`.zip.001 + .zip.002`, 2,54 GB):** todas as **48.739 texturas (`18,5 GB`)** extraídas, retomadas e validadas com `verified=48739 bad=0`.
- **Retomada segura contra saída/crash + validação final:**
  - Escrita atômica (`.part → rename`) em pasta persistente `.unpacking_<pack>`.
  - Ao reabrir após sair no meio, verifica tamanho + cabeçalho `DDS`/`PNG`, pula o que está íntegro e extrai/repara somente o que faltou.
- **Reorganização da aba Texturas + botão "Apagar todas as texturas":**
  - Ordem limpa: **Armazenamento disponível** no topo → botão vermelho **"Apagar todas as texturas"** (com confirmação e total ocupado incluindo packs ativos, desativados, `.unpacking_*` e cache `cache/import/`) → chave **Usar packs de texturas** → download direto + guia claro explicando a seleção simultânea de `.zip.001 + .zip.002` no BT4.
  - Removidos os botões antigos confusos de URL manual / procurar na internet no BT3 e BT4.

---

## 3. Medidor de Desempenho / FPS Unificado, Personalizável, Arrastável e Tematizado (BT3, BT4 e BT2)
- Implementado via `PerfMeterPrefs.kt`, `UnifiedPerfOverlay.kt`, `PerfMeterSettingsUi.kt`, `UiPrefs.kt` (sincronização multi-processo real via `perf_meter.properties` e `ui_theme.properties`) e telemetria nativa em `ui.cpp`/`ui_android.inc` (BT3 e BT4) + `Bt2Bridge.nativeStats()` (BT2).
- **Métricas individuais ligáveis/desligáveis:**
  - FPS e velocidade (%)
  - Uso da CPU (%) e Temperatura da CPU (°C)
  - Uso da GPU (%) e Temperatura da GPU (°C)
  - Nível da bateria (%) e Temperatura da bateria (°C)
- **Totalmente arrastável pela tela** (com botão **Resetar posição**) e **sincronizado globalmente em tempo real** entre a Launcher e os menus in-game dos 3 jogos (BT3, BT4 e BT2).
- **Combina automaticamente com o tema da Launcher:** adapta-se ao tema padrão claro/escuro de cada jogo (Laranja/Ouro no BT3, Ciano SSB/Violeta no BT4, Verde Scouter no BT2) e ao **Material You** dinâmico (Android 12+), tanto no medidor quanto no menu lateral in-game.

---

## 4. Novas Barras de Vida, Câmera, Seleção de Personagens e Seleção de Mapas
- **Seletor visual de HUD na Launcher:**
  - **Original (PS2)**
  - **Sparking! ZERO** (barras inclinadas com retratos dos personagens devidamente alinhados)
  - **BT3 Rebuild (`hud_style = 2`):** corrigida escala de Ki (`kiPerBar = 20000`), retratos corretos, efeitos de onda ao carregar Ki e indicador de progresso **SPARKING! `XX%` / MAX POWER!** com raios.
- **Câmera estilo Sparking! ZERO** configurável na launcher e no menu in-game.
- **Seleção de Personagens Rebuild (BT3 e BT4):**
  - Otimizada a 60 FPS, ícones em alta resolução e **painel de Trajes / Customização reposicionado** para nunca cobrir o personagem 3D enquanto você escolhe a roupa.
- **Seleção de Mapas Cinema / Arena 3D (`src/menu/port_stagesel.c`):**
  - Corrigido o crash ao rolar e eliminado o flicker/troca constante de ícones (cache ampliado `4 → 8` slots, prioridade consistente de `STG_PIC` e ciclo do ícone Aleatório suavizado para `1600 ms`).
- **Toque nativo nos menus (BT3 e BT4):**
  - Funcionamento corrigido nas subtelas (Battle Settings, Single/Team/DP Battle, etc.) + botão **Voltar** posicionado no canto superior direito, visível **somente nos menus** (sem cobrir legendas de controle físico).

---

## 5. Sistema de Mods (BT3 e BT4 Independentes), Scripts Lua e Conversor de Música
- **Aba Mods habilitada também no BT4** (logo abaixo de Texturas), totalmente independente do BT3 (Personagens, Estágios, Músicas, Scripts e Arquivos).
- **Guias completos em todas as abas de Mods** (validados em horizontal e vertical) explicando formatos e instalação.
- **Pasta oficial [`lua_scripts/`](https://github.com/dfdx047/Tenkaichi3DecompAndroid/tree/main/lua_scripts) no GitHub:**
  - Todos os scripts mantidos organizados com `.zip` prontos (`modern_hud.zip`, `modern_camera.zip`, `modern_look.zip`, `skill_list.zip`, `example_hud.zip`, `example_camera.zip`, `sparking_vfx.zip`) e `README.md` completo nas **3 línguas (PT-BR, EN, ES)**.
  - Botão direto **"Abrir pasta de Scripts no GitHub"** na aba Scripts.
  - Toggle 2D experimental de `sparking_vfx` removido do APK (efeitos 3D de rajadas estilo Sparking! ZERO guardados para a próxima versão, conforme combinado).
  - Corrigido o carregamento de imagens PNG (`SDL_LoadPNG`) em mods Lua no Android e exposto `f.anim` (`BtlAnim_GetId`).
- **Conversor integrado de músicas para CRI ADX:**
  - Converte `.mp3`, `.wav`, `.m4a`, `.opus` e `.flac` para o formato CRI ADX real aceito pelo jogo (corrigido o problema do som de bipe contínuo; validado in-game com música real).

---

## 6. Online, CrossPlay, Status dos Servidores, Drivers e Extras da Launcher
- **Status visual ao vivo + contagem global de jogadores online** nas telas iniciais de **BT3, BT4 e BT2** (`SERVIDOR ONLINE` verde / `SERVIDOR OFFLINE` vermelho).
- **CrossPlay PC ↔ Android** (BT3 e BT4) com tradução completa PT-BR/ES, correções de rollback/desync na seleção 3D, **TBO (Ninho do Tempo)**, **BT4 Online (Planeta Vegeta + Bardock + Perfil clean)** e **failover imediato** no Dragon Net.
- **Saúde dos servidores verificada ao vivo (19/12/2026):**
  - **ONLINE (`HTTP 200`):** BT3 Worker A (`mitigo-rooms`), BT3/BT2 Worker B (`supabase`), BT3 PC CrossPlay, BT3 Tag Team, BT3 Z Warriors, BT4 Casual, BT4 CrossPlay, BT4 Ranked e BT4 Tag Team/Voice.
  - **VPS Primária (`dragonnetandroid.duckdns.org`):** estava fora do ar no momento do teste, mas o failover imediato redireciona automaticamente para Worker A/B sem travar partidas.
- **Aba Drivers melhorada:**
  - **Driver ativo** e **Drivers baixados** movidos para o topo.
  - **Instalação automática** ao finalizar o download.
  - **Alerta automático de Fallback** (vermelho) quando um driver customizado (ex.: Turnip) falha ao iniciar e o jogo cai para o driver do sistema.
- **RetroAchievements** (aba Conquistas + banner dourado in-game com SFX), **Onboarding interativo** (Snapdragon vs Mali), **verificador de ISO** e notificação Android de atualizações.

---

## 7. Git, Documentação e Publicação (Draft `v1.2.0`)
- **`.gitignore` atualizado:** `dumps/`, `discord/`, `verify_final/`, `mods-teste/`, `APK/`, `bt4/android/`, `third_party/unrar_build_arm64/`, scripts de validação local e `dragonrage-test.jks` mantidos fora do repositório; apenas `lua_scripts/` e o código-fonte/docs limpos foram enviados.
- **Changelogs completos nas 3 línguas + 14 imagens reais (`docs/images/1.2/`):**
  - `CHANGELOG.pt.md`, `CHANGELOG.md`, `CHANGELOG.es.md`
  - `README.pt.md`, `README.md`, `README.es.md`
- **Commit principal enviado para `origin/main`:** `a1e3a936`.
- **Release Draft criada no GitHub:** `Dragon Rage 1.2.0` (`android-v1.2.0`) com notas trilíngues ilustradas e `DragonRage-1.2.0.apk` (`165 MB`) anexado, pronta para revisão e publicação.
