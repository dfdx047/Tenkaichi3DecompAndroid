# Auditoria Hotfix Online — DragonRage v1.2.0 (BT3 + BT4 + CrossPlay PC)

Data: 2026-12-21  
Branch base: `main` (`a1e3a936`, tag `android-v1.2.0`)  
PR em integração: **PR #12** (`origin/bt4-crossplay-pc`, commits `c1aa5b4a` e `375c3da7` — Regulus / `Lawliet1516`)

---

## 1. Estado da Bancada de Testes (ADB)

| Dispositivo | Status | Endereço / Observação |
|---|---|---|
| **Xiaomi Mi A3** (Adreno 610) | **CONECTADO** ✅ | `192.168.1.136:5555` (`model:Mi_A3`), 18 GB livres, BT3 instalado |
| **PC local (CachyOS/Linux)** | **DISPONÍVEL** ✅ | `pc-port/Tenkaichi3Decomp` (v0.1.39.6) presente; `bt4/` compilável para PC Linux |
| **AYN Odin 3** (Adreno 830) | **CONECTADO** ✅ | `192.168.1.247:5555` (`Odin3`, `sun`, `CQ8725S`) |

*Dispositivos visíveis fora da lista obrigatória (NÃO tocados, conforme regra): POCO X6 Pro (`192.168.1.213`), Retroid Pocket 5 (`192.168.1.89`), PTP-N49 (`192.168.1.93`), Anbernic RG Cube (`192.168.1.184`), OPD2403 (`192.168.1.249`, desconectado).*

---

## 2. Achados da Auditoria — PR #12 (`origin/bt4-crossplay-pc`)

- **Commits analisados:**
  - `c1aa5b4a`: *BT4 Android: CrossPlay com o PC (R5.2)* — integra base NauTaro R5.2 (`v0.1.40.0-R5.2`), protocolo Cloudflare V5 (`bt4-online-v5.mellamannau22.workers.dev`) via `libcurl` + `mbedTLS` (`bt4/port/tools/android_net.sh`), compila com `-DBT4_TAG_TEAM_EXPANDED`, corrige `Ui_TakeOptionsSound` e IDs de imagens nos menus.
  - `375c3da7`: *Junta a main (1.2.0) ao CrossPlay do BT4 com o PC* — já resolveu os 13 conflitos com a `main` v1.2.0.
