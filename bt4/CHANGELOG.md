# BT4decomp 0.1.40.0 R5 2.0 (Hotfix)

Fixes a severe frame rate drop at the start of online duels. A slow menu or loading frame no longer affects the first frames of combat.

Use the full platform downloads above for manual installation. The updater in R5 1.0 downloads the full package once. Starting with R5 2.0, compatible installations can download smaller patches automatically.

<!-- bt4-update:en
Fixes the FPS drop at the start of online duels. This update enables smaller automatic patches for future releases.
-->

<!-- bt4-update:es
Corrige la caída de FPS al empezar los duelos online. Esta actualización permite descargar parches más chicos en las próximas versiones.
-->

<!-- bt4-update:pt
Corrige a queda de FPS no início dos duelos online. Esta atualização permite baixar patches menores nas próximas versões.
-->

# BT4decomp 0.1.40.0 R5 1.0

Back up your installation before updating. R5 1.0 requires R4 6.0 and B14 Rev2.

## Modern Roster and Modern Renders

- Open Settings → Mods to enable 3D character selection or updated portraits. Each section collapses independently. Restart the game after enabling Modern Renders.
- Rotate and zoom in on fighters, check your team and toggle battle damage separately from outfit selection. The classic selector and stage menu show PlayStation or Xbox button icons.
- Preview stages in 3D and move to the end of a row to browse music. Improved widescreen framing and fixed crashes when switching quickly between stages.

## Online and Tag Team

- Both players need R5 1.0 to start a new online match. In online duels, both players can see an exclusive outfit, but only the account granted access can select it.
- Improved camera stability during rollback and fixed Player 2 camera controls. The suspension screen now shows the reason provided by moderation.
- Removed the Battle Rules submenu from local and online Tag Team. Existing settings are preserved.

## Controls, video and audio

- Reconnecting a controller keeps its player assignment. Adjust stage detail and performance options under Video.
- Turn off intro skipping to watch the new opening. Preview music from the Online settings menu.

<!-- bt4-update:en
R5 1.0 adds 3D character and stage selection, updated portraits, music previews and controller prompts. Requires R4 6.0.
-->

<!-- bt4-update:es
R5 1.0 incorpora selección de personajes y escenarios en 3D, nuevos retratos, vista previa de música e iconos de mando. Requiere R4 6.0.
-->

<!-- bt4-update:pt
R5 1.0 traz seleção de personagens e cenários em 3D, novos retratos, prévias de músicas e ícones de controle. Requer R4 6.0.
-->

# BT4decomp 0.1.40.0 R4 6.0

## Settings and Tenkaichi Budokai Online

- Open the redesigned Settings menu with Escape. It has a section index, contextual help and six accent colors. Orange is the default.
- Tenkaichi Budokai Online has a new arena background and a Daishinkan presenter. The redesign covers the hub and its Online screens, including the widescreen overlays.
- Quick Match updates the queue counts from the same screen.
- In Settings, under Audio, choose a track from the game or an imported song to loop in the Online menus. To add your own MP3s, place them in the `songs` folder beside the game and restart. Select the song, then re-enter Online.

## Z Warriors and tournaments

- In the Z Warriors editor, hold the right mouse button and drag to rotate. Use the wheel to zoom. Escape closes the editor's active screen or opens Settings when appropriate.
- Export tournament brackets as JSON from the bracket screen. The file is saved under `BT4decomp/tournaments` in your user data folder.

## Chat and moderation

- In 1v1, offensive text detected by the client is replaced with the same line for both players. Room chat shows the line broadcast by the room.
- Use `/report` or `/report <reason>` in match or room chat to send a report to moderation. The command stays out of the public chat.

<!-- bt4-update:en
Redesigned Settings and Online menus, selectable looping music, Z Warriors mouse controls, tournament JSON exports and chat reports.
-->

<!-- bt4-update:es
Nuevos menús de Configuración y Online, música en bucle a elección, mouse en Z Warriors, exportación JSON de torneos y reportes por chat.
-->

<!-- bt4-update:pt
Novos menus de Configuração e Online, música em loop à escolha, mouse em Z Warriors, exportação de torneios em JSON e denúncias pelo chat.
-->

# BT4decomp 0.1.40.0 R4 5.0

## Quick Match

- Z Warriors synchronize faster when both players update. The game compresses the recipes and reuses the guest's local recipes instead of sending them back.
- Quick Match remains compatible with players on the previous version. If synchronization fails and the match uses the original roster, the game now tells both players.

<!-- bt4-update:en
Quick Match shares Z Warriors faster when both players update. The game now tells you if it needs to use the original roster.
-->

<!-- bt4-update:es
Partida rápida comparte los Z Warriors más rápido cuando ambos jugadores actualizan. El juego ahora avisa si necesita usar el plantel original.
-->

<!-- bt4-update:pt
A Partida Rápida compartilha os Z Warriors mais rápido quando os dois jogadores atualizam. O jogo agora avisa se precisar usar o elenco original.
-->

# BT4decomp 0.1.40.0 R4 4.0

## Z Warriors and HUD

- Z Warriors keep their clean textures after super blasts and rush attacks, including at low health.
- Custom fighters are available after roster sharing in Quick Match and private rooms.
- The Modern HUD loads fighter portraits from the compressed game data.

## Online Tournament

- The third-place match is played before the final.
- Players see the live FT2 or FT3 series score during combat.
- When a series needs another game, players return directly to fighter selection.
- Falling out of the ring on World Tournament stages no longer awards a loss in Online Tournament.

<!-- bt4-update:en
Keeps Z Warriors textures intact, restores the shared roster in Quick Match and private rooms, and fixes Modern HUD portraits. Online Tournament plays third place first, shows the series score, returns to fighter selection between games, and removes ring-out losses.
-->

<!-- bt4-update:es
Corrige las texturas de Z Warriors, recupera los luchadores creados en partida rápida y salas privadas, y restaura los retratos del HUD moderno. Torneo online juega el tercer puesto antes de la final, muestra el marcador de la serie, vuelve al selector entre combates y desactiva la derrota por caída del ring.
-->

<!-- bt4-update:pt
Corrige as texturas dos Z Warriors, recupera os lutadores criados nas partidas rápidas e salas privadas e restaura os retratos da interface moderna. No Torneio Online, o terceiro lugar é disputado antes da final, o placar da série aparece na luta, a seleção volta entre partidas e cair fora da arena não causa derrota.
-->

# BT4decomp 0.1.40.0 R1 3.0

- Restored the native-style Z Warriors menu label and fitted the reserve fighter portrait to its HUD frame.
- Z Warriors retain their clean outfit and palette through damage and status effects. Old generated packs are rebuilt from the saved warrior recipe.
- Ranked badges now follow the requested thresholds. Bronze starts at 0, Silver at 1000, Gold at 2500, Diamond at 3000, and Kacchin Steel at 5000.
- Restored the Dragon Homing follow-up and Tag Team behavior from the R3 1.5 release.
- Practice clears the previous online session before loading its fighter selector.
- Local battles and the character reference use the selected Z Warrior costume. Composed models retain their texture layout when a battle requests a damaged variant.
- Workshop resolves dependencies from the shared warrior library in both game editions. BT3 appearances stay in the custom roster.
- The character preview can zoom out past its starting position. The fighter selector bounds the crop used to construct the small portrait.
- The modern HUD uses the standard fighter portrait outside Tag Team. Compatible quick matches can retry with the standard roster if the shared fighters differ.
- On Windows, F1 Performance includes a Stuttering Fix that disables DirectInput after restarting the game.

<!-- bt4-update:en
Restores the Z Warriors menu label, fits reserve portraits, keeps Z Warriors in their clean outfit during battle, and updates the Ranked badge thresholds. Restores the Dragon Homing follow-up and the previous Tag Team behavior. Updates Practice, Z Warriors, Workshop, the modern HUD and quick match. Adds a Windows Stuttering Fix in F1.
-->

<!-- bt4-update:es
Restaura el rótulo de Z Warriors, encuadra los retratos de relevo, conserva el traje limpio en combate y actualiza los rangos de Clasificatorias. Restaura la acometida dragón y el comportamiento anterior de Tag Team. Actualiza Práctica, Z Warriors, Workshop, el HUD moderno y partida rápida. Añade Stuttering Fix en F1 para Windows.
-->

<!-- bt4-update:pt
Restaura o título de Z Warriors, enquadra os retratos de reserva, mantém o traje intacto em combate e atualiza os limites das ranqueadas. Restaura a perseguição do dragão e o comportamento anterior do Tag Team. Atualiza Treino, Z Warriors, Workshop, HUD moderno e partida rápida. Adiciona Stuttering Fix no F1 para Windows.
-->

# BT4decomp 0.1.40.0 R4 2.0

## Combat and Training

