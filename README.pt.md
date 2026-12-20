<p align="center">
  <img src="android/art/banner.png" alt="Dragon Rage" width="100%">
</p>

<p align="center">
  <b>Dragon Ball Z: Budokai Tenkaichi 3, 4 e 2, rodando nativamente no Android.</b><br>
  Um port para Android do <a href="https://github.com/z3xox/Tenkaichi3Decomp">Tenkaichi3Decomp</a>, o port nativo para PC feito sobre a decompilação do BT3.
</p>

<p align="center">
  <a href="README.md">English</a> · <b>Português</b> · <a href="README.es.md">Español</a>
</p>

<p align="center">
  <a href="../../releases"><img alt="Release" src="https://img.shields.io/github/v/release/dfdx047/Tenkaichi3DecompAndroid?label=release&color=ff8a1f"></a>
  <a href="../../releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/dfdx047/Tenkaichi3DecompAndroid/total?label=downloads&color=2eb85c"></a>
  <a href="../../actions/workflows/android.yml"><img alt="Android build" src="https://github.com/dfdx047/Tenkaichi3DecompAndroid/actions/workflows/android.yml/badge.svg"></a>
  <img alt="Platform" src="https://img.shields.io/badge/platform-Android%2010%2B%20·%20arm64-1e4fa8">
  <a href="https://discord.gg/6XXxT547Qx"><img alt="Discord" src="https://img.shields.io/badge/Discord-join-5865F2?logo=discord&logoColor=white"></a>
  <a href="https://www.youtube.com/@DFDX47"><img alt="YouTube" src="https://img.shields.io/badge/YouTube-@DFDX47-ff0000?logo=youtube&logoColor=white"></a>
  <a href="https://ko-fi.com/dfdx047"><img alt="Ko-fi" src="https://img.shields.io/badge/Ko--fi-support-29abe0?logo=kofi&logoColor=white"></a>
</p>

---

> [!IMPORTANT]
> **Status (1.2.0): três jogos Dragon Ball Z Budokai Tenkaichi nativos em um único app Android arm64.**
> Traz **extrator nativo ARM64 NEON + Hardware CRC32** para texturas HD em **`.rar` (RAR4/RAR5), `.zip` e `.zip.001 + .002`** com retomada automática, validação final e botão **Apagar todas as texturas**, **medidor de desempenho/FPS unificado, personalizável, arrastável e sincronizado com o tema da launcher (Padrão ou Material You)** nos 3 jogos, **status real dos servidores online + contagem global de jogadores** (BT3, BT4 e BT2), **CrossPlay PC ↔ Android**, novas **barras de vida (Original / Sparking! ZERO / BT3 Rebuild)**, **Seleção de Personagens Rebuild** e **Seleção de Mapas Cinema**, **aba Mods independente no BT4 + pasta [`lua_scripts/`](lua_scripts/) + conversor de música CRI ADX**, **ZeroFG v1.3 + Movimento Suave**, **aba Drivers com alerta de fallback** e **RetroAchievements**. Instala por cima da 1.1.x / 1.0.x / 0.9.0 / 0.8.x mantendo saves, ajustes e ISOs. Disponível em **Português, Inglês e Espanhol**. Veja o [CHANGELOG completo](CHANGELOG.pt.md).

Este repositório **não contém nenhum dado do jogo**. Você precisa da sua própria cópia de cada jogo em `.iso`: **BT3
americano (SLUS-21678)**, **BT2 americano (SLUS-21441)** e **o mod BT4 da Team BT4, Beta 14 Rev2 (SLUS-219.78), em inglês ou espanhol**. O app lê
o arquivo no seu aparelho; nada é baixado nem enviado.

## O que é

O port para PC não é um emulador: é o próprio código do jogo, decompilado e compilado para PC, com uma nova camada de
renderização, som e controles por baixo. O Dragon Rage leva isso para o Android, junto com o BT4 e o BT2 recompilados:

| Parte | Onde | Estado |
|---|---|---|
| **App launcher** (Kotlin, Jetpack Compose, Material 3; português, inglês e espanhol) | [`android/`](android) | ✅ Pronto (perfil automático por GPU + presets rápidos) |
| **Budokai Tenkaichi 3** (nativo arm64 `libbt3.so`) | `src/`, `include/`, `port/` | ✅ Dragon Net Online, Tag Team, mods Lua, ZeroFG |
| **Budokai Tenkaichi 4** (BT4decomp, [decompilação do NauTaro](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp) como `libbt4dec.so`) | `bt4/` | ✅ Seleção 3D, Dragon Net Online, ZeroFG |
| **Budokai Tenkaichi 2** (recompilado como `libbt2.so`) | `bt2/` | ✅ Vulkan Rápido + paraLLEl-GS, 2P local, Online 1P vs 2P, ZeroFG |

## Novidades da 1.1.0

<p align="center"><img src="docs/images/1.1/selector_landscape.jpg" alt="Nova tela de seleção diagonal do Dragon Rage 1.1.0 (horizontal)" width="96%"></p>