- **Pendências identificadas no PR #12 a tratar na integração:**
  1. `bt4/port/tools/android_net.sh` precisa ser executado para compilar `libcurl.a` + `libmbedtls.a` / `libmbedx509.a` / `libmbedcrypto.a` para `aarch64-linux-android` antes de compilar `libbt4dec.so`.
  2. **Tag Team HUD / FFA:** o PR #12 manteve o HUD R5.2 em `bt4/src/battle/tag_team_hud.inc`; precisa validar e restaurar compatibilidade de rótulos/equipes no Free for All e menus pós-"Pronto" no Tag Team Online.
  3. **Assets R5.2 (roupas do Goku, vozes, áudio TBO, `.pss`):** verificar impacto em sincronização/transformação no CrossPlay PC ↔ Android.
  4. **Compatibilidade de versão Dragon Net / BT4 Workers:**
     - `bt4-casual.bt4casual-worker.workers.dev`: **HTTP 200** para `v=140001`.
     - `bt4-crossplay.mellamannau22.workers.dev`: **HTTP 200** para `v=140001`.
     - `bt4-online.rankedmatch.workers.dev`: **HTTP 200** para `v=140001`.
     - `bt4-online-v5.mellamannau22.workers.dev`: ativo no Cloudflare (V5 usada no CrossPlay PC pós-PR #12).
     - Conferir `bt4/port/include/bt4_online_compat.h` (`BT4-B14-Rev2-balance-r3.1` / `0x502a09a8b8b8b18eULL`) contra o binário/port PC R5.2.
  5. **Empacotamento:** `libbt4dec.so` em `android/app/src/main/jniLibs/arm64-v8a/` precisa ser recompilado com o motor R5.2 pós-merge.

---

## 3. Achados da Auditoria — BT3 Online & CrossPlay PC (`v1.2.0`)

### Bug Crítico #1: BT3 CrossPlay PC bloqueado por `!Match_CrossPlayKey()` (`PcSign_HasKey() == 0`)
- **Causa raiz identificada:**
  - Em `port/src/gs/pc_sign.c`, `PcSign_HasKey()` retorna `1` apenas quando `BT3_PC_KEY` é injetada na compilação via `port/tools/buildkey.py`.
  - Nenhum workflow (`.github/workflows/android.yml`, `android-beta.yml`) nem build local define `BT3_PC_KEY`, logo o `libbt3.so` da v1.2.0 foi compilado com `PcSign_HasKey() == 0` (confirmado em `port/build/android/libbt3.so.map`, função de 8 bytes).
  - Em `src/menu/port_tbo.c` (linhas 1145, 1177, 3137, 5232) e `port/src/gs/net_match.c` (linha 1172), `!Match_CrossPlayKey()` bloqueia preventivamente **todo o menu CrossPlay** (inclusive `Create Room` e `Join Room`, exibindo `"OFFICIAL BUILD ONLY"` / `"CROSSPLAY NEEDS THE OFFICIAL BUILD OF THE GAME"`).
  - **Teste real nos endpoints do servidor PC (`https://odd-surf-0af7.bt3decomp.workers.dev`):**
    - `POST /v1/hello` → **HTTP 200** (`{"min":139,"latest":0,...}`) — sem key.
    - `POST /v1/queues` → **HTTP 200** — sem key.
    - `POST /v1/host` → **HTTP 200** (`{"code":"...","key":"..."}`) — **Criar Sala funciona SEM key!**
    - `POST /v1/join` → **HTTP 200** (`{"key":"...","peer":{...}}`) — **Entrar em Sala funciona SEM key!**
    - `POST /v1/quick` → **HTTP 403** (`{"error":"build key","why":"none"}`) — apenas Quick Match no worker oficial do PC exige a chave de assinatura do PC.
- **Correção planejada:**
  - Desbloquear `Create Room` e `Join Room` no CrossPlay BT3 mesmo sem `BT3_PC_KEY`, além de auditar todo o handshake UDP/STUN/Relay/Lobby/Fingerprint (`net.c`, `net_lobby.c`, `net_match.c`, `sPcRules`, `T_PLAT`) contra `Tenkaichi3Decomp` v0.1.39.6 (PC Host × Android Guest e Android Host × PC Guest).
  - Investigar o comportamento de Quick Match CrossPlay e garantir mensagens claras (sem falso bloqueio em salas por código).

### Bug #2: Saúde dos servidores Dragon Net BT3 e failover
- Teste real dos 4 endpoints configurados em `OnlineStatus.kt` e `port/src/gs/net_match.c`:
  1. `https://mitigo-rooms.minetivacraft.workers.dev/v1/queues` (`v=6001`) → **HTTP 200** ✅
  2. `https://jeowmebvwxcqfbmcjqlf.supabase.co/functions/v1/bt3/v1/queues` (`v=6001`) → **HTTP 200** ✅
  3. `https://dragonnetandroid.duckdns.org/v1/queues` → **TIMEOUT (6s, offline)** ❌
  4. `https://dbt-nx-matchmaking.alexyt2021es.workers.dev/v1/queues` (`v=6001`) → **HTTP 409 `{"error":"version"}`** ❌
- **Impacto:** `OnlineStatus.kt` tenta todos os 4 sequencialmente (causando atraso de 6s no timeout do VPS morto `duckdns.org`); em `net_match.c`, se o servidor ativo cair ou o failover passar pelo VPS morto, há latência desnecessária.

### Bug #3: BT3 Ranqueada ("Carregando perfil...") e Identidade
- `POST https://jeowmebvwxcqfbmcjqlf.supabase.co/functions/v1/bt3/v1/ranked/register` (`v=6001`) → **HTTP 200** (retorna `id` + `token` válidos).
- Necessário testar fluxo completo in-game (`DrRanked_Open` / `Bt3Profile_Identity` / `ranked/profile` / `ranked/queue` / `ranked/result`) e verificar se há travamento de UI, timeout de rede no Android (JNI `http_post_native`) ou falha de storage/retry.

### Bug #4: Mods/Configs da v1.2.0 no Online (determinismo)
- Verificar na Fase 2/3 se recursos novos da v1.2.0 (câmera Sparking! ZERO, HUDs, ZeroFG, mods Lua, touchscreen de menu) alteram timing/RNG/memória determinística durante partidas online e garantir estado seguro durante sessões em rede.

---

## 4. Logs do Discord (`discord/logs/`)
- Últimos logs presentes são de **2026-12-09 a 2026-12-13** (anteriores à tag `android-v1.2.0` de 19/12).
- Principais ocorrências neles (já tratadas ou em monitoramento): extração de pacotes `.rar`/`.zip` inválidos, seleção de ISO incorreta (BT4 selecionado na aba BT3), e `QUEUE_BUFFER_TIMEOUT` em dispositivos low-end (Moto G15).
- Repositório GitHub `dfdx047/Tenkaichi3DecompAndroid` tem Issues desabilitadas; PR ativo é apenas o **#12**.
