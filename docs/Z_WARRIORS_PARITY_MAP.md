# Mapa de Paridade 100% — *Z Warriors* → DragonRage Studio

Auditoria exaustiva baseada diretamente no código-fonte de:
- `port/src/plat_mods.c` (`WarriorSpec`, `warrior_build`, `warrior_lab_apply`, `mod.txt` — **BT3 / BTBR**)
- `bt4/port/src/plat_mods.c` (`WarriorSpec`, `warrior_build`, `warrior_fusion_of`, `warrior_lab_apply` — **BT4**)
- `src/menu/port_zw.c` e `bt4/src/menu/port_zw.c` (`kRowsWarrior`, `kRowsParts`, `kRowsMoves`, `kRowsForms`)
- `bt4/port/src/gs/zw_recipe.c` (receitas, retratos, vozes `voices/slot_0..12`, `paint/*.bin`, `shapes/*.obj`)

---

## 1. Aba *WARRIOR* (`kRowsWarrior`) — Identidade, Aparência, Retratos & Trajes

| Opção no *Z Warriors* | Chave (`warrior.txt` / `mod.txt`) | Seção no DragonRage Studio | Status |
|---|---|---|---|
| Name | `name=` / `white=` | Base & Corpo → Identidade | [x] Adaptado e Validado |
| Title | `title=` / `yellow=` | Base & Corpo → Identidade | [x] Adaptado e Validado |
| Body (+ Costume `1..4`) | `body=<id>[, costume N]` | Base & Corpo → Identidade | [x] Adaptado e Validado |
| Body from Mods (`.pak`) | `studio_body_pak=` | Base & Corpo → Identidade / Importador 1-Clique | [x] Adaptado |
| Stance | `stance=` | Combate & Stats → Estilo & Stats | [x] Adaptado |
| Custom Pose (ossos) | `pose=` | Compatibilidade Bidirecional (`preservedWarriorLines`) + Preview Pose | [x] Adaptado e Validado |
| Voice | `voice=` (+ `.wav`/`.ogg`) | Aba Vozes | [x] Adaptado |
| Portrait (Render grande) | `render=` / `portrait_src.png` / Captura 3D | Base & Corpo → Identidade | [x] Adaptado e Validado |
| Small Portrait (Chip) | `chip=` (`mod.txt`) / `portrait_custom.bin` | Base & Corpo → Identidade (auto-gerado + preservado) | [x] Adaptado |
| Health Bar Face (HUD) | `hud=` / `hud_photo.raw` | Base & Corpo → Identidade | [x] Adaptado e Validado |
| Costumes / Looks Alternativos | `damaged=`, `look2=`, `look3=`, `look4=` | Base & Corpo → Identidade | [x] Adaptado e Validado |
| Battle Damage | `damage=` (`0=own, 1=scuffed, 2=torn, 3=clean`) | Base & Corpo → Identidade | [x] Adaptado e Validado |

---

## 2. Aba *PARTS* (`kRowsParts`) — Peças 3D, Camadas Extras, Proporções & Iluminação

| Opção no *Z Warriors* | Chave (`warrior.txt`) | Seção no DragonRage Studio | Status |
|---|---|---|---|
| Whole Head (macro) | `hair=`, `head=`, `face=` | Base & Corpo → Peças (12) | [x] Adaptado e Validado |
| Whole Outfit (macro) | `chest=`, `waist=`, `upperarms=`, `forearms=`, `hands=`, `hips=`, `shins=`, `feet=` | Base & Corpo → Peças (12) | [x] Adaptado e Validado |
| Randomize / Reset All Parts | Todos os 12 slots | Base & Corpo → Peças (12) | [x] Adaptado e Validado |
| 12 Slots de Peças Individuais | `hair=`, `head=`, `face=`, `chest=`, `waist=`, `upperarms=`, `forearms=`, `hands=`, `hips=`, `shins=`, `feet=`, `accessories=` | Base & Corpo → Peças (12) | [x] Adaptado e Validado |
| 4 Camadas Extras (+ Tail/Cauda) | `extra1=`..`extra4=` (`slot,fighter[,costume]`) | Base & Corpo → Peças (12) | [x] Adaptado e Validado |
| Escala Geral do Corpo | `bodyscale=` (`50..250%`) | Base & Corpo → Proporções | [x] Adaptado |
| 7 Sliders de Proporção | `headsize=`, `hairsize=`, `torsobuild=`, `armbuild=`, `legbuild=`, `handsize=`, `footsize=` (`50..180%`) | Base & Corpo → Proporções | [x] Adaptado e Validado |
| Pintura Rápida 3D + Cores por Zona | `studio_hair_rgb=`, `studio_outfit_rgb=`, `studio_accent_rgb=`, `colour=` | Base & Corpo → Cores & Luz (+ preservação `colour=`) | [x] Adaptado e Validado |
| Borrowed Shading (Sombreamento) | `shadefrom=` | Base & Corpo → Cores & Luz | [x] Adaptado e Validado |
| Super Saiyan Glow (Luz Dinâmica) | `dynamic=` (`0=auto, 1=on, 2=off`) | Base & Corpo → Cores & Luz | [x] Adaptado e Validado |
| Sculpt / Paint Textures / BT4 Shapes | `edit=`, `shade_tex=`, `shape1..3=` | Compatibilidade Bidirecional (`preservedWarriorLines`, sem perda) | [x] Adaptado e Validado |