- **Nova Tela de Seleção Animada & Experiência da Launcher**:
  - Cortes diagonais interativos em **horizontal e vertical** com artes HD (Goku SSJ no BT3, Goku UI no BT4, Trunks do Futuro no BT2) e abertura 360° da **Esfera do Dragão de 4 Estrelas**. O corte diagonal interativo (**V3**) é o padrão, enquanto **V1 (Cascata Anime)** e **V2 (Cards → Corte Diagonal)** aparecem como **eventos raros** (também selecionáveis manualmente em Ajustes).
  - **Trilha sintetizada estilo Dragon Ball (Roland SC-55) por jogo + efeitos sonoros autênticos de DBZ**: tema próprio para a Seleção, BT3 (J-Rock de batalha PS2), BT4 (épico orquestral/synth Instinto Superior) e BT2 (Jazz-Rock Fusion clássico de 2006) com crossfade suave, mais efeitos de **Scouter**, **Z-Vanish (teleporte)**, **Z-Dash**, **faísca Super Saiyajin**, **Esfera do Dragão** e **ignição de Ki**, com controles independentes de volume/mudo e pausa automática ao iniciar o jogo.
  - **Suporte total a controles físicos em toda a launcher**: D-Pad e analógico esquerdo em todas as telas e diálogos, `L1/R1` para abas, `START` para jogar direto, `SELECT` para trocar de jogo, modos **Automático / Só Toque / Só Controle**, layout Padrão ou Nintendo e ícones de dica personalizáveis.

<p align="center">
  <img src="docs/images/1.1/ingame_drawer_bt3.jpg" alt="Novo menu lateral compacto do BT3 (Vídeo e Perfil Rápido)" width="49%">
  <img src="docs/images/1.1/ingame_drawer_bt3_perf.jpg" alt="Novo menu lateral compacto do BT3 (Desempenho e ZeroFG)" width="49%">
</p>

- **Novo Menu Lateral Minimalista In-Game (`START + SELECT` / Voltar)** nos 3 jogos: compacto, translúcido e com o tema de cada jogo (laranja no BT3, azul no BT4, verde Scouter no BT2), com opções em tempo real, selo **`Reiniciar`** onde necessário, perfis rápidos de GPU em 1 toque (*Auto / Ultra Leve / Equilibrado / Qualidade*), **ZeroFG (geração de quadros 2x / 3x / 4x offline)** e **Desbloquear Tudo** direto no menu.
- **Controle Físico (Multiplayer Local P1 e P2) + Hotkeys** nos **3 jogos (BT3, BT4 e BT2)**: remapeamento completo para 2 controles simultâneos (e P3/P4 no Tag Team), presets PS2/Xbox e Nintendo, zona morta, legendas adaptadas para o BT2, aplicação em tempo real sem reiniciar e atalhos determinísticos (Menu lateral, FPS, Acelerar offline, Mostrar/Ocultar Toque, Sair rápido).

<p align="center">
  <img src="docs/images/1.1/controls_gamepad.jpg" alt="Configurações de navegação por controle físico e áudio da launcher" width="49%">
  <img src="docs/images/1.1/ingame_drawer_bt2.jpg" alt="Novo menu lateral compacto do BT2 no tema verde Scouter" width="49%">
</p>

- **BT3 — Z Warriors, Seleção de Mapas Scouter, Tag Team & Mods Lua**:
  - **Z Warriors (Editor + Z Warriors Online)**: crie, pinte e jogue online com guerreiros customizados, com nova tela animada de nome do Shin (toque + teclado do celular) e salvamento corrigido para mods como o Granola Mod.
  - **Nova Seleção de Mapas Scouter** (1v1 e Luta em Equipe): abertura animada, coluna giratória, rastreador com trava no alvo e lista de músicas no Quadrado.
  - **Novo Menu do Tag Team + 2v2 na Partida Rápida**: acesso direto no menu principal do BT3, arena animada, Goku em filme, música *CAUTION!* e fila 2v2 no Dragon Net.
  - **Dragon Net atualizado**: animações novas do Raditz, nova página de perfil (Quadrado abre ranking completo), pareamento regional e timeout de 30s para rival sem resposta.
  - **Mod Manager 2 + Mods em Lua** (`Mods → Scripts`) seguros no online e modo Foto/Captura.
- **BT4 — Seleção de Personagens & Online renovados**: novo visual da seleção 3D com retratos grandes, fumaça na entrada, equipe agrupada em profundidade e câmera mais próxima; medalha compacta no canto superior direito, radar na Partida Rápida, 10 conquistas no perfil, correção de desconexão na revanche e ranqueada dessincronizada sem perda de pontos.
- **BT2 — Motor `BT2-Recomp` (`f04a804`) + 21 patches do `paraLLEl-GS` + BT2 Online corrigido**:
  - **BT2 Online sincronizado**: a partida começa direto na tela de Duelo nos dois aparelhos juntos (sem travar no menu).
  - **8 novas opções integradas ao menu do BT2**: volume de **Vozes**, **Segundo controle**, **Choque de poderes por botões** (Quadrado/X), **Carregamento rápido**, **Começo rápido**, **Imagem mais cedo**, **Contorno HD** e **Desfoque de distância leve**.
  - **Aceleração de CPU/VIF/IPU**: acesso direto à RAM + `memcpy` nativo, VIF1 V4-32 inteiro e IPU 2,4× mais rápido.
- **Otimização real para aparelhos de entrada (30 FPS estáveis)**: perfil automático por nível de GPU na primeira execução, resoluções **`0.5x` e `0.75x`**, **Frame Skip removido** (menos engasgos e menor latência), **cache de pipelines Vulkan em disco** no BT3 e BT4, **redução de render passes TBDR** (-52% no Mi A3), **evicção LRU de texturas**, reversão automática de driver custom com crash, rolagem nas telas de log e exportação de log corrigida para o Discord.

Todas as mudanças detalhadas nas 3 línguas: [`CHANGELOG.pt.md`](CHANGELOG.pt.md) · [`CHANGELOG.md`](CHANGELOG.md) · [`CHANGELOG.es.md`](CHANGELOG.es.md).

## Novidades da 1.0.2

