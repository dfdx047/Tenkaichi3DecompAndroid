# Dragon Rage 1.1.0

**Grande atualização para os três jogos nativos (Budokai Tenkaichi 3, 4 e 2) no Android arm64.**
Instala por cima da 1.0.2, 1.0.1 e 1.0.0 sem desinstalar: todos os saves, ajustes, controles e jogos importados continuam intactos.

Você precisa da sua própria imagem de disco (`.iso`) de cada jogo:
- **Budokai Tenkaichi 3**: disco americano, `SLUS-21678`.
- **Budokai Tenkaichi 4**: mod da Team BT4, **Beta 14 Rev2**, em **inglês ou espanhol** (`SLUS-219.78`).
- **Budokai Tenkaichi 2**: disco americano, `SLUS-21441`.

## Nova Tela de Seleção & Experiência da Launcher
- **Nova tela de seleção animada com cortes diagonais/transversais**, adaptada para **horizontal e vertical**, com artes em alta definição (Goku SSJ no BT3, Goku UI no BT4, Trunks do Futuro no BT2) e abertura com a **Esfera do Dragão de 4 Estrelas girando 360°**.
  - O padrão usa o corte diagonal interativo leve (**V3**), com **V1 (Cascata Anime)** e **V2 (Cards → Corte Diagonal)** surgindo como **eventos raros** (também selecionáveis manualmente em Ajustes).
- **Música ambiente minimalista e efeitos sonoros sutis por jogo**: trilha própria para Seleção, BT3, BT4 (aura Instinto Superior) e BT2 (clima clássico Trunks/anos 2000) com crossfade suave, efeitos leves de baixa latência, controle de volume/mudo independente e pausa automática ao entrar no jogo.
- **Suporte total e completo a controles físicos em toda a launcher** (todas as telas, abas, diálogos e submenus de BT3, BT4 e BT2):
  - **D-Pad e Analógico Esquerdo** (com zona morta ajustável e repetição suave), **L1/R1** para trocar abas, **START** para abrir o jogo direto, **SELECT** para trocar de jogo, opção **Padrão (A/✕)** ou **Nintendo (B)** e barra minimalista de dicas de botões.
  - Modos **Automático**, **Só Toque** ou **Só Controle** configuráveis em Controles, Ajustes ou no atalho rápido no topo da tela inicial.

## Novo Menu Lateral Compacto In-Game (`START + SELECT` / Voltar)
- Menu lateral minimalista com o tema de cada jogo (**BT3, BT4 e BT2**), sem cobrir a tela inteira durante a luta.
- **`START + SELECT` corrigido**: agora abre e fecha sempre o novo menu lateral compacto nos 3 jogos (o gatilho do menu ImGui antigo foi removido no Android).
- Expandido com todas as configurações da launcher, legendas explicativas e selo **`Reiniciar`** (PT/EN/ES) nas opções que só valem ao reabrir o jogo.
- **ZeroFG (geração de quadros 2x / 3x / 4x offline)** agora implementado e controlável pelo menu in-game nos **3 jogos (BT3, BT4 e BT2)**.
- **Desbloquear Tudo** acessível direto pelo menu lateral in-game nos 3 jogos.

## Controle Físico (Multiplayer Local P1 e P2) + Hotkeys
- Remapeamento completo de controle físico para **Player 1 e Player 2** (e P3/P4 no Tag Team do BT3/BT4) em **BT3, BT4 e BT2**, com nomes exatos das ações de PS2 adaptados para as diferenças do BT2, presets **PS2/Xbox** e **Nintendo**, zona morta, vibração e aplicação **em tempo real** sem reiniciar.
- **Multiplayer local 2P nativo no BT2**: conectar um segundo controle Bluetooth/USB ativa automaticamente a Porta 2 do DualShock 2.
- **Hotkeys determinísticas**: atalhos opcionais de botão único para Menu Lateral, Contador de FPS, Acelerar Jogo (offline), Ocultar/Mostrar Toque e Sair Rápido (2 toques).

