#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 DFD (dfdx047)
# Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

"""
Single Source of Truth synchronizer & validator for DragonRage Online i18n (EN / PT-BR / ES).
1. Updates android/app/src/main/res/values{,-pt,-es}/strings.xml with all Android UI & TBO Online keys.
2. Generates android/app/src/main/java/com/dfdx047/dragonrage/data/OnlineStringCatalog.kt from XML tbo_* keys.
3. Updates assets/{engine,btbr/engine}/translations/{tbo,port}/{pt,es}.json and bt4dec pt-BR.json.
4. Fills 100% of NULL PT-BR columns & missing entries in bt4/port/src/gs/online_language.c.
5. Verifies 100% XML key & placeholder parity across values/, values-pt/, values-es/.
"""
import ast
import json
import pathlib
import re
import sys
import xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parents[2]

# ---------------------------------------------------------------------------
# Part A: Android UI Online strings (Compose Launcher, GameMenu, Bt2Online)
# (key, en, pt, es)
# ---------------------------------------------------------------------------
ANDROID_ONLINE_STRINGS = [
    # HomeScreen.kt
    ("online_play_dragon_net", "Play Online · Dragon Net", "Jogar Online · Dragon Net", "Jugar Online · Dragon Net"),
    ("online_play_tbo", "Play Online · Tenkaichi Budokai Online", "Jogar Online · Tenkaichi Budokai Online", "Jugar Online · Tenkaichi Budokai Online"),
    ("online_server_online", "SERVER ONLINE", "SERVIDOR ONLINE", "SERVIDOR EN LÍNEA"),
    ("online_server_offline", "SERVER OFFLINE", "SERVIDOR OFFLINE", "SERVIDOR SIN CONEXIÓN"),
    ("online_players_count", "%1$s · %2$d player(s) online", "%1$s · %2$d jogador(es) online", "%1$s · %2$d jugador(es) en línea"),
    ("online_official_crossplay_extra",
     "Code Rooms and 8-player Lobbies remain available on PC CrossPlay.",
     "Salas por Código e Lobbies de 8 jogadores continuam disponíveis no CrossPlay PC.",
     "Las Salas por Código y Lobbies de 8 jugadores siguen disponibles en CrossPlay PC."),

    # Bt2HomeScreen.kt
    ("bt2_online_checking", "CHECKING SERVER…", "VERIFICANDO SERVIDOR…", "COMPROBANDO SERVIDOR…"),
    ("bt2_online_active_tag", "BT2 ONLINE 1P VS 2P ACTIVE", "BT2 ONLINE 1P VS 2P ATIVO", "BT2 ONLINE 1P VS 2P ACTIVO"),
    ("bt2_online_active_desc", "Rooms & Quick Match available · %1$d online", "Salas e Partida Rápida disponíveis · %1$d na rede", "Salas y Partida Rápida disponibles · %1$d en red"),
    ("bt2_online_no_response", "%1$s · no response", "%1$s · sem resposta", "%1$s · sin respuesta"),
    ("bt2_online_play_btn", "Play Online", "Jogar Online", "Jugar Online"),

    # GameMenu.kt (OnlineTab, CompactNetBar, CompactLuaModsDialog) & Bt2Menu.kt
    ("menu_tab_online", "Online", "Online", "Online"),
    ("menu_online_hub_group", "Online Hub", "Acesso Online", "Acceso Online"),
    ("menu_online_open", "Open Online Menu (%1$s)", "Abrir Menu Online (%1$s)", "Abrir Menú Online (%1$s)"),
    ("menu_online_open_desc",
     "Jump straight to Ranked, Quick Match, Rooms & Tag Online.",
     "Entra direto no Ranked, Partida Rápida, Salas e Tag Online.",
     "Entra directo a Clasificatoria, Rápida, Salas y Tag Online."),
    ("menu_online_options_group", "Online Options", "Opções Online", "Opciones Online"),
    ("menu_online_chat_title", "Show rival chat", "Mostrar chat do rival", "Mostrar chat rival"),
    ("menu_online_chat_desc", "Displays live chat messages during matches.", "Mostra mensagens do oponente na partida.", "Muestra mensajes del rival en partida."),
    ("menu_online_spectators_title", "Allow spectators", "Permitir espectadores", "Permitir espectadores"),
    ("menu_online_spectators_desc", "Up to 6 viewers in hosted rooms.", "Até 6 pessoas assistindo suas salas.", "Hasta 6 personas viendo tus salas."),
    ("menu_net_split", "Split", "Dividida", "Dividida"),
    ("menu_net_watching", "Watching · %1$s", "Assistindo · %1$s", "Viendo · %1$s"),
    ("menu_net_lobby", "Lobby", "Lobby", "Sala"),
    ("menu_net_lobby_code", "Lobby · %1$s", "Lobby · %1$s", "Sala · %1$s"),
    ("menu_net_camera", "Camera", "Câmera", "Cámara"),
    ("menu_net_back_lobby", "Back to lobby", "Voltar ao lobby", "Volver a la sala"),
    ("menu_net_close_lobby", "Close lobby", "Fechar lobby", "Cerrar sala"),
    ("menu_net_leave", "Leave", "Sair", "Salir"),
    ("menu_net_stop", "Stop", "Parar", "Dejar"),
    ("menu_lua_mods_title", "Lua Script Mods", "Mods em Lua", "Mods en Lua"),
    ("menu_lua_mods_reload", "Reload", "Recarregar", "Recargar"),
    ("menu_lua_mods_empty",
     "No Lua scripts found in mods/ folder. Install or add mod.lua scripts to configure HUD, camera and visual enhancements.",
     "Nenhum script Lua encontrado na pasta mods/. Adicione scripts mod.lua para personalizar HUD, câmera e visuais.",
     "No se encontraron scripts Lua en la carpeta mods/. Agrega scripts mod.lua para personalizar HUD, cámara y visuales."),
    ("menu_lua_mods_options", "Options (%1$d)", "Opções (%1$d)", "Opciones (%1$d)"),
    ("menu_lua_mods_hide_options", "Hide options", "Ocultar opções", "Ocultar opciones"),
    ("bt2_menu_framegen_offline", "Vulkan frame gen · offline only.", "Frame gen Vulkan · apenas offline.", "Frame gen Vulkan · solo offline."),

    # Bt2Online.kt & Bt2OnlineOverlay.kt
    ("bt2_online_default_player", "Player", "Jogador", "Jugador"),
    ("bt2_online_err_version", "The other player's game is another version.", "O jogo da outra pessoa é de outra versão.", "El juego de la otra persona es de otra versión."),
    ("bt2_online_err_no_room", "Room not found. Check the code.", "Sala não encontrada. Confira o código.", "Sala no encontrada. Comprueba el código."),
    ("bt2_online_err_full", "The room is already full.", "A sala já está cheia.", "La sala ya está llena."),
    ("bt2_online_err_busy", "Too many tries. Wait a little.", "Muitas tentativas. Espere um pouco.", "Demasiados intentos. Espera un poco."),
    ("bt2_online_err_old", "This game is out of date.", "Este jogo está desatualizado.", "Este juego está desactualizado."),
    ("bt2_online_err_build_key", "The server only takes official versions of the game.", "O servidor só aceita versões oficiais do jogo.", "El servidor solo acepta versiones oficiales del juego."),
    ("bt2_online_err_bad_request", "The server did not take the request.", "O servidor não aceitou o pedido.", "El servidor no aceptó la petición."),
    ("bt2_online_err_network", "No connection to the server.", "Sem conexão com o servidor.", "Sin conexión con el servidor."),
    ("bt2_online_err_limit", "Server busy, try again later.", "Servidor ocupado, tente mais tarde.", "Servidor ocupado, inténtalo más tarde."),
    ("bt2_online_err_server", "The server said: %1$s", "O servidor respondeu: %1$s", "El servidor respondió: %1$s"),
    ("bt2_online_name_placeholder", "Your online name", "Seu nome online", "Tu nombre en línea"),
    ("bt2_online_clip_label", "Room code", "Código da sala", "Código de la sala"),
    ("bt2_online_code_copied", "Code copied", "Código copiado", "Código copiado"),
    ("bt2_online_joining", "Joining room %1$s…", "Entrando na sala %1$s…", "Entrando en la sala %1$s…"),
    ("bt2_online_join_title", "Join a room", "Entrar em uma sala", "Entrar en una sala"),
    ("bt2_online_room_code", "Room code", "Código da sala", "Código de la sala"),
    ("bt2_online_join_btn", "Join", "Entrar", "Entrar"),
    ("bt2_online_creating", "Creating the room…", "Criando a sala…", "Creando la sala…"),
    ("bt2_online_join_hint", "Type the code your friend gave you.", "Digite o código que seu amigo passou.", "Escribe el código que te dio tu amigo."),
    ("bt2_online_searching", "Looking for an opponent…", "Procurando um oponente…", "Buscando un oponente…"),
    ("bt2_online_searching_detail", "Whoever is looking with the same game shows up here.", "Quem estiver procurando com o mesmo jogo aparece aqui.", "Quien esté buscando con el mismo juego aparece aquí."),
    ("bt2_online_net_open_fail", "The game could not open its network connection.", "O jogo não conseguiu abrir a conexão de rede.", "El juego no pudo abrir la conexión de red."),
    ("bt2_online_net_open_fail_detail", "Check that the device has internet and press △ to go back.", "Confira se o celular está com internet e aperte △ para voltar.", "Comprueba que el equipo tiene internet y pulsa △ para volver."),
    ("bt2_online_room_created", "Room created!", "Sala criada!", "¡Sala creada!"),
    ("bt2_online_room_created_detail", "Give this code to a friend (tap to copy).\nWaiting for them to join…", "Passe este código para um amigo (toque para copiar).\nAguardando ele entrar…", "Pasa este código a un amigo (toca para copiar).\nEsperando a que entre…"),
    ("bt2_online_room_expired", "Room expired.", "A sala expirou.", "La sala caducó."),
    ("bt2_online_room_expired_detail", "No opponent joined in time. Press △ to go back.", "Nenhum oponente entrou a tempo. Aperte △ para voltar.", "Ningún oponente entró a tiempo. Pulsa △ para volver."),
    ("bt2_online_press_back", "Press △ to go back.", "Aperte △ para voltar.", "Pulsa △ para volver."),
    ("bt2_online_connecting_to", "Connecting to %1$s…", "Conectando com %1$s…", "Conectando con %1$s…"),
    ("bt2_online_connected", "Connected!", "Conectado!", "¡Conectado!"),
    ("bt2_online_opponent", "Opponent: %1$s", "Oponente: %1$s", "Oponente: %1$s"),
    ("bt2_online_delay", "Delay: %1$d ms", "Atraso: %1$d ms", "Retraso: %1$d ms"),
    ("bt2_online_connect_fail", "Could not connect to %1$s.", "Não foi possível conectar com %1$s.", "No se pudo conectar con %1$s."),
    ("bt2_online_nat_peer_sym",
     "The other player's network (probably mobile data) does not take direct connections. Ask them to try on Wi-Fi.",
     "A rede da outra pessoa (provavelmente dados móveis) não aceita conexão direta. Peça para ela tentar no Wi-Fi.",
     "La red de la otra persona (probablemente datos móviles) no acepta conexión directa. Pídele que pruebe con Wi-Fi."),
    ("bt2_online_nat_self_sym",
     "Your network (probably the carrier's mobile data) does not take direct connections with another network. Try on Wi-Fi.",
     "A sua rede (provavelmente os dados móveis da operadora) não aceita conexão direta com outra rede. Tente no Wi-Fi.",
     "Tu red (probablemente los datos móviles de la operadora) no acepta conexión directa con otra red. Prueba con Wi-Fi."),
    ("bt2_online_nat_no_addr",
     "The other player could not find their address on the internet. Ask them to change network (Wi-Fi or data) and try again.",
     "A outra pessoa não conseguiu descobrir o endereço dela na internet. Peça para ela trocar de rede (Wi-Fi ou dados) e tentar de novo.",
     "La otra persona no pudo averiguar su dirección en internet. Pídele que cambie de red (Wi-Fi o datos) y lo intente de nuevo."),
    ("bt2_online_nat_generic",
     "It may be either player's network (some Wi-Fi and mobile data block direct connections). Try changing from Wi-Fi to data, or the other way.",
     "Pode ser a rede de um dos dois (alguns Wi-Fi e dados móveis bloqueiam conexão direta). Tente trocar de Wi-Fi para dados, ou o contrário.",
     "Puede ser la red de cualquiera de los dos (algunos Wi-Fi y datos móviles bloquean la conexión directa). Prueba a cambiar de Wi-Fi a datos, o al revés."),
]