- **Budokai Tenkaichi 4 com o BT4decomp**: o card do BT4 abre o [BT4decomp](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp), a decompilação do mod da Team BT4
  feita pelo **NauTaro** sobre o Tenkaichi3Decomp, com o port Android do Dragon Rage. Ele substitui o motor anterior (o mod
  recompilado com o renderizador do ARMSX2).
- **Beta 14 Rev2 em inglês ou espanhol**. A importação copia os arquivos do jogo (uns 5,7 GB) e confere cada um; depois a
  ISO pode ser apagada. Quem já tinha o BT4 na 1.0.0 ou 1.0.1 importa a ISO de novo (o formato mudou; os saves ficam).
- **Ajustes do BT4** iguais aos do BT3, com o movimento suave; saíram a proporção e os 60 fps do motor antigo.
- **Tag Team no BT4**: o Local Room (contra a CPU) funciona sem rede; o online depende do Dragon Net ser liberado para esta versão.
- BT3 e BT2 iguais aos da 1.0.1. Todas as mudanças: [`CHANGELOG.pt.md`](CHANGELOG.pt.md).

A **1.0.1** trouxe o Tag Team online estável (sala sem quedas, revanche só do anfitrião, menu pós-partida, lobby novo),
desempenho no BT3, no Tag e no BT2, e a tempestade do Full Power.

## Telas da Interface (1.1.0)

<p align="center">
  <img src="docs/images/1.1/launcher_bt3_home.jpg" alt="Tela inicial do BT3 com status ao vivo do Dragon Net" width="49%">
  <img src="docs/images/1.1/launcher_bt2_home.jpg" alt="Tela inicial do BT2 no tema verde Scouter" width="49%">
</p>

Um app, três jogos. Cada um tem a própria ISO, os próprios saves, texturas e ajustes. A 1.1.0 instala por cima da 1.0.x, 0.9.0 e
0.8.x, sem desinstalar: saves, ajustes, controles e jogos importados continuam.

### Toque Pro

<p align="center"><img src="docs/images/touch-pro/01-dynamic-stick.png" alt="O analógico dinâmico: nasce onde o polegar toca, e o centro acompanha o polegar" width="70%"></p>

O controle na tela refeito para jogar sem controle físico, principalmente no online. Em **Controles > Toque Pro**, com um guia
**Como funciona** dentro do app.

- **Perfis prontos**: Padrão, Online competitivo, Tranquilo e Clássico (0.9), mais o Canhoto, que espelha o layout.
- **Analógico dinâmico** (também Fixo e Flutuante), **zona morta**, **inclinação total** e **8 direções**.
- **Área de toque** em volta de cada botão, **arrastar entre todos os botões**, **toque alterna** para botões que você segura,
  **Meus perfis**, vibração.
- Vale no BT3, no Tag Team e no BT2. O layout que você já tinha salvo continua.

### Seleção de personagens nova

- Grade de lutadores, o lutador em 3D num pedestal e tela dividida em azul e vermelho, em todos os modos do BT3 e do Tag Team,
  offline e online.
- **Nova ou Clássica**: escolhida na primeira vez que você abre o BT3 na 1.0, e dá para trocar depois em Ajustes.

### Budokai Tenkaichi 2 só com a ISO

- **O motor vem dentro do app.** Não há mais pacote de motor para importar; se você tinha um, ele é apagado depois de um aviso.
- **A ISO fica onde está**: é lida no lugar, sem cópia. Só arquivos pequenos ficam na pasta do app.
- **ISO errada é recusada**, com uma mensagem que diz o que foi encontrado e em qual aba instalar.
- **Online Mode no menu do jogo**: crie uma sala, entre com um código ou use a partida rápida. Os dois aparelhos abrem direto na tela de Duelo sincronizada e chegam juntos à seleção de personagens.

Testado entre um RG Cube e um Retroid Pocket 5: duas lutas (11.100 e 5.700 quadros) a 100% e 30 imagens por segundo nos dois, nenhuma dessincronia. Quem sai da partida avisa o outro, que volta ao Online Mode.

### Dragon Net Online

- **Telas novas no lugar do Dragon Net Battle**: partida rápida por região, Classificatória, entrar por código ou endereço, perfil.
- **Lobbies para até oito**: dois lutadores, seis espectadores, regras na página do lobby, revanches e torneios.
- **Menos pedidos aos servidores**: nada em segundo plano, espera crescente quando o servidor recusa, e a mensagem "Servidor ocupado, tente mais tarde" em vez de uma falha sem explicação.
- A música aleatória não separa mais os dois jogadores numa partida.

