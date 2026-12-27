# Relatório Final — DragonRage Hotfix Online (BT3 + BT4 R5.2 CrossPlay PC)

**Data:** 21/12/2026  
**Workspace:** `/home/dfdx047/AndroidStudioProjects/DragonRage`  
**Branch local:** `main` (nenhum `git push` realizado; nenhum release publicado)  
**Bancada validada:**
- **AYN Odin 3** (Adreno 830, Android 15, `192.168.1.247:5555`) — `fan_mode` preservado sem alteração
- **Xiaomi Mi A3** (Adreno 610, Android 17, `192.168.1.136:5555`)
- **PC Linux (CachyOS, RTX 4080 SUPER, Vulkan):**
  - BT3 PC oficial: `Tenkaichi3Decomp` v0.1.39.6 (`pc-port/Tenkaichi3Decomp/Tenkaichi3Decomp`)
  - BT4 PC oficial: `BT4decomp` v0.1.40.0-R5.4 (`pc-port/BT4decomp/BT4decomp/BT4decomp`, 116.686 arquivos verificados por CRC-32)

---

## 1. Causas-Raiz Identificadas e Corrigidas

### A. BT3 Online, CrossPlay PC, Ranked, Netcode & Launcher
1. **Desbloqueio de salas CrossPlay BT3 (Android + PC):**
   - [src/menu/port_tbo.c](file:///home/dfdx047/AndroidStudioProjects/DragonRage/src/menu/port_tbo.c): removidos bloqueios preventivos `!Match_CrossPlayKey()` em `Tb_CrossRoom()` e `Tb_CrossStart()`; habilitados **Criar Sala** e **Entrar na Sala** (`ANDROID + PC`).
   - [src/menu/port_tbo_look.inc](file:///home/dfdx047/AndroidStudioProjects/DragonRage/src/menu/port_tbo_look.inc): atualizados `Tl_Desc(TB_CROSS)` e `Tl_Cross()` para exibir `ANDROID + PC`.
   - [port/src/gs/net_match.c](file:///home/dfdx047/AndroidStudioProjects/DragonRage/port/src/gs/net_match.c): removido abort preventivo `!PcSign_HasKey()` antes da consulta ao servidor.
   - [port/src/gs/net.c](file:///home/dfdx047/AndroidStudioProjects/DragonRage/port/src/gs/net.c#L3644): unificadas regras em `sPcRules = Match_CrossPlay() || DrNet_Mode() != 0;`.
2. **Bug de rótulos deslocados (+1) no Menu Ranked BT3:**
   - [src/menu/port_tbo_look.inc](file:///home/dfdx047/AndroidStudioProjects/DragonRage/src/menu/port_tbo_look.inc#L813): `label[RK_COUNT]` tinha 4 itens para `RK_COUNT = 3` (`{"Battle", "Search for a Rival", "Ranking", "Update Profile"}`), deslocando cada rótulo em +1 (clicar em "Procurar Rival" abria "Ranking" e escondia "Atualizar Perfil"). Corrigido para `{"Search for a Rival", "Ranking", "Update Profile"}` e adicionado aviso de indisponibilidade com orientação para atualizar perfil.
   - [port/src/gs/net_dragon.c](file:///home/dfdx047/AndroidStudioProjects/DragonRage/port/src/gs/net_dragon.c): promovidos `retryAt`/`retryWait` para estáticos (`sIdRetryAt`/`sIdRetryWait`) com reset imediato em `DrRanked_Open()`.
3. **Texto invisível em traduções longas (PT-BR "Como Funciona" no Ranked):**
   - [port/src/gs/tbo_text.c](file:///home/dfdx047/AndroidStudioProjects/DragonRage/port/src/gs/tbo_text.c): adicionado fallback automático `cap / 2` em `line_measure()` quando `MenuText_LineMeasure()` retorna `0` por exceder o limite de largura de textura de 4096 px (`menu_text.c:2447`).
4. **Desconexão fantasma no `blank 1` em 2ª partida online (`sGone` residual):**
   - [port/src/gs/net.c](file:///home/dfdx047/AndroidStudioProjects/DragonRage/port/src/gs/net.c): após um oponente sair (`sGone == 1`), `Port_NetLeave()` retornava via `Port_SessionReturn()` sem limpar `sGone`/`sEndedThere`, e `Port_NetInit()` pulava o reset quando `sFromLobby == 1`, encerrando imediatamente a partida seguinte no `blank 1`. Corrigido zerando `sGone = 0; sGoneNote[0] = '\0'; sEndedThere = 0;` em `Port_NetLeave()` e ajustando o guarda em `Port_NetInit()` para `if (!sFromLobby || sGone < 3)`.
5. **Status Online no Launcher (failover paralelo):**
   - [android/app/src/main/java/com/dfdx047/dragonrage/data/OnlineStatus.kt](file:///home/dfdx047/AndroidStudioProjects/DragonRage/android/app/src/main/java/com/dfdx047/dragonrage/data/OnlineStatus.kt): paralelizados os probes HTTP (`coroutineScope` + `async`, timeout 4s), testando servidores ativos antes do mirror offline `duckdns.org`.

### B. Bugs Pós-1.2.0 Reportados em Logs de Usuários
1. **Crash SIGSEGV `0xc40` em `EftStorm_DrawRain+0x3c` (BT3 Stage Select 3D — Arena 15):**
   - [src/battle/eft_g.c](file:///home/dfdx047/AndroidStudioProjects/DragonRage/src/battle/eft_g.c): adicionados guardas `#ifdef PORT` para `!gEftStorm || !gBtlCam || !gBtlCam->cur || !gBtlCamView`, checagem de limites de `view` e `gEftStorm = NULL` em `EftStorm_Term()`, espelhando a proteção do BT4. Validado ao vivo na Arena 15 (`Terra em Ruínas`, 3.275.648 bytes carregados em 4 ms, 0 crash).
2. **Falso positivo "Versão modificada do BT4 detectada" na verificação da ISO:**
   - [android/app/src/main/java/com/dfdx047/dragonrage/data/IsoVerifier.kt](file:///home/dfdx047/AndroidStudioProjects/DragonRage/android/app/src/main/java/com/dfdx047/dragonrage/data/IsoVerifier.kt): corrigidas as constantes `BT4_DBZ4_EN` e `BT4_DBZ4_ES` para referenciar `Bt4Installer.INDEX_SHA1_EN` / `Bt4Installer.INDEX_SHA1_ES`. Validado ao vivo no Odin 3 (11s, 116.686 arquivos, `modified image: false`) e Mi A3 (77s, `modified image: false`).

### C. Integração BT4 R5.2 (PR #12) + Correções Descobertas em Teste Real
1. **Merge PR #12 (`dd60191d`) + restauração de assets e compilação completa:**
   - Restaurados `bt4/port/assets/bars/{fill,trim}.png`, compilados `libcurl.a` + `libmbedtls.a` estáticos e todos os **431/431** arquivos-fonte do BT4 (`0 failed`, `family=BT4-B14-Rev2-balance-r3.1 protocol=54540009`, gameplay fingerprint `502a09a8b8b8b18e` **100% idêntico** ao binário oficial `BT4decomp` R5.4 do PC).
   - Empacotados `libbt4dec.so`, `assets/bt4dec/libbt3.so.{dat,mem,rel}`, traduções/UI R5.2 e **56 arquivos** de `tbo/goku-costumes/` (sincronia de transformações do Goku contra PC).
2. **Erro `"The matchmaking service could not be reached"` em BT4 Casual/Salas:**
   - [bt4/port/src/gs/net_match.c](file:///home/dfdx047/AndroidStudioProjects/DragonRage/bt4/port/src/gs/net_match.c): `match_server_urls()` tentava `MATCH_VPS_URL` (`dragonnetandroid.duckdns.org`, offline) antes de `bt4-casual.bt4casual-worker.workers.dev` com `MATCH_FAILS = 3`. Invertida a prioridade (`urls[0] = match_url()`, `urls[1] = MATCH_VPS_URL`, `MATCH_FAILS = 1`).
3. **Erro `admission failed (UPDATE_REQUIRED)` no BT4 CrossPlay Android (bug crítico do PR #12):**
   - [bt4/port/src/gs/net_match.c](file:///home/dfdx047/AndroidStudioProjects/DragonRage/bt4/port/src/gs/net_match.c): `supabase_discovery()` retornava `Match_CrossPlay()`, sequestrando `match_thread` e `queues_thread` para o gateway privado do PC (`bt4-online-v5`) em vez do worker dedicado `https://bt4-crossplay.mellamannau22.workers.dev` (tornando `crossplay_url()` código morto!). Corrigido `supabase_discovery()` para `return 0;` no Android, mantendo `DRNET_BT4_VERSION = 140001` (compatível com `ALLOWED_VERSIONS=140001` de `bt4-crossplay`), adicionando suporte a `"members":[...]` em `json_watchers()` para lobbies CrossPlay de 8 jogadores e parsing de fila `"pc"` em `queues_thread()`.
4. **Certificados CA no Android 14+ (Conscrypt) e texto longo:**
   - [bt4/port/src/gs/supabase_signal.cpp](file:///home/dfdx047/AndroidStudioProjects/DragonRage/bt4/port/src/gs/supabase_signal.cpp) e [bt4/port/src/gs/curl_ws_io.h](file:///home/dfdx047/AndroidStudioProjects/DragonRage/bt4/port/src/gs/curl_ws_io.h): adicionado `CURLOPT_CAPATH` apontando para `/apex/com.android.conscrypt/cacerts` (fallback `/system/etc/security/cacerts`).
   - [bt4/port/src/gs/tbo_text.c](file:///home/dfdx047/AndroidStudioProjects/DragonRage/bt4/port/src/gs/tbo_text.c): adicionado fallback `cap / 2` para strings longas.

---

## 2. Matriz Completa de Validação Real (14+ Cenários)

Evidências salvas em `/home/dfdx047/AndroidStudioProjects/DragonRage/dumps/hotfix_online/{imagens,videos,logs}/`.

| # | Cenário | Resultado | Métricas Reais | Evidências (`dumps/hotfix_online/`) |
|---|---|---|---|---|
| **1** | BT3 Sala Privada: Odin 3 (Host) × Mi A3 (Guest) | **PASS** | Código `48HU82`, direct, delay 2, ping 4–12 ms, 0 rollbacks/s, **0 desync** | `imagens/bt3_01_{odin3,mia3}_fight.png`, `videos/bt3_01_private_odin3_host_vs_mia3.mp4` (26 MB), `logs/bt3_01_*.log` |
| **2** | BT3 Sala Privada (inv): Mi A3 (Host) × Odin 3 (Guest) | **PASS** | Código `GYC8TS`, direct, delay 2, ping 4–10 ms, 0 rollbacks/s, **0 desync** | `imagens/bt3_02_{odin3,mia3}_fight.png`, `videos/bt3_02_private_mia3_host_vs_odin3.mp4` (17 MB), `logs/bt3_02_*.log` |
| **3** | BT3 Quick Match / Casual: Odin 3 × Mi A3 | **PASS** | Pareado em 6s, direct, delay 2, ping 4–16 ms, 0 rollbacks/s, **0 desync** | `imagens/bt3_03_{odin3,mia3}_fight.png`, `videos/bt3_03_quickmatch_odin3_vs_mia3.mp4` (24 MB), `logs/bt3_03_*.log` |
| **4** | BT3 Ranked: Odin 3 × Mi A3 (3v3 completo até K.O. e pontos) | **PASS** | Pareado `08701e85` (`ESP6P2`), ping 4–10 ms, 0 rollbacks/s, **0 desync**, digest idêntico `9d169041`, `result http=200`, `series http=200` | `imagens/bt3_04_{odin3,mia3}_ranked_ok.png`, `bt3_04_odin3_ranked_points.png`, `videos/bt3_04_ranked_odin3_vs_mia3.mp4` (26 MB), `bt3_04_ranked_ko_and_points.mp4` |
| **5** | BT3 CrossPlay PC ↔ Android: PC Oficial (P1 Host) × Odin 3 (P2 Guest) | **PASS** | `Tenkaichi3Decomp` v0.1.39.6 (`SZNMB4`, `hosting on port 54068`), direct, delay 1, ping 4–14 ms, 68 fps (114%), 0 rollbacks/s, **0 desync** | `imagens/bt3_05_odin3_fight.png`, `videos/bt3_05_crossplay_pc_host_vs_odin3.mp4` (29 MB), `logs/bt3_05_{pc_host,odin3_guest}.log` |
| **6** | BT3 CrossPlay PC ↔ Android: Mi A3 (Host) × PC Oficial (Guest) | **PASS** | Código `D68EWP`, `Tenkaichi3Decomp` v0.1.39.6, direct, delay 1, ping 4–10 ms, 0–2 rollbacks/s, **0 desync** | `imagens/bt3_06_mia3_fight.png`, `videos/bt3_06_crossplay_mia3_host_vs_pc.mp4` (15 MB), `logs/bt3_06_{mia3,pc_guest}.log` |
| **7** | BT3 Lobby (Regras, Luta, Retorno Limpo e Fechamento) | **PASS** | Código `UFVXFC`, P1/P2/6 espectadores, ping 8–10 ms, 0 rollbacks/s, **0 desync**, retorno e fechamento limpos | `imagens/bt3_07_{odin3,mia3}_fight.png`, `bt3_07_odin3_back_lobby.png`, `videos/bt3_07_lobby_odin3_vs_mia3.mp4` (37 MB) |
| **8** | BT4 Sala Privada: Odin 3 (Host) × Mi A3 (Guest) | **PASS** | Código `CWY6XY`, direct, delay 0, rollback 4, speed 114%, **0 desync** (timer 466/465 sincronizado) | `imagens/bt4_08_{odin3,mia3}_fight.png`, `videos/bt4_08_private_odin3_host_vs_mia3.mp4` (26 MB), `logs/bt4_08_*.log` |
| **9** | BT4 Sala Privada (inv): Mi A3 (Host) × Odin 3 (Guest) | **PASS** | Código `CYEXJS`, direct, delay 0, rollback 4, speed 114%, **0 desync** (timer 465/464 sincronizado) | `imagens/bt4_09_{odin3,mia3}_fight.png`, `videos/bt4_09_private_mia3_host_vs_odin3.mp4` (25 MB), `logs/bt4_09_*.log` |
| **10** | BT4 Casual / Quick Match: Odin 3 × Mi A3 | **PASS** | Pareado via `bt4-casual` (`CEF3ZV`), direct, round trip 6 ms, delay 0, rollback 4, speed 114%, **0 desync** | `imagens/bt4_10_{odin3,mia3}_fight.png`, `videos/bt4_10_quickmatch_odin3_vs_mia3.mp4` (13 MB), `logs/bt4_10_{odin3,mia3}.log` |
| **11** | BT4 Ranked (Android): Odin 3 × Mi A3 | **BLOQUEIO EXTERNO (HTTP 500)** | Verificado ao vivo via `curl` e nos dois dispositivos: o worker externo `https://bt4-online.rankedmatch.workers.dev` responde `200 OK` em `/v1/health`, mas retorna **HTTP 500 `{"error":"server"}`** em `/v1/top` e `/v1/register` (exceção interna D1 no servidor externo; cliente Android exibe corretamente *"Ranked service unavailable"* sem crash). | `imagens/bt4_11_ranked_hub_{o3,m3}.png`, `bt4_11_find1_{o3,m3}.png` |
| **12** | BT4 Tag Team Online (2v2): Odin 3 × Mi A3 | **PASS** | Sala `M48QZG` via Dragon Net, 4 atores (`teams=2:2 humans=2`), UI pós-Ready 100% legível, `shared START frame=149/152`, timer `171` idêntico, **0 desync** | `imagens/bt4_12_{odin3,mia3}_fight.png`, `bt4_12_ready_{o3,m3}.png`, `videos/bt4_12_tagteam_odin3_vs_mia3.mp4` (15 MB), `logs/bt4_12_{odin3,mia3}.log` |
| **13** | BT4 CrossPlay PC ↔ Android: PC R5.4 Oficial (P1 Host) × Odin 3 (P2 Guest) | **PASS** | Código CrossPlay `XCABPB` (`bt4-crossplay`), `BT4decomp` R5.4 oficial (`hosting on port 36275 (player 1)`), round trip 4 ms, delay 0, rollback 4, speed 114%, **0 desync** | `imagens/bt4_13_swapped_o3.png`, `bt4_13_odin3_fight.png`, `videos/bt4_13_crossplay_pc_host_vs_odin3.mp4` (24 MB), `logs/bt4_13_{pc_host,odin3_guest}.log` |
| **14** | BT4 CrossPlay PC ↔ Android: Mi A3 (P1 Host) × PC R5.4 Oficial (P2 Guest) | **PASS** | Código CrossPlay `XMQU65` (`bt4-crossplay`), `BT4decomp` R5.4 oficial Guest, Goku (Early) sincronizado (`goku-costumes`), round trip 4 ms, delay 0, rollback 4, speed 114%, **0 desync** | `imagens/bt4_14_mia3_lobby_2p.png`, `bt4_14_mia3_fight.png`, `videos/bt4_14_crossplay_mia3_host_vs_pc.mp4` (17 MB), `logs/bt4_14_{mia3_host,pc_guest}.log` |
| **Extra 1** | BT4 Tournament Online (`TOURNAMENT`, 32 jogadores) | **PASS** | Sala de torneio `C2QXMA` aberta (`rules tournament of 32, single battle, 240 s, 114%, rollback 4`), interface de regras e slots validada | `imagens/bt4_extra_tourn_bracket_o3.png` |
| **Extra 2** | BT3 Stage Select 3D — Arena 15 (`EftStorm_DrawRain`) | **PASS** | `stage select: arena 15 (3275648 bytes) up in 4 ms` carregada 2× em sequência com **0 crash** | `imagens/bt3_fix_stagesel_arena15.png` |
| **Release** | Confirmação final no Release APK assinado (Odin 3 + Mi A3) | **PASS** | Launcher `SERVIDOR ONLINE` (R8/Release OK), `GameActivity` (BT3 + CrossPlay `15 online / 2 no PC esperando`) e `Bt4Activity` (`family=BT4-B14-Rev2-balance-r3.1 protocol=54540009 status=compatible`, 60 FPS) rodando limpos com saves preservados | `imagens/release_confirm_{launcher_m3,bt3_hub_o3,bt3_cp_o3,bt4_m3_state}.png` |

---

## 3. Commits Locais na Branch `main` (Nenhum `git push` Executado)

```text
f4269a00 (HEAD -> main) Fix BT4 R5.2 Android CrossPlay routing, primary worker priority, Conscrypt CA certs, long text fallback, and bars assets
e945b735 Fix BT3 Stage Select 3D EftStorm_DrawRain SIGSEGV and BT4 IsoVerifier SHA-1 constants
936729e7 Fix BT3 online CrossPlay PC, Ranked UI/retry, stale sGone disconnect, long text fallback, and OnlineStatus failover
dd60191d Merge PR #12 (origin/bt4-crossplay-pc): BT4 Android CrossPlay PC (R5.2)
```

---

## 4. Release APK Final Assinado

- **Arquivo:** [DragonRage-release.apk](file:///home/dfdx047/AndroidStudioProjects/DragonRage/APK/versao-jogavel/DragonRage-release.apk)
- **Tamanho:** `209 MB`
- **SHA-256 do APK:** `bb66461b9aa2cd38d82296787722e29886d971addd505442efb645fb8235fb3b`
- **Certificado de Assinatura Oficial (`apksigner verify --print-certs`):**
  - `DN`: `CN=Dragon Rage test builds, O=dfdx047`
  - `SHA-256`: `10db404f3450f5ff3e073e7926857381b372bd2efd380dc9e75bc9a9232f2757`
- **Engines nativos embarcados (`lib/arm64-v8a/`):**
  - `libbt3.so` (21,5 MB)
  - `libbt4dec.so` (28,9 MB) + `assets/bt4dec/libbt3.so.{dat,mem,rel}` + 56 arquivos `goku-costumes/`
  - `libbt2.so` (58,3 MB)
  - `libbt2online.so` (1,1 MB)
  - `libdatachannel.so` (6,3 MB)
  - `libmain.so` (1,3 MB) + `libSDL3.so` (2,9 MB)
- **Instalado via `adb install -r` (saves e dados preservados) em:**
  - **AYN Odin 3** (`192.168.1.247:5555`) — `Success`
  - **Xiaomi Mi A3** (`192.168.1.136:5555`) — `Success`
