# Hooks e Code Caves MIPS Pendentes — DBSBT: Versão Brasileira (Beta 5)

Data: 2026-12-24  
Base auditada: `SLBR_220.78` (vs `SLUS_216.78`) + `BOOT/DBSP.BIN` (vs `BIN/DBZP.BIN`)

---

## 1. Já Portados em C (`libbtbr.so` — `-DDRAGONRAGE_BTBR=1`)

| Subsistema | Endereços MIPS Originais | Status |
|---|---|---|
| Decodificador LCG `BOOT/BETA5.BIN` + CRI ADXF `ptinfo` (`PAK3BR0..4.AFS`, 77.456 arquivos) | `0x00104F80..0x0010512C` (`ADXF_LoadPartitionNw`) | ✅ Portado (`Btbr_DecodePtinfo`) |
| Carregamento de tabelas de `SLBR_220.78` + `BOOT/DBSP.BIN` | `Port_LoadGameData` | ✅ Portado (`plat_mem.c`) |
| 5 partições `PAK3BR0..4` + abertura/encerramento `ZS3BROP.*`/`ZS3BRED.*` | `0x002694C0`, `0x002696F4`, `0x00269F34` | ✅ Portado (`plat_file.c`, `plat_fcache.c`) |
| Modelos de 253 slots / 235 personagens (`PAK3BR3` stride 40 + shift char 79/81; `PAK3BR4` stride 45) | `0x003BFFC8..0x003C0D9C`, `0x003C2428` | ✅ Portado (`Btbr_ModelFile`, `Btbr_ModelCharacter`) |
| Animações, técnicas de combate e retratos/renders únicos por traje (até 10 trajes + fallback) | `0x003C0C08..0x003C125C`, `0x003C0A68` | ✅ Portado (`Btbr_AnimationFile`, `Btbr_CombatFile`, `Btbr_PortraitFile`, `Btbr_Costumes`) |
| 134 arquivos de estágio/mapa (`0..75`, buffer 16 MB para mapas até 7.65 MB) | `0x003C1260..0x003C1380`, `0x00100BD8` | ✅ Portado (`Btbr_StageFile`, `Port_StageBufSize`) |
| 88 BGMs ADX em `PAK3BR1` (`1543..1623` + `973..979`) | `0x003BF298`, `0x003C1384` | ✅ Portado (`Btbr_MusicFile`) |
| Dublagem PT-BR (`PAK3BR1[1624..1784]` + `PAK3BR4[+42]`) e dados de membro (`PAK3BR4[+40/+41]`) | `0x003C02BC`, `0x003C0324` | ✅ Portado (`Btbr_VoiceBankFile`, `Btbr_MemberFile`) |
| Grades expandidas de seleção (`ChrGrid` 253 slots, `StgGrid` 76 estágios, `ChrTbl_WrapCostume`, `ChrTbl_IsRelated`) | `0x003C03A0..0x003C0B50` | ✅ Portado (`view_a_e.c`, `view_b_b.c`, `view_b_c.c`, `menu_c_e.c`, `menu_e_b.c`) |
| Scripts, textos, lip-sync, imagens e vozes PT-BR dos 83 episódios do Modo História (incl. 16 episódios de Dragon Ball Super) + `GetWin_Setup` | `0x001280D8` (`0x1E0`), `0x0025AA6C` (`0x233`), `0x0025AAC0` (`0x286`), `0x0025969C` (`0xD48`), `0x00265E68` (`0xCC32`), `0x0025CDC8`, `DBSP.BIN @ 0x00338F58` (`0x2D9..0x31C`) | ✅ Portado (`battle_load.c`, `btl_script.c`, `btl_script_cmd.c`, `view_a.c`, `menu_a_d.c`, `menu_b_c.c`, `menu_c_c.c`, `plat_game.c`) |
| Retratos HD (buffers `0x20000`/`0x28000` > `0x18704`) e remoção do conflito `0x2F9..0x398` em todos os 13 menus + ícones `PAK3BR4` na grade customizada | `DBSP.BIN` (`ori 0x6800 -> 0x8704`, `Btbr_PortraitFile`) | ✅ Portado (`btbr_patches.c`, `menu_c_e.c`, `menu_e_b.c`, `menu_h_b.c`, `menu_i_d.c`, `menu_k_b.c`, `menu_k_f.c`, `menu_l_b.c`, `menu_m_b.c`, `menu_n_c.c`, `menu_q_b.c`, `menu_u_g.c`, `menu_v_b.c`, `menu_y_b.c`, `menu_z_d.c`, `port_charsel.c`, `port_zw_bar.inc`) |

---

## 2. Hooks / Code Caves Secundários Pendentes (Próxima Iteração)