Testado: lobby entre os dois aparelhos com ping de 10 a 14 ms e nenhum rollback; 55 lutas seguidas em 580 s por conexão direta, com nenhuma dessincronia. A Classificatória não foi testada até o fim e os espectadores precisam de um terceiro aparelho que não tínhamos: veja os [problemas conhecidos](#problemas-conhecidos).

**Para o online do BT3 funcionar corretamente, use a ISO do disco americano (SLUS-21678), sem modificações.** Uma ISO modificada ou de outra cópia pode não parear ou dessincronizar. O app avisa isso na tela Início.

### Tag Team Mod

- Até 10 lutadores, com os modos e o Tag Team Online do mod de tehmufti e dos contribuidores, adaptados para o celular.
- **Tag Team Online**: salas por código, fila **2 contra 2 na Partida Rápida** e espectadores; a sala inteira joga no ritmo do anfitrião.
- **Gráfico leve**: opcional, disponível direto na tela Início e no menu lateral.
- **Sempre disponível no menu principal do BT3**, com visual próprio (arena animada, Goku em filme e música *CAUTION!*).

Testado no Retroid Pocket 5: luta 5 contra 5 a 100% e cerca de 30 imagens por segundo. Os outros modos foram abertos, mas não jogados até o fim.

### Budokai Tenkaichi 4

- **Cenário distante corrigido**: as montanhas não saem mais em blocos de ruído colorido, e o desfoque de distância do jogo funciona.
- **Renderizador por aparelho**: aparelho fraco ou modo Lite usa o Dragon Rage; se o ARMSX2 ficar abaixo de 27 atualizações por segundo por 5 s numa luta, a próxima abertura usa o Dragon Rage. Sua escolha em Ajustes sempre vale.

### Correções a partir dos logs dos jogadores

Lemos 208 logs enviados por jogadores (485 execuções, 84 modelos de aparelho). Os 15 maiores problemas e o estado de cada um estão em [`docs/logs-1.0.md`](docs/logs-1.0.md).

<p align="center"><img src="docs/images/1.0/refused_pack.jpg" alt="Um pacote .7z recusado com uma mensagem clara" width="70%"></p>

- Menu font e letreiros não pedem mais dados do jogo que já estão na ISO.
- Sem aviso falso de pacote de textura com a pasta vazia.
- Um arquivo que falha ao ser lido: o jogo diz o motivo, tenta de novo e a luta continua.
- Disco modificado: tamanho negativo vira um aviso claro, não "sem memória".
- `.7z` e `.rar` são recusados com uma mensagem clara. Sem internet, verificar atualização não aparece mais como falha.
- O controle navega no launcher de novo, no RG Cube e no Retroid Pocket 5.

### Equipe e licenças no app

<p align="center"><img src="docs/images/1.0/about.jpg" alt="A tela Sobre, com a equipe e o botão Licenças" width="70%"></p>

## Números medidos: 1.1.0 (Aparelhos de Entrada) e linha de base 0.9 → 1.0

### Ganhos reais medidos na 1.1.0 — Xiaomi Mi A3 (Snapdragon 665 / Adreno 610, Nível Entrada)

Medido em aparelho real sem root (**Xiaomi Mi A3**, Adreno 610 — GPU de entrada) comparando antes e depois das otimizações da 1.1.0 (redução de render passes TBDR, cache de pipelines Vulkan em disco, evicção LRU de texturas, acesso direto à RAM + `memcpy` nativo + VIF1 V4-32 + IPU 2,4× no BT2 e perfil automático de GPU):

| Jogo e cenário (Mi A3 · Adreno 610) | Velocidade | Imagens/s | Tempo de driver / CPU | Render passes | Destaque da 1.1.0 |
|---|---|---|---|---|---|
| **BT3** — Luta 3D real (1x Vulkan, perfil Auto Entrada) | **100%** | **29,9 – 30,0 fps** | **2,26 ms → 0,95 ms** (-58% driver) | **57,4 → 27,7** (-52%) | 30 fps travados sem Frame Skip; 63 pipelines carregados do disco em **42 ms** |
| **BT3** — Menus + 6 mods Lua ativos (1x Vulkan) | **100%** | **60,1 fps** | **0,37 ms** (driver) | **1,0** | 0 cópias por quadro, 0 travadas de shader |
| **BT2** — Renderizador Vulkan Rápido (1x) | **100%** | **30,00 flips/s** (`60,01 fields/s`) | **21,0 ms → 18,0 ms** (-14% a -20% CPU) | **1,0** | 0 cópias, carregamento rápido a **151%** (`90,5 blanks/s`) |

> **Celular fraco ganha desempenho na 1.1.0?** **Sim!** Diferente da 1.0, a **1.1.0** trouxe cortes grandes de carga real na GPU e na CPU: metade dos render passes TBDR em luta no BT3/BT4/BT2, cache de pipelines Vulkan em disco no BT3 e BT4, resoluções internas `0.5x` e `0.75x`, evicção LRU no cache de texturas, perfil automático na primeira abertura e aceleração de CPU/VIF/IPU no BT2.

### Linha de base histórica (0.9.0 → 1.0 — RG Cube e Retroid Pocket 5)

Como medimos na linha de base 0.9 → 1.0: a mesma luta gravada, com as mesmas entradas, nos mesmos aparelhos. **RG Cube** é um Mali-G57 MC4. **Retroid Pocket 5** é um Adreno 650. **RG Cube limitado** é o mesmo Cube preso a um chip como o Mali-G52 MC1 (1 núcleo de GPU a 512 MHz, só 4 núcleos pequenos de CPU a 1,85 GHz).

<p align="center"><img src="docs/images/1.0/perf_speed_pt.svg" alt="Velocidade nas lutas: as tabelas abaixo têm os mesmos números" width="100%"></p>

**Budokai Tenkaichi 3** (0.9.0 → 1.0)

| Aparelho e perfil | Velocidade | Imagens/s | Trabalho por quadro (ms) | Desenho (ms) | Pior quadro (ms) | Passes | Cópias |
|---|---|---|---|---|---|---|---|
| RG Cube, 1x, Vulkan | 100% → 100% | 30,0 → 30,0 | 18,1 → 17,0 | 3,66 → 2,75 | 22,5 → 21,9 | 55,0 → 55,0 | 10,5 → 10,5 |
| Retroid Pocket 5, 2x, Vulkan | 100% → 100% | 30,7 → 30,7 | 13,8 → 13,4 | 3,77 → 3,05 | 42,8 → 11,5 | 45,4 → 45,4 | 3,7 → 3,7 |
| Retroid Pocket 5, 2x, OpenGL ES | 100% → 100% | 30,7 → 30,7 | 14,2 → 14,4 | | | | |
| RG Cube limitado, 1x | 100% → 100% | 19,3 → 18,5 | 30,9 → 31,0 | 6,89 → 7,21 | 64,1 → 83,2 | 48,5 → 49,4 | 6,6 → 7,4 |
| RG Cube limitado, 1x, Lite | 100% → 100% | 20,0 → 19,5 | 28,3 → 28,3 | 7,08 → 7,16 | | 47,9 → 46,4 | 6,5 → 6,9 |

Só na 1.0: RG Cube em OpenGL ES, 100%, 30,0 imagens/s, 18,6 ms. Retroid Pocket 5 com a CPU presa a 2 núcleos grandes e 4 pequenos, como um Snapdragon 480+ (a GPU fica inteira, porque esse aparelho não tem root): 100%, 30,7 imagens/s, 14,0 ms.

**Budokai Tenkaichi 4** (0.9.0 → 1.0)

| Aparelho e renderizador | Atualizações/s | Tempo do jogo por quadro (ms) | Desenho (ms) |
|---|---|---|---|
| RG Cube, ARMSX2 | 28,9 → 29,6 | 21,8 → 22,5 | |
| RG Cube, Dragon Rage | 29,7 → 29,8 | 21,7 → 21,4 | 8,53 → 7,05 |
| Retroid Pocket 5, ARMSX2 | 30,0 → 30,0 | 17,0 → 16,3 | |
| Retroid Pocket 5, Dragon Rage | 30,0 → 30,0 | 14,2 → 14,8 | 6,04 → 4,89 |
| RG Cube limitado, ARMSX2 | 10,3 → 9,9 | 61,9 → 70,5 | |
| RG Cube limitado, Dragon Rage | 12,2 → 11,8 | 55,5 → 60,2 | 5,04 → 5,36 |

Só na 1.0: OpenGL ES no renderizador Dragon Rage, RG Cube 29,6 e Retroid Pocket 5 30,0 atualizações/s. ARMSX2 a 60 fps no Retroid Pocket 5: 44 imagens/s com 34,7 atualizações/s (experimental, cai para 30 onde o aparelho não aguenta). Retroid Pocket 5 com a CPU limitada como acima: 30,0 atualizações/s nos dois renderizadores.

<p align="center"><img src="docs/images/1.0/perf_draw_pt.svg" alt="Tempo de desenho por quadro: as tabelas acima têm os mesmos números" width="100%"></p>

**Budokai Tenkaichi 2** (só na 1.0, já que antes ele pedia um pacote de motor à parte)

| Aparelho | Velocidade | Imagens/s | Quadro típico (ms) | Quadro mais lento (ms) | Travadas |
|---|---|---|---|---|---|
| RG Cube | 100% | 30 | 33,3 | 40,8 | 0 |
| Retroid Pocket 5 | 100% | 30 | 33,3 | 35,1 | 0 |
| Xiaomi Mi A3 (1.1.0) | 100% | 30,0 | 18,0 (CPU) | 19,6 | 0 |

### Problemas conhecidos

- **Tag Team Online**: o menu de modos do anfitrião, depois de "Pronto" na sala, aparece sem as letras (visto no Retroid Pocket 5, em português). Quem entra por código chega à luta.
- **BT3 no Retroid Pocket 5 a 2x**: 5 de 10 quadros da demonstração de abertura diferem da 0.9.0. Causa ainda não encontrada; no RG Cube são 0 de 11.
- **BT2 online**: não há relay no processo da luta, então quem só conecta por relay pode não conseguir jogar.
- **Dessincronia no Dragon Net**: há correções, mas o problema aparece em logs de várias versões e continua aberto.
- **Classificatória**: às vezes fica em "Carregando perfil..." quando o servidor não responde.
- **Quem só joga BT2** não recebe o aviso de atualização do app.
- O cartão do online no launcher ainda diz "Dragon Net Battle".
- **BT4 (BT4decomp)**: o Tag Team online depende do Dragon Net ser liberado para a 1.0.2; o Local Room funciona.
- **Ainda sem teste**: importação limpa do BT3 e do BT4 nesta versão, Classificatória até o fim, espectadores, Tag Team Online em todos os modos, modo contra o PC.

## O app

<table>
<tr><td><b>Início</b></td><td>Escolha sua ISO. O app confere se é a versão americana (as mesmas verificações SHA-1 da instalação do PC; uma imagem traduzida ou modificada também instala, com um aviso) e copia os dados do jogo na estrutura que o motor espera. O botão <b>Jogar</b>, um <b>atalho de Jogar</b> para a tela inicial, <b>como funciona o online</b> (e o que fazer quando não conecta) e links para YouTube, Discord, Ko-fi e GitHub.</td></tr>
<tr><td><b>Texturas</b></td><td>Importe um pacote de texturas em <code>.zip</code>, baixe um direto pelo app (de uma lista mantida em <a href="android/texture-packs.json"><code>android/texture-packs.json</code></a>, ou de qualquer link direto para um <code>.zip</code>), ou copie a pasta dele para <code>textures/</code>. Pacotes feitos para o PCSX2 (<code>.dds</code> / <code>.png</code>) funcionam do jeito que estão: os arquivos <code>.dds</code> são descompactados para as GPUs de celular, que não leem DXT.</td></tr>
<tr><td><b>Mods</b></td><td>Mods de substituição de arquivos em <code>.zip</code> (com ordem de prioridade), estágios extras (<code>.unk</code>) e músicas extras (<code>.adx</code>, ou <code>.mp3</code>: convertidas pelo jogo), com o nome exibido nos menus do jogo editável.</td></tr>
<tr><td><b>Controles</b></td><td>O controle na tela: o visual <b>Dragão</b> (novo padrão: botões redondos escuros com ícones dourados, letras nas cores do Xbox, uma Esfera do Dragão de três estrelas no analógico), o visual <b>Vidro</b> da 0.5 ou o controle <b>clássico</b> de console; um layout feito para este jogo que alterna <b>sozinho</b> entre menus e lutas (modo história incluído), letras de PlayStation, Xbox ou Nintendo, editor de layout, macros, opacidade, tamanho, vibração, um botão só nos confrontos; <b>Toque Pro</b>: analógico dinâmico, zona morta, área de toque, arrastar, toque alterna, perfis e um guia.</td></tr>
<tr><td><b>Cheats</b></td><td><i>Desbloquear tudo</i>: todos os personagens, estágios, músicas e itens, e Zeni no máximo (a função de debug que os desenvolvedores deixaram no jogo).</td></tr>
<tr><td><b>Drivers</b></td><td>Drivers Vulkan personalizados para GPUs Adreno (Snapdragon) via AdrenoTools: as versões mais recentes de <b>Mr. Purple</b>, <b>StevenMXZ</b> e <b>K11MCH1</b> baixadas e instaladas com um toque, um <code>.zip</code> dos seus arquivos, escolher, remover.</td></tr>
<tr><td><b>Depuração</b></td><td>Seu aparelho e sua GPU com o <b>nível</b> dela, as configurações recomendadas para ele, o <b>log de desempenho</b> da última sessão (velocidade nas lutas e nos menus, quadros por segundo; ligado por padrão, sem custo perceptível) e <i>Salvar log em Download</i> para relatar bugs.</td></tr>
<tr><td><b>Configurações</b></td><td>Renderizador (<b>Vulkan</b>, ou <b>OpenGL ES</b> para drivers em que o Vulkan falha), resolução interna de <b>0.5x a 8x</b> (incluindo <code>0.5x</code> e <code>0.75x</code> para celulares de entrada), filtro de tela (bilinear, nítido, FXAA, AMD FSR 1, Snapdragon GSR), formato da imagem, <b>orientação da tela</b>, <b>profundidade precisa</b>, <b>ZeroFG (2x/3x/4x offline)</b>, movimento suave (60 / 120 / 240), modo de apresentação, efeitos do PS2, volumes, <b>animação, áudio e navegação por controle da launcher</b>, idioma, tema, Material You e <b>seleção de personagens</b> (Nova ou Clássica).</td></tr>
<tr><td><b>No jogo</b></td><td>Novo <b>menu lateral compacto e minimalista</b> feito para dedos e controles, seguindo o tema de cada jogo (BT3, BT4 e BT2) e no seu idioma: Perfil Rápido, Vídeo, Desempenho (<b>ZeroFG</b>), Efeitos, Áudio, Interface/Mods Lua, Controles (Toque + Remapeamento P1/P2 + Hotkeys), <b>Desbloquear Tudo</b> e <b>Sair para o app</b>, com selo <code>Reiniciar</code> nas opções que precisam reabrir. Aberto pelo botão Voltar, <code>START + SELECT</code> ou botão MENU.</td></tr>
</table>

<p align="center"><img src="docs/images/v0.6-controls-pt.png" alt="Os controles na tela e o que cada um faz" width="90%"></p>

### Sua GPU, a 30 fps

Na primeira vez que abre com uma GPU conhecida, o app identifica o nível dela e já aplica o perfil ideal automaticamente (você também pode alternar em 1 toque entre **Auto / Ultra Leve / Equilibrado / Qualidade** na launcher ou dentro do jogo):

| Nível | GPUs (exemplos) | Configurações padrão (1.1.0) |
|---|---|---|
| Entrada | Mali-G31/G51/G52/G57, Mali-T, Adreno 3xx–5xx e 610/612, PowerVR GE/GM | `0.75x`–`1x` (`0.5x` disponível), Modo Lite, profundidade precisa desligada, brilho/desfoque desligados, cache Vulkan ativo (sem Frame Skip) |
| Fraca | Mali-G68/G71/G72, Adreno 613–620 e 702–712, Xclipse 530/540, PowerVR BXM | `1x`, profundidade precisa desligada, movimento suave desligado, desfoque de movimento desligado |
| Intermediária | Mali-G76/G77/G78/G610/G615, Adreno 630–644 e série 720, Maleoon | `1.5x`, profundidade precisa desligada, movimento suave desligado |
| Forte | Mali-G710/G715/G720/G725, Adreno 650–699 e série 730, Xclipse 920 | `2x`, ZeroFG 2x opcional |
| Topo de linha | Adreno 740 e mais novas (8 Gen 2, 8 Gen 3, 8 Elite), Immortalis, Mali-G925, Xclipse 940+ | `2x`, movimento suave 60 ou ZeroFG 2x/3x/4x |

### Instalação

Baixe o `DragonRage-<version>.apk` da [versão mais recente](../../releases/latest) e instale. Uma versão nova
instala por cima da antiga e mantém seus dados do jogo, configurações e saves; a 1.0.2 instala por cima da 1.0.x, da
0.9.0 e da 0.8.x, sem desinstalar. O app verifica o GitHub quando abre e oferece as versões novas com o changelog.

Para relatar um problema: *Depuração → Salvar log em Download*, depois envie o arquivo `DragonRage-log-….txt` (no [Discord](https://discord.gg/6XXxT547Qx), por exemplo).

Para compilar você mesmo:

```sh
sh port/tools/android_toolchain.sh   # LLVM 21, the NDK's sysroot, SDL3 (once)
python3 port/tools/android.py        # the engine -> android/app/src/main/jniLibs (and its fonts and pictures -> assets)
sh .github/bt4dec-engine.sh            # BT4 (BT4decomp): libbt4dec.so and libdatachannel.so from the draft release bt4dec-engine
                                       # (built from the branch bt4dec-proto with blank data tables: no game data)
python3 bt2/android/build.py         # BT2, from your own disc (only with its files on this PC; nothing goes to git)
cd android && ./gradlew assembleRelease   # needs JDK 17+ and the Android SDK (compileSdk 35)
```

A biblioteca do BT2 é feita a partir do programa do jogo: só vai dentro do APK compilado no seu PC, nunca para o git. O BT4decomp
não leva dados do jogo: as tabelas vêm em branco e são lidas da sua ISO na importação.

### Onde ficam os arquivos

Tudo fica em `Android/data/com.dfdx047.dragonrage/files/`, na **mesma estrutura que o port para PC usa ao lado do
executável**:

```
gamedata/            the disc's files (disc/SLUS_216.78, disc/BIN/, disc/DATA/ with the AFS archives, .installed)
gamedata/mods/       replaced files (rebuilt by the app from modlib/)
textures/            active texture packs (any depth)      textures_off/   packs switched off
stages/  songs/      extra stages and songs (maps.txt / songs.txt hold the menu names)
saves/               memory card
fonts/  tbo/ui/      the menu fonts and the online screens' pictures (copied from the app)
bt3_settings.txt     engine settings (name=number lines)
bt3_log.txt          the game's log of its last run
modlib/              the app's mod library
```

Chaves do Android em `bt3_settings.txt`: `dr_unlock_all`, `dr_renderer` (0 automático, 1 Vulkan, 2 OpenGL ES), `dr_orient`
(0 paisagem, 1 retrato, 2 automático), `dr_lang` (o idioma do menu dentro do jogo), `dr_gpu_tier` (o nível cujas
configurações foram sugeridas), `perf_log`, `frag_depth`. O controle na tela fica em `touch_controls.json`. Um arquivo
opcional `match_url.txt` (uma linha, `https://...`) aponta outro serviço de matchmaking.

## Roadmap

### Pronto
- [x] Launcher: instalação a partir da ISO com checksums, pacotes de texturas, mods, estágios e músicas extras, cheats,
      todas as configurações do motor, inglês / português / espanhol
- [x] Motor para arm64, carregado em qualquer ponto dos 4 GB baixos; o jogo inteiro em velocidade total em Snapdragon e
      Mali recentes
- [x] Toque: um controle feito para este jogo com layout automático de menu / luta, editor de layout, macros, três
      visuais (0.3–0.6)
- [x] Mali e GPUs fracas: Vulkan sem os recursos opcionais que faltam na Mali, shaders sem `discard`, render targets
      pequenos; renderizador OpenGL ES 3.2 com um anel de uniform buffers (0.5–0.6)
- [x] Modo online com códigos de sala e rollback, PC e Android juntos (0.4)
- [x] Pacotes de texturas HD (`.dds` descompactados na CPU), um limite de memória para o cache (0.5)
- [x] **0.6.0**: as novidades do port para PC (telas do Tenkaichi Budokai Online, fontes de menu e de batalha, painéis
      de lutadores nas laterais, profundidade precisa, sombras planas com stencil, músicas em MP3, Lutar de Novo no modo
      história), um novo menu dentro do jogo para toque, níveis de GPU com configurações recomendadas, download de
      drivers, página de Depuração, orientação, espanhol, o controle Dragão, o layout automático do modo história
      corrigido
- [x] **0.7.0**: a 0.1.36 do port de PC (online aceito de novo), aviso da situação do online no launcher, página
      Dragon Net Battle para toque, pacotes de textura guardados em ASTC, verificação de ISOs modificadas ou incompletas e um aviso explicando por que o
      jogo fechou
- [x] **0.7.1**: framebuffer fetch desligado de novo (blocos pretos e GPU travada em Mali-G52 com OpenGL ES), aviso
      ao escolher OpenGL ES numa Mali
- [x] **0.7.2**: pacotes de textura em ASTC desligados por padrão (experimental): as lutas voltam ao código de motor
      da 0.6.0
- [x] **0.7.3**: a 0.1.37 do port de PC (online aceito de novo, mensagens no início da partida, blending da Solar Flare,
      catálogos de texto)
- [x] **0.8.0**: **Dragon Net**: online com o port de Nintendo Switch (DBT-NX) num serviço próprio (salas, partida
      rápida, Classificatória com Elo, chat geral, jogadores online), sem depender das versões do port de PC; nova tela
      Dragon Net Battle; online contra PC mantido como opção (`port/dragonnet`, `docs/DRAGON_NET.md`)
- [x] **0.8.1**: Dragon Net em três servidores (um reserva e a Classificatória à parte), menos pedidos a eles
- [x] **0.9.0**: a 0.1.38.7 do port de PC; Budokai Tenkaichi 4 com o renderizador do ARMSX2 por padrão (shaders
      compilados de antemão), lutas a 60 fps (experimental, volta para 30 onde o aparelho não aguenta); o online pausa
      no HTTP 429 e avisa que o servidor está ocupado; o controle clássico cabe em telas quadradas; medida num RG Cube
      e num Retroid Pocket 5 (`docs/release-0.9.0.md`)
- [x] **1.0.0**: Toque Pro; a seleção de personagens nova (Nova ou Clássica); BT2 só com a ISO e BT2 online; Dragon Net
      Online com lobbies, espectadores e Classificatória (PC 0.1.39); Tag Team Mod como opção, com Tag Team Online; instala
      por cima da 0.9.0 e da 0.8.x; cenário distante do BT4 corrigido e renderizador por aparelho; correções a partir de 208 logs de
      jogadores; menos pedidos aos servidores; equipe e licenças no app; mapa de mudanças em `docs/changes/`
      (`docs/release-1.0.md`)
- [x] **1.0.1**: Tag Team online estável (sala sem quedas, revanche só do anfitrião, menu pós-partida, lobby novo);
      desempenho no BT3, no Tag e no BT2; tempestade do Full Power; menos pedidos ao Dragon Net
- [x] **1.0.2**: Budokai Tenkaichi 4 com o BT4decomp (NauTaro), Beta 14 Rev2 em inglês ou espanhol, importação conferida
      arquivo por arquivo, ajustes do BT3 no BT4
- [x] **1.1.0**: nova tela de seleção diagonal animada (V3 padrão + V1/V2 raras), trilha sintetizada DBZ (Roland SC-55) e efeitos sonoros de Scouter/Z-Vanish/Ki por jogo, suporte completo a controles físicos em toda a launcher, menu lateral compacto in-game (`START + SELECT`), ZeroFG (2x/3x/4x) e Desbloquear Tudo nos 3 jogos, remapeamento P1/P2 + hotkeys, Z Warriors + Z Warriors Online, seleção de mapas Scouter, Tag Team renovado + 2v2, BT4 Seleção/Online renovados, BT2 atualizado (`BT2-Recomp f04a804` + 21 patches `paraLLEl-GS` + BT2 Online sincronizado), otimizações para celulares fracos (30 fps no Mi A3, TBDR, cache Vulkan em disco, `0.5x/0.75x`, LRU, sem Frame Skip)

### Próximos passos
- [ ] Mais GPUs medidas para os níveis (mande seu log!)
- [ ] Imagem: filtragem anisotrópica, SMAA, mais pós-processamento
- [ ] Pausar o jogo enquanto o app estiver em segundo plano

## Estrutura do repositório

| Caminho | Conteúdo |
|---|---|
| `android/` | **Dragon Rage**, o app Android (projeto Gradle) |
| `src/`, `include/` | O código do jogo, vindo da decompilação; as mudanças do PC ficam dentro de `#ifdef PORT` |
| `port/` | O port para PC: camada de plataforma, renderizador, som, controles, ferramentas de build |
| `bt2/` | O Budokai Tenkaichi 2 recompilado: runtime, plugin online, build para Android |
| `port/bt4/` | O motor anterior do Budokai Tenkaichi 4 (até a 1.0.1): ganchos, shim e build. O BT4decomp fica na branch `bt4dec-proto` |
| `docs/` | Notas sobre o jogo e sobre o port para PC; [`docs/changes/`](docs/changes) é o mapa do que mudou, por área e por arquivo |

## Equipe e créditos

- **[Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp)**, de **z3xox** e colaboradores: o port nativo de PC
  em que isto se baseia, e a decompilação por baixo dele.
- **Dragon Rage** (app Android e port): [dfdx047](https://github.com/dfdx047) ·
  [YouTube](https://www.youtube.com/@DFDX47) · [Discord](https://discord.gg/6XXxT547Qx) · [Ko-fi](https://ko-fi.com/dfdx047)
- **Regulus CiberSec**: BT2 Recomp no Android, Dragon Net Online, Tag Team no Android e online, a seleção de personagens
  nova, espectadores e lobbies.
- **Androidxxt01**, **jllacchua**, **victorgonl**: contribuições ao port de PC e ao app.
- **tehmufti e os colaboradores do Tag Team Mod**: o Tag Team Mod.
- **Team BT4**: o mod Budokai Tenkaichi 4.
- **[NauTaro](https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp)**: o BT4decomp, a decompilação do mod BT4 que roda no card do BT4.
- Arte: **MarshallPunk** (o locutor), **pluantoine** (os botões, CC BY 4.0).
- Drivers de GPU de [Mr. Purple](https://github.com/MrPurple666/purple-turnip), [StevenMXZ](https://github.com/StevenMXZ/Adreno-Tools-Drivers)
  e [K11MCH1](https://github.com/K11MCH1/AdrenoToolsDrivers), carregados com [libadrenotools](https://github.com/bylaws/libadrenotools) (BSD-2-Clause).
- [AMD FidelityFX Super Resolution 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR) (MIT),
  [Snapdragon Game Super Resolution](https://github.com/SnapdragonStudios/snapdragon-gsr) (BSD-3-Clause), [SDL3](https://libsdl.org) (zlib), [Apache Commons Compress](https://commons.apache.org/proper/commons-compress/) (Apache-2.0),
  [Dear ImGui](https://github.com/ocornut/imgui) (MIT), as fontes em `port/third_party/fonts` (cada uma com sua licença).
- Feito com a ajuda de IA.

## Licença

O código próprio do port para PC (`port/`, exceto `port/third_party/`) está sob a [GNU Affero General Public License,
versão 3](LICENSE) a partir do commit `06e4671` do port para PC (2026-10-14); o código anterior a ele continua disponível
sob a [licença MIT](LICENSE-MIT). O Dragon Rage é construído sobre esse código, então o app como um todo é distribuído
sob a AGPL-3.0, com o código-fonte completo aqui; os arquivos próprios do app Android (`android/`) também são oferecidos
sob MIT. As bibliotecas em `port/third_party/` e os shaders de FSR / GSR mantêm suas próprias licenças (nos arquivos ao
lado deles). O código do jogo em `src/` e `include/` vem da decompilação e pertence aos detentores dos direitos do jogo.

## Aviso legal

Este projeto não tem vínculo com os desenvolvedores, publicadoras ou detentores dos direitos do jogo, nem é endossado
por eles. Ele existe para preservação, estudo e interoperabilidade, e não distribui nenhum asset do jogo. Dragon Ball e
todos os nomes relacionados pertencem aos seus donos. Você precisa da sua própria cópia do jogo, obtida legalmente.