# ---------------------------------------------------------------------------
# Part B: Native In-Game Online Menu strings (tbo_* in XML -> tbo_strings_active.txt + JSON + BT4 online_language.c)
# Every entry: (xml_key, en_exact_engine_key, pt, es)
# Note: printf format strings (%s, %d, %u%%) are stored with Android formatted="false" in XML so Android AAPT never complains!
# ---------------------------------------------------------------------------
TBO_STRINGS = [
    # --- BT3 / BTBR Hub titles & explanatory captions ---
    ("tbo_hub_friendly_match", "Friendly Match", "Partida Amistosa", "Partida Amistosa"),
    ("tbo_hub_friendly_match_caps", "FRIENDLY MATCH", "PARTIDA AMISTOSA", "PARTIDA AMISTOSA"),
    ("tbo_hub_friendly_match_desc",
     "Friendly 1v1 or Team Battle: quick match, create a lobby, or join with a code.",
     "Amistoso 1v1 ou Batalha em Equipe: partida rápida, criar sala ou entrar por código.",
     "Amistoso 1v1 o Batalla en Equipo: partida rápida, crear sala o entrar con código."),
    ("tbo_hub_tag_team_match", "Tag Team Match", "Batalha Tag Team", "Batalla Tag Team"),
    ("tbo_hub_tag_team_match_caps", "TAG TEAM MATCH", "BATALHA TAG TEAM", "BATALLA TAG TEAM"),
    ("tbo_hub_tag_team_match_desc",
     "2v2 Tag Team online: enable the Tag Team mod in the launcher first.",
     "Tag Team 2v2 online: ative o mod Tag Team na launcher antes de jogar.",
     "Tag Team 2v2 online: activa el mod Tag Team en el lanzador antes de jugar."),
    ("tbo_hub_leaderboard_desc",
     "World Top 10. Your ranking will appear here.",
     "Top 10 mundial. Sua posição aparecerá aqui.",
     "Top 10 mundial. Tu posición aparecerá aquí."),
    ("tbo_hub_quick_match_desc",
     "Find an opponent quickly for a friendly match without affecting your rank.",
     "Encontre um adversário rápido para uma partida amistosa sem valer pontos no ranking.",
     "Encuentra un rival rápido para una partida amistosa sin afectar tu rango."),
    ("tbo_hub_ranked_desc",
     "Competitive 1v1 ranked matches with global ELO rating and leaderboard.",
     "Partidas competitivas 1v1 valendo pontos ELO e posição no placar mundial.",
     "Partidas competitivas 1v1 con puntuación ELO y clasificación mundial."),
    ("tbo_hub_create_room_desc",
     "Create a private room with a 6-character code, custom rules, and spectators.",
     "Crie uma sala privada com código de 6 caracteres, regras personalizadas e espectadores.",
     "Crea una sala privada con código de 6 caracteres, reglas personalizadas y espectadores."),
    ("tbo_hub_join_room_desc",
     "Enter a friend's room code or IP address to join a match or spectate.",
     "Digite o código da sala ou endereço IP de um amigo para jogar ou assistir.",
     "Introduce el código de sala o dirección IP de un amigo para jugar o mirar."),
    ("tbo_hub_crossplay_hint",
     "CrossPlay Quick Match needs the official PC key; Create Room and Join Room work with PC by code.",
     "Partida Rápida CrossPlay exige a chave oficial de PC; Criar Sala e Entrar em Sala funcionam com PC por código.",
     "Partida Rápida CrossPlay requiere la clave oficial de PC; Crear Sala y Entrar en Sala funcionan con PC por código."),
    ("tbo_profile_unavailable", "Profile unavailable", "Perfil indisponível", "Perfil no disponible"),
    ("tbo_select_update_profile", "Select Update Profile", "Selecione Atualizar Perfil", "Selecciona Actualizar Perfil"),
    ("tbo_mode_3vs3", "3 VS 3", "3 VS 3", "3 VS 3"),
    ("tbo_mode_cell_games", "CELL GAMES", "JOGOS DO CELL", "JUEGOS DE CELL"),
    ("tbo_label_online", "Online", "Online", "En línea"),
    ("tbo_label_online_caps", "ONLINE", "ONLINE", "EN LÍNEA"),
    ("tbo_label_chat_prefix", "Chat: ", "Chat: ", "Chat: "),

    # --- BT3 / BTBR Ranked error & search status messages (replaced hardcoded PT strings) ---
    ("tbo_rk_local_lobby_fail", "Could not open local lobby", "Não foi possível abrir o lobby local", "No se pudo abrir el lobby local"),
    ("tbo_rk_lobby_refused", "Lobby refused by server", "Lobby recusado pelo servidor", "Lobby rechazado por el servidor"),
    ("tbo_rk_lobby_no_conn", "Lobby has no connection", "Lobby sem conexão", "Lobby sin conexión"),
    ("tbo_rk_version_mismatch", "Incompatible game version", "Versão incompatível", "Versión incompatible"),
    ("tbo_rk_lobby_aborted", "Lobby aborted", "Lobby abortado", "Lobby abortado"),
    ("tbo_rk_stale_room_cap", "The server is still returning the previous room", "O servidor ainda está devolvendo a sala antiga", "El servidor todavía devuelve la sala anterior"),
    ("tbo_rk_stale_room", "the server is still returning the previous room", "o servidor ainda devolve a sala antiga", "el servidor todavía devuelve la sala anterior"),
    ("tbo_rk_cancel_unconfirmed", "Cancel not confirmed by server", "Cancelamento sem confirmação do servidor", "Cancelación sin confirmación del servidor"),
    ("tbo_rk_cancel_pending", "Cancellation pending on server", "Cancelamento pendente no servidor", "Cancelación pendiente en el servidor"),
    ("tbo_rk_prev_result_pending", "Previous ranked result still pending", "Resultado ranked anterior pendente", "Resultado clasificatorio anterior pendiente"),
    ("tbo_rk_version_server", "Incompatible version with server", "Versão incompatível com o servidor", "Versión incompatible con el servidor"),
    ("tbo_rk_rate_limit", "Temporary server limit reached", "Limite temporário do servidor atingido", "Límite temporal del servidor alcanzado"),
    ("tbo_rk_no_rival", "Search ended without finding a rival", "Busca encerrada sem encontrar rival", "Búsqueda finalizada sin rival"),
    ("tbo_rk_bg_timeout", "Background search timed out", "Tempo de busca em segundo plano esgotado", "Tiempo de búsqueda en segundo plano agotado"),
    ("tbo_rk_server_no_result", "Server ended search without a match", "O servidor encerrou a busca sem resultado", "El servidor terminó la búsqueda sin resultado"),
    ("tbo_rk_net_http", "Network error http=%d", "Erro de rede http=%d", "Error de red http=%d"),
    ("tbo_rk_net_no_reply", "Network error: no response", "Erro de rede sem resposta", "Error de red sin respuesta"),
    ("tbo_rk_rival_no_conn_cap", "The opponent failed to connect", "O adversário não conectou", "El rival no pudo conectar"),
    ("tbo_rk_rival_no_conn", "the opponent failed to connect", "o adversário não conectou", "el rival no pudo conectar"),
    ("tbo_rk_server_closed", "Search ended by server", "Busca encerrada pelo servidor", "Búsqueda finalizada por el servidor"),
    ("tbo_rk_search_ended_fmt", "Search ended: %.42s", "Busca encerrada: %.42s", "Búsqueda finalizada: %.42s"),

    # --- Tag Team Online (BT3 / BTBR) ---
    ("tbo_tag_btn_square", "SQUARE", "QUADRADO", "CUADRADO"),
    ("tbo_tag_copy_code", "COPY CODE", "COPIAR CÓDIGO", "COPIAR CÓDIGO"),
    ("tbo_tag_code_copied_fmt", "Room code copied: %s", "Código da sala copiado: %s", "Código de sala copiado: %s"),
    ("tbo_tag_p_ms_fmt", "P%d  -  %d ms", "J%d  -  %d ms", "J%d  -  %d ms"),

    # --- BT3 / BTBR / BT4 net.c & spec_menu notices ---
    ("tbo_net_checking_data", "Checking your game data...", "Verificando os dados do seu jogo...", "Comprobando los datos de tu juego..."),
    ("tbo_net_bind_fail", "Could not bind network port.", "Não foi possível abrir a porta de rede.", "No se pudo abrir el puerto de red."),
    ("tbo_net_bind_fail_ret", "Could not bind online port. Returning to menu.", "Não foi possível abrir a porta online. Voltando ao menu.", "No se pudo abrir el puerto online. Volviendo al menú."),
    ("tbo_net_invalid_addr", "Invalid server address.", "Endereço de servidor inválido.", "Dirección de servidor no válida."),
    ("tbo_net_invalid_online_addr", "Invalid online address.", "Endereço online inválido.", "Dirección online no válida."),
    ("tbo_net_unknown_addr", "That address is not known.", "Endereço desconhecido.", "No se reconoce esa dirección."),
    ("tbo_net_host_not_started", "The host's match has not begun yet. Waiting for it...", "A partida do anfitrião ainda não começou. Aguardando...", "La partida del anfitrión aún no ha comenzado. Esperando..."),
    ("tbo_net_match_ended", "The match has ended.", "A partida terminou.", "La partida ha terminado."),
    ("tbo_net_host_timeout", "The host's match did not begin in two minutes.", "A partida do anfitrião não começou em dois minutos.", "La partida del anfitrión no comenzó en dos minutos."),
    ("tbo_net_diff_version", "The other player's game is a different version.", "O jogo do outro jogador está em outra versão.", "El juego del otro jugador es de otra versión."),
    ("tbo_net_nobody_answered", "Nobody answered in two minutes.", "Ninguém respondeu em dois minutos.", "Nadie respondió en dos minutos."),
    ("tbo_net_rival_connect_fail", "Could not connect to your rival. Search again.", "Não foi possível conectar ao rival. Busque novamente.", "No se pudo conectar con tu rival. Busca de nuevo."),
    ("tbo_net_agree_fail", "Could not agree on the connection. Create or search the room again.", "Não foi possível negociar a conexão. Crie ou busque a sala novamente.", "No se pudo acordar la conexión. Crea o busca la sala de nuevo."),
    ("tbo_net_back_to_lobby", "Back to the lobby.", "De volta ao lobby.", "De vuelta a la sala."),
    ("tbo_net_players_match_ended", "The players' match has ended.", "A partida dos jogadores terminou.", "La partida de los jugadores terminó."),
    ("tbo_net_host_lost", "The connection to the host was lost.", "A conexão com o anfitrião foi perdida.", "Se perdió la conexión con el anfitrión."),
    ("tbo_net_joining_spec", "Joining the match as a spectator...", "Entrando na partida como espectador...", "Entrando a la partida como espectador..."),
    ("tbo_net_waiting_match", "Waiting for the match...", "Aguardando a partida...", "Esperando la partida..."),
    ("tbo_net_catching_up", "Catching up with the match... %u%%", "Sincronizando com a partida... %u%%", "Sincronizando con la partida... %u%%"),
    ("tbo_net_rival_here_tbo", "Tenkaichi Budokai Online: your opponent is here! The match begins.", "Tenkaichi Budokai Online: seu adversário chegou! A partida vai começar.", "Tenkaichi Budokai Online: ¡tu rival llegó! Comienza la partida."),
    ("tbo_net_room_closed_tbo", "Tenkaichi Budokai Online: the room was closed.", "Tenkaichi Budokai Online: a sala foi fechada.", "Tenkaichi Budokai Online: la sala se cerró."),
    ("tbo_net_zw_not_loaded", "The shared Z Warriors roster did not finish loading.", "A lista compartilhada de Guerreiros Z não terminou de carregar.", "La lista compartida de Guerreros Z no terminó de cargar."),
    ("tbo_net_connecting", "Connecting to your rival...", "Conectando ao seu rival...", "Conectando con tu rival..."),
    ("tbo_net_desync", "The match went out of sync. Returning to the menu.", "A partida dessincronizou. Voltando ao menu.", "La partida perdió la sincronización. Volviendo al menú."),
    ("tbo_net_rival_left", "Your opponent left the match.", "Seu oponente saiu da partida.", "Tu rival abandonó la partida."),
    ("tbo_net_rival_disconnected", "Connection with your opponent was lost.", "A conexão com seu oponente foi perdida.", "Se perdió la conexión con tu rival."),

    # --- BT4 missing / explanatory captions & cards (port_tbo.c, tbo_look.inc, online_language.c) ---
    ("tbo_bt4_tag_team", "Tag Team", "Tag Team", "Tag Team"),
    ("tbo_bt4_normal_caps", "NORMAL", "NORMAL", "NORMAL"),
    ("tbo_bt4_checking_disc",
     "CHECKING YOUR GAME DATA AGAINST THE DISC... TRY AGAIN IN A MOMENT",
     "VERIFICANDO OS DADOS DO JOGO COM O DISCO... TENTE NOVAMENTE EM INSTANTES",
     "COMPROBANDO LOS DATOS DEL JUEGO CON EL DISCO... INTÉNTALO EN UN MOMENTO"),
    ("tbo_bt4_port_range",
     "THE PORT AFTER THE COLON IS A NUMBER FROM 1 TO 65535",
     "A PORTA APÓS OS DOIS-PONTOS DEVE SER UM NÚMERO DE 1 A 65535",
     "EL PUERTO TRAS LOS DOS PUNTOS ES UN NÚMERO DEL 1 AL 65535"),
    ("tbo_bt4_type_owner_addr",
     "TYPE THE OWNER'S ADDRESS FIRST, AS 192.168.1.20 OR 192.168.1.20:7000",
     "DIGITE O ENDEREÇO DO ANFITRIÃO PRIMEIRO, COMO 192.168.1.20 OU 192.168.1.20:7000",
     "ESCRIBE PRIMERO LA DIRECCIÓN DEL ANFITRIÓN, COMO 192.168.1.20 O 192.168.1.20:7000"),
    ("tbo_bt4_conn_refused", "THE CONNECTION WAS REFUSED", "A CONEXÃO FOI RECUSADA", "LA CONEXIÓN FUE RECHAZADA"),
    ("tbo_bt4_other_release",
     "THE OTHER GAME IS ANOTHER VERSION: BOTH NEED THE SAME RELEASE",
     "O OUTRO JOGO ESTÁ EM OUTRA VERSÃO: AMBOS PRECISAM DA MESMA VERSÃO",
     "EL OTRO JUEGO ES OTRA VERSIÓN: AMBOS NECESITAN LA MISMA VERSIÓN"),
    ("tbo_bt4_search_start_fail", "THE SEARCH COULD NOT BE STARTED", "NÃO FOI POSSÍVEL INICIAR A BUSCA", "NO SE PUDO INICIAR LA BÚSQUEDA"),
    ("tbo_bt4_update_avail",
     "Update available. Online servers are unreachable until you update.",
     "Atualização disponível. Os servidores online ficam indisponíveis até atualizar.",
     "Actualización disponible. Los servidores online no están accesibles hasta que actualices."),
    ("tbo_bt4_move", "Move", "Mover", "Mover"),
    ("tbo_bt4_rollback", "Rollback", "Rollback", "Rollback"),
    ("tbo_bt4_by_address", "By Address", "Por Endereço", "Por Dirección"),
    ("tbo_bt4_dp_10", "10 DP", "10 PD", "10 PD"),
    ("tbo_bt4_dp_15", "15 DP", "15 PD", "15 PD"),
    ("tbo_bt4_dp_20", "20 DP", "20 PD", "20 PD"),
    ("tbo_bt4_cpu_fmt", "CPU %02d", "COM %02d", "CPU %02d"),
    ("tbo_bt4_entrants_locked",
     "THE ENTRANTS CANNOT CHANGE DURING A TOURNAMENT",
     "OS PARTICIPANTES NÃO PODEM MUDAR DURANTE UM TORNEIO",
     "LOS PARTICIPANTES NO PUEDEN CAMBIAR DURANTE UN TORNEO"),
    ("tbo_bt4_copied_addr",
     "COPIED: PASTE THE ADDRESS TO THE OTHERS",
     "COPIADO: ENVIE O ENDEREÇO PARA OS OUTROS",
     "COPIADO: PEGA LA DIRECCIÓN PARA LOS DEMÁS"),
    ("tbo_bt4_offline_cpu_room",
     "Play a room on this device with CPU fighters. No network is needed.",
     "Jogue uma sala neste aparelho com lutadores da CPU. Não precisa de internet.",
     "Juega una sala en este dispositivo con luchadores de la CPU. No necesita red."),
    ("tbo_bt4_soon_suffix", ", soon", ", em breve", ", pronto"),
    ("tbo_bt4_tag_room_count", "Tag Team Room, %d of %d fighters", "Sala Tag Team, %d de %d lutadores", "Sala Tag Team, %d de %d luchadores"),
    ("tbo_bt4_controls_footer", "   R1: CHANGE   START: MENU", "   R1: TROCAR   START: MENU", "   R1: CAMBIAR   START: MENÚ"),
    ("tbo_bt4_tourn_desc",
     "Create an online tournament for 2 to 8 players. Follow the bracket and watch each match.",
     "Crie um torneio online para 2 a 8 jogadores. Acompanhe a chave e assista a cada luta.",
     "Crea un torneo online para 2 a 8 jugadores. Sigue el cuadro y mira cada combate."),
    ("tbo_bt4_acct_banned", "THIS ACCOUNT CANNOT PLAY ONLINE.", "ESTA CONTA NÃO PODE JOGAR ONLINE.", "ESTA CUENTA NO PUEDE JUGAR ONLINE."),
    ("tbo_bt4_pc_unreachable", "COULD NOT REACH THE PC SERVER. TRY AGAIN.", "NÃO FOI POSSÍVEL CONECTAR AO SERVIDOR DE PC. TENTE NOVAMENTE.", "NO SE PUDO CONECTAR AL SERVIDOR DE PC. INTÉNTALO DE NUEVO."),
    ("tbo_bt4_pc_connecting", "CONNECTING TO THE PC SERVER...", "CONECTANDO AO SERVIDOR DE PC...", "CONECTANDO AL SERVIDOR DE PC..."),
    ("tbo_bt4_recover", "RECOVER", "RECUPERAR", "RECUPERAR"),
    ("tbo_bt4_all_achievements", "All achievements", "Todas as conquistas", "Todos los logros"),
    ("tbo_bt4_tag_create_desc",
     "Create a room for 2 vs 2, 5 vs 5 or six-player Free for All.",
     "Crie uma sala para 2 vs 2, 5 vs 5 ou Todos contra Todos para 6 jogadores.",
     "Crea una sala para 2 vs 2, 5 vs 5 o Todos contra Todos de seis jugadores."),
    ("tbo_bt4_tag_mode_desc",
     "Choose team battles or a six-player free-for-all.",
     "Escolha batalhas em equipe ou todos contra todos para seis jogadores.",
     "Elige batallas por equipos o un todos contra todos para seis jugadores."),
    ("tbo_bt4_week_ranking", "THIS WEEK'S RANKING", "RANKING DESTA SEMANA", "CLASIFICACIÓN DE ESTA SEMANA"),
    ("tbo_bt4_global_top", "GLOBAL TOP", "TOP GLOBAL", "TOP GLOBAL"),
    ("tbo_bt4_top_3", "TOP 3", "TOP 3", "TOP 3"),
    ("tbo_bt4_crossplay", "CrossPlay", "CrossPlay", "CrossPlay"),
    ("tbo_bt4_crossplay_caps", "CROSSPLAY", "CROSSPLAY", "CROSSPLAY"),
    ("tbo_bt4_android_vs_pc", "ANDROID VS PC", "ANDROID VS PC", "ANDROID VS PC"),
    ("tbo_bt4_ready_battle", "READY FOR BATTLE", "PRONTO PARA A BATALHA", "LISTO PARA EL COMBATE"),
    ("tbo_bt4_match_starts_rival",
     "The match starts the moment your rival arrives.",
     "A partida começa assim que o seu adversário entrar.",
     "La partida comienza en cuanto llegue tu rival."),
    ("tbo_bt4_give_code_rival", "GIVE THIS CODE TO YOUR RIVAL", "PASSE ESTE CÓDIGO PARA O SEU RIVAL", "DALE ESTE CÓDIGO A TU RIVAL"),
    ("tbo_bt4_asking_service", "ASKING THE MATCHMAKING SERVICE", "CONSULTANDO O SERVIÇO DE MATCHMAKING", "CONSULTANDO EL SERVICIO DE EMPAREJAMIENTO"),
    ("tbo_bt4_looking_host", "LOOKING FOR THE HOST...", "PROCURANDO O ANFITRIÃO...", "BUSCANDO AL ANFITRIÓN..."),
    ("tbo_bt4_connection_caps", "CONNECTION", "CONEXÃO", "CONEXIÓN"),
    ("tbo_bt4_empty_cpu", "Empty Slots: CPU", "Vagas Vazias: CPU", "Espacios Vacíos: CPU"),
    ("tbo_bt4_empty_open", "Empty Slots: Open", "Vagas Vazias: Abertas", "Espacios Vacíos: Abiertos"),
    ("tbo_bt4_tag_modes_sub",
     "2 vs 2, 5 vs 5, Free for All or Custom Teams.",
     "2 vs 2, 5 vs 5, Todos contra Todos ou Equipes Personalizadas.",
     "2 vs 2, 5 vs 5, Todos contra Todos o Equipos Personalizados."),

    # --- BT4 Hub card subtitles (ES was missing!) ---
    ("tbo_bt4_sub_1v1_teams", "1 VS 1 OR TEAMS", "1 VS 1 OU EQUIPES", "1 VS 1 O EQUIPOS"),
    ("tbo_bt4_sub_rival_near", "RIVAL NEAR YOU", "RIVAL PERTO DE VOCÊ", "RIVAL CERCA DE TI"),
    ("tbo_bt4_sub_weekly", "WEEKLY SEASON", "TEMPORADA SEMANAL", "TEMPORADA SEMANAL"),
    ("tbo_bt4_sub_medals", "MEDALS AND TROPHIES", "MEDALHAS E TROFÉUS", "MEDALLAS Y TROFEOS"),
    ("tbo_bt4_sub_you_host", "YOU ARE THE HOST", "VOCÊ É O ANFITRIÃO", "TÚ ERES EL ANFITRIÓN"),
    ("tbo_bt4_sub_6letter", "6-LETTER CODE", "CÓDIGO DE 6 LETRAS", "CÓDIGO DE 6 LETRAS"),
    ("tbo_bt4_sub_code_addr", "CODE OR ADDRESS", "CÓDIGO OU ENDEREÇO", "CÓDIGO O DIRECCIÓN"),
    ("tbo_bt4_sub_players_cpu", "PLAYERS AND CPU", "JOGADORES E CPU", "JUGADORES Y CPU"),
    ("tbo_bt4_sub_simultaneous", "SIMULTANEOUS BATTLES", "BATALHAS SIMULTÂNEAS", "BATALLAS SIMULTÁNEAS"),
    ("tbo_bt4_sub_2to8", "2 TO 8 PLAYERS", "2 A 8 JOGADORES", "2 A 8 JUGADORES"),
    ("tbo_bt4_sub_leaderboard", "LEADERBOARD", "PLACAR", "CLASIFICACIÓN"),
    ("tbo_bt4_wins", "Wins", "Vitórias", "Victorias"),
    ("tbo_bt4_losses", "Losses", "Derrotas", "Derrotas"),
    ("tbo_bt4_rank", "Rank", "Posição", "Rango"),
    ("tbo_bt4_season_weekly", "SEASON %d  ·  WEEKLY", "TEMPORADA %d  ·  SEMANAL", "TEMPORADA %d  ·  SEMANAL"),
    ("tbo_bt4_rank_of_week", "#%d of %d this week", "#%d de %d nesta semana", "#%d de %d esta semana"),
    ("tbo_bt4_not_ranked_week", "Not ranked this week", "Sem posição nesta semana", "Sin clasificación esta semana"),
    ("tbo_bt4_top_of_week", "TOP OF THE WEEK", "MELHORES DA SEMANA", "MEJORES DE LA SEMANA"),
    ("tbo_bt4_this_week", "THIS WEEK", "ESTA SEMANA", "ESTA SEMANA"),
    ("tbo_bt4_rematch_rule",
     "A match + 3 rematches a day per rival count.",
     "Contam 1 luta + 3 revanches por dia contra cada rival.",
     "Cuentan 1 combate + 3 revanchas al día por cada rival."),
    ("tbo_bt4_your_address", "YOUR ADDRESS", "SEU ENDEREÇO", "TU DIRECCIÓN"),
    ("tbo_bt4_rival_joins_addr",
     "Your rival joins by your address and port",
     "Seu rival entra usando seu endereço e porta",
     "Tu rival se une usando tu dirección y puerto"),
    ("tbo_bt4_pass_code", "Pass the code to the others", "Passe o código para os outros", "Pasa el código a los demás"),
    ("tbo_bt4_rules_locked_1", "The rules do not change", "As regras não mudam", "Las reglas no cambian"),
    ("tbo_bt4_rules_locked_2", "during a match.", "durante a partida.", "durante un combate."),
    ("tbo_bt4_code_hint_caps", "CODE (6 LETTERS AND NUMBERS)", "CÓDIGO (6 LETRAS E NÚMEROS)", "CÓDIGO (6 LETRAS Y NÚMEROS)"),
    ("tbo_bt4_other_ways", "OTHER WAYS", "OUTRAS FORMAS", "OTRAS FORMAS"),
    ("tbo_bt4_ip_port_hint", "IP:port (port 7000)", "IP:porta (porta 7000)", "IP:puerto (puerto 7000)"),
    ("tbo_bt4_single_battle", "Single battle", "Batalha única", "Batalla individual"),
    ("tbo_bt4_team_battle_5v5", "Team battle (up to 5 vs 5)", "Batalha em equipe (até 5 vs 5)", "Batalla en equipo (hasta 5 vs 5)"),
    ("tbo_bt4_near_you_first", "Near you first", "Mais próximos primeiro", "Más cercanos primero"),
    ("tbo_bt4_earned", "EARNED", "CONQUISTADO", "LOGRADO"),
    ("tbo_bt4_locked", "LOCKED", "BLOQUEADO", "BLOQUEADO"),
    ("tbo_bt4_achievements_caps", "ACHIEVEMENTS", "CONQUISTAS", "LOGROS"),
    ("tbo_bt4_all_achievements_caps", "ALL ACHIEVEMENTS", "TODAS AS CONQUISTAS", "TODOS LOS LOGROS"),
    ("tbo_bt4_recovery_code_fmt", "Recovery code: %s", "Código de recuperação: %s", "Código de recuperación: %s"),
    ("tbo_bt4_last_10", "LAST 10", "ÚLTIMAS 10", "ÚLTIMAS 10"),
    ("tbo_bt4_weekly_trophies", "WEEKLY TROPHIES", "TROFÉUS SEMANAIS", "TROFEOS SEMANALES"),
    ("tbo_bt4_type_recovery", "TYPE YOUR RECOVERY CODE", "DIGITE SEU CÓDIGO DE RECUPERAÇÃO", "ESCRIBE TU CÓDIGO DE RECUPERACIÓN"),
    ("tbo_bt4_gold_wins", "GOLD  ·  Wins", "OURO  ·  Vitórias", "ORO  ·  Victorias"),
    ("tbo_bt4_silver_losses", "SILVER  ·  Losses", "PRATA  ·  Derrotas", "PLATA  ·  Derrotas"),

    # --- The 14 BT4 kText entries previously missing from BOTH online_language.c and pt-BR.json ---
    ("tbo_bt4_ranked_points_rule",
     "Wins earn +13, +15, +17... A normal defeat ends your streak and costs 1 to 32 points based on both ratings, down to zero. At equal ratings you lose 16 points, regardless of your streak. Draws keep points and streaks.",
     "Vitórias dão +13, +15, +17... Uma derrota normal encerra sua sequência e desconta de 1 a 32 pontos conforme as duas pontuações, até zero. Com pontuações iguais você perde 16 pontos, sem importar a sequência. Empates mantêm pontos e sequência.",
     "Las victorias suman +13, +15, +17... Perder corta la racha y descuenta de 1 a 32 puntos según ambas puntuaciones, hasta cero. Con puntos iguales pierdes 16, sin importar la racha. Empatar conserva puntos y racha."),
    ("tbo_bt4_fighters", "Fighters", "Lutadores", "Luchadores"),
    ("tbo_bt4_fighters_prefix", "Fighters: ", "Lutadores: ", "Luchadores: "),
    ("tbo_bt4_3_fighters", "3 fighters", "3 lutadores", "3 luchadores"),
    ("tbo_bt4_6_fighters", "6 fighters", "6 lutadores", "6 luchadores"),
    ("tbo_bt4_signin_fail",
     "Online sign-in failed. Check your connection and try again.",
     "Falha ao entrar no online. Verifique sua conexão e tente novamente.",
     "No se pudo iniciar la sesión online. Comprueba tu conexión e inténtalo de nuevo."),
    ("tbo_bt4_old_route_code",
     "This room code belongs to an older online route. Ask the host for a new code.",
     "Este código pertence a uma rota online antiga. Peça um código novo ao anfitrião.",
     "El código pertenece a una ruta online anterior. Pídele al anfitrión un código nuevo."),
    ("tbo_bt4_service_changing",
     "The online room service is changing over. Wait a moment and try again.",
     "O serviço de salas online está em transição. Aguarde um instante e tente novamente.",
     "El servicio de salas online está cambiando. Espera un momento e inténtalo de nuevo."),
    ("tbo_bt4_room_settings_invalid",
     "The room settings are invalid. Review them and try again.",
     "As configurações da sala são inválidas. Revise-as e tente novamente.",
     "Los ajustes de la sala no son válidos. Revísalos e inténtalo de nuevo."),
    ("tbo_bt4_service_problem",
     "The online service had a problem. Please try again later.",
     "O serviço online teve um problema. Tente novamente mais tarde.",
     "El servicio online tuvo un problema. Vuelve a intentarlo más tarde."),
    ("tbo_bt4_option_unavail",
     "THIS ONLINE OPTION IS UNAVAILABLE.",
     "ESTA OPÇÃO ONLINE NÃO ESTÁ DISPONÍVEL.",
     "ESTA OPCIÓN ONLINE NO ESTÁ DISPONIBLE."),
    ("tbo_bt4_l3_ally_enemy", "L3 ALLY / ENEMY", "L3 ALIADO / INIMIGO", "L3 ALIADO / ENEMIGO"),
    ("tbo_bt4_season_best", "SEASON %d  ·  Best: %d", "TEMPORADA %d  ·  Recorde: %d", "TEMPORADA %d  ·  Récord: %d"),
    ("tbo_bt4_wl_fmt", "%d W  ·  %d L", "%d V  ·  %d D", "%d V  ·  %d D"),
]