- Fixed the directional Triangle Vanish getting stuck after earlier combos. After a heavy hit, press Triangle and move the stick to choose where the follow-up strike lands.
- Fixed Practice returning to the menu when the fighter selector could not load with Z Warriors.

## Ranked and Character Mastery

- Ranked matchmaking starts without a fighter preselection. Choose your fighter after matching, with one minute to lock in.
- Open Character Mastery from the Online menu to browse each fighter’s progress. Transformations share the base fighter’s mastery.

## Online Tournament

- Supports up to 32 players. Quarterfinals and semifinals are first to two, the final is first to three, and third place is first to one. A two-player bracket begins in the final.
- Return to character selection between games to change fighters. Tournaments use the stock roster.
- Press Select to export the bracket as JSON.

<!-- bt4-update:en
Triangle Vanish resets between combos. Practice opens the fighter selector. Ranked restores post-matchmaking fighter selection with a one-minute timer and adds a separate Character Mastery library. Tournaments add series rules, a third-place match, and JSON export.
-->
<!-- bt4-update:es
El vanish de triángulo vuelve a estar disponible entre combos. Práctica abre el selector. Clasificatorias vuelve a elegir luchador tras el emparejamiento, con un minuto de límite y una biblioteca de maestrías aparte. Torneo añade series, tercer puesto y exportación JSON.
-->
<!-- bt4-update:pt
O teletransporte com Triângulo volta a funcionar entre combos. O Treino abre o seletor. As ranqueadas voltam à seleção após encontrar um rival, com um minuto de limite e uma biblioteca de maestria separada. O Torneio inclui séries, disputa pelo terceiro lugar e exportação JSON.
-->

# BT4decomp 0.1.40.0 R4 1.0

Compared with the public [R1 1.5 release](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp/releases/tag/v0.1.39.6-R1.5).

## Ranked, Duel and Tag Team

- Ranked uses Elo for matches with two advance picks. Choose a fighter before searching, view a 3D preview, and check character mastery. Alternate forms share their base fighter's mastery.
- Hold up or down for faster scrolling in the Ranked fighter list. L1 and R1 move by five fighters. The model preview waits briefly while scrolling so the list responds immediately.
- The Ranked guide explains Elo, matchmaking filters, fighter mastery and confirmed quits in English, Spanish and Portuguese. All sections fit in one panel.
- Private rooms keep the start request while the connection or shared roster is being prepared. If roster sharing stalls or a spectator leaves during synchronization, both fighters can start with the stock roster.
- The five Ranked cards appear in the Ranked menu, in Match Found and in combat. Gold, Diamond and Kacchin Steel have animated artwork. Combat profile cards sit below the health gauges and display player flags.
- Ranked matches on World Tournament variants continue after a ring-out. Other modes retain their stage rules.
- Adaptive Duel opponents use recent guard, charge and attack patterns to choose counters. Tag Team radial controls and HUD stay in Tag Team.

## Z Warriors

- Custom fighters retain the composed Color 1 model across clothing-damage events. Stock fighters still use their own damage variants.
- Custom portraits fit inside the hexagonal fighter-select frame. High-resolution photos retain their size and use a smooth mask. Existing photos are updated when first used in the selector.
- Online sharing rebuilds one playable costume and reuses cached portraits for matching recipes. Transfers recover dropped packets sooner. Quick matches and classic lobbies use the stock roster when the clients advertise different Z Warriors sharing versions.
- The combat chat hotkey opens the input field. Press Enter to submit or Escape to close it. A letter used as the hotkey can be typed into a message once the field is open.

- Create a warrior in the editor, save it and reopen its colours, glow and transformation settings.
- Import BT3 warriors through the Workshop. BT3 appearances and native BT4 bodies can coexist.
- The appearance picker uses larger portraits drawn from the character selection artwork. The name, costume and preview controls have dedicated space.
- Fixed the editor crash when opening Zaiko and other fighters that need a fallback portrait. The renderer now checks the texture table and uses BT4's portrait bank.
- Fixed borrowed shading rejecting a fighter whose original textures already fit. Changing the shading alone preserves the body's texture layout.
- Borrowed Dragon Fist techniques load the original dragon model and finish their cinematics. Soul Punisher clears any unrelated cinematic actor inherited from the base fighter.
- Imported recipes retain the technique's own effects if a replacement uses an incompatible effect type.
- Configure transformation costs, auras and directional inputs. Custom teams support Fusion Dance and Potara with a living partner.
- Share custom fighters between compatible clients. Local Tag Team and regular Team Battle support custom fighters. Online Tag Team uses the stock roster.

## Character balance

These changes apply in Online and Training.

- Saibaman uses Kid Trunks' ki-blast firing animation.
- Doore's False Courage lasts 20 seconds.
- Super Saiyan 3 Gotenks regenerates up to three ki bars passively.
- Orange Piccolo's two Blast 2 attacks cost three ki bars each.

Pending in the next tester build

- Dr. Wheelo's throw deals double damage in Training and in casual matches between builds that support the correction. Mixed builds use the same legacy throw rule.

## Menus, online and installation

- Includes the Fukkatsu title screen and Ranked 2.0 from the previous build.
- Ranked wins and losses have fields on both the Match Found card and the Profile screen.
- Select a country flag in the profile editor. Search by country name or code, or clear the flag at any time.
- Sign in with a name and password or play as a guest with your existing local identity. The account recovery link opens Discord support.
- Windows lets SDL detect DirectInput controllers.
- The updater installs the BT3 appearance bank. Existing installations verify indexed asset packages before removing eligible loose copies.

<!-- bt4-update:en
- Create, save and reopen custom fighters with colours, glow and transformation settings.
- Browse full selection artwork for BT3 and BT4 fighters in the appearance picker.
- Fixed Zaiko's fallback portrait crash and a texture allocation failure with borrowed shading.
- Custom transformations, Fusion Dance and Potara are supported. Tag Team uses the original roster.
- Includes the Fukkatsu title screen, Ranked 2.0 and win/loss fields in Match Found and Profile.
- Play as a guest or sign in with a password. Recovery opens Discord support.
- The updater installs the BT3 appearance bank and verifies compact game packages.
-->

# BT4decomp 0.1.39.6 R3 1.7

- Save Dios Tube replays as MP4 on Windows. Press R2 or RT from the catalogue to start recording at the beginning of a fight.
- Dios Tube replays show both players’ names and their recorded ping when available.
- Restored saving and displaying high-resolution profile photos.

<!-- bt4-update:en
- Save Dios Tube replays as MP4 on Windows with R2 or RT.
- Restored high-resolution profile photo uploads.
-->
<!-- bt4-update:es
- Guarda repeticiones de Dios Tube en MP4 con R2 o RT en Windows.
- Se corrigió la subida de fotos de perfil en alta resolución.
-->
<!-- bt4-update:pt
- Salve replays do Dios Tube em MP4 com R2 ou RT no Windows.
- Corrigido o envio de fotos de perfil em alta resolução.
-->

# BT4decomp 0.1.39.6 R3 1.4

- Goku (End) keeps his chosen outfit and its battle damage through transformations. Fixed texture corruption when reloading larger models.
- Tournament fighters can confirm Ready from the lobby or bracket. Fixed bracket synchronization in tournaments with more than eight entrants.
- Ranked match cards can display each player's wins and losses when the server provides their record.
- Celebrate Me's audio is louder in battle.
- Dios Tube features up to ten Ranked duels from the last 24 hours. Browse looping highlights or watch the full fight with pause and free camera. The catalogue resets on Sundays at 23:59 Argentina time.

<!-- bt4-update:en
- Fixed damaged outfits for Goku (End) and Ready prompts in large tournaments.
- Updated Ranked match cards and increased the Celebrate Me emote volume.
- Watch Ranked highlights and full replays in Tenkaichi Budokai Online → Dios Tube.
-->
<!-- bt4-update:es
- Corregidos los trajes dañados de Goku (Fin) y el botón Listo en torneos grandes.
- Actualizadas las tarjetas de Clasificatorias y aumentado el volumen de Celebrate Me.
- Mira las repeticiones completas en Tenkaichi Budokai Online → Dios Tube.
-->
<!-- bt4-update:pt
- Corrigidos os trajes danificados de Goku (Fim) e o botão Pronto em torneios grandes.
- Atualizados os cartões das ranqueadas e aumentado o volume do Celebrate Me.
-->

# BT4decomp 0.1.39.6 R3 1.3

- Fixed a crash when opening Tenkaichi Budokai Online if the game could not allocate memory to load fighter names.

