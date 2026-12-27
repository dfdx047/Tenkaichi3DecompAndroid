# Auditoria Binária ELF + AFS — `SLUS_219.78.DBZBT4B14REV2ENG.iso`

## 1. Inspeção ISO9660 & Executável Principal
- **Fonte analisada:** `isos/SLUS_219.78.DBZBT4B14REV2ENG.iso`
- **Volume ID:** `SLUS_21678`
- **Tamanho total:** `5,914,853,376` bytes (5.51 GB)
- **Total de arquivos na ISO:** `31`
- **ELF principal:** `SLUS_219.78` (`2,115,696` bytes, Entry `0x00100008`, SHA-1 `0716ef8ba62e297eb0df5b352c0da1c474134735`)
- **BIN/DBZP.BIN:** `557.5 KB` | **BIN/DBZ4.BIN:** `229.0 KB`
- **SYSTEM.CNF BOOT2:** `cdrom0:\SLUS_219.78;1`
- **Árvore completa:** ver `iso_tree.txt`

## 2. Identificação da Árvore-Mãe (BT3 vs BT4)
- **Base real identificada:** **`BT3` (`SLUS_216.78`)**

| Base | ELF Base | Bytes Carregados (Base / Mod) | Bytes Idênticos | % Idêntico (Global) | % Idêntico (Sobreposição) |
|---|---|---:|---:|---:|---:|
| **BT3** | `SLUS_216.78` | 2,093,358 / 2,093,358 | 2,086,151 | **99.6557%** | 99.6557% |

### Comparação seção por seção vs BT3 (`SLUS_216.78`)
| Seção | Endereço MIPS | Tamanho Base | Bytes Idênticos | Bytes Alterados | % Idêntico |
|---|---|---:|---:|---:|---:|
| `.text` | `0x00100000` | 1,832,624 | 1,825,664 | 6,960 | **99.6202%** |
| `.vutext` | `0x002BF6B0` | 15,568 | 15,568 | 0 | **100.0000%** |
| `.data` | `0x002C3400` | 163,668 | 163,658 | 10 | **99.9939%** |
| `.rodata` | `0x002EB380` | 69,374 | 69,154 | 220 | **99.6829%** |
| `.lit4` | `0x002FC280` | 9,632 | 9,617 | 15 | **99.8443%** |
| `.sdata` | `0x002FE880` | 2,286 | 2,284 | 2 | **99.9125%** |

### Overlay de Menus (`BIN/DBZP.BIN`) vs BT3
- Base: `563,996` bytes | Mod: `570,836` bytes | Idênticos: **98.3640%** (561,497 bytes)

## 3. Mapeamento Cirúrgico de Hooks e Code Caves MIPS (vs BT3)
- **Blocos contíguos alterados/novos:** `461`
- **Instruções de desvio/hook injetadas (`j`/`jal`/`beq`/`bne`):** `145`
- **Code caves descobertos:** `80`
- **Disassembly completo (`llvm-objdump`):** ver `code_caves_disasm.txt`