---

## 3. Aba *MOVES* (`kRowsMoves`) — Combate, Atributos/Stats, Animações & *Technique Lab*

| Opção no *Z Warriors* | Chave (`warrior.txt` / `mod.txt`) | Seção no DragonRage Studio | Status |
|---|---|---|---|
| Melee Moves | `moves=` | Combate & Stats → Estilo & Stats | [x] Adaptado |
| Finishers | `finishers=` | Combate & Stats → Estilo & Stats | [x] Adaptado |
| Stats (HP/Atk/Def/Ki/DP/AI) | `style=` | Combate & Stats → Estilo & Stats | [x] Adaptado |
| Z-Items / Potaras Permanentes (4 slots) | `items=a,b,c,d` (`mod.txt`) | Combate & Stats → Estilo & Stats | [x] Adaptado e Validado |
| Ki Blasts (Projéteis básicos) | `effects=` | Combate & Stats → Estilo & Stats | [x] Adaptado e Validado |
| Aura Source & Aura Color | `aurafrom=`, `aura=` | Base & Corpo → Cores & Luz | [x] Adaptado e Validado |
| 8 Categorias de Animação | `anim_move=`, `anim_charge=`, `anim_ki=`, `anim_grab=`, `anim_guard=`, `anim_intro=`, `anim_victory=`, `anim_taunt=` (+ `anim_melee=`) | Combate & Stats → Animações (8) | [x] Adaptado e Validado |
| Blast 1 (1 & 2) — Técnica, Nome, Visual, Cor | `blast1_1=`, `blast1_2=`, `blast1_1name=`, `blast1_2name=`, `blast1_1fx=`, `blast1_2fx=`, `blast1_1colour=`, `blast1_2colour=` | Poderes & Tech Lab → B1-1 / B1-2 | [x] Adaptado e Validado |
| **Technique Lab — Blast 1 (10 parâmetros)** | `lab_blast1_1=`, `lab_blast1_2=` (`0` Dano, `1` Blast Stocks, `3` Atk%, `4` Def%, `5` Ki/Vel%, `6` Blast%, `7` Duração%, `11` Max Power/Sparking, `13` Cura HP, `14` Delta Ki) | Poderes & Tech Lab → B1-1 / B1-2 | [x] Adaptado e Validado |
| Blast 2 (1 & 2) e Ultimate — Técnica, Nome, Efeitos, Cor, Câmera | `blast2_1=`, `blast2_2=`, `ultimate=`, `*name=`, `*fx=`, `*colour=`, `cam_blast2_1=`, `cam_blast2_2=`, `cam_ultimate_in=`, `cam_ultimate_loop=` | Poderes & Tech Lab → B2-1 / B2-2 / ULT | [x] Adaptado e Validado |
| **Technique Lab — Blast 2 & Ultimate (12 parâmetros)** | `lab_blast2_1=`, `lab_blast2_2=`, `lab_ultimate=` (`0` Dano, `1` Custo Ki, `2` Hits, `3` Disparos/Shots, `4` Tamanho%, `5` Velocidade, `6` Perseguição/Homing, `7` Duração%, `8` Empurrão/Push, `9` Carga%, `10` Recuo/Recoil, `11` Indefensável/Unblockable) | Poderes & Tech Lab → B2-1 / B2-2 / ULT | [x] Adaptado e Validado |
| Trava de Segurança de Gigantes | Validação `requiresGiant` | Poderes & Tech Lab (automática) | [x] Adaptado |

---

## 4. Aba *FORMS* (`kRowsForms`) — Transformações & Fusões

| Opção no *Z Warriors* | Chave (`warrior.txt`) | Seção no DragonRage Studio | Status |
|---|---|---|---|
| Transformações (4 slots: Alvo, Custo Ki/Stocks, Tipo) | `form1=`..`form4=` (`cost,kind,target` — `0` Power Up, `1` Base, `2` Oozaru, `3` Absorção, `4` Fusão Mecânica) | Combate & Stats → Formas & Fusões | [x] Adaptado e Validado |
| Fusões (3 slots: Resultado, Parceiro, Dança/Potara, Custo) | `fusion1=`..`fusion3=` (`cost,type,result,partner` — `1` Dança, `2` Potara) | Combate & Stats → Formas & Fusões | [x] Adaptado e Validado |

---

## 5. Compatibilidade Bidirecional & Gerenciamento de Mods

| Recurso | Implementação no DragonRage Studio | Status |
|---|---|---|
| Abrir e editar guerreiros já criados no *Z Warriors* (`warrior.txt` sem `studio.json`) | `StudioStorage.listCharacters()` + `parseWarriorTxt()` com preservação 100% de todas as chaves e linhas extras (`pose=`, `edit=`, `colour=`, `shade_tex=`, `shape*=`) | [x] Adaptado e Validado |
| Ativar / Desativar / Duplicar / Excluir em 1 toque | Aba Pacotes (`toggleCharacterEnabled`, `duplicateCharacter`, `deleteCharacter`) com sync atômico de `enabled.txt` e `roster.txt` | [x] Adaptado e Validado |