<!-- bt4-update:en
- Fixed a crash when opening Tenkaichi Budokai Online if fighter names could not be loaded due to insufficient game memory.
-->
<!-- bt4-update:es
- Corregimos un cierre al abrir Tenkaichi Budokai Online cuando faltaba memoria interna del juego para cargar los nombres de los luchadores.
-->
<!-- bt4-update:pt
- Corrigimos um encerramento ao abrir o Tenkaichi Budokai Online quando faltava memória interna do jogo para carregar os nomes dos lutadores.
-->

# BT4decomp 0.1.39.6 R3 1.2

- New profile photos appear sharper. Ranked match cards now show a larger portrait, the player's nickname, and their points, wins, and losses.
- Your personalized card now appears on the right of the Profile screen with a larger portrait and a cleaner frame.
- Your personalized card also appears throughout Tenkaichi Budokai Online wherever your name was shown.
- Pick any RGB color for your online name and banner.
- Upload profile photos and banners up to 10 MB. Club members can upload a GIF from the same Profile Photo button. Character portraits are listed using the game's language, and failed uploads can be retried.
- Player cards stay visible on the Modern HUD. Show or hide player cards and their ping separately in F1 → UI.
- Open F1 → UI → Customize HUD to move battle HUD elements, including online profile cards and Tag Team indicators. Your layout saves when you release an element.
- Added the BT4 unlock code to the main menu. Hold L1 + R1 and enter ↘, Triangle, ↙, Triangle, ↑ on the D-pad.
- Equip up to four emotes in **F1 → Cheats**. Stand still, hold **L1 / LB** to open the wheel, choose with the left stick and release to play. All playable characters can use the wheel. Move to cancel.
- Added Celebrate Me and audio for Celebrate Me and Gangnam Style. Nearby players can hear these tracks, and battle music resumes when the emote ends.
- Ginyu's Body Change now swaps both fighters and their outfits together. Both players return to combat with control of their new fighter.

<!-- bt4-update:en
- Sharper profile photos and expanded Ranked match cards with points, wins, and losses.
- Move battle HUD elements from F1 → UI → Customize HUD.
- The original BT4 unlock code is now available from the main menu.
- Hold L1 / LB while standing still to open the emote wheel. Select with the left stick and release to play.
- Fixed the online fighter swap after Ginyu's Body Change.
-->
<!-- bt4-update:es
- Fotos de perfil más nítidas y tarjetas de Ranked con puntos, victorias y derrotas.
- Mueve los elementos de combate desde F1 → UI → Personalizar HUD.
- El truco de desbloqueo de BT4 ya está disponible en el menú principal.
- Mantén L1 / LB sin moverte para abrir la rueda de emotes. Elige con la palanca izquierda y suelta para usarlo.
- Corregido el intercambio de luchadores al usar el Cambio de cuerpo de Ginyu en línea.
-->
<!-- bt4-update:pt
- Fotos de perfil mais nítidas e cartões ranqueados com pontos, vitórias e derrotas.
- Mova os elementos de combate em F1 → UI → Personalizar HUD.
- O código de desbloqueio de BT4 está disponível no menu principal.
- Segure L1 / LB sem se mover para abrir a roda de emotes. Use o analógico esquerdo para escolher e solte para executar.
- Corrigida a troca de lutadores ao usar a Troca de Corpo do Ginyu online.
-->

# BT4decomp 0.1.39.6 R3 1.1

- Click the left stick (L3) to cycle through enemies and allies in Tag Team.
- Added optional rollback and a minimum input delay setting for online Tag Team. Fixed issues with fusion timers and restoring fighters after separation.
- Tournament players have 60 seconds to confirm they are ready when called for their match.
- Improved joining public matches as a spectator and returning to the lobby afterward.
- Voice chat now starts in listening mode with the microphone muted.
- Added customizable player profiles and a Ko-fi pass for animated avatars and banners. Player cards now show connection latency during online battles.
- Updated the random fighter selection and the default battle soundtrack in Duel.
- Added four configurable emote slots and Xbox button prompts to the native controller options.
- Added Time Nest autosave, restored the opening beam clash against Toppo, and widened Corrupted Zamasu's victory shot.
- Fixed a battle lockup after Ginyu's Body Change. His Tagoma outfit is now selectable as his third costume.
- Goku (End) now carries his selected outfit into Ultra Instinct and back when he reverts.
- Updated fighter balance in Online and Training, including Ki recovery, Blast recharge, move costs, and giant follow-ups.
- Reduced normal melee damage by 10% for giants in Online and Training. Great Ape Baby, Hirudegarn, and Cell Max keep their current damage.
- Improved Smooth Motion during fast camera movement.

Update from the game menu before playing online. Everyone in the room needs the same version.

<!-- bt4-update:en
- Press L3 to switch targets in Tag Team. Online Tag Team now supports optional rollback and minimum input delay.
- Customize your online player card and see connection latency during battles.
- Tournament players now have 60 seconds to confirm they are ready.
- Updated random fighter and music selection. Added four emote slots and Time Nest autosave.
-->
<!-- bt4-update:es
- Pulsa L3 para cambiar de objetivo en Tag Team. El modo online ahora admite rollback opcional y retraso mínimo de entrada.
- Personaliza tu tarjeta de jugador y consulta la latencia durante los combates en línea.
- En torneos, los jugadores tienen 60 segundos para confirmar que están listos.
- Mejoramos la selección aleatoria de luchador y música. Añadimos cuatro espacios para gestos y autoguardado en el Nido del Tiempo.
-->
<!-- bt4-update:pt
- Pressione L3 para trocar de alvo no Tag Team. O modo online agora oferece rollback opcional e atraso mínimo de entrada.
- Personalize seu cartão de jogador e veja a latência durante as partidas online.
- Nos torneios, os jogadores têm 60 segundos para confirmar que estão prontos.
- Atualizamos a seleção aleatória de lutadores e músicas. Adicionamos quatro espaços para gestos e salvamento automático no Ninho do Tempo.
-->

# BT4decomp 0.1.39.6 R3

- Character select now plays a random track each time you open it, across offline and online modes.
- Rebalanced fighters across the roster, with adjustments to Ki blasts, special moves, defensive skills, and combo damage.
- Updated several move animations and improved how they connect in combos.
- Restored the original menu presentation and corrected the cloud decoration in widescreen.

Update from the game menu before playing online.

<!-- bt4-update:en
- Character select now plays a random track each time you open it.
- Rebalanced fighters across the roster and corrected several move animations and combos.
- Restored the original menu presentation and corrected the cloud decoration in widescreen.
-->
<!-- bt4-update:es
- El selector de personajes elige una canción al azar cada vez que lo abres.
- Ajustamos el balance del plantel y corregimos varias animaciones y combos.
- Restauramos la presentación original del menú y alineamos la nube en pantalla panorámica.
-->
<!-- bt4-update:pt
- A seleção de personagens toca uma música aleatória sempre que você a abre.
- Ajustamos o equilíbrio do elenco e corrigimos várias animações e combos.
- Restauramos a apresentação original do menu e alinhamos a nuvem em tela widescreen.
-->

# BT4decomp 0.1.39.6 R2

- The Fukkatsu no F event brings new artwork and music to the title screen, with a greeting from Frieza in your selected voice language.

Update from the game menu.

<!-- bt4-update:en
- The Fukkatsu no F event brings new artwork, music and Frieza dialogue to the title screen.
-->
<!-- bt4-update:es
- El evento de Fukkatsu no F trae una pantalla de inicio con nueva ilustración, música y frases de Freezer.
-->
<!-- bt4-update:pt
- O evento de Fukkatsu no F traz nova arte, música e falas de Freeza à tela de título.
-->

# BT4decomp 0.1.39.6 R1 1.12

- All fighters can use emotes in local and online battles, including Tag Team.
- Choose an emote in **F1 → Cheats → Emote**. While standing still in battle, hold **L1** and press **Circle** (**LB + B** on Xbox). Move to stop the emote.

- Fixed the winning streak text spilling outside the Ranked panel.
- Xbox button icons are detected automatically. Choose a different icon style under F1 → Controls → Button icons.

Update from the game menu so everyone in the room is on the same version.

<!-- bt4-update:en
- All fighters can use emotes in local and online battles, including Tag Team.
- Choose an emote in F1 → Cheats → Emote. While standing still, hold L1 and press Circle (LB + B on Xbox). Move to stop the emote.
- Fixed the winning streak text spilling outside the Ranked panel.
- Xbox button icons are detected automatically. Choose a different icon style under F1 → Controls → Button icons.
-->
<!-- bt4-update:es
- Todo el plantel puede usar emotes en combates locales y online, incluido Tag Team.
- Elegí un emote en F1 → Trucos → Emote. Cuando estés quieto, mantené L1 y pulsá Círculo (LB + B en Xbox). Movete para cancelar.
- Corregimos la posición del texto de la racha en el cuadro de Rankeds.
- El juego detecta los iconos de Xbox automáticamente. Podés elegir otro estilo en F1 → Controles → Iconos del mando.
-->
<!-- bt4-update:pt
- Todo o elenco pode usar emotes em batalhas locais e online, incluindo Tag Team.
- Escolha um emote em F1 → Trapaças → Emote. Enquanto estiver parado, segure L1 e aperte Círculo (LB + B no Xbox). Mova-se para cancelar.
- Corrigimos a posição do texto da sequência no painel das ranqueadas.
- O jogo detecta os ícones do Xbox automaticamente. Escolha outro estilo em F1 → Controles → Ícones do controle.
-->