### Top 30 Blocos Alterados (por tamanho)
| Endereço MIPS | Tamanho | Tipo | Seção | Função C / Símbolo |
|---|---:|---|---|---|
| `0x00200660..0x00200A6C` | 1,036 B | `modified` | `.text` | `BtlSkill_Apply+0x198` |
| `0x0026BCC6..0x0026C01C` | 854 B | `modified` | `.text` | `ADXF_GetNumFiles+0x6` |
| `0x00269550..0x0026988C` | 828 B | `modified` | `.text` | `ADXF_LoadPartitionRangeNw` |
| `0x0019BD88..0x0019C04C` | 708 B | `modified` | `.text` | `EftBladeMgr_Init+0xA8` |
| `0x0029962C..0x002997C4` | 408 B | `modified` | `.text` | `sceMpegAddCallback+0x185C` |
| `0x002004C8..0x00200640` | 376 B | `modified` | `.text` | `BtlSkill_Apply` |
| `0x002F0FD0..0x002F10A7` | 215 B | `modified` | `.rodata` | `gBtlSndBankMask+0x1D40` |
| `0x001E1110..0x001E11C8` | 184 B | `modified` | `.text` | `BtlAct_SetFormRandom+0x18` |
| `0x0024FCE0..0x0024FD70` | 144 B | `modified` | `.text` | `BtlObj_BindTables+0x290` |
| `0x002117CC..0x00211858` | 140 B | `modified` | `.text` | `BtlSuper_GetThrowCostume+0xC` |
| `0x0028214C..0x002821D8` | 140 B | `modified` | `.text` | `PS2RNA_GetStartSmpl+0x134` |
| `0x0025004A..0x002500B0` | 102 B | `modified` | `.text` | `BtlObj_BindCommonTables+0x62` |
| `0x001276FA..0x0012775C` | 98 B | `modified` | `.text` | `BtlLoad_StepObject+0x7A` |
| `0x0024FFE8..0x00250044` | 92 B | `modified` | `.text` | `BtlObj_BindCommonTables` |
| `0x00207216..0x00207270` | 90 B | `modified` | `.text` | `BtlCharApi_IsAction103OrFlagA6+0x6` |
| `0x002997CA..0x0029981C` | 82 B | `modified` | `.text` | `sceMpegAddCallback+0x19FA` |
| `0x002719B0..0x002719FC` | 76 B | `modified` | `.text` | `adxstmf_stat_exec+0x398` |
| `0x00249C64..0x00249CAD` | 73 B | `modified` | `.text` | `BtlObj_RequestCharaModel+0x4` |
| `0x00282018..0x00282060` | 72 B | `modified` | `.text` | `PS2RNA_GetStartSmpl` |
| `0x00282230..0x00282274` | 68 B | `modified` | `.text` | `PS2RNA_SetTotalNumSmpl` |
| `0x0024FC28..0x0024FC69` | 65 B | `modified` | `.text` | `BtlObj_BindTables+0x1D8` |
| `0x00265528..0x00265567` | 63 B | `modified` | `.text` | `File_StartAdxById` |
| `0x00100954..0x00100990` | 60 B | `modified` | `.text` | `Dma_ResetBuffers+0x5C` |
| `0x00272134..0x00272170` | 60 B | `modified` | `.text` | `adxstmf_stat_exec+0xB1C` |
| `0x0029C380..0x0029C3B8` | 56 B | `modified` | `.text` | `sceMpegAddStrCallback+0x130` |
| `0x001D4D5C..0x001D4D90` | 52 B | `modified` | `.text` | `BtlInput_Pop+0x74` |
| `0x00211748..0x0021177C` | 52 B | `modified` | `.text` | `BtlSuper_GetThrowChara+0x30` |
| `0x00249A78..0x00249AAC` | 52 B | `modified` | `.text` | `BtlObj_Setup+0x50` |
| `0x00261650..0x00261684` | 52 B | `modified` | `.text` | `ChrTbl_IsRelated` |
| `0x002654DC..0x00265510` | 52 B | `modified` | `.text` | `File_OpenById+0x4` |