## Desempenho & Otimização para Aparelhos Fracos (30 FPS Estáveis)
- **Perfil automático por nível de GPU na primeira abertura** + presets rápidos em 1 toque (**Auto / Ultra Leve / Equilibrado / Qualidade**) nos 3 jogos, garantindo **30 FPS estáveis** de fábrica mesmo em aparelhos de entrada (validado em luta 3D real no Xiaomi Mi A3 / Adreno 610).
- **Frame Skip ("Pular quadros") removido** da launcher e dos menus in-game (forçado desligado nos 3 motores para eliminar engasgos e atraso de comandos).
- **Resoluções internas `0.5x` e `0.75x`** adicionadas no BT3, BT4 e BT2 para GPUs mais simples.
- **Cache de pipelines Vulkan em disco** (`vk_pipelines.*.bin`) ativado no BT3 e BT4, reduzindo drasticamente travadas de compilação de shaders e tempo de abertura.
- **Otimização de render passes TBDR (Mali/Adreno)** no BT3, BT4 e BT2 + **evicção LRU no cache de texturas** no BT3 e BT4.
- **Aceleração de CPU/VIF/IPU no BT2**: acesso direto à RAM + `memcpy` nativo no código gerado, cópia completa de quadwords V4-32 no VIF1 e decodificação IPU 2,4× mais rápida (**-14% a -20%** de tempo de CPU por quadro medido no Mi A3).
- **Proteção contra driver de vídeo custom com crash**: se um driver personalizado fechar o jogo antes do frame 0, ele é desativado automaticamente na próxima abertura com aviso.

## Correções, Modos Novos & Online (integração completa da 1.0.2-Regulus)
- **Z Warriors no BT3 (Editor + Z Warriors Online)**: crie, personalize, pinte e jogue online com guerreiros customizados, com nova tela de nome do Shin animada (teclado por toque e teclado do celular), salvamento corrigido para mods como Granola Mod e navegação por controle/toque.
- **Nova Seleção de Mapas Scouter no BT3** (1 contra 1 e Luta em Equipe): abertura animada, coluna giratória, rastreador que trava no alvo e lista de músicas no Quadrado.
- **Novo Menu do Tag Team no BT3 + 2v2 na Partida Rápida**: arena animada, Goku em filme, placas inclinadas, música *CAUTION!*, acesso direto no menu principal do BT3 e fila 2 contra 2 no Dragon Net.
- **Dragon Net atualizado**: animações novas da tela do Raditz, nova página de perfil (Quadrado abre ranking completo), timeout de 30s no BT3 para rival pareado que não responde e pareamento regional (perto primeiro).
- **BT4 Online & Seleção de Personagens renovados**: novo visual da seleção com retratos grandes, fumaça na entrada, equipe agrupada em profundidade e câmera mais próxima; medalha compacta no canto superior direito, radar na Partida Rápida, 10 conquistas no perfil, correção de desconexão na revanche e ranqueada dessincronizada sem perda de pontos.
- **BT2 atualizado com o BT2-Recomp (f04a804) + 21 patches do paraLLEl-GS + correção do BT2 Online**:
  - **BT2 Online corrigido (`d8325913`)**: a partida começa direto na tela de Duelo sincronizada nos dois aparelhos (sem travar no menu), com visão individual de cada jogador.
  - **Novas opções do BT2 no menu lateral compacto**: volume separado para **Vozes**, **Segundo controle** (1 controle no P2 + toque no P1 ou 2 controles), **Choque de poderes por botões** (Quadrado/X), **Carregamento rápido**, **Começo rápido**, **Imagem mais cedo** (menor latência), **Contorno HD** e **Desfoque de distância leve**.
  - Inicia direto da ISO sem precisar gerar arquivos auxiliares de partida, com filmes usando IDCT inteira fiel ao PCSX2.
- **Gerenciador de Mods 2 + Mods em Lua** no BT3 (`Mods → Scripts`) com exemplos inclusos e modo Foto/Captura.
- **Logs & Estabilidade**: rolagem completa nas telas de erro/crash, exportação de log corrigida (não gera mais arquivo vazio recusado pelo Discord) e toque nos menus do BT3 funcionando mesmo com os controles virtuais ocultos.
- **Workflows de build corrigidos (`android.yml` / `android-beta.yml`)**: build de release separado do `-PsideBySide` (mantendo o pacote oficial `com.dfdx047.dragonrage`) e verificação obrigatória dos **3 motores** (`libbt3.so`, `libbt4dec.so`, `libbt2.so`) antes de gerar qualquer draft release.