# BT4decomp 0.1.39.6 R1 1.11

- Gohan (Super Saiyan 2) charges Ki at his original speed. His Blast Stock takes about seven seconds longer to fill.
- Goku (End), Jiren and Fused Zamasu gain new transformations in offline play and all online modes except Ranked.
- Jiren and Zamasu have red and purple transformation auras. Jiren has a new shout in English, Japanese and Spanish.

Update from the game menu. Everyone in the room should use the same version.

<!-- bt4-update:en
- Gohan (Super Saiyan 2) charges Ki at his original speed. His Blast Stock takes about seven seconds longer to fill.
- Goku (End), Jiren and Fused Zamasu gain new transformations in offline play and all online modes except Ranked.
- Jiren and Zamasu have red and purple transformation auras. Jiren has a new shout in English, Japanese and Spanish.
-->
<!-- bt4-update:es
- Gohan Super Saiyan 2 recupera su velocidad de carga de ki. Cada reserva de Blast tarda unos siete segundos más en llenarse.
- Goku (Fin), Jiren y Zamasu Fusionado tienen nuevas transformaciones en el modo local y en todos los modos online excepto Rankeds.
- Jiren y Zamasu tienen auras roja y morada. Jiren tiene un grito nuevo en inglés, japonés y español.
-->
<!-- bt4-update:pt
- Gohan Super Saiyajin 2 recupera a velocidade original de carga de Ki. Cada reserva de Blast demora cerca de sete segundos a mais para encher.
- Goku (Fim), Jiren e Zamasu Fundido têm novas transformações no modo local e em todos os modos online, exceto nas ranqueadas.
- Jiren e Zamasu têm auras vermelha e roxa. Jiren ganhou um novo grito em inglês, japonês e espanhol.
-->

# BT4decomp 0.1.39.6 R1 1.10

- Corrected Cell’s balance adjustment. Perfect Cell’s Ki blasts deal 70% less damage. Super Perfect Cell’s original Ki blast damage has been restored.

Update from the game menu. Everyone in the room should use the same version.

<!-- bt4-update:en
- Corrected Cell’s balance adjustment. Perfect Cell’s Ki blasts deal 70% less damage. Super Perfect Cell’s original Ki blast damage has been restored.
-->
<!-- bt4-update:es
- Corregimos el balance de Cell. Las ráfagas de ki de Cell Perfecto hacen un 70 % menos de daño. Cell Súper Perfecto recupera su daño original.
-->
<!-- bt4-update:pt
- Corrigimos o balanceamento de Cell. As rajadas de ki de Cell Perfeito causam 70% menos dano. Super Cell Perfeito recupera seu dano original.
-->

# BT4decomp 0.1.39.6 R1 1.9

- Adjusted damage, Ki costs, and defensive abilities for several fighters. Gamma 2’s first super takes longer to fire, and Broly and giant fighters lose their innate armor.
- Random picks now reveal your fighter before stage selection in online solo battles.
- Browse public rooms and join private rooms by code from the same menu.
- Fixed a loop that could send spectators back and forth between the lobby and an ongoing match.
- Automatic input delay now adapts to ping and the room’s rollback setting.

Update from the game menu. Everyone in the room should use the same version.

<!-- bt4-update:en
- Adjusted damage, Ki costs, and defensive abilities for several fighters. Gamma 2’s first super takes longer to fire, and Broly and giant fighters lose their innate armor.
- Random picks now reveal your fighter before stage selection in online solo battles.
- Browse public rooms and join private rooms by code from the same menu.
- Fixed a loop that could send spectators back and forth between the lobby and an ongoing match.
- Automatic input delay now adapts to ping and the room’s rollback setting.
-->
<!-- bt4-update:es
- Ajustamos el daño, los costes de ki y las habilidades defensivas de varios luchadores. La primera técnica de Gamma 2 tarda más en salir, y los Broly y los gigantes pierden su armadura innata.
- En los duelos online, la selección aleatoria muestra qué luchador te tocó antes de elegir el escenario.
- Consulta las salas públicas y entra a salas privadas por código desde el mismo menú.
- Corregimos el bucle que podía hacer rebotar a los espectadores entre la sala y un combate en curso.
- El retraso automático se ajusta al ping y al rollback de la sala.
-->
<!-- bt4-update:pt
- Ajustamos o dano, os custos de ki e as habilidades defensivas de vários lutadores. O primeiro super de Gamma 2 demora mais para sair, e Broly e os gigantes perdem a armadura inata.
- Nos duelos online, a seleção aleatória revela seu lutador antes da escolha da arena.
- Veja as salas públicas e entre em salas privadas por código pelo mesmo menu.
- Corrigimos o retorno repetido entre a sala e a luta ao entrar como espectador.
- O atraso automático é ajustado ao ping e ao rollback da sala.
-->

# BT4decomp 0.1.39.6 R1 1.8

- Restored the original arena boundaries.

Update from the game menu. Everyone in the room should use the same version.

<!-- bt4-update:en
- Restored the original arena boundaries.
-->
<!-- bt4-update:es
- Se restauraron los límites originales de los escenarios.
-->
<!-- bt4-update:pt
- Os limites originais das arenas foram restaurados.
-->

# BT4decomp 0.1.39.6 R1 1.7

- Browse open rooms for Duels, Tournaments and Tag Team. Room hosts can choose open access or invite players by code.
- Practice 1v1 and 2v2 against the CPU from the online menu, or learn Tag Team in its new tutorial.
- Fight across more of each arena and enjoy cleaner 4:3 fighter artwork.
- Ranked shows your opponent's points and a clearer result notification. Confirmed withdrawals award points to the player who stayed.
- Fixed missing audio for the second player in split-screen Tag Team. Thanks to @dantemustlive42-del for the report.

Update from the game menu. Everyone in the room should use the same version.

<!-- bt4-update:en
- Browse open rooms for Duels, Tournaments and Tag Team. Room hosts can choose open access or invite players by code.
- Practice 1v1 and 2v2 against the CPU from the online menu, or learn Tag Team in its new tutorial.
- Fight across more of each arena and enjoy cleaner 4:3 fighter artwork.
- Ranked shows your opponent's points and a clearer result notification. Confirmed withdrawals award points to the player who stayed.
- Fixed missing audio for the second player in split-screen Tag Team. Thanks to @dantemustlive42-del for the report.
-->
<!-- bt4-update:es
- Encuentra salas abiertas de Duelo, Torneo y Tag Team, o invita por código al crear una sala.
- Practica 1 contra 1 y 2 contra 2 contra la CPU desde el menú online y aprende las mecánicas en el tutorial de Tag Team.
- Las arenas tienen más espacio para combatir y los bordes 4:3 muestran solo las ilustraciones.
- Clasificatorias muestra los puntos del rival y un aviso de resultados más claro. Si se confirma un abandono, el jugador que se quedó recibe sus puntos.
- Corregido el audio del segundo jugador en la pantalla dividida de Tag Team. Gracias a @dantemustlive42-del por el reporte.
-->
<!-- bt4-update:pt
- Encontre salas abertas de Duelo, Torneio e Tag Team ou convide jogadores pelo código da sala.
- Pratique 1 contra 1 e 2 contra 2 contra a CPU pelo menu online e aprenda as mecânicas no tutorial de Tag Team.
- As arenas têm mais espaço para lutar e as bordas 4:3 mostram apenas as ilustrações.
- As ranqueadas mostram os pontos do adversário e um aviso de resultado mais claro. Em caso de abandono confirmado, quem ficou recebe seus pontos.
- Corrigido o áudio do segundo jogador na tela dividida de Tag Team. Obrigado a @dantemustlive42-del pelo relato.
-->

# BT4decomp 0.1.39.6 R1 1.6

- Online tournaments now support 32 players and two additional spectators.
- Browse a clearer tournament bracket with a separate view for the final rounds.
- Smoother online camera movement and fixes for Tag Team clashes, stage transitions and revivals.

Update from the game menu. Everyone in the room should use the same version.

