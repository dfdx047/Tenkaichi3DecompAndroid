<p align="center">
  <b>🇧🇷 Português</b> · <a href="#-english">🇺🇸 English</a> · <a href="#-español">🇪🇸 Español</a>
</p>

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

# 🇺🇸 English

**Focused update for Online stability, PC ↔ Android CrossPlay (BT3 & BT4 R5.2), and critical post-1.2.0 bug fixes.**
Installs cleanly over **1.2.0**, **1.1.x**, **1.0.x**, **0.9.0**, and **0.8.x** without uninstalling: all saves, settings, controls, mods, HD texture packs, and imported games stay intact.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_crossplay_hub.jpg" alt="BT4 PC vs Android CrossPlay hub in Dragon Rage 1.2.1" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_crossplay_lobby_pc.jpg" alt="BT4 CrossPlay lobby connected to official PC R5.4 with 0 desync" width="49%">
</p>

You need your own disc image (`.iso`) for each game:
- **Budokai Tenkaichi 3**: USA release, `SLUS-21678`.
- **Budokai Tenkaichi 4**: Team BT4's mod, **Beta 14 Rev2**, in **English or Spanish** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: USA release, `SLUS-21441`.

---

## BT4 Online R5.2 & PC ↔ Android CrossPlay (PR #12 + Networking Fixes)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_tagteam_2v2.jpg" alt="BT4 Online 2v2 Tag Team synced with 0 desync" width="66%">
</p>

- **Full BT4 Android PC CrossPlay (R5.2) integration** matching the official **BT4 PC (R5.4)** protocol (`family=BT4-B14-Rev2-balance-r3.1`, `protocol=54540009`) and gameplay fingerprint — verified in real matches both PC Host × Android Guest and Android Host × PC Guest at **114% full speed** with **0 desync**.
- **Critical BT4 CrossPlay routing fix (`UPDATE_REQUIRED`)**: fixed `supabase_discovery()` on Android so CrossPlay rooms, lobbies, and queues (`X*****`) route directly to the dedicated `bt4-crossplay` service instead of the PC-only admission gateway, plus added `"members"` parsing in `json_watchers()` (8-player lobbies + spectators) and proper `"pc"` queue counting.
- **Fixed `"The matchmaking service could not be reached"` in BT4**: reordered failover priority so the live `bt4-casual` worker is tried before the offline `duckdns.org` mirror, opening Private Rooms, Quick Match, 2v2 Tag Team, and 32-player Online Tournaments in under 1 second.
- **Android 14+ Conscrypt TLS/CA certificate support**: configured `CURLOPT_CAPATH` to use `/apex/com.android.conscrypt/cacerts` (falling back to `/system/etc/security/cacerts`) in `supabase_signal.cpp` and `curl_ws_io.h`, preventing silent TLS failures on Android 14/15/16/17 devices.
- **Goku transformation sync against PC**: bundled all **56 `tbo/goku-costumes/` files** plus R5.2 assets (`bars/fill.png`, `bars/trim.png`, translations, and UI) in the APK.
- **Long translated text rendering in BT4 Online**: added automatic `cap / 2` fallback in `tbo_text.c` so long localized strings never vanish when exceeding the 4096 px texture width cap.

## BT3 Online, PC ↔ Android CrossPlay, Ranked & Ghost-Disconnect Fix
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_crossplay_online.jpg" alt="BT3 CrossPlay Android + PC rooms unlocked" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_ranked_fixed.jpg" alt="BT3 Ranked menu labels and translated help text fixed" width="49%">
</p>

- **BT3 CrossPlay (Android + PC) rooms unlocked**: removed preventive local key blocks on `Create Room` and `Join Room` (`ANDROID + PC`), enabling real matches against official **Tenkaichi3Decomp PC (v0.1.39.6)** both as Host and as Guest (**0 desync**, `delay 1`, `rollback 8`).
- **Fixed BT3 Ranked off-by-one menu labels**: corrected `label[RK_COUNT]` in `port_tbo_look.inc` where every Ranked menu entry was shifted by +1 (selecting *Search for a Rival* opened *Ranking* and hid *Update Profile*), and added instant profile retry on opening Ranked (`net_dragon.c`).
- **Fixed invisible long translated text in BT3 Ranked ("How It Works")**: added automatic `cap / 2` fallback in `port/src/gs/tbo_text.c` when `MenuText_LineMeasure()` exceeds the 4096 px texture width limit.
- **Fixed blank-1 ghost disconnect on consecutive online matches**: cleared stale `sGone`, `sGoneNote`, and `sEndedThere` in `Port_NetLeave()` and guarded `Port_NetInit()` (`port/src/gs/net.c`), preventing a second online match from ending immediately at `blank 1` with *"The other player left the match."*