### Top 40 Hooks de Desvio Injetados
| PC (MIPS) | Função C Afetada | Instrução | Destino | Fora do `.text` Base? |
|---|---|---|---|---|
| `0x00100964` | `Dma_GetUsedSize+0x4` | `j` | `0x0019BDC4` | Não |
| `0x00100984` | `Dma_GetFreeSize+0x4` | `j` | `0x0019BE04` | Não |
| `0x00110B94` | `ObjDraw_UploadTextures+0x2F4` | `jal` | `0x002996AC` | Não |
| `0x001133F4` | `BtlObjMdl_BindFiles+0xFC` | `j` | `0x003BEE20` | Sim (Code Cave) |
| `0x0011344C` | `BtlObjMdl_BindFiles+0x154` | `j` | `0x003BEE44` | Sim (Code Cave) |
| `0x0011FE78` | `IVec_Stub` | `j` | `0x0026BDFC` | Não |
| `0x00127498` | `BtlLoad_StepStageChange+0x68` | `jal` | `0x00240940` | Não |
| `0x001276FC` | `BtlLoad_StepObject+0x7C` | `jal` | `0x0026BDFC` | Não |
| `0x0012774C` | `BtlLoad_StepObject+0xCC` | `jal` | `0x001E1178` | Não |
| `0x00127920` | `BtlLoad_StepChara+0x70` | `jal` | `0x0026BDFC` | Não |
| `0x00127990` | `BtlLoad_StepChara+0xE0` | `jal` | `0x0019BD88` | Não |
| `0x001279D8` | `BtlLoad_StepChara+0x128` | `j` | `0x002009F0` | Não |
| `0x00127D0C` | `BtlLoad_StepInitial+0xCC` | `jal` | `0x0019BD88` | Não |
| `0x00127D3C` | `BtlLoad_StepInitial+0xFC` | `jal` | `0x0019BD88` | Não |
| `0x0012802C` | `BtlLoad_StepInitial+0x3EC` | `j` | `0x00200900` | Não |
| `0x00128838` | `BtlLoad_FreeAll+0xA8` | `jal` | `0x00200880` | Não |
| `0x00129AF0` | `BtlMember_Init+0x88` | `j` | `0x003BEA0C` | Sim (Code Cave) |
| `0x0012B504` | `BattleSide_IsCharaUsable+0x14` | `j` | `0x003BF68C` | Sim (Code Cave) |
| `0x001479BC` | `EftStorm_Init+0x94` | `j` | `0x003BE9A8` | Sim (Code Cave) |
| `0x0019BE50` | `EftBladeMgr_Init+0x170` | `jal` | `0x00100954` | Não |
| `0x0019BE60` | `EftBladeMgr_Init+0x180` | `jal` | `0x00100974` | Não |
| `0x0019C028` | `EftBladeMgr_Init+0x348` | `jal` | `0x003BFAB8` | Sim (Code Cave) |
| `0x001C0460` | `BtlChar_Reset+0x198` | `j` | `0x003BF04C` | Sim (Code Cave) |
| `0x001C236C` | `BtlChar_PostScene+0x54` | `j` | `0x003BEE88` | Sim (Code Cave) |
| `0x001C86A4` | `BtlHit_CheckDodge+0x124` | `j` | `0x003BEA7C` | Sim (Code Cave) |
| `0x001C9128` | `BtlHit_CheckClash+0x118` | `j` | `0x003BE7E8` | Sim (Code Cave) |
| `0x001C98DC` | `BtlHit_TestHit+0x11C` | `j` | `0x003BEAA0` | Sim (Code Cave) |
| `0x001CA008` | `BtlHit_ApplyHit+0x4B8` | `jal` | `0x00282018` | Não |
| `0x001CA8B0` | `BtlColl_StartThrow+0x1E0` | `jal` | `0x001E118C` | Não |
| `0x001CA8DC` | `BtlColl_StartThrow+0x20C` | `jal` | `0x001E118C` | Não |
| `0x001CB9C4` | `BtlColl_HitByBlast+0x394` | `j` | `0x003BEFAC` | Sim (Code Cave) |
| `0x001CBEF4` | `BtlColl_ApplyRushHit+0x184` | `j` | `0x003BEF7C` | Sim (Code Cave) |
| `0x001CDD88` | `BtlMember_LoadParams+0x48` | `j` | `0x003BEFBC` | Sim (Code Cave) |
| `0x001CF4A4` | `BtlMembers_UpdateQueuedDamage+0x284` | `jal` | `0x00282018` | Não |
| `0x001D32E8` | `BtlPartner_HandleEvents+0x178` | `j` | `0x003BF184` | Sim (Code Cave) |
| `0x001D9654` | `BtlClash_UpdateC+0x13C` | `j` | `0x003BEA28` | Sim (Code Cave) |
| `0x001D96B0` | `BtlClash_UpdateC+0x198` | `jal` | `0x0026BCC0` | Não |
| `0x001D96EC` | `BtlClash_UpdateC+0x1D4` | `j` | `0x003BE8E8` | Sim (Code Cave) |
| `0x001E13D8` | `BtlAct_CheckForced+0x108` | `jal` | `0x0019BEDC` | Não |
| `0x001E1908` | `BtlAct_UpdateGauges+0x248` | `j` | `0x003BFA84` | Sim (Code Cave) |