<!-- bt4-update:en
- Online tournaments now support 32 players and two additional spectators.
- Browse a clearer tournament bracket with a separate view for the final rounds.
- Smoother online camera movement and fixes for Tag Team clashes, stage transitions and revivals.
-->
<!-- bt4-update:es
- Los torneos online admiten 32 jugadores y dos espectadores adicionales.
- El cuadro del torneo incluye una vista para las rondas finales.
- Cámara online más fluida y mejoras en choques, cambios de escenario y reanimaciones de Tag Team.
-->
<!-- bt4-update:pt
- Os torneios online aceitam 32 jogadores e mais dois espectadores.
- A chave tem uma área própria para as fases finais.
- Câmera online mais suave e correções nos choques, nas transições de cenário e nas revives de Tag Team.
-->

# BT4decomp 0.1.39.6 R1 1.5

- The winner controls the Ranked results menu, regardless of who hosted.
- Search Again returns to the Ranked radar and starts a fresh search.
- Ordinary defeats use both players' ratings. Repeated normal wins against the same rival are scored normally.

Update from the game menu to keep your existing installation, saves and settings. Both players should update before searching for Ranked.

<!-- bt4-update:en
- The winner controls the Ranked results menu.
- Search Again returns to the Ranked radar for a new match.
- Ordinary defeats no longer deduct a percentage of your streak.
-->
<!-- bt4-update:es
- El ganador controla el menú de resultados de Ranked.
- Volver a buscar te lleva al radar de Ranked para una partida nueva.
- Las derrotas normales ya no descuentan un porcentaje de la racha.
-->
<!-- bt4-update:pt
- O vencedor controla o menu de resultados da Ranked.
- Buscar novamente volta ao radar da Ranked para uma nova partida.
- As derrotas normais já não descontam uma porcentagem da sequência.
-->

# BT4decomp 0.1.39.6 R1 1.4

- Ranked: confirmed abandonment costs 100 points, down to zero. The opponent receives the normal win reward.
- Fix incorrect surrender attribution during connection failures and recovery of pending match results.
- Broaden online admission for shared connections. Other scoring rules and existing points are retained.

Update before searching for a new Ranked match. Saves, languages and personal settings are retained.

<!-- bt4-update:en
- Confirmed Ranked abandonment costs 100 points, down to zero; the opponent receives the normal win reward.
- Fix incorrect surrender attribution during connection failures.
- Broaden online admission for shared connections. Update before entering Ranked.
-->
<!-- bt4-update:es
- Abandonar una Ranked cuesta 100 puntos, hasta llegar a cero; el rival recibe la recompensa normal de victoria.
- Corrige las rendiciones atribuidas incorrectamente durante cortes de conexión.
- Amplía el acceso online en conexiones compartidas. Actualiza antes de entrar en Rankeds.
-->
<!-- bt4-update:pt
- Abandonar uma Ranked custa 100 pontos, até chegar a zero; o adversário recebe a recompensa normal da vitória.
- Corrige desistências atribuídas incorretamente durante falhas de conexão.
- Amplia o acesso online em conexões compartilhadas. Atualize antes de entrar nas Rankeds.
-->

# BT4decomp 0.1.39.6 R1 1.3

- Fix Tag Team camera shaking when switching between lock-on and free view.
- Fix aerial clashes that could leave fighters invisible or unable to move, including interference from another fighter.

All players must update and create a new room. Saves, languages and personal settings are retained.

<!-- bt4-update:en
- Fix camera shaking between lock-on and free view in Tag Team.
- Fix fighters becoming invisible or stuck after aerial clashes.
- Everyone must update and create a new room.
-->
<!-- bt4-update:es
- Corrige los tirones de cámara entre el fijado de objetivo y la vista libre en Tag Team.
- Corrige los luchadores invisibles o inmovilizados después de los choques aéreos.
- Todos deben actualizar y crear una sala nueva.
-->
<!-- bt4-update:pt
- Corrige os movimentos bruscos da câmera entre a mira e a visão livre no Tag Team.
- Corrige lutadores invisíveis ou presos após confrontos aéreos.
- Todos devem atualizar e criar uma sala nova.
-->

# BT4decomp 0.1.39.6 R1 1.2

- Correcciones de cierres, cámaras y selección de personajes en Tag Team.
- Corregido el cambio de cuerpo de Ginyu y varios problemas de voces.
- Potharas habilitados en salas privadas, torneos y Tag Team. Partida rápida y Rankeds mantienen las restricciones.
- Mejoras en torneos, compatibilidad con mandos y guardado de ajustes.
- Compatibilidad con RecompLauncher.

Todos los jugadores deben actualizar y crear una sala nueva.

<!-- bt4-update:en
- Tag Team crash, camera and character-selection fixes.
- Fixes for Ginyu's Body Change and character voices.
- Potaras in private rooms, tournaments and custom Tag Team. Quick Match and Ranked retain restrictions.
- Tournament, controller and settings improvements. RecompLauncher support.
- Everyone must update and create a new room.
-->
<!-- bt4-update:es
- Correcciones de cierres, cámaras y selección de personajes en Tag Team.
- Corregido el cambio de cuerpo de Ginyu y varios problemas de voces.
- Potharas en privadas, torneos y Tag Team. Partida rápida y Rankeds mantienen las restricciones.
- Mejoras en torneos, mandos y ajustes. Compatibilidad con RecompLauncher.
- Todos deben actualizar y crear una sala nueva.
-->
<!-- bt4-update:pt
- Correções de fechamentos, câmeras e seleção de personagens no Tag Team.
- Correções na troca de corpo de Ginyu e nas vozes.
- Potaras em salas privadas, torneios e Tag Team personalizado. Partida Rápida e Ranked mantêm as restrições.
- Melhorias em torneios, controles e configurações. Suporte ao RecompLauncher.
- Todos devem atualizar e criar uma sala nova.
-->

# 0.1.39.6 R1 1.0

- Restore controller and keyboard input during online combat. Public builds now deliver gameplay inputs independently of developer pause controls.

<!-- bt4-update:en
- Fix controls becoming unresponsive when an online fight starts. Update both players before creating a new match.
-->
<!-- bt4-update:es
- Corrige los controles que dejan de responder al comenzar un combate online. Actualicen ambos jugadores antes de crear una nueva partida.
-->
<!-- bt4-update:pt
- Corrige os controles que param de responder quando uma luta online começa. Os dois jogadores devem atualizar antes de criar uma nova partida.
-->

# BT4decomp 0.1.39.6

- Expand Tag Team with a dedicated local menu, simultaneous character selection, per-fighter health and Boss rules, shared private-room options, cooperative revival, joint attacks, three-link pursuits and cooperative fusions.
- Add optional split-screen presentation, classic and Modern ally HUDs over the fighters, clearer technique costs and controller-button prompts. Keep the approved Modern HUD layout and Boost priority.
- Add enemy, ally and free-camera focus modes with one selectable targeting method: L3, right stick or D-pad. Protect Z Counters from accidental retargeting.
- Correct the two identified effect/technique lifecycle crashes, preserve other players' selections when undoing a choice, and base percentage healing on native health under Tag Team health multipliers.
- Keep other fighters active during transformations and show a shared attack camera when a sequence stops everyone.
- Negotiate duel input delay and up to eight rollback frames from the measured connection. Private hosts can retain manual settings.
- Expand online tournaments to 22 total members, with at most two watching the current bout, original-style bracket pages and a native in-battle winner menu before returning.
- Add training resource controls, opponent behaviors, four recording slots and an input-delay simulator. Add the English-profile anime soundtrack option using installed Spanish-profile music.
- Prepare monthly Ranked scoring, the shared Dragon Ball collection and longer private-room idle leases. These service changes remain gated until the separate server rollout.
- Other open audio, rendering, controller and security reports remain scheduled for the following hotfix; this release does not claim all GitHub issues are fixed.

<!-- bt4-update:en
- Expanded Tag Team: local and private online options, Boss rules, revival, joint attacks, chained pursuits and cooperative fusions.
- Optional split screen, classic/Modern ally HUDs, clearer technique costs and enemy/ally/free camera focus.
- Adaptive duel connection settings, 22-member tournaments and an in-battle winner menu.
- Expanded training tools, soundtrack options and fixes for the two identified Tag Team crashes.
- Monthly Ranked rules and Dragon Ball persistence require the separate server activation. Remaining reported bugs follow in a later hotfix.
-->
<!-- bt4-update:es
- Tag Team ampliado: opciones locales y privadas online, modo Jefe, reanimación, ataques conjuntos, acometidas encadenadas y fusiones cooperativas.
- Pantalla dividida opcional, HUD de aliados clásico/Modern, costes de técnicas más claros y enfoque en enemigos, aliados o cámara libre.
- Conexión automática para duelos, torneos de 22 miembros y menú de victoria dentro del combate.
- Entrenamiento ampliado, opciones de música y correcciones de las dos causas de cierre identificadas en Tag Team.
- Las reglas mensuales de Clasificatorias y la colección persistente de esferas requieren la activación del servidor. Los errores reportados restantes quedan para un hotfix posterior.
-->
<!-- bt4-update:pt
- Tag Team ampliado: opções locais e privadas online, modo Chefe, reanimação, ataques conjuntos, investidas encadeadas e fusões cooperativas.
- Tela dividida opcional, HUD clássico/Modern dos aliados, custos de técnicas mais claros e foco em inimigos, aliados ou câmera livre.
- Conexão automática para duelos, torneios com 22 membros e menu de vitória dentro da luta.
- Treinamento ampliado, opções de música e correções das duas causas de fechamento identificadas no Tag Team.
- As regras mensais das ranqueadas e a coleção persistente de esferas exigem a ativação do servidor. Os demais erros relatados ficam para um hotfix posterior.
-->

