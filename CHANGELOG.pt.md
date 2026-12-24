# Dragon Rage 1.2.3

**Hotfix focado no DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios): correção definitiva do crash no Modo História (83 episódios incluindo a Saga Dragon Ball Super), auditoria completa de endereçamento de arquivos da Beta 5, correção de buffers de retratos HD em todos os menus e ícones completos na tela de seleção.**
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

---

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

# Dragon Rage 1.2.1

**Atualização focada em estabilidade Online, CrossPlay PC ↔ Android (BT3 e BT4 R5.2) e correções críticas pós-1.2.0.**
Instala diretamente por cima da **1.2.0**, **1.1.x**, **1.0.x**, **0.9.0** e **0.8.x** sem desinstalar: todos os saves, ajustes, controles, mods, texturas HD e jogos importados permanecem intactos.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_crossplay_hub.jpg" alt="BT4 CrossPlay PC vs Android no Dragon Rage 1.2.1" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_crossplay_lobby_pc.jpg" alt="Lobby CrossPlay BT4 conectado ao PC oficial R5.4 com 0 desync" width="49%">
</p>

Você precisa da sua própria imagem de disco (`.iso`) de cada jogo:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod da Team BT4, **Beta 14 Rev2**, em **inglês ou espanhol** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.

---

## BT4 Online R5.2 & CrossPlay PC ↔ Android (PR #12 + Correções de Rede)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_tagteam_2v2.jpg" alt="BT4 Tag Team 2v2 Online sincronizado com 0 desync" width="66%">
</p>

- **Integração completa do BT4 Android CrossPlay PC (R5.2)** com compatibilidade de protocolo (`family=BT4-B14-Rev2-balance-r3.1`, `protocol=54540009`) e fingerprint idêntico ao **BT4 PC oficial (R5.4)** — validado em combates reais PC Host × Android Guest e Android Host × PC Guest a **114% full speed** com **0 desync**.
- **Correção crítica de roteamento no BT4 CrossPlay (`UPDATE_REQUIRED`)**: corrigido `supabase_discovery()` no Android para direcionar salas, lobbies e filas CrossPlay (`X*****`) ao servidor dedicado `bt4-crossplay` em vez do gateway restrito do PC, incluindo suporte a lista `"members"` em `json_watchers()` (lobbies de até 8 jogadores + espectadores) e leitura correta da fila `"pc"`.
- **Correção de erro `"The matchmaking service could not be reached"` no BT4**: invertida a ordem de failover para tentar primeiro o servidor ativo (`bt4-casual`) antes do mirror offline (`duckdns.org`), abrindo salas privadas, Quick Match, Tag Team 2v2 e Torneio Online de 32 jogadores em menos de 1 segundo.
- **Suporte a certificados TLS/CA no Android 14+ (Conscrypt)**: configurado `CURLOPT_CAPATH` para `/apex/com.android.conscrypt/cacerts` (com fallback para `/system/etc/security/cacerts`) em `supabase_signal.cpp` e `curl_ws_io.h`, eliminando falhas silenciosas de TLS em aparelhos Android 14/15/16/17.
- **Sincronia de transformações do Goku contra PC**: empacotados os **56 arquivos** de `tbo/goku-costumes/` + assets R5.2 (`bars/fill.png`, `bars/trim.png`, traduções e UI) dentro do APK.
- **Textos longos no BT4 Online**: adicionado fallback automático (`cap / 2`) em `tbo_text.c` para impedir que frases traduzidas longas fiquem invisíveis ao exceder o limite de largura de textura.

## BT3 Online, CrossPlay PC ↔ Android, Ranked & Correção de Desconexão Fantasma
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_crossplay_online.jpg" alt="BT3 CrossPlay Android + PC com salas habilitadas" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_ranked_fixed.jpg" alt="BT3 Ranked com rótulos e instruções PT-BR corrigidos" width="49%">
</p>