### Code Caves Descobertos
| Endereço MIPS | Tamanho | Seção | Chamadores (Hooks) |
|---|---:|---|---|
| `0x00100954..0x00100990` | 60 B | `.text` | `EftBladeMgr_Init+0x170` (`0x0019BE50`), `File_OpenById+0xC` (`0x002654E4`) |
| `0x0011FE78..0x0011FE80` | 8 B | `.text` | `ChrView_StepLoad+0xAC` (`0x0025D6E4`) |
| `0x0019BD88..0x0019C04C` | 708 B | `.text` | `BtlLoad_StepChara+0xE0` (`0x00127990`), `BtlLoad_StepInitial+0xCC` (`0x00127D0C`), `BtlLoad_StepInitial+0xFC` (`0x00127D3C`) |
| `0x001D4D5C..0x001D4D90` | 52 B | `.text` | `BtlCtrl_GetChangePrompt+0x54` (`0x0020C61C`) |
| `0x001E1178..0x001E11C8` | 80 B | `.text` | `BtlLoad_StepObject+0xCC` (`0x0012774C`) |
| `0x002004F4..0x00200640` | 332 B | `.text` | `File_InitAdx+0x158` (`0x00264D48`), `File_StartAdxById+0x14` (`0x0026553C`), `File_StartAdxById+0x24` (`0x0026554C`) |
| `0x002006AC..0x00200A6C` | 960 B | `.text` | `BtlSkill_Apply+0x240` (`0x00200708`), `BtlSuper_GetThrowChara+0x5C` (`0x00211774`), `BtlSuper_GetThrowCostume+0x90` (`0x00211850`) |
| `0x00240940..0x00240970` | 48 B | `.text` | `BtlLoad_StepStageChange+0x68` (`0x00127498`) |
| `0x0025D468..0x0025D498` | 48 B | `.text` | `adxf_GetNumFilesFromAfs+0x4` (`0x0026BDC4`), `ADXF_SetReqRdSct+0x10` (`0x0026BE40`), `ADXF_GetStatRead+0x24` (`0x0026BECC`) |
| `0x00265534..0x00265568` | 52 B | `.text` | `File_Init+0x14` (`0x00264BE4`) |
| `0x0026BCC0..0x0026BCC4` | 4 B | `.text` | `BtlClash_UpdateC+0x198` (`0x001D96B0`) |
| `0x0026BD98..0x0026C01C` | 644 B | `.text` | `ADXF_SetOcbiSw+0x8` (`0x0026BE28`), `ADXF_GetStatRead+0x4` (`0x0026BEAC`) |
| `0x00272134..0x00272170` | 60 B | `.text` | `Progress_ClearSession+0x90` (`0x0025DFC0`) |
| `0x00282018..0x00282060` | 72 B | `.text` | `BtlHit_ApplyHit+0x4B8` (`0x001CA008`), `BtlMembers_UpdateQueuedDamage+0x284` (`0x001CF4A4`) |
| `0x00282230..0x00282274` | 68 B | `.text` | `ChrView_Init+0x64` (`0x0025DC84`) |
| `0x0029967C..0x002997C4` | 328 B | `.text` | `sceMpegAddCallback+0x19C8` (`0x00299798`), `sceMpegAddStrCallback+0x138` (`0x0029C388`) |
| `0x0029C380..0x0029C3B8` | 56 B | `.text` | `sceMpegAddCallback+0x19B0` (`0x00299780`), `sceMpegAddCallback+0x19E8` (`0x002997B8`) |
| `0x003361A0..0x003361A0` | 0 B | `(external_overlay_or_ram)` | `sceMpegAddCallback+0x1A44` (`0x00299814`) |
| `0x00347AAC..0x00347AAC` | 0 B | `(external_overlay_or_ram)` | `BtlSkill_Apply+0x26C` (`0x00200734`) |
| `0x0036ADD4..0x0036ADD4` | 0 B | `(external_overlay_or_ram)` | `adxstmf_stat_exec+0x3DC` (`0x002719F4`) |
| `0x0036B15C..0x0036B15C` | 0 B | `(external_overlay_or_ram)` | `PS2RNA_ClearOverflow` (`0x00282198`) |
| `0x003BE7E8..0x003BE7E8` | 0 B | `(external_overlay_or_ram)` | `BtlHit_CheckClash+0x118` (`0x001C9128`) |
| `0x003BE8E8..0x003BE8E8` | 0 B | `(external_overlay_or_ram)` | `BtlClash_UpdateC+0x1D4` (`0x001D96EC`) |
| `0x003BE9A8..0x003BE9A8` | 0 B | `(external_overlay_or_ram)` | `EftStorm_Init+0x94` (`0x001479BC`) |
| `0x003BEA0C..0x003BEA0C` | 0 B | `(external_overlay_or_ram)` | `BtlMember_Init+0x88` (`0x00129AF0`) |
| `0x003BEA28..0x003BEA28` | 0 B | `(external_overlay_or_ram)` | `BtlClash_UpdateC+0x13C` (`0x001D9654`) |
| `0x003BEA44..0x003BEA44` | 0 B | `(external_overlay_or_ram)` | `BtlAct_ClashExchangeHandler+0x348` (`0x001F51E0`) |
| `0x003BEA7C..0x003BEA7C` | 0 B | `(external_overlay_or_ram)` | `BtlHit_CheckDodge+0x124` (`0x001C86A4`) |
| `0x003BEAA0..0x003BEAA0` | 0 B | `(external_overlay_or_ram)` | `BtlHit_TestHit+0x11C` (`0x001C98DC`) |
| `0x003BEAC8..0x003BEAC8` | 0 B | `(external_overlay_or_ram)` | `BtlAct_VanishStepHandler+0x394` (`0x001F28EC`) |
| `0x003BEAF8..0x003BEAF8` | 0 B | `(external_overlay_or_ram)` | `BtlAct_Thrown+0x1C` (`0x001FC934`) |
| `0x003BEBFC..0x003BEBFC` | 0 B | `(external_overlay_or_ram)` | `BtlSuper_GetStagePlacement+0x2C` (`0x00211EA4`) |
| `0x003BEC18..0x003BEC18` | 0 B | `(external_overlay_or_ram)` | `StgGrid_MoveRightWrap+0x5C` (`0x0025F4B4`) |
| `0x003BEC3C..0x003BEC3C` | 0 B | `(external_overlay_or_ram)` | `StgGrid_IsSelectable+0xC` (`0x0025F38C`) |
| `0x003BEC5C..0x003BEC5C` | 0 B | `(external_overlay_or_ram)` | `StgGrid_MoveRight+0x54` (`0x0025F3EC`) |
| `0x003BEC80..0x003BEC80` | 0 B | `(external_overlay_or_ram)` | `StgGrid_MoveLeft+0x44` (`0x0025F444`) |
| `0x003BECA4..0x003BECA4` | 0 B | `(external_overlay_or_ram)` | `StgGrid_MoveDown+0x84` (`0x0025F54C`) |
| `0x003BECC8..0x003BECC8` | 0 B | `(external_overlay_or_ram)` | `StgGrid_MoveUp+0x7C` (`0x0025F5EC`) |
| `0x003BED6C..0x003BED6C` | 0 B | `(external_overlay_or_ram)` | `BtlStage_GetChangeTarget+0x38` (`0x002434A8`) |
| `0x003BEE20..0x003BEE20` | 0 B | `(external_overlay_or_ram)` | `BtlObjMdl_BindFiles+0xFC` (`0x001133F4`) |