## Critical Post-1.2.0 Fixes (3D Stage Crash, BT4 ISO Verifier & Online Status)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_stagesel_arena15.jpg" alt="BT3 3D Stage Select on Arena 15 (Ruined Earth) with zero crash" width="66%">
</p>

- **Fixed BT3 3D Stage Select crash (`SIGSEGV` in `EftStorm_DrawRain+0x3c`)**: added NULL pointer and camera view bounds guards in `src/battle/eft_g.c` (plus `gEftStorm = NULL` in `EftStorm_Term()`), eliminating crashes when browsing past **Arena 15 (Ruined Earth / storm & rain)**.
- **Fixed false `"Modified BT4 version detected"` warning**: fixed the BT4 EN and ES SHA-1 constants in `IsoVerifier.kt` to reference `Bt4Installer.INDEX_SHA1_EN` and `Bt4Installer.INDEX_SHA1_ES`, cleanly verifying genuine BT4 Beta 14 Rev2 ISOs (116,686 files).
- **Faster, more reliable Launcher Online Status**: `OnlineStatus.kt` now probes servers in parallel (`coroutineScope` + `async`, 4s timeout), checking active primary endpoints before the offline `duckdns.org` mirror.

---

# 🇪🇸 Español

**Actualización enfocada en estabilidad Online, CrossPlay PC ↔ Android (BT3 y BT4 R5.2) y correcciones críticas posteriores a la 1.2.0.**
Se instala directamente encima de **1.2.0**, **1.1.x**, **1.0.x**, **0.9.0** y **0.8.x** sin desinstalar: se conservan todas las partidas guardadas, ajustes, controles, mods, packs de texturas HD y juegos importados.

<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_crossplay_hub.jpg" alt="Pantalla CrossPlay PC vs Android de BT4 en Dragon Rage 1.2.1" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_crossplay_lobby_pc.jpg" alt="Lobby CrossPlay BT4 conectado al PC oficial R5.4 con 0 desync" width="49%">
</p>

Necesitas tu propia imagen de disco (`.iso`) de cada juego:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod de Team BT4, **Beta 14 Rev2**, en **inglés o español** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.

---

## BT4 Online R5.2 y CrossPlay PC ↔ Android (PR #12 + Correcciones de Red)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt4_tagteam_2v2.jpg" alt="BT4 Tag Team 2v2 Online sincronizado con 0 desync" width="66%">
</p>

- **Integración completa de BT4 Android CrossPlay PC (R5.2)** con protocolo (`family=BT4-B14-Rev2-balance-r3.1`, `protocol=54540009`) y fingerprint idénticos al **BT4 PC oficial (R5.4)** — validado en combates reales PC Host × Android Invitado y Android Host × PC Invitado a **114% de velocidad** con **0 desync**.
- **Corrección crítica de enrutamiento en BT4 CrossPlay (`UPDATE_REQUIRED`)**: corregido `supabase_discovery()` en Android para dirigir salas, lobbies y colas CrossPlay (`X*****`) al servidor dedicado `bt4-crossplay` en lugar de la puerta exclusiva de PC, añadiendo además soporte para `"members"` en `json_watchers()` (lobbies de hasta 8 jugadores + espectadores) y lectura correcta de la cola `"pc"`.
- **Corrección de `"The matchmaking service could not be reached"` en BT4**: invertida la prioridad de failover para consultar primero el servidor activo (`bt4-casual`) antes del espejo caído (`duckdns.org`), abriendo Salas Privadas, Partida Rápida, Tag Team 2v2 y Torneos Online de 32 jugadores en menos de 1 segundo.
- **Soporte de certificados TLS/CA en Android 14+ (Conscrypt)**: configurado `CURLOPT_CAPATH` en `/apex/com.android.conscrypt/cacerts` (con respaldo en `/system/etc/security/cacerts`) en `supabase_signal.cpp` y `curl_ws_io.h`, eliminando fallos silenciosos de TLS en dispositivos Android 14/15/16/17.
- **Sincronía de transformaciones de Goku frente a PC**: empaquetados los **56 archivos** de `tbo/goku-costumes/` + recursos R5.2 (`bars/fill.png`, `bars/trim.png`, traducciones e interfaz) dentro del APK.
- **Textos largos en BT4 Online**: añadido respaldo automático (`cap / 2`) en `tbo_text.c` para evitar que textos traducidos extensos desaparezcan al superar el límite de 4096 px de textura.