# 0.1.39.5 R5 1.7

- Online system maintenance and compatibility updates across matchmaking modes.

<!-- bt4-update:en
- Online system maintenance and compatibility updates across matchmaking modes. Update through the launcher to use the latest revision.
-->
<!-- bt4-update:es
- Mantenimiento del sistema online y ajustes de compatibilidad entre modos. Actualiza desde el launcher para utilizar la versión más reciente.
-->
<!-- bt4-update:pt
- Manutenção do sistema online e ajustes de compatibilidade entre modos. Atualize pelo launcher para utilizar a versão mais recente.
-->

# 0.1.39.5 R5 1.6

- Recover a rejected online session through the installation's verified existing account, instead of retrying the same rejected credentials indefinitely. Registered profiles and competitive records are retained.
- Retry authentication when a connection rejects a cached access token before its local renewal time. Apply the recovery to both WebSocket and HTTPS signaling.
- Check the primary saved session when an obsolete secondary session prevents the initial migration. Existing account IDs are retained in the session cache and checked before recovery can replace it.

<!-- bt4-update:en
- Fix online access getting stuck after a saved session is rejected. Recover through your verified existing account and retain your profile and progress.
-->
<!-- bt4-update:es
- Corrige el acceso online bloqueado por una sesión guardada rechazada. Recupera tu cuenta existente verificada y conserva tu perfil y progreso.
-->
<!-- bt4-update:pt
- Corrige o acesso online bloqueado por uma sessão salva rejeitada. Recupera sua conta existente verificada e mantém seu perfil e progresso.
-->

# 0.1.39.5 R5 1.5

- Move online accounts, unique nicknames and competitive profiles to the Cloudflare service. Existing installations migrate their identity automatically when first connecting.
- Use an authenticated WebSocket for rooms, matchmaking and signaling, with HTTPS recovery on networks that block WebSocket connections. Combat remains peer to peer, with temporary Cloudflare TURN credentials available when a relay is needed.
- Add a reversible Performance mode, 0.5x and 0.75x internal resolution, and window resolution controls. Effects and HD texture preferences remain adjustable.
- Add a native Direct3D 11 renderer on Windows with offline Shader Model 5 programs, alongside the native Direct3D 12 and Vulkan backends.
- Add unlimited presentation under Smooth motion. Additional rendered pictures use the time before the next simulation tick, without changing combat or online timing.

<!-- bt4-update:en
- Online accounts and matchmaking move to Cloudflare, with automatic identity migration and temporary relay credentials.
- Performance mode adds lower resolution options and adjustable effects, native DirectX 11 and unlimited presentation.
-->
<!-- bt4-update:es
- Las cuentas y el emparejamiento pasan a Cloudflare, con migración automática de identidad y credenciales temporales de relay.
- El modo rendimiento añade resoluciones más bajas y efectos ajustables, DirectX 11 nativo y renderizado sin límite de FPS.
-->
<!-- bt4-update:pt
- As contas e o pareamento passam para a Cloudflare, com migração automática de identidade e credenciais temporárias de relay.
- O modo de desempenho oferece resoluções menores e efeitos ajustáveis, DirectX 11 nativo e renderização sem limite de FPS.
-->

# 0.1.39.5 R5 1.4

- Online play can fall back to a relay when a direct connection fails. Duel adjusts input delay for relayed connections to reduce stalls, and Tag Team measures round-trip time for both hosts and guests.
- The updater keeps temporary rollback files in its own folder and cleans them up after installation.

<!-- bt4-update:en
- Online matches can use a relay when direct connection fails. Relayed duels adjust input delay to reduce stalls.
- Update backups are kept in the updater folder and cleaned up after installation.
-->
<!-- bt4-update:es
- Las partidas online pueden usar un relay si falla la conexión directa. Duelo ajusta el retardo por relay para reducir tirones.
- Los respaldos de la actualización quedan en la carpeta del actualizador y se limpian tras instalar.
-->
<!-- bt4-update:pt
- As partidas online podem usar um relay quando a conexão direta falha. No Duelo, o atraso é ajustado para reduzir travamentos.
- Os backups da atualização ficam na pasta do atualizador e são removidos após a instalação.
-->

# 0.1.39.5 R5 1.3

- Ranked now identifies which player confirmed a surrender in the pause menu. A verified abandonment transfers 16 points to the opponent, subject to rating limits. Inconclusive disconnects leave both ratings unchanged.

<!-- bt4-update:en
- A confirmed Ranked surrender penalizes the player who left and awards points to the opponent.
-->
<!-- bt4-update:es
- Una rendición confirmada en Clasificatorias descuenta puntos a quien abandona y se los otorga al rival.
-->
<!-- bt4-update:pt
- Uma desistência confirmada nas ranqueadas desconta pontos de quem saiu e os concede ao adversário.
-->

# 0.1.39.5 R5 1.2

- See the ten highest-ranked fighters and their scores in the Online menu. Open the Global Top directly from Ranked and keep the last standings visible while new data loads. The standings refresh every ten minutes.
- Reserve an online nickname for your account. Existing scores and match history stay with the account when its nickname changes.
- Resume waiting searches more quickly when the Online service switches routes.

<!-- bt4-update:en
- See the Top 10 in the Online menu, with standings refreshed every ten minutes.
- Reserve a unique online nickname and keep your Ranked progress.
- Resume waiting searches more quickly during Online failover.
-->
<!-- bt4-update:es
- Consulta el Top 10 en el menú Online, con una tabla que se actualiza cada diez minutos.
- Reserva un apodo único y conserva tu progreso en Clasificatorias.
- Reanuda más rápido las búsquedas cuando cambia el servidor Online.
-->
<!-- bt4-update:pt
- Consulte o Top 10 no menu Online, atualizado a cada dez minutos.
- Reserve um apelido exclusivo e mantenha seu progresso nas ranqueadas.
- Retome as buscas mais rapidamente quando o servidor Online mudar.
-->

# 0.1.39.5 R5 1.1

- Keep an opponent's disconnect separate from your own surrender in Ranked. When the server confirms an abandonment, the player who stayed gains 16 points and the player who left loses 16, within the rating limits. The result is shown for two seconds even if the game has already returned to the menu.
- Confirm the selected fighter from the roster in individual and native team battles so a stale portrait cannot replace Yamcha with another fighter.

<!-- bt4-update:en
- Fix Ranked abandonment notices and confirm the selected fighter from the roster.
-->
<!-- bt4-update:es
- Corrige los avisos de abandono en Clasificatorias y confirma al luchador desde su casilla.
-->
<!-- bt4-update:pt
- Corrige os avisos de abandono nas ranqueadas e confirma o lutador pelo elenco.
-->

# 0.1.39.5 R5 Hotfix

> **Windows antivirus review in progress.** Users reported alerts for the R5 executable and libdatachannel.dll. The vendor verdicts remain unresolved. See the [investigation](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp/blob/main/docs/security/windows-antivirus-review.md) and the [SHA-256 manifests for the Hotfix](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp/tree/main/checksums/v0.1.39.5-R5.1).