- **Salas CrossPlay BT3 (Android + PC) desbloqueadas**: removidos os bloqueios preventivos de chave local em `Criar Sala` e `Entrar na Sala` (`ANDROID + PC`), permitindo jogar diretamente contra o **Tenkaichi3Decomp oficial do PC (v0.1.39.6)** tanto como Host quanto como Guest (**0 desync**, `delay 1`, `rollback 8`).
- **Correção do menu Ranked BT3 (rótulos deslocados em +1)**: corrigido `label[RK_COUNT]` em `port_tbo_look.inc` que deslocava todas as opções do Ranked (clicar em *Procurar Rival* abria *Ranking* e escondia *Atualizar Perfil*) e adicionado retry imediato ao abrir a tela Ranked (`net_dragon.c`).
- **Correção de texto invisível em PT-BR ("Como Funciona" no Ranked)**: adicionado fallback `cap / 2` em `port/src/gs/tbo_text.c` quando `MenuText_LineMeasure()` ultrapassa o limite de 4096 px.
- **Correção da desconexão fantasma no `blank 1` em partidas consecutivas**: limpos `sGone`, `sGoneNote` e `sEndedThere` em `Port_NetLeave()` e ajustado o reset em `Port_NetInit()` (`port/src/gs/net.c`), evitando que a 2ª partida online encerre instantaneamente com *"O outro jogador saiu da partida"*.

## Correções Críticas Pós-1.2.0 (Crash 3D, Verificador de ISO BT4 & Status Online)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_stagesel_arena15.jpg" alt="BT3 Stage Select 3D na Arena 15 (Terra em Ruínas) sem crash" width="66%">
</p>

- **Correção de crash (`SIGSEGV` em `EftStorm_DrawRain+0x3c`) no BT3 Stage Select 3D**: adicionados guardas de ponteiro nulo e limite de view em `src/battle/eft_g.c` (e reset `gEftStorm = NULL` em `EftStorm_Term()`), corrigindo o fechamento abrupto ao passar pela **Arena 15 (Terra em Ruínas / tempestade e chuva)** na seleção de mapas 3D.
- **Correção do falso positivo `"Versão modificada do BT4 detectada"`**: corrigidas as constantes SHA-1 de BT4 EN e ES em `IsoVerifier.kt` para referenciar exatamente `Bt4Installer.INDEX_SHA1_EN` e `Bt4Installer.INDEX_SHA1_ES`, validando ISOs íntegras BT4 Beta 14 Rev2 (116.686 arquivos) sem falso alerta.
- **Status Online na Launcher muito mais rápido e confiável**: `OnlineStatus.kt` agora dispara probes HTTP em paralelo (`coroutineScope` + `async`, timeout 4s) priorizando os servidores ativos antes do mirror offline `duckdns.org`.

---

# Dragon Rage 1.2.0

**Grande atualização de qualidade de vida, desempenho e recursos — para os três jogos nativos (Budokai Tenkaichi 3, 4 e 2) no Android arm64.**
Instala por cima da 1.1.x, 1.0.x, 0.9.0 e 0.8.x sem desinstalar: todos os saves, ajustes, controles, mods e jogos importados continuam intactos.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/rebuild_hud_perf_bt3.jpg" alt="HUD BT3 Rebuild e novo Medidor de Desempenho Unificado Arrastável no Dragon Rage 1.2.0" width="96%">
</p>

Você precisa da sua própria imagem de disco (`.iso`) de cada jogo:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod da Team BT4, **Beta 14 Rev2**, em **inglês ou espanhol** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.

---

## Extrator Nativo ARM64 NEON para Texturas HD (`.rar`, `.zip`, `.zip.001 + .002`) & Botão Apagar Tudo
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/textures_neon_progress.jpg" alt="Extrator nativo ARM64 NEON com retomada automática no BT4" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/textures_bt4_delete_all.jpg" alt="Aba Texturas com espaço disponível e botão Apagar todas as texturas" width="49%">
</p>

- **Novo extrator nativo em C++ (`libtexfast.so`) com ARM64 NEON + CRC32 IEEE 802.3 em hardware + multi-thread**: acelera drasticamente a extração de pacotes pesados de texturas HD no celular (mais de **300 MB/s** na descompressão no Snapdragon 865).
- **Suporte nativo direto a `.rar` (RAR4 e RAR5) e Split-ZIP (`.zip.001 + .zip.002`)**: o pack oficial de texturas HD do **BT3 (`.rar`, 18.704 texturas)** e o pack em 2 partes do **BT4 (`BT4-HD-Light-v1.0.zip.001 + .002`, 48.739 texturas)** agora são importados diretamente pelo app sem precisar extrair fora.
- **Retomada automática à prova de falhas + validação final de integridade**: gravação atômica (`.part → rename`) para nunca corromper arquivos se você sair no meio. Ao reimportar, pula instantaneamente os arquivos já íntegros (tamanho + cabeçalho `DDS`/`PNG`), extrai/repara apenas o que faltou e valida tudo antes de concluir.
- **Novo botão "Apagar todas as texturas"** no topo da aba **Texturas** (BT3 e BT4), exibindo o espaço total ocupado e removendo com 1 confirmação todos os packs instalados, extrações incompletas e cache temporário.
- **Layout reorganizado**: **Armazenamento disponível** no topo → chave **Usar packs de texturas** logo abaixo → download direto + guia claro explicando como selecionar as duas partes (`.001` + `.002`) no BT4 (removidos botões confusos antigos de URL manual).

