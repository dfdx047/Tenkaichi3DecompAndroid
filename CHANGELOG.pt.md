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