Estes *code caves* ficam nos segmentos extras `0x000D0000..0x000FFFE0` e `0x00400000..0x00421610` (copiados para `0x000A0000..0x000C8680` em `Game_Main+0x10`) e implementam mecânicas cosméticas/avançadas exclusivas da Beta 5 que **não bloqueiam** boot, menus, seleção de elenco/trajes/mapas nem lutas completas:

| Endereço MIPS (Code Cave) | Chamadores (Funções C) | Comportamento Identificado | Prioridade |
|---|---|---|---|
| `0x000D0000..0x000D1000` / `0x000DDD50` | `Game_Main+0x10`, `Game_Main+0xD8` | Loader de overlays em RAM baixa (`0x000A0000..0x000C8390`) e patch table runtime (`0x000EAD70`) | Média |
| `0x000F0000..0x000F1000` | `Game_Main+0xD0`, `Battle_ClearWork`, `Battle_Restart`, `BattleResult_Finish`, `BtlEvent_Raise` | Estado global de batalha da Beta 5 (flags de mecânicas extras, regras de sobrevivência/especiais) | Média |
| `0x000F1000..0x000F6644` | `BtlAiMgr_Update`, `BtlAi_SendInput`, `BtlAiMove_Run`, `BtlHit_CheckDodge`, `EftAbsorb_*` | IA customizada, esquiva automática / surfe em feixe (Instinto Superior) e portais/esquiva (Janemba) | Alta (gameplay) |
| `0x000F6644..0x000FA4F0` | `BtlChars_UpdateMain`, `BtlHit_ApplyHit`, `BtlAct_SuperRushSequenceHandler`, `BtlObjAnim_Play` | Efeitos de dano, super rush customizados e transições de animação especiais | Média |
| `0x00100954..0x00100A68` | `BtlAct_ClashStruggleHandler+0x2AC` (`0x001FB90C`) | Mecânica modificada de Choque de Poderes (Triângulo / analógico) | Alta (gameplay) |
| `0x000FC5F0..0x000FE7D8` | `EftShot_Start`, `EftShotChar_Update`, `EftShot_SetHeldFlagA8/A9` | Comportamento de feixes especiais e projéteis customizados | Média |
| `0x0013B310..0x0013BF34` / `0x0019BCE8` | `EftBlade_Update`, `EftBlade_Draw`, `EftBlast_Update`, `EftSurf_DrawTriOt*` | Efeitos visuais de lâminas de Ki e explosões customizadas | Baixa (VFX) |
| `0x000E90E0..0x000EA0E0` | `ChrCam_StartCut+0x74` (`0x001C73CC`) | Ajustes de câmera cinematográfica em especiais/cortes | Baixa |
| `0x000E5000..0x000E6000` | `BtlObjDraw_DrawModel`, `ObjDraw_DrawParts` | Overrides de renderização de partes de modelo/acessórios | Baixa |
| `0x000E06B0..0x000E3000` / `0x000FAA00` | `Shen_DrawList`, `Shen_BuildList`, `ShenScene_StepSeq/Load/Update` | Super Shenlong e desejos adicionais | Baixa (modos extras) |
| `0x000E6048..0x000E9040` | `Load_BuildSprites`, `Load_UpdateScreen`, `Load_DrawScreen` | Minigames de tela de loading / telas customizadas | Baixa |
| `0x000EA000..0x000EB1F0` | `McCard_WriteSave`, `McCardFile_SetNames`, `McFlow_SetupRequest` | Nome/slot customizado de save no Memory Card PS2 (no DragonRage já isolado em `btbr/saves/`) | Não necessário (já isolado) |
| `0x000FE6DC..0x000FF7E4` | `BtlScriptCmd_PlaceChar/MoveChar/Talk` | Hook opcional de "3º ator em cutscene" (só ativa quando flag em `0x000FFECC != 0`; o Modo História completo e seus 83 episódios já funcionam 100% com o remapeamento portado acima). | Baixa (extra cutscene) |

---

## 3. Itens Cosméticos Menores Observados em Teste Real (Não-Bloqueantes)

- **Ícone pequeno na grade customizada (`Nova` / `BT3 Rebuild`) para personagens extras (`PAK3BR4`, ID >= 165):** o modelo 3D no preview e o retrato no HUD de batalha carregam corretamente via `Btbr_ModelFile`/`Btbr_PortraitFile`; o pequeno ícone da grade para slots >= 165 fica vazio no grid customizado (na Seleção Clássica PS2 `select_classic=1`, todos os retratos aparecem normalmente).
- **Nome no canto superior direito da grade customizada:** requer o pacote de fonte `gamedata/pzs3us1/00005.bin` / Tahoma Bold (na Seleção Clássica PS2 o nome em PT-BR aparece normalmente).