## 4. Auditoria de Tabelas AFS / Slots (Mod vs BT3)

### Arquivos AFS no Mod
| Arquivo AFS | Tamanho | Formato | Total Slots | Slots Não-Vazios | Payload Total | Diretório Nomes? |
|---|---:|---|---:|---:|---:|---|
| `DATA/PZS4US0.AFS` | 1.12 GB | `DBZ4-IDX` | 50,503 | 50,503 | 1.12 GB | Não |
| `DATA/PZS4US1.AFS` | 1.97 GB | `DBZ4-IDX` | 3,400 | 3,400 | 1.97 GB | Não |
| `DATA/PZS4US2.AFS` | 1.58 GB | `DBZ4-IDX` | 32,775 | 32,775 | 1.58 GB | Não |
| `DATA/PZS4US3.AFS` | 649.91 MB | `DBZ4-IDX` | 30,000 | 30,000 | 648.31 MB | Não |

### Arquivos AFS na Base (`BT3`)
| Arquivo AFS | Tamanho | Formato | Total Slots | Slots Não-Vazios | Payload Total |
|---|---:|---|---:|---:|---:|
| `DATA/PZS3US0.AFS` | 14.0 KB | `CRI-AFS` | 1 | 1 | 8.4 KB |
| `DATA/PZS3US1.AFS` | 1.36 GB | `CRI-AFS` | 3,399 | 3,399 | 1.36 GB |
| `DATA/PZS3US2.AFS` | 1.14 GB | `CRI-AFS` | 65,201 | 65,201 | 1.05 GB |

- **Total de slots AFS (Mod vs BT3):** `116,678` vs `68,601` (delta `+48,077`)

## 5. Próximo Passo para Port em C (`port/src/btbr_patches.c`)
- Conferir os code caves em `code_caves_disasm.txt` e portar cada função/tabela alterada para os hooks de `port/include/btbr_patches.h` e `port/src/btbr_patches.c`.
- Ajustar `BTBR_MAX_CHARS`, `BTBR_MAX_STAGES`, `BTBR_MAX_BGM` e `BTBR_MAX_COSTUMES` conforme as tabelas reais extraídas.