## Medidor de Desempenho / FPS Unificado, Personalizável, Arrastável & Tematizado (BT3, BT4 e BT2)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/perf_overlay_bt4_synced.jpg" alt="Medidor de Desempenho no tema Azul SSB / Violeta do BT4" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/perf_drawer_bt4.jpg" alt="Toggles individuais do Medidor de Desempenho no menu in-game do BT4" width="49%">
</p>
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/perf_settings_bt2.jpg" alt="Personalização global do Medidor de Desempenho na launcher do BT2" width="66%">
</p>

- **Totalmente personalizável** com chaves individuais para ligar ou desligar cada métrica: **FPS e velocidade (%)**, **Uso da CPU (%)**, **Temperatura da CPU (°C)**, **Uso da GPU (%)**, **Temperatura da GPU (°C)**, **Nível da bateria (%)** e **Temperatura da bateria (°C)**.
- **Arrastável para qualquer lado da tela** durante o jogo (com botão de **Resetar posição** na launcher e no menu in-game).
- **Sincronização global em tempo real entre os 3 jogos (BT3, BT4 e BT2) e a Launcher**: alterar qualquer métrica ou mover a posição no menu in-game atualiza automaticamente a configuração global da launcher e dos outros dois jogos.
- **Segue o tema da Launcher automaticamente**: adapta cores e contraste tanto para o **tema padrão de cada jogo** (Laranja/Ouro no BT3, Ciano SSB/Violeta no BT4, Verde Scouter no BT2 — claro ou escuro) quanto para o **Material You** dinâmico (Android 12+).

## Status Real do Servidor Online + Jogadores Online (BT3, BT4 e BT2) & CrossPlay
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/online_status_bt3.jpg" alt="Status online ao vivo na tela inicial do BT3" width="32%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/online_status_bt4.jpg" alt="Status online ao vivo e jogadores online no BT4" width="32%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/online_status_bt2.jpg" alt="Status online global ao vivo na tela inicial do BT2" width="32%">
</p>

- **Indicador visual ao vivo na tela inicial dos 3 jogos** (**`SERVIDOR ONLINE`** em verde / **`SERVIDOR OFFLINE`** em vermelho) exibindo o **total global de jogadores online** nas filas/salas.
- **CrossPlay PC ↔ Android** no BT3 e BT4 com tradução completa PT-BR/ES, prevenção de crash de rollback/desync na seleção 3D contra o PC e **failover imediato** no Dragon Net.
- **Novas telas Online**: **Tenkaichi Budokai Online (TBO)** renovado no BT3 (fundo Ninho do Tempo) e **BT4 Online** redesenhado (Planeta Vegeta + animação contínua do Bardock + Perfil clean traduzido em PT-BR/ES).

## Novas Barras de Vida, Seleção de Personagens Rebuild & Seleção de Mapas Cinema
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/hud_selector_launcher.jpg" alt="Seletor visual de estilo de barra de vida e seleção de personagens na launcher" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/rebuild_charsel_costume.jpg" alt="Seleção de personagens Rebuild com painel de Trajes sem cobrir o lutador 3D" width="49%">
</p>
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/stagesel_cinema.jpg" alt="Seleção de Mapas Cinema estável a 60 FPS sem flicker" width="66%">
</p>