def xml_escape(s: str) -> str:
    s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    s = s.replace("\\", "\\\\").replace("'", "\\'").replace('"', '\\"').replace("\n", "\\n")
    return s


def update_strings_xml(path: pathlib.Path, entries: list[tuple[str, str, bool]], fix_notif: str | None = None):
    text = path.read_text(encoding="utf-8")
    if fix_notif is not None:
        text = re.sub(
            r'(<string name="notif_update_body">).*?(</string>)',
            lambda m: m.group(1) + xml_escape(fix_notif) + m.group(2),
            text,
            count=1,
        )
    added = 0
    updated = 0
    to_append = []
    for key, val, formatted_false in entries:
        attr = ' formatted="false"' if formatted_false else ""
        esc = xml_escape(val)
        line = f'    <string name="{key}"{attr}>{esc}</string>'
        pat = re.compile(rf'^[ \t]*<string name="{re.escape(key)}"[^>]*>.*?</string>[ \t]*$', re.M)
        if pat.search(text):
            text = pat.sub(lambda _m, l=line: l, text, count=1)
            updated += 1
        else:
            to_append.append(line)
            added += 1
    if to_append:
        block = "\n    <!-- Online UI & Native TBO Trilingual Catalog (Single Source of Truth) -->\n" + "\n".join(to_append) + "\n</resources>"
        text = text.replace("</resources>", block, 1)
    path.write_text(text, encoding="utf-8")
    print(f"XML {path.relative_to(ROOT)}: +{added} added, ~{updated} updated")