## BT3 Online, CrossPlay PC ↔ Android, Ranked y Corrección de Desconexión Fantasma
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_crossplay_online.jpg" alt="BT3 CrossPlay Android + PC con salas desbloqueadas" width="49%">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_ranked_fixed.jpg" alt="BT3 Ranked con etiquetas y guía corregidas" width="49%">
</p>

- **Salas CrossPlay de BT3 (Android + PC) desbloqueadas**: eliminados los bloqueos preventivos de clave local en `Crear Sala` y `Unirse a Sala` (`ANDROID + PC`), permitiendo jugar directamente contra **Tenkaichi3Decomp oficial de PC (v0.1.39.6)** tanto de Host como de Invitado (**0 desync**, `delay 1`, `rollback 8`).
- **Corrección del menú Ranked de BT3 (etiquetas desplazadas +1)**: corregido `label[RK_COUNT]` en `port_tbo_look.inc` que desplazaba todas las opciones de Ranked (pulsar *Buscar Rival* abría *Ranking* y ocultaba *Actualizar Perfil*) y añadido reintento inmediato al abrir Ranked (`net_dragon.c`).
- **Corrección de texto invisible en BT3 Ranked ("Cómo Funciona")**: añadido respaldo automático `cap / 2` en `port/src/gs/tbo_text.c` cuando `MenuText_LineMeasure()` supera los 4096 px.
- **Corrección de la desconexión fantasma en `blank 1` en partidas consecutivas**: limpiados `sGone`, `sGoneNote` y `sEndedThere` en `Port_NetLeave()` y protegido `Port_NetInit()` (`port/src/gs/net.c`), evitando que la segunda partida online se corte al instante con *"El otro jugador abandonó la partida"*.

## Correcciones Críticas Post-1.2.0 (Crash 3D, Verificador ISO BT4 y Estado Online)
<p align="center">
  <img src="https://raw.githubusercontent.com/dfdx047/Tenkaichi3DecompAndroid/main/docs/images/1.2.1/bt3_stagesel_arena15.jpg" alt="Selección de Escenarios 3D de BT3 en Arena 15 (Tierra en Ruinas) sin cierres" width="66%">
</p>

- **Corrección de cierre (`SIGSEGV` en `EftStorm_DrawRain+0x3c`) en la Selección de Escenarios 3D de BT3**: añadidas comprobaciones de puntero nulo y límites de cámara en `src/battle/eft_g.c` (y `gEftStorm = NULL` en `EftStorm_Term()`), solucionando el cierre al pasar por el **escenario 15 (Tierra en Ruinas / tormenta y lluvia)**.
- **Corrección del falso aviso `"Versión modificada de BT4 detectada"`**: corregidas las constantes SHA-1 de BT4 EN y ES en `IsoVerifier.kt` para apuntar a `Bt4Installer.INDEX_SHA1_EN` y `Bt4Installer.INDEX_SHA1_ES`, verificando correctamente ISOs íntegras de BT4 Beta 14 Rev2 (116.686 archivos).
- **Estado Online del Launcher más rápido y fiable**: `OnlineStatus.kt` ahora consulta los servidores en paralelo (`coroutineScope` + `async`, tiempo límite 4s) priorizando los servidores activos antes del espejo caído `duckdns.org`.