- **Seletor visual de HUD na Launcher**: escolha livremente entre **Original (PS2)**, **Sparking! ZERO** (barras inclinadas com retratos alinhados) e **BT3 Rebuild** (timer hexagonal metálico, escala de Ki corrigida, efeitos de carga e indicador de progresso **SPARKING! / MAX POWER!**).
- **Seleção de Personagens Rebuild corrigida e otimizada (BT3 e BT4)**: ícones em alta resolução, 60 FPS estáveis sem crashes ao alternar personagens e **painel de Trajes / Customização reposicionado** para nunca cobrir o personagem 3D enquanto você escolhe a roupa.
- **Seleção de Mapas Cinema / Arena 3D corrigida**: cache de miniaturas ampliado (`4 → 8` slots) eliminando completamente travamentos ao rolar e ícones piscando/trocando sozinhos.
- **Câmera Sparking! ZERO**, **ZeroFG v1.3** (com perfis **Desempenho / Equilibrado / Qualidade**) e **Movimento Suave (Interpolação 3D 60/120/240 FPS)** mantidos juntos como opções independentes no BT3, BT4 e BT2.

## Sistema de Mods Completo no BT3 & BT4 + Scripts Oficiais (`lua_scripts/`) + Conversor de Música
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/mods_bt4_scripts.jpg" alt="Nova aba Mods independente no BT4 com guia de Scripts Lua e botão direto para o GitHub" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2/drivers_top_fallback.jpg" alt="Nova aba Drivers com driver ativo no topo e alerta real de fallback" width="49%">
</p>