- Add authenticated Ranked fight liveness and a fixed 16-point transfer for forfeits, applied once after both players have started fighting. Failed room connections and character selection do not cost points; two disconnected clients do not receive a timeout win.
- Allow 30 minutes without room communication before established lobbies and tournaments time out; renew active room leases instead of imposing a total playtime limit.
- Expire Ranked result notifications after two seconds, including when switching menus.
- Keep advertised UDP mappings alive during long matchmaking waits, discover alternate public endpoints on UDP 3478, and add an independent STUN fallback to Tag Team.
- Retry unacknowledged Tag Team negotiation messages within a bounded connection window.
- Join the [official Discord community](https://discord.gg/EBhh5ef3T6) for matchmaking, news and support.

<!-- bt4-update:en
- Award the remaining player 16 points and deduct them from a Ranked opponent who leaves a started fight.
- Dismiss rating notifications after two seconds.
- Improve connection discovery and retry Tag Team negotiation messages.
-->
<!-- bt4-update:es
- Suma 16 puntos al rival que permanece y los descuenta a quien abandona un combate clasificatorio iniciado.
- Oculta los avisos de puntos después de dos segundos.
- Mejora el descubrimiento de conexiones y reintenta los mensajes de conexión de Tag Team.
-->
<!-- bt4-update:pt
- Adiciona 16 pontos ao jogador que permanece e desconta de quem abandona uma luta ranqueada iniciada.
- Oculta os avisos de pontos após dois segundos.
- Melhora a descoberta de conexões e repete as mensagens de negociação do Tag Team.
-->

# 0.1.39.5 R5

- Add separate Ranked queues for solo and native Team Battle, with independent ratings and matchmaking rules.
- Explain starting points, rating changes, weekly records and the hourly Top in a concise localized Ranked guide.
- Start new players at 1000 points, apply Elo K=32, and keep ratings between weekly seasons. Weekly records reset Sunday at 23:59 Argentina time; the public Top refreshes hourly.
- Submit Ranked results only after both participants report the same outcome and match digest. This peer-to-peer agreement is not independent anti-cheat verification.
- Keep the secondary database as the single Ranked rating authority. Ranked matchmaking reports unavailable while the primary route is active, avoiding separate rating histories during failover.
- Keep online room discovery and casual matchmaking separate from Ranked admission and result reporting.
- Ship only the six signed Windows, Linux and macOS update files; the database deployment archive is not a game installer asset.

<!-- bt4-update:en
- Add separate Ranked solo and native Team Battle queues with independent ratings.
- Keep points between weekly seasons, refresh the Top hourly, and reset weekly records Sunday at 23:59 Argentina time.
- Count a result only when both players report matching results; peer reports are not independent anti-cheat verification.
- Keep casual matchmaking separate and ship the six signed platform update files.
-->
<!-- bt4-update:es
- Añade colas clasificatorias separadas para Duelo individual y Combate por equipos nativo, con puntuaciones independientes.
- Conserva los puntos entre temporadas semanales, actualiza el Top cada hora y reinicia el registro semanal los domingos a las 23:59 de Argentina.
- Cuenta el resultado sólo cuando ambos jugadores informan el mismo resultado; los informes entre pares no son una verificación antitrampas independiente.
- Mantiene separado el emparejamiento casual e incluye los seis archivos firmados de actualización para las plataformas.
-->
<!-- bt4-update:pt
- Adiciona filas ranqueadas separadas para Solo e Batalha de Equipes nativa, com pontuações independentes.
- Mantém os pontos entre temporadas semanais, atualiza o Top a cada hora e reinicia o registro semanal aos domingos às 23h59 da Argentina.
- Só contabiliza o resultado quando ambos os jogadores enviam o mesmo resultado; os relatos entre pares não são uma verificação antitrapaça independente.
- Mantém o pareamento casual separado e inclui os seis arquivos de atualização assinados para as plataformas.
-->

# 0.1.39.5 R4

- Restore the full single-view layout after chase-camera updates when cinematic cameras are disabled; cache each visible camera update independently of rollback rendering.
- Keep uploaded effect work buffers on the GPU texture path and recognize pending framebuffer draws before submission, addressing the multicolored blocks during special attacks without removing their original textures.
- Preserve full-width effect pointers for stage streaks, including the Spirit Bomb sequence on 64-bit platforms.
- Restore extended native health bars in the Interface settings in English, Spanish and Brazilian Portuguese, retaining the selected layout at startup.
- Keep Potara names, descriptions and their frames together in widescreen menus; retain the original dialogue inset in Tournament menus.
- Apply the same smooth portrait edge fade to Tournament, Time Nest, customization and related selection screens without editing ISO artwork.
- Correct costume-number plates and arrow direction across the native selection menus.
- Increase label sizes throughout the online menus and render those menus at a bounded higher resolution when the internal setting is X1 or X2; restore the selected resolution on leaving it.
- Retain early duel endpoint and Tag Team negotiation messages until room membership arrives; retry rejected duel endpoint announcements and pass updated candidates to the native handshake.
- Report connection timeouts without claiming that an unconfigured relay was attempted. No new relay provider is required or enabled by this release.
- Add signed principal/reserve matchmaking routing with separate project identities, pinned rooms, invitation namespaces and bounded retries.
- Include an additive Supabase deployment bundle and a coordinated minimum-client gate for new matchmaking. Activation remains disabled until the public signed update packages are verified and the operator completes the database preparation.
- Extend native footer panels without repeating the corner ornaments or leaving discontinuous texture joins; match the main Online entry to the installed BT4 menu lettering and colour ramp.

<!-- bt4-update:en
- Correct full-screen chase-camera layout and repeated camera updates.
- Correct the GPU source used by uploaded special-attack effects.
- Preserve 64-bit stage-effect pointers and restore extended native HUD bars.
- Prepare coordinated online routing and required-update support.
- Correct widescreen menu text, costume selection and portrait fades; improve online menu readability.
- Retain early connection messages and retry failed endpoint announcements.
-->
<!-- bt4-update:es
- Corrige el encuadre completo de la cámara y sus actualizaciones repetidas.
- Corrige la fuente de GPU usada por efectos de ataques especiales.
- Conserva los punteros de efectos de 64 bits y restaura las barras extendidas.
- Prepara el respaldo coordinado del online y las actualizaciones requeridas.
- Corrige textos panorámicos, selección de trajes y difuminados; mejora la lectura del menú online.
- Conserva los mensajes de conexión anticipados y reintenta los anuncios de dirección fallidos.
-->
<!-- bt4-update:pt
- Corrige o enquadramento completo da câmera e suas atualizações repetidas.
- Corrige a fonte da GPU usada pelos efeitos dos ataques especiais.
- Preserva ponteiros de efeitos de 64 bits e restaura as barras estendidas.
- Prepara a reserva coordenada do online e as atualizações obrigatórias.
- Corrige textos panorâmicos, seleção de trajes e bordas suaves; melhora a leitura do menu online.
- Preserva mensagens antecipadas de conexão e repete anúncios de endereço que falharam.
-->

# 0.1.39.5 R3

- Restore Hit's original Time Skip backdrop and allow its HD replacement to load.
- Keep transient effect preparation running under the original pause flag during developer pauses, instead of redrawing stale aura/effect resources.
- Align the rim-light pass with its shading pass's exact interpolated bones, camera and light direction; preserve the rim's own colour and intensity.
- Remove cross-address HD replacement sharing and match native palette cache coordinates to the decoder.
- Replace periodic full-cache memory sweeps with tracked texture storage and a working-set budget that retains recent frame references. Keep a separate bounded CPU image cache.
- Invalidate artwork address aliases when cache entries move, and cancel software enlargement after an HD replacement arrives.
- Keep the native gauges suppressed throughout the Modern HUD exit animation, and upgrade only the exact unmodified bundled script.
- Respect the saved interpolation setting and allocate interpolation history only while enabled.
- Speed up indexed texture matching without adding another texture cache.
- Allocate water wakes for all Tag Team fighters and reject out-of-range object IDs instead of overwriting adjacent particle lists.
- Filter Tag Team RTT samples, ignore duplicate delay feedback, and reset adaptive timing between battles.
- Improve 1v1 room routing, legacy member descriptors and room admission diagnostics.
- Exchange Ginyu's body and current health with the struck opponent, retaining each player's controls and other roster members.
- Match BT4's tournament selection lock instead of disabling navigation in the former Yamcha slot.
- Preserve native ISO artwork and fonts; legacy generated-art/font settings no longer replace them, including after startup language selection.
- Offer the supplied BT4 HD v1.0 Light DDS archive (2.54 GB) as a separate optional GitHub download, verified and read directly from ZIP.
- Restore the ISO's Ragged Clothes Potara model selection, retain local Tag Team item sets, and block mechanical item bonuses on both online paths while retaining recognized visual components.
- Automatically migrate the managed v1.07 pack through Setup at an offline menu, with no ISO or language reinstallation; keep the previous pack until the replacement is verified.
- Receive synchronized development test rules for health, Ki, Blast Stock, pause and single-step. These rules apply equally to all fighters; only the separate Dev client exposes their controls.
- Use simulation family sim6 for the corrected gameplay and shared test-rule inputs. All players in a room need a compatible R3 build.

- Keep Modern Camera presentation consistent when a render frame is skipped; use stable view identities for alternating display buffers and freeze the world camera during native pause.
- Bound camera collision traversal to valid stage data and intersected zones.
- Apply one smooth fade across every piece of a character-selection artwork, preserving original ISO files and unrelated interface elements.
- Restore F1 font choices, including Original, without changing saved choices when selecting a language.
- Restore Modern Look energy lighting on DirectX 12 as well as Vulkan, sample effect colour with bounded work and avoid the lighting pass when no energy light is active.

<!-- bt4-update:en
- Restore Hit's Time Skip effect and correct Modern HUD transition overlap.
- Improve texture-cache lifetime and bounded memory use.
- Improve Tag Team timing feedback and 1v1 room admission.
-->
<!-- bt4-update:es
- Restaura el efecto de salto temporal de Hit y corrige la superposición durante la salida del HUD moderno.
- Mejora la duración de la caché de texturas y su control de memoria.
- Mejora el ajuste de tiempos de Tag Team y el acceso a salas 1 vs 1.
-->
<!-- bt4-update:pt
- Restaura o efeito de salto temporal do Hit e corrige a sobreposição na saída do HUD moderno.
- Melhora a duração do cache de texturas e o controle de memória.
- Melhora o ajuste de tempo do Tag Team e a entrada em salas 1 contra 1.
-->

# 0.1.39.5 R2

- Align health-bar alpha clearing with widescreen HUD scaling, so the remaining blue tier and the exposed green tier use the same mask on both sides.
- Reuse exact matching resident HD textures across GS writes and read every entry of native 16-color palettes when caching textures.
- Bound decoded texture memory and queued GPU frames, including hidden or minimized windows.
- Keep Lua camera smoothing relative to a moving fighter and preserve camera preferences during rollback. Apply the Tag Team camera mod once to the selected view.
- Interpolate rim lighting with the fighter model and sample colored HD ki effects for energy lighting on SDL GPU renderers.
- Track arena-boundary geometry by its own packets instead of reused texture addresses.
- Keep unrelated Tag Team effects running during another pair's cinematics and use external framing rules for clashes.
- Add an optional left-stick rotation control for beam and melee clashes under F1 > Controls. Button controls remain available.
- Show the ultimate technique and maximum-power readiness in Skill List.
- Align the native Team Battle stage reel and honor an explicitly selected installation data folder during setup validation.
- Upgrade unmodified bundled presentation scripts while preserving customized scripts and saved settings.

- Update the online simulation family to sim4 for the Tag Team effect changes. All players in a room need a compatible R2 build.

- Show localized update highlights beside Restart now throughout menus, excluding battles and character selection.

<!-- bt4-update:en
- Correct widescreen health-bar colors and HD texture stability.
- Reduce retained texture memory and queued GPU frames.
- Improve camera smoothing, lighting and Tag Team effects.
- Add stick rotation in clashes and maximum-power readiness.
- Show translated update highlights in menus before restarting.
-->
<!-- bt4-update:es
- Corrige los colores de las barras de vida en panorámica y la estabilidad de las texturas HD.
- Reduce la memoria retenida por texturas y los fotogramas pendientes de la GPU.
- Mejora el suavizado de cámara, la iluminación y los efectos de Tag Team.
- Añade giro de palanca en los choques e indicador de máximo poder.
- Muestra las mejoras de las actualizaciones en los menús antes de reiniciar.
-->
<!-- bt4-update:pt
- Corrige as cores das barras de vida em tela panorâmica e a estabilidade das texturas HD.
- Reduz a memória retida por texturas e os quadros pendentes da GPU.
- Melhora a suavização da câmera, a iluminação e os efeitos de Tag Team.
- Adiciona rotação do analógico nos confrontos e indicador de poder máximo.
- Mostra as novidades das atualizações nos menus antes de reiniciar.
-->

# 0.1.39.5 R1

- Integrate upstream 0.1.39.5 Skill List changes while retaining BT4 and Tag Team presentation mappings.
- Add F1 > Updates with manual checks, retry, download progress and a confirmed restart from the offline main menu.
- Read ADX version 3 and 4 loop points for combat music, restore the predictor at loop boundaries and correct shared music timing metadata.
- Skip Lua presentation work during rollback resimulation and discarded display frames.
- Add optional right-stick enemy targeting and a local special-move camera preference.
- Keep unrelated Tag Team fighters active during another pair's special-move preparation.
- Score both human players' correct button-clash answers independently.
- Restore scripted Parallel Quest setup and descriptions; load all BT4 roster chips in the remaining mission and ranking selectors.
- Center Modern HUD portraits with artwork-specific eye anchors and soften portrait borders.
- Fix the automatic GitHub download and installation flow for the existing DBZ BT4 HD v1.07 pack.
- Preserve installed language profiles, custom scripts, saves, setup ISO selection and signed update checks. The online simulation family advances to sim3; participants need compatible builds.

# 0.1.39.4 R1

- Integrate upstream 0.1.39.4 Lua presentation mods, animated matchmaking radar and widescreen message alignment.
- Include Modern HUD, Modern Camera, Modern Look, Skill List and two examples, disabled by default; deliver them through older BT4 updaters while preserving existing scripts.
- Adapt mod camera and fighter data to Tag Team targeting; keep free-camera priority and Hide HUD behavior.
- Add English, Spanish and Brazilian Portuguese controls for Mods and optional offline duel mechanics.
- Preserve BT4 language setup, HD textures, HUD colors, signed updates and native Windows, Linux and macOS packages.

# 0.1.39.3 R1.1

- Center installed-language choices and download optional packages directly from GitHub; setup only asks for the ISO.
- Fix Portuguese menu captions, restore high-resolution font rendering and keep localized lettering ahead of generic HD artwork.
- Recognize matching HD portraits across texture alpha modes while preserving palette and size checks.
- Align the Potara Shop scroll bar, restore the screen-position preview and correct full health-bar backing colors.
- Refresh the HUD editor preview and run Windows game and setup executables without requesting elevation.

# 0.1.39.3 R1

- Integrate upstream 0.1.39.3 widescreen menus, replay loading and screen reader support.
- Fix Portuguese selection and install its required English data automatically.
- Add Brazilian Portuguese installer text and keep the optional HD pack checkbox visible.
- Download public language and texture packs without GitHub sign-in.

# 0.1.39.2 R9

- Install Brazilian Portuguese through setup and select it from the native game language menu, using the English data profile.
- Download the optional HD texture pack (3.69 GB) with progress and archive verification.
- Isolate Portuguese text and textures from the Spanish and English installations; no command scripts or junctions are needed.
- Keep language packs and HD textures in their dedicated releases, separate from signed game updates.
- Rebuild the Windows RTC library from locked upstream sources and verify its build receipt during packaging.

# 0.1.39.2 R8 Hotfix

- Restore the One on One / native BT3 Team Battle selector in Quick Match and route both modes through the standard online lobby queues.

# 0.1.39.2 R8

- Separate Tag Team Quick Match (2 vs 2) from custom rooms, with 2 vs 2, 5 vs 5 and six-player Free for All presets.
- Restore configurable duel creation and use a four-frame rollback limit for Quick Match.
- Add an online-menu fighter count refreshed every five minutes.
- Expand native message panels without stretching their decorations; align menu groups and enlarge ultrawide labels.
- Synchronize Free for All rules, targeting and winner selection through the participant-hosted room protocol.
- Reset Tag Team input admission when a same-room quick-match roster fills, so the four-player match accepts its first synchronized frames.

# 0.1.39.2 R7 Hotfix

- Load all 250 BT4 portrait sheets in tournament, Hero and Time Nest selectors, including alternate forms.
- Restore BT4 menu music IDs, tournament fanfare and mode-specific Time Nest tracks.
- Preserve panoramic artwork proportions, align costume captions with their panels and hide fighter portraits during stage selection.
- Restore the full spectator controls: free camera, fighter tracking, fight overview, target, speed, zoom and reset.
- Restore keyboard and controller navigation with complete English, Spanish and Brazilian Portuguese labels.
- Keep camera motion outside rollback state; route camera controls before local input is recorded or transmitted.

# 0.1.39.2 R7

- Bundle nested macOS library dependencies, including Brotli, and reject packages with missing or external libraries.
- Expand menus and HUD across the full panoramic viewport, including character, costume, stage, settings and Dragon Wisdom screens.
- Align F1 help with the full-width layout and recognize ordered patch-revision updater tags.
- Align costume captions and Tag Team HUD editor widgets at ultrawide aspect ratios; hide selection portraits on stage previews.
- Expose the local free camera in every battle mode with English, Spanish and Brazilian Portuguese controls.
- Dismiss the Start pause menu immediately when toggling HUD visibility; Start opens it again.

# 0.1.39.2 R6

- Move room discovery and matchmaking to private Supabase signaling.
- Host Tag Team input coordination on the room owner through direct peer channels.
- Negotiate voice directly between participants, including manual-address sessions.
- Preserve room membership for voice across duel and tournament transitions.
- Pin Windows GitHub CLI packaging to its verified upstream archive; remove the deleted R26 bootstrap dependency.
- Retain R5 custom-content, music-tempo, rematch and renderer fixes.