def generate_kotlin_catalog():
    out = ROOT / "android/app/src/main/java/com/dfdx047/dragonrage/data/OnlineStringCatalog.kt"
    lines = [
        "package com.dfdx047.dragonrage.data",
        "",
        "import android.content.Context",
        "import com.dfdx047.dragonrage.R",
        "import java.io.File",
        "",
        "/**",
        " * Single source of truth exporting Android's active-locale strings.xml Online/TBO entries",
        " * to native engines (BT3, BTBR, BT4) as UTF-8 `tbo_strings_active.txt` (`EN_KEY\\tLOCALIZED\\n`).",
        " * Generated/kept in sync by `port/tools/sync_online_i18n.py`.",
        " */",
        "object OnlineStringCatalog {",
        "    private val entries: Array<Pair<String, Int>> = arrayOf(",
    ]
    for key, en, _pt, _es in TBO_STRINGS:
        en_kt = en.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("$", "\\$")
        lines.append(f'        "{en_kt}" to R.string.{key},')
    lines.extend([
        "    )",
        "",
        "    fun writeActiveCatalog(context: Context, gameDir: File) {",
        "        runCatching {",
        "            gameDir.mkdirs()",
        "            val sb = StringBuilder(entries.size * 64)",
        "            for ((enKey, resId) in entries) {",
        "                val raw = context.getString(resId)",
        "                val k = enKey.replace(\"\\t\", \" \").replace(\"\\r\", \"\").replace(\"\\n\", \"\\\\n\")",
        "                val v = raw.replace(\"\\t\", \" \").replace(\"\\r\", \"\").replace(\"\\n\", \"\\\\n\")",
        "                sb.append(k).append('\\t').append(v).append('\\n')",
        "            }",
        "            val target = File(gameDir, \"tbo_strings_active.txt\")",
        "            val tmp = File(gameDir, \"tbo_strings_active.txt.tmp\")",
        "            tmp.writeText(sb.toString(), Charsets.UTF_8)",
        "            if (!tmp.renameTo(target)) {",
        "                target.writeText(sb.toString(), Charsets.UTF_8)",
        "                tmp.delete()",
        "            }",
        "        }",
        "    }",
        "}",
        "",
    ])
    out.write_text("\n".join(lines), encoding="utf-8")
    print(f"Generated {out.relative_to(ROOT)} ({len(TBO_STRINGS)} entries)")