- **Aba Mods agora disponível também no BT4** (logo abaixo de Texturas), totalmente independente do BT3, com suporte a **Personagens, Estágios, Músicas, Scripts Lua e Arquivos**.
- **Pasta oficial [`lua_scripts/`](https://github.com/dfdx047/Tenkaichi3DecompAndroid/tree/main/lua_scripts) no GitHub + botão de download direto** na aba **Scripts** + guias explicativos em todas as telas de Mods (adaptados para horizontal e vertical) + carregamento nativo de PNG em scripts no Android.
- **Conversor de músicas embutido (`.mp3`, `.wav`, `.m4a`, `.opus`, `.flac` → CRI ADX)** para instalar trilhas personalizadas direto pelo celular sem som de bipe.

## Drivers, Toque Nativo nos Menus, RetroAchievements & Onboarding
- **Aba Drivers melhorada**: **Driver ativo** e **Drivers baixados** movidos para o topo, **instalação automática ao terminar o download** (sem precisar apertar *Usar* depois) e **alerta automático de Fallback** avisando na hora se o driver escolhido não assumiu a GPU.
- **Toque nativo direto nos menus** (BT3 e BT4) com botão **Voltar** no canto superior direito (visível somente nos menus, sem tampar a legenda do controle).
- **RetroAchievements** (aba **Conquistas** + banner dourado in-game com efeito sonoro), **Onboarding interativo** com detecção Snapdragon vs Mali e notificação Android de atualizações.
- **Verificador de ISO** e correções de estabilidade/desempenho de GPU (VRAM, stencil, Vulkan fallback e correção de regressão em aparelhos intermediários/entrada como Mi A3 e Snapdragon 865).

---

# Dragon Rage 1.1.0

**Maior atualização do Dragon Rage até hoje — para os três jogos nativos (Budokai Tenkaichi 3, 4 e 2) no Android arm64.**
Instala por cima da 1.0.2, 1.0.1, 1.0.0, 0.9.0 e 0.8.x sem desinstalar: todos os saves, ajustes, controles e jogos importados continuam intactos.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/selector_landscape.jpg" alt="Nova tela de seleção diagonal do Dragon Rage 1.1.0 (horizontal)" width="96%">
</p>

Você precisa da sua própria imagem de disco (`.iso`) de cada jogo:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod da Team BT4, **Beta 14 Rev2**, em **inglês ou espanhol** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.

---

## Nova Tela de Seleção, Trilha Dragon Ball & Experiência da Launcher
- **Nova tela de seleção animada com cortes diagonais/transversais**, adaptada para **horizontal e vertical**, com artes em alta definição (Goku SSJ no BT3, Goku UI no BT4, Trunks do Futuro no BT2) e abertura 360° da **Esfera do Dragão de 4 Estrelas**.
  - O padrão usa o corte diagonal interativo leve (**V3**), com **V1 (Cascata Anime)** e **V2 (Cards → Corte Diagonal)** surgindo como **eventos raros** (também selecionáveis manualmente em Ajustes).
- **Trilha sintetizada inspirada em Dragon Ball (Roland SC-55) por jogo + efeitos sonoros autênticos de DBZ**:
  - **4 músicas exclusivas em loop perfeito com crossfade suave**: tema heróico da **Esfera de 4 Estrelas / Shenlong** na Seleção, **J-Rock de batalha PS2** no BT3, **épico orquestral/synth Instinto Superior** no BT4 e **Jazz-Rock Fusion clássico de 2006** no BT2.
  - **7 efeitos sonoros característicos de Dragon Ball**: bip digital do **Scouter** ao navegar, trava do Scouter + impacto de **Ki** ao confirmar, **Z-Vanish (teleporte)** ao voltar, **Z-Dash** ao trocar de aba, **faísca elétrica Super Saiyajin** nos botões, brilho místico da **Esfera do Dragão** e **ignição de Aura / Ki** ao iniciar o jogo.
  - Volume e mudo independentes para música e efeitos, pausando automaticamente ao abrir um jogo ou ir para segundo plano.
- **Suporte total e completo a controles físicos em toda a launcher** (todas as telas, abas, diálogos e submenus de BT3, BT4 e BT2):
  - **D-Pad e Analógico Esquerdo** (com zona morta ajustável e repetição suave), **L1/R1** para trocar abas, **START** para abrir o jogo direto, **SELECT** para trocar de jogo, opção **Padrão (A/✕)** ou **Nintendo (B)** e **cápsula flutuante translúcida** de dicas de botões (Auto / PlayStation / Xbox / Nintendo) integrada ao visual da launcher sem cortar os cards.
  - Modos **Automático**, **Só Toque** ou **Só Controle** configuráveis em Controles, Ajustes ou no atalho rápido no topo da tela inicial.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/launcher_bt3_home.jpg" alt="Tela inicial do BT3 com Dragon Net" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/launcher_bt2_home.jpg" alt="Tela inicial do BT2 no tema verde Scouter" width="49%">
</p>

## Novo Menu Lateral Compacto In-Game (`START + SELECT` / Voltar)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/ingame_drawer_bt3.jpg" alt="Novo menu lateral compacto do BT3 (Vídeo e Perfil Rápido)" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/ingame_drawer_bt3_perf.jpg" alt="Novo menu lateral compacto do BT3 (Desempenho e ZeroFG)" width="49%">
</p>

- **Menu lateral minimalista e translúcido** com o tema de cada jogo (**laranja BT3, azul BT4 e verde Scouter BT2**), ocupando apenas uma faixa lateral sem tampar a luta inteira — agora com **controle total por controle físico e toque em modo automático** (tocar alterna na hora para toque; apertar botão ou mover o analógico ativa o foco, `L1/R1` troca abas, `◀/▶` ajusta sliders e `B/○` volta/fecha).
- **Perfis gráficos rápidos com marcação visual (`✓`) e sincronização real** (**Auto / Ultra Leve / Equilibrado / Qualidade**) na launcher e no menu lateral in-game dos 3 jogos — ao escolher um perfil, o card fica destacado na cor do jogo e atualiza na hora resolução, renderizador e efeitos abaixo (incluindo **Desfoque de movimento** no BT3 e BT4).
- **`START + SELECT` corrigido**: agora abre e fecha sempre o novo menu lateral compacto nos 3 jogos (o gatilho do menu ImGui antigo foi removido no Android).
- Expandido com todas as configurações da launcher, legendas explicativas e selo **`Reiniciar`** (PT/EN/ES) nas opções que só valem ao reabrir o jogo.
- **ZeroFG (geração de quadros 2x / 3x / 4x offline)** implementado e controlável ao vivo pelo menu in-game nos **3 jogos (BT3, BT4 e BT2)**, com troca automática de taxa de atualização (Hz) e desligamento automático no online.
- **Desbloquear Tudo** acessível direto pelo menu lateral in-game nos 3 jogos (com botão rápido de reiniciar no BT2).

## Controle Físico (Multiplayer Local P1 e P2) + Hotkeys
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/controls_gamepad.jpg" alt="Configurações de controle físico e áudio da launcher" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.1/ingame_drawer_bt2.jpg" alt="Menu lateral compacto do BT2" width="49%">
</p>

- Remapeamento completo de controle físico para **Player 1 e Player 2** (e P3/P4 no Tag Team do BT3/BT4) em **BT3, BT4 e BT2**, com nomes exatos das ações de PS2 adaptados para as diferenças do BT2, presets **PS2/Xbox** e **Nintendo**, zona morta independente, vibração e aplicação **em tempo real** sem reiniciar.
- **Vistoria profunda e correções de controle físico + Analógico Esquerdo (BT3, BT4 e BT2)**: entrega direta de eventos de controles combinados (como Xbox / Odin 3), restauração imediata de foco da superfície de jogo e liberação de `START/SELECT`/hotkeys ao abrir ou fechar menus laterais, proteção anti-travamento de input (`600 ms`), reset automático dos assentos ao sair do **Tag Team** e navegação completa por **D-Pad e Analógico Esquerdo** no Menu Principal, Tag Team, Seleção de Personagens (1v1 e Equipes), Seleção de Mapas Scouter, Seleção de Música e Dragon Net Online.
- **Correção definitiva de `L1, R1, L2 e R2` no online e gameplay (BT3, BT4 e BT2)**: limiar dos gatilhos `L2/R2` calibrado ao padrão XInput (`~12%`), leitura combinada de eixo analógico + botão digital `L2/R2` no Android nos 3 motores (eliminando toques rápidos perdidos em controles como Odin 3 / Xbox / Bluetooth), entrega direta de botões e gatilhos físicos ao SDL sem roubo de foco, correção da máscara `SOURCE_JOYSTICK` + reconexão instantânea (*hotplug*) no `SDLControllerManager`, liberação limpa de `L1/R1` no menu lateral e restauração de foco após o diálogo de sala do BT2 Online.
- **Multiplayer local 2P nativo no BT2**: use 2 controles Bluetooth/USB ou ative **Segundo controle** para jogar P1 no toque + P2 no controle físico.
- **Hotkeys determinísticas**: atalhos opcionais de botão único para **Menu Lateral**, **Contador de FPS**, **Acelerar Jogo (offline)**, **Ocultar/Mostrar Toque** e **Sair Rápido (2 toques)**.

## BT3 — Z Warriors, Seleção de Mapas Scouter, Tag Team & Mods
- **Z Warriors (Editor de Guerreiros + Z Warriors Online)**: crie, customize, pinte e batalhe online com guerreiros criados, com nova tela de nome animada com o **Shin** (toque direto, botão `Aa` e teclado do celular), navegação por controle/toque sem repetição acidental e salvamento corrigido para mods com modelo cortado (como **Granola Mod**).
- **Nova Seleção de Mapas Scouter** (no **1 contra 1** e na **Luta em Equipe**): abertura animada com **visor do Scouter e 35 cards em HD**, mapa em movimento, coluna giratória, rastreador que trava no alvo, navegação por D-Pad/Analógico Esquerdo e lista de músicas no Quadrado (substituindo o antigo `PortMapSel`).
- **Novo Menu do Tag Team + 2 contra 2 na Partida Rápida**: agora sempre disponível direto no menu principal do BT3, com arena animada, Goku em filme, placas inclinadas, música *CAUTION!*, suporte completo a controles físicos em todas as telas do Tag Team e fila 2v2 no Dragon Net.
- **Novo servidor Dragon Net (VPS dedicada + failover automático `VPS → A → B`)**: Partida Rápida, Salas por Código (com busca automática entre servidores), Lobbies e Espectador agora passam primeiro pela nova VPS (`dragonnetandroid.duckdns.org`), com fallback automático para os servidores A e B — refletido também no indicador de status da launcher.
- **Novo servidor Ranqueada & Amistoso (`v6001`)**: identidade única assinada, **Ranqueada 3v3 / Melhor de 3 (BO3)**, tela de seleção com **31 bandeiras de países**, **Top 10 Mundial** com acesso direto pelo hub e layout corrigido (tabela + *"Sua posição"* separados da caixa de legenda inferior sem sobreposição), animações novas do **Raditz**, legendas descritivas completas nas **3 línguas (PT/EN/ES)** em todos os itens do Dragon Net Online (incluindo *Criar sala* e *Entrar com código* em português) e página de perfil renovada (`○` abre **Bandeira** e `□` abre o **Ranking Completo**, sem conflito de botões).
- **Gerenciador de Mods 2 + Mods em Lua** (`Mods → Scripts`) com exemplos prontos (`modern_camera`, `modern_hud`, `modern_look`, `skill_list`), seguros no online, além de **Modo Foto/Captura**.

## BT4 — Nova Seleção 3D & Online Renovado
- **Seleção de Personagens renovada**: novo visual em resolução nítida da tela com retratos grandes do disco, fumaça na entrada da luta, equipe agrupada em profundidade no *Ver equipe* e câmera mais próxima.
- **BT4 Online atualizado + VPS dedicada para amistosos**: seletor de VPS com **failover automático após 3 falhas** nas partidas amistosas (mantendo a Ranqueada D20 dedicada), novas telas do **Trunks**, radar na Partida Rápida, medalha compacta no canto superior direito (fechável com X), perfil com **10 conquistas**, últimas 10 lutas e lutadores mais usados, correção do bug de desconexão na revanche e ranqueada dessincronizada encerrando sem perda de pontos.

## BT2 — Motor `BT2-Recomp` (`f04a804`), 21 Patches `paraLLEl-GS` & BT2 Online
- **Motor atualizado com o `BT2-Recomp` do Oric (`f04a804`)** (mantendo FPU/VU0 estáveis) + **21 patches do `paraLLEl-GS`** + shaders nativos, iniciando direto da ISO com filmes em IDCT fiel ao PCSX2.
- **BT2 Online no novo servidor Amistoso (`v6001`) + início sincronizado**: matchmaking unificado no novo servidor compartilhado com long-polling e a partida agora abre direto na **tela de Duelo sincronizada** nos dois aparelhos juntos (sem travar esperando no menu), com visão individual de cada jogador.
- **8 novas opções integradas ao visual minimalista da launcher e ao menu lateral compacto do BT2** (sem menus sobrepostos nem cards duplicados): volume separado de **Vozes**, **Segundo controle** e **Choque de poderes por botões** (Quadrado e X, integrados ao card de controle físico), **Carregamento rápido**, **Começo rápido**, **Imagem mais cedo** (menor latência), **Contorno HD** e **Desfoque de distância leve**.

## Desempenho & Otimização para Aparelhos Fracos (30 FPS Estáveis)
- **Perfil automático por nível de GPU na primeira abertura** + presets rápidos em 1 toque (**Auto / Ultra Leve / Equilibrado / Qualidade**) nos 3 jogos.
- **Frame Skip ("Pular quadros") removido** da launcher e dos menus in-game (forçado desligado nos 3 motores para eliminar engasgos e atraso de comandos).
- **Resoluções internas `0.5x` e `0.75x`** adicionadas no BT3, BT4 e BT2 para GPUs mais simples.
- **Cache de pipelines Vulkan em disco** (`vk_pipelines.*.bin`) ativado no BT3 e BT4 — no Xiaomi Mi A3 (Adreno 610), carrega **63 pipelines em 42 ms**.
- **Otimização de render passes TBDR (Mali/Adreno)** no BT3, BT4 e BT2 (**57,4 → 27,7 render passes** e tempo de driver **2,26 ms → 0,95 ms** em luta 3D no Mi A3, mantendo **30,0 fps / 100%**) + **evicção LRU no cache de texturas** no BT3 e BT4.
- **Aceleração de CPU/VIF/IPU no BT2**: acesso direto à RAM + `memcpy` nativo no código gerado, cópia completa de quadwords V4-32 no VIF1 e decodificação IPU 2,4× mais rápida (**21,0 ms → 18,0 ms**, -14% a -20% de tempo de CPU no Mi A3; carregamento rápido a **151%**).
- **Proteção contra driver de vídeo custom com crash**: se um driver personalizado derrubar o jogo antes do frame 0, ele é desativado sozinho na próxima abertura com aviso.

## Correções & Build
- **Rolagem completa nas telas de erro/crash** e **exportação de log corrigida** (não gera mais arquivo vazio recusado pelo Discord).
- **Toque nos menus do BT3** funcionando mesmo quando os controles virtuais estão ocultos.
- **Workflows de build endurecidos (`android.yml` / `android-beta.yml`)**: build de release separado do `-PsideBySide` (garantindo o pacote oficial `com.dfdx047.dragonrage`) e verificação obrigatória dos **3 motores** (`libbt3.so`, `libbt4dec.so`, `libbt2.so`) + bundles privados atualizados no GitHub.