def update_tbo_json(path: pathlib.Path, lang_idx: int):
    data = json.loads(path.read_text(encoding="utf-8"))
    labels = data.setdefault("labels", {})
    existing = {v.get("original"): k for k, v in labels.items() if isinstance(v, dict)}
    added = 0
    for key, en, pt, es in TBO_STRINGS:
        val = pt if lang_idx == 1 else es
        if en in existing:
            labels[existing[en]]["text"] = val
        else:
            labels[f"tbo/x_{key}"] = {"original": en, "text": val}
            existing[en] = f"tbo/x_{key}"
            added += 1
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"TBO JSON {path.relative_to(ROOT)}: +{added} new entries (total {len(labels)})")


def write_port_translations():
    pt_port = {
        "schema_version": 1,
        "labels_version": 3,
        "translation_version": 1,
        "labels_count": 18,
        "locale": "pt",
        "name": "Português",
        "order": 2,
        "labels": {
            "quit/confirm": {"original": "Close the game?\nUnsaved progress will be lost.", "text": "Fechar o jogo?\nO progresso não salvo será perdido."},
            "net/connecting": {"original": "Connecting to your rival...", "text": "Conectando ao seu rival..."},
            "net/rival_here": {"original": "Your rival \"{name}\" is here! The match begins.", "text": "Seu rival \"{name}\" chegou! A partida vai começar."},
            "net/lobby_joined": {"original": "You are in the lobby. Its screen opens from the main menu (Dragon Net Battle).", "text": "Você está no lobby. A tela dele abre pelo menu principal (Batalha Dragon Net)."},
            "net/rival_from": {"original": "Your rival \"{name}\" from {region} is here! The match begins.", "text": "Seu rival \"{name}\" ({region}) chegou! A partida vai começar."},
            "net/round_trip": {"original": "Round trip: ~{ms} ms", "text": "Latência (ping): ~{ms} ms"},
            "region/NA": {"original": "North America", "text": "América do Norte"},
            "region/SA": {"original": "South America", "text": "América do Sul"},
            "region/EU": {"original": "Europe", "text": "Europa"},
            "region/ME": {"original": "the Middle East", "text": "Oriente Médio"},
            "region/AF": {"original": "Africa", "text": "África"},
            "region/AS": {"original": "Asia", "text": "Ásia"},
            "region/OC": {"original": "Oceania", "text": "Oceania"},
            "update/available": {"original": "Update {version} available. F1 to update.", "text": "Atualização {version} disponível."},
            "update/downloading": {"original": "Downloading update {version}: {percent}%", "text": "Baixando atualização {version}: {percent}%"},
            "update/ready": {"original": "Update {version} is ready. F1 > Restart now.", "text": "Atualização {version} pronta. Reinicie o jogo."},
            "update/done": {"original": "Updated to {version}.", "text": "Atualizado para {version}."},
            "update/online_off": {"original": "An update is being installed: online play is off until the game restarts (F1 > Restart now).", "text": "Uma atualização está sendo instalada: o modo online fica pausado até reiniciar."},
        },
    }
    es_port = {
        "schema_version": 1,
        "labels_version": 3,
        "translation_version": 1,
        "labels_count": 18,
        "locale": "es",
        "name": "Español",
        "order": 3,
        "labels": {
            "quit/confirm": {"original": "Close the game?\nUnsaved progress will be lost.", "text": "¿Cerrar el juego?\nSe perderá el progreso no guardado."},
            "net/connecting": {"original": "Connecting to your rival...", "text": "Conectando con tu rival..."},
            "net/rival_here": {"original": "Your rival \"{name}\" is here! The match begins.", "text": "¡Tu rival \"{name}\" ha llegado! Comienza el combate."},
            "net/lobby_joined": {"original": "You are in the lobby. Its screen opens from the main menu (Dragon Net Battle).", "text": "Estás en la sala. Su pantalla se abre desde el menú principal (Batalla Dragon Net)."},
            "net/rival_from": {"original": "Your rival \"{name}\" from {region} is here! The match begins.", "text": "¡Tu rival \"{name}\" ({region}) ha llegado! Comienza el combate."},
            "net/round_trip": {"original": "Round trip: ~{ms} ms", "text": "Latencia (ping): ~{ms} ms"},
            "region/NA": {"original": "North America", "text": "América del Norte"},
            "region/SA": {"original": "South America", "text": "América del Sur"},
            "region/EU": {"original": "Europe", "text": "Europa"},
            "region/ME": {"original": "the Middle East", "text": "Oriente Medio"},
            "region/AF": {"original": "Africa", "text": "África"},
            "region/AS": {"original": "Asia", "text": "Asia"},
            "region/OC": {"original": "Oceania", "text": "Oceanía"},
            "update/available": {"original": "Update {version} available. F1 to update.", "text": "Actualización {version} disponible."},
            "update/downloading": {"original": "Downloading update {version}: {percent}%", "text": "Descargando actualización {version}: {percent}%"},
            "update/ready": {"original": "Update {version} is ready. F1 > Restart now.", "text": "Actualización {version} lista. Reinicia el juego."},
            "update/done": {"original": "Updated to {version}.", "text": "Actualizado a {version}."},
            "update/online_off": {"original": "An update is being installed: online play is off until the game restarts (F1 > Restart now).", "text": "Se está instalando una actualización: el modo online está pausado hasta reiniciar."},
        },
    }
    for base in [
        ROOT / "android/app/src/main/assets/engine/translations/port",
        ROOT / "android/app/src/main/assets/btbr/engine/translations/port",
    ]:
        base.mkdir(parents=True, exist_ok=True)
        (base / "pt.json").write_text(json.dumps(pt_port, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        (base / "es.json").write_text(json.dumps(es_port, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        print(f"Wrote {base.relative_to(ROOT)}/{{pt,es}}.json (18 keys each)")


def c_str(s: str) -> str:
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def update_bt4_online_language():
    pt_json_path = ROOT / "android/app/src/main/assets/bt4dec/engine/translations/port/pt-BR.json"
    pt_data = json.loads(pt_json_path.read_text(encoding="utf-8"))
    pt_labels = pt_data.setdefault("labels", {})
    pt_map = {v["original"]: v["text"] for v in pt_labels.values() if isinstance(v, dict) and "original" in v and "text" in v}

    # Add our TBO_STRINGS to pt_map and pt-BR.json
    extra_pt = {en: pt for _k, en, pt, _es in TBO_STRINGS}
    extra_es = {en: es for _k, en, _pt, es in TBO_STRINGS}
    # Also map the two double-encoded mojibake keys in online_language.c just in case
    extra_pt["SEASON %d  Â·  Best: %d"] = "TEMPORADA %d  ·  Recorde: %d"
    extra_pt["%d W  Â·  %d L"] = "%d V  ·  %d D"

    added_json = 0
    for key, en, pt, _es in TBO_STRINGS:
        if en not in pt_map:
            pt_labels[f"tbo/x_{key}"] = {"original": en, "text": pt}
            pt_map[en] = pt
            added_json += 1
    pt_json_path.write_text(json.dumps(pt_data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"BT4 pt-BR.json: +{added_json} new entries")

    ol_path = ROOT / "bt4/port/src/gs/online_language.c"
    src = ol_path.read_text(encoding="utf-8")
    m = re.search(r"(static const char \*const kText\[\]\[3\]=\{)(.*?)(\n\};)", src, re.S)
    assert m, "kText[][3] not found in bt4/port/src/gs/online_language.c"
    body = m.group(2)

    pat = re.compile(r'\{\s*("(?:\\.|[^"\\])*")\s*,\s*("(?:\\.|[^"\\])*")\s*(?:,\s*("(?:\\.|[^"\\])*"))?\s*\}')
    existing_en = set()
    filled = 0

    def repl(match):
        nonlocal filled
        en_q, es_q, pt_q = match.group(1), match.group(2), match.group(3)
        en = ast.literal_eval(en_q)
        es = ast.literal_eval(es_q)
        # Fix mojibake if present
        if "Â·" in en:
            en_clean = en.replace("Â·", "·")
            es_clean = es.replace("Â·", "·")
            en_q = c_str(en_clean)
            es_q = c_str(es_clean)
            en = en_clean
        existing_en.add(en)
        if pt_q:
            return match.group(0)
        pt = extra_pt.get(en) or pt_map.get(en)
        if not pt:
            raise RuntimeError(f"Missing PT-BR translation for kText entry: {en!r}")
        filled += 1
        return f'{{{en_q},{es_q},{c_str(pt)}}}'

    new_body = pat.sub(repl, body)

    # Also append any TBO_STRINGS not yet in kText (so BT4 has BOTH ES and PT-BR for all of them!)
    # Check existing across ALL tables in online_language.c
    all_existing = set(ast.literal_eval(q) for q in re.findall(r'\{\s*("(?:\\.|[^"\\])*")\s*,', src))
    appended = []
    for _k, en, pt, es in TBO_STRINGS:
        if en not in all_existing and en not in existing_en:
            appended.append(f"    {{{c_str(en)},{c_str(es)},{c_str(pt)}}},")
            existing_en.add(en)
    if appended:
        new_body = new_body.rstrip() + "\n    /* Added trilingual EN/ES/PT-BR online entries */\n" + "\n".join(appended)

    new_src = src[:m.start(2)] + new_body + src[m.end(2):]
    ol_path.write_text(new_src, encoding="utf-8")
    print(f"BT4 online_language.c: filled {filled} NULL PT-BR entries + appended {len(appended)} new trilingual entries")


def verify_xml_parity():
    paths = {
        "en": ROOT / "android/app/src/main/res/values/strings.xml",
        "pt": ROOT / "android/app/src/main/res/values-pt/strings.xml",
        "es": ROOT / "android/app/src/main/res/values-es/strings.xml",
    }
    parsed = {}
    for lang, p in paths.items():
        tree = ET.parse(p)
        root = tree.getroot()
        d = {}
        for el in root.findall("string"):
            if el.attrib.get("translatable") == "false":
                continue
            d[el.attrib["name"]] = (el.text or "", el.attrib.get("formatted", "true"))
        parsed[lang] = d

    ph_re = re.compile(r"%(\d+\$)?[sdfox]")
    errors = []
    all_keys = set(parsed["en"]) | set(parsed["pt"]) | set(parsed["es"])
    for k in sorted(all_keys):
        for lang in ("en", "pt", "es"):
            if k not in parsed[lang]:
                errors.append(f"MISSING key {k} in {lang}")
        if k in parsed["en"] and k in parsed["pt"] and k in parsed["es"]:
            if parsed["en"][k][1] == "false":
                continue
            phs = {lang: sorted(ph_re.findall(parsed[lang][k][0])) for lang in ("en", "pt", "es")}
            # check exact set of placeholder specs
            spec_re = re.compile(r"%\d+\$[sdfox]|%[sdfox]")
            specs = {lang: sorted(spec_re.findall(parsed[lang][k][0])) for lang in ("en", "pt", "es")}
            if not (specs["en"] == specs["pt"] == specs["es"]):
                errors.append(f"PLACEHOLDER mismatch on {k}: {specs}")
    if errors:
        print("XML PARITY ERRORS:")
        for e in errors[:30]:
            print("  -", e)
        sys.exit(1)
    print(f"XML PARITY 100% PASSED across EN/PT/ES ({len(all_keys)} translatable keys verified, 0 mismatches)!")


def main():
    en_entries = [(k, en, False) for k, en, _pt, _es in ANDROID_ONLINE_STRINGS] + [(k, en, True) for k, en, _pt, _es in TBO_STRINGS]
    pt_entries = [(k, pt, False) for k, _en, pt, _es in ANDROID_ONLINE_STRINGS] + [(k, pt, True) for k, _en, pt, _es in TBO_STRINGS]
    es_entries = [(k, es, False) for k, _en, _pt, es in ANDROID_ONLINE_STRINGS] + [(k, es, True) for k, _en, _pt, es in TBO_STRINGS]

    update_strings_xml(
        ROOT / "android/app/src/main/res/values/strings.xml",
        en_entries,
        fix_notif="Tap to download Dragon Rage %1$s",
    )
    update_strings_xml(
        ROOT / "android/app/src/main/res/values-pt/strings.xml",
        pt_entries,
    )
    update_strings_xml(
        ROOT / "android/app/src/main/res/values-es/strings.xml",
        es_entries,
        fix_notif="Toca para descargar Dragon Rage %1$s",
    )
    generate_kotlin_catalog()
    for base in [
        ROOT / "android/app/src/main/assets/engine/translations/tbo",
        ROOT / "android/app/src/main/assets/btbr/engine/translations/tbo",
    ]:
        update_tbo_json(base / "pt.json", 1)
        update_tbo_json(base / "es.json", 2)
    write_port_translations()
    update_bt4_online_language()
    verify_xml_parity()


if __name__ == "__main__":
    main()
