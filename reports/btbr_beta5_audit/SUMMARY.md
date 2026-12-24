# Auditoria Binária ELF + AFS — `DBSBT_BETA_5.iso`

## 1. Inspeção ISO9660 & Executável Principal
- **Fonte analisada:** `/home/dfdx047/Downloads/DBSBT_BETA5/DBSBT BETA 5/DBSBT_BETA_5.iso`
- **Volume ID:** `BETA6_TRANCADA`
- **Tamanho total:** `4,652,400,640` bytes (4.33 GB)
- **Total de arquivos na ISO:** `37`
- **ELF principal:** `SLBR_220.78` (`2,449,008` bytes, Entry `0x00100008`, SHA-1 `b44d73290708bd1d6b5f8899449f383cc974a64a`)
- **Overlay de Menus (`BOOT/DBSP.BIN`):** `566.7 KB` | **Índice/Patch (`BOOT/BETA5.BIN`):** `160.0 KB`
- **SYSTEM.CNF BOOT2:** `cdrom0:\SLBR_220.78;1`
- **Árvore completa:** ver `iso_tree.txt`

## 2. Identificação da Árvore-Mãe (BT3 vs BT4)
- **Base real identificada:** **`BT3` (`SLUS_216.78`)**

| Base | ELF Base | Bytes Carregados (Base / Mod) | Bytes Idênticos | % Idêntico (Global) | % Idêntico (Sobreposição) |
|---|---|---:|---:|---:|---:|
| **BT3** | `SLUS_216.78` | 2,093,358 / 2,426,654 | 2,076,989 | **85.5907%** | 99.2181% |
| **BT4** | `SLUS_219.78` | 2,093,358 / 2,426,654 | 2,070,936 | **85.3412%** | 98.9289% |

### Comparação seção por seção vs BT3 (`SLUS_216.78`)
| Seção | Endereço MIPS | Tamanho Base | Bytes Idênticos | Bytes Alterados | % Idêntico |
|---|---|---:|---:|---:|---:|
| `.text` | `0x00100000` | 1,832,624 | 1,817,285 | 15,339 | **99.1630%** |
| `.vutext` | `0x002BF6B0` | 15,568 | 15,568 | 0 | **100.0000%** |
| `.data` | `0x002C3400` | 163,668 | 163,652 | 16 | **99.9902%** |
| `.rodata` | `0x002EB380` | 69,374 | 68,388 | 986 | **98.5787%** |
| `.lit4` | `0x002FC280` | 9,632 | 9,610 | 22 | **99.7716%** |
| `.sdata` | `0x002FE880` | 2,286 | 2,280 | 6 | **99.7375%** |

### Comparação seção por seção vs BT4 (`SLUS_219.78`)
| Seção | Endereço MIPS | Tamanho Base | Bytes Idênticos | Bytes Alterados | % Idêntico |
|---|---|---:|---:|---:|---:|
| `.text` | `0x00100000` | 1,832,624 | 1,811,445 | 21,179 | **98.8443%** |
| `.vutext` | `0x002BF6B0` | 15,568 | 15,568 | 0 | **100.0000%** |
| `.data` | `0x002C3400` | 163,668 | 163,649 | 19 | **99.9884%** |
| `.rodata` | `0x002EB380` | 69,374 | 68,181 | 1,193 | **98.2803%** |
| `.lit4` | `0x002FC280` | 9,632 | 9,607 | 25 | **99.7404%** |
| `.sdata` | `0x002FE880` | 2,286 | 2,280 | 6 | **99.7375%** |

### Overlay de Menus (`BOOT/DBSP.BIN`) vs BT3 (`BIN/DBZP.BIN`)
- Base: `563,996` bytes | Mod: `580,272` bytes | Idênticos: **96.4742%** (559,813 bytes)

### Contagens Reais de Tabelas da Beta 5 (`PAK3BR1/3/4` + `ChrTblFile`)
- **Slots de Personagens (`ChrTblFile`):** `253` (BT3 base: 161)
- **Personagens com modelos `.PAK` (`0xFC`) populados:** `235` (`161` em `PAK3BR3` [1012 PAKs] + `74` em `PAK3BR4` [382 PAKs])
- **Máximo de trajes por personagem:** `10` (BT3 base: 4)
- **Arquivos de estágios/mapas (`0x19` >= 512 KB):** `134` (maior mapa: `7.65 MB` / `8,017,920` B; BT3 base: 74)
- **Músicas BGM (`ADX` em `PAK3BR1`):** `88` (BT3 base: ~80)

## 3. Mapeamento Cirúrgico de Hooks e Code Caves MIPS (vs BT3)
- **Blocos contíguos alterados/novos:** `610`
- **Instruções de desvio/hook injetadas (`j`/`jal`/`beq`/`bne`):** `391`
- **Code caves descobertos:** `108`
- **Disassembly completo (`llvm-objdump`):** ver `code_caves_disasm.txt`

### Top 30 Blocos Alterados (por tamanho)
| Endereço MIPS | Tamanho | Tipo | Seção | Função C / Símbolo |
|---|---:|---|---|---|
| `0x000D0000..0x000FFFE0` | 196,576 B | `new_region` | `(outside_sections)` | `0x000D0000` |
| `0x00400000..0x00421610` | 136,720 B | `new_region` | `(outside_sections)` | `0x00400000 (after gDcSave+0x43604)` |
| `0x002B6FC8..0x002B8394` | 5,068 B | `modified` | `.text` | `sceIoctl2+0x398` |
| `0x002952D0..0x00295958` | 1,672 B | `modified` | `.text` | `sceDbcGetDepNumber+0x170` |
| `0x002B85D8..0x002B8C58` | 1,664 B | `modified` | `.text` | `sceDevctl` |
| `0x0013B1B0..0x0013B7F4` | 1,604 B | `modified` | `.text` | `EftSurf_DrawTriOt` |
| `0x0013BB01..0x0013BF34` | 1,075 B | `modified` | `.text` | `EftSurf_DrawTriOtEx+0x1F9` |
| `0x002B9578..0x002B996C` | 1,012 B | `modified` | `.text` | `sceSifQueryBlockSize+0x450` |
| `0x0019BCE8..0x0019C04C` | 868 B | `modified` | `.text` | `EftBladeMgr_Init+0x8` |
| `0x00104F78..0x001051C8` | 592 B | `modified` | `.text` | `GfxPost_DrawTex16` |
| `0x002FBE88..0x002FC0BC` | 564 B | `modified` | `.rodata` | `gShenTextClip+0x18` |
| `0x0013B910..0x0013BAFC` | 492 B | `modified` | `.text` | `EftSurf_DrawTriOtEx+0x8` |
| `0x00100CA8..0x00100DC4` | 284 B | `modified` | `.text` | `Dma_SendVif1Sync+0x110` |
| `0x00100954..0x00100A68` | 276 B | `modified` | `.text` | `Dma_ResetBuffers+0x5C` |
| `0x00100B94..0x00100CA0` | 268 B | `modified` | `.text` | `Dma_SendVif1+0xDC` |
| `0x002FC110..0x002FC1F0` | 224 B | `modified` | `.rodata` | `gShenTextClip+0x2A0` |
| `0x00109E38..0x00109EDC` | 164 B | `modified` | `.text` | `TexChain_BuildPairs` |
| `0x0013B828..0x0013B8C0` | 152 B | `modified` | `.text` | `EftSurf_DrawTriOt+0x678` |
| `0x00107788..0x00107800` | 120 B | `modified` | `.text` | `GfxLens_Start` |
| `0x00249C60..0x00249CD3` | 115 B | `modified` | `.text` | `BtlObj_RequestCharaModel` |
| `0x002EBD30..0x002EBD8E` | 94 B | `modified` | `.rodata` | `gGfxLensCornerOfs+0x690` |
| `0x0025F400..0x0025F448` | 72 B | `modified` | `.text` | `StgGrid_MoveLeft` |
| `0x0011F549..0x0011F588` | 63 B | `modified` | `.text` | `Mathf_WrapAngle+0x1` |
| `0x002628D8..0x00262910` | 56 B | `modified` | `.text` | `ShenScene_StepLoad+0x48` |
| `0x00269F30..0x00269F64` | 52 B | `modified` | `.text` | `ADXF_GetPtStatEx` |
| `0x0025F398..0x0025F3C8` | 48 B | `modified` | `.text` | `StgGrid_MoveRight` |
| `0x002EBAE3..0x002EBB0B` | 40 B | `modified` | `.rodata` | `gGfxLensCornerOfs+0x443` |
| `0x0019D238..0x0019D255` | 29 B | `modified` | `.text` | `EftBlade_FindDef+0x38` |
| `0x0026A390..0x0026A3AC` | 28 B | `modified` | `.text` | `ADXF_GetPtinfoSize` |
| `0x002BDC48..0x002BDC5F` | 23 B | `modified` | `.text` | `Shen_DrawList+0x2F8` |

### Top 40 Hooks de Desvio Injetados
| PC (MIPS) | Função C Afetada | Instrução | Destino | Fora do `.text` Base? |
|---|---|---|---|---|
| `0x00100568` | `Game_Main+0x10` | `jal` | `0x000DDD50` | Sim (Code Cave) |
| `0x00100628` | `Game_Main+0xD0` | `jal` | `0x000F0000` | Sim (Code Cave) |
| `0x00100630` | `Game_Main+0xD8` | `jal` | `0x000D0000` | Sim (Code Cave) |
| `0x00100980` | `Dma_GetFreeSize` | `jal` | `0x00349D48` | Sim (Code Cave) |
| `0x00100994` | `Dma_GetFreeSize+0x14` | `j` | `0x0034E2B8` | Sim (Code Cave) |
| `0x00100A04` | `Dma_ReclaimBufferTails+0x4` | `j` | `0x003BF394` | Sim (Code Cave) |
| `0x00100A60` | `Dma_InitController+0x30` | `j` | `0x00351B9C` | Sim (Code Cave) |
| `0x00100BB8` | `Dma_SendVif1Sync+0x20` | `j` | `0x00337184` | Sim (Code Cave) |
| `0x00100BD0` | `Dma_SendVif1Sync+0x38` | `j` | `0x003364F4` | Sim (Code Cave) |
| `0x00100C08` | `Dma_SendVif1Sync+0x70` | `jal` | `0x003C241C` | Sim (Code Cave) |
| `0x00100C10` | `Dma_SendVif1Sync+0x78` | `j` | `0x003C1458` | Sim (Code Cave) |
| `0x00100C20` | `Dma_SendVif1Sync+0x88` | `j` | `0x003A1AB0` | Sim (Code Cave) |
| `0x00100C28` | `Dma_SendVif1Sync+0x90` | `j` | `0x003A25B0` | Sim (Code Cave) |
| `0x00100C3C` | `Dma_SendVif1Sync+0xA4` | `j` | `0x003A32D4` | Sim (Code Cave) |
| `0x00100C44` | `Dma_SendVif1Sync+0xAC` | `j` | `0x003A2358` | Sim (Code Cave) |
| `0x00100C58` | `Dma_SendVif1Sync+0xC0` | `j` | `0x003A32D4` | Sim (Code Cave) |
| `0x00100C60` | `Dma_SendVif1Sync+0xC8` | `j` | `0x003A2448` | Sim (Code Cave) |
| `0x00100C94` | `Dma_SendVif1Sync+0xFC` | `j` | `0x0034CE0C` | Sim (Code Cave) |
| `0x00100C9C` | `Dma_SendVif1Sync+0x104` | `j` | `0x0034CE18` | Sim (Code Cave) |
| `0x00100CB0` | `Dma_SendVif1Sync+0x118` | `j` | `0x00347A6C` | Sim (Code Cave) |
| `0x00100CB8` | `Dma_SendVif1Sync+0x120` | `j` | `0x00347A74` | Sim (Code Cave) |
| `0x00100D08` | `Dma_SendVif1Spr+0x48` | `j` | `0x003476F4` | Sim (Code Cave) |
| `0x00100D1C` | `Dma_SendVif1Spr+0x5C` | `j` | `0x00348D08` | Sim (Code Cave) |
| `0x00100D54` | `Dma_SendVif1Spr+0x94` | `j` | `0x0034F95C` | Sim (Code Cave) |
| `0x00100D68` | `Dma_SendVif1Spr+0xA8` | `j` | `0x00379998` | Sim (Code Cave) |
| `0x00100D74` | `Dma_SendVif1Spr+0xB4` | `j` | `0x003799F0` | Sim (Code Cave) |
| `0x00100D80` | `Dma_SendVif1Spr+0xC0` | `j` | `0x00379A38` | Sim (Code Cave) |
| `0x00100D98` | `Dma_SendVif1SprSync+0x10` | `j` | `0x0036D98C` | Sim (Code Cave) |
| `0x00100DBC` | `Dma_SendVif1SprSync+0x34` | `j` | `0x00371860` | Sim (Code Cave) |
| `0x00104F9C` | `GfxPost_DrawTex16+0x24` | `jal` | `0x001050CC` | Não |
| `0x00105030` | `GfxPost_DrawTex16+0xB8` | `jal` | `0x001050D8` | Não |
| `0x00105088` | `GfxPost_DrawTex16+0x110` | `jal` | `0x001050D8` | Não |
| `0x001051B0` | `GfxPost_DrawTex16+0x238` | `j` | `0x003C1BC8` | Sim (Code Cave) |
| `0x001051B8` | `GfxPost_DrawTex16+0x240` | `j` | `0x003C1B74` | Sim (Code Cave) |
| `0x0011150C` | `ObjDraw_DrawParts+0x1B4` | `jal` | `0x000E508C` | Sim (Code Cave) |
| `0x00111724` | `ObjDraw_DrawParts+0x3CC` | `jal` | `0x000E508C` | Sim (Code Cave) |
| `0x00111CC0` | `BtlObjDraw_DrawModel+0xA0` | `jal` | `0x000E5000` | Sim (Code Cave) |
| `0x00111CE8` | `BtlObjDraw_DrawModel+0xC8` | `j` | `0x000E529C` | Sim (Code Cave) |
| `0x00116BA0` | `McCard_ResetStep` | `j` | `0x000EA2A4` | Sim (Code Cave) |
| `0x001177B8` | `McCard_WriteSave` | `j` | `0x000EA1F0` | Sim (Code Cave) |

### Code Caves Descobertos
| Endereço MIPS | Tamanho | Seção | Chamadores (Hooks) |
|---|---:|---|---|
| `0x000C8390..0x000C8390` | 0 B | `(external_overlay_or_ram)` | `Mathf_WrapAngle+0x20` (`0x0011F568`) |
| `0x000C83B0..0x000C83B0` | 0 B | `(external_overlay_or_ram)` | `Mathf_WrapAngle+0x2C` (`0x0011F574`) |
| `0x000C83D0..0x000C83D0` | 0 B | `(external_overlay_or_ram)` | `sceRename+0xC0` (`0x002B7DE0`) |
| `0x000D0000..0x000D1000` | 4,096 B | `(outside_sections)` | `Game_Main+0xD8` (`0x00100630`) |
| `0x000DDD50..0x000DED50` | 4,096 B | `(outside_sections)` | `Game_Main+0x10` (`0x00100568`) |
| `0x000E06B0..0x000E16B0` | 4,096 B | `(outside_sections)` | `Shen_DrawList+0xB8` (`0x002BDA08`) |
| `0x000E2000..0x000E3000` | 4,096 B | `(outside_sections)` | `Shen_BuildList` (`0x002BDD90`) |
| `0x000E5000..0x000E6000` | 4,096 B | `(outside_sections)` | `BtlObjDraw_DrawModel+0xA0` (`0x00111CC0`) |
| `0x000E6048..0x000E7048` | 4,096 B | `(outside_sections)` | `Load_BuildSprites+0x88` (`0x00263780`) |
| `0x000E8040..0x000E9040` | 4,096 B | `(outside_sections)` | `Load_BuildSprites+0x5D8` (`0x00263CD0`) |
| `0x000E90E0..0x000EA0E0` | 4,096 B | `(outside_sections)` | `ChrCam_StartCut+0x74` (`0x001C73CC`) |
| `0x000EA1F0..0x000EB1F0` | 4,096 B | `(outside_sections)` | `McCard_WriteSave` (`0x001177B8`) |
| `0x000EF000..0x000F0000` | 4,096 B | `(outside_sections)` | `BtlCharApi_SetInjectedInput+0x2C` (`0x002081C4`) |
| `0x000F0000..0x000F1000` | 4,096 B | `(outside_sections)` | `Game_Main+0xD0` (`0x00100628`) |
| `0x000F1000..0x000F2000` | 4,096 B | `(outside_sections)` | `BtlAiMgr_Update+0xC4` (`0x001BB6E4`) |
| `0x000F2200..0x000F3200` | 4,096 B | `(outside_sections)` | `BtlAi_SendInput` (`0x001B6CD8`) |
| `0x000F3400..0x000F4400` | 4,096 B | `(outside_sections)` | `BtlAi_SendInput+0x20` (`0x001B6CF8`) |
| `0x000F450C..0x000F550C` | 4,096 B | `(outside_sections)` | `BtlHit_CheckDodge` (`0x001C8580`) |
| `0x000F55E4..0x000F65E4` | 4,096 B | `(outside_sections)` | `BtlAiMove_Run+0x128` (`0x001BC760`) |
| `0x000F6644..0x000F7644` | 4,096 B | `(outside_sections)` | `BtlChars_UpdateMain+0x80` (`0x001C2D00`) |
| `0x000F7844..0x000F8844` | 4,096 B | `(outside_sections)` | `BtlHit_ApplyHit+0x8E4` (`0x001CA434`) |
| `0x000F9190..0x000FA190` | 4,096 B | `(outside_sections)` | `BtlAct_SuperRushSequenceHandler+0x2E0` (`0x001F9AD8`) |
| `0x000FA4F0..0x000FB4F0` | 4,096 B | `(outside_sections)` | `BtlObjAnim_Play+0xF0` (`0x0024D128`) |
| `0x000FC5F0..0x000FD5F0` | 4,096 B | `(outside_sections)` | `EftShot_Start+0x124` (`0x0014BAD4`) |
| `0x000FD7D8..0x000FE7D8` | 4,096 B | `(outside_sections)` | `EftShot_Start+0x14C` (`0x0014BAFC`) |
| `0x000FE7E4..0x000FF7E4` | 4,096 B | `(outside_sections)` | `BtlScriptCmd_Talk+0x8C` (`0x0025B004`), `BtlScriptCmd_Talk+0xE8` (`0x0025B060`) |
| `0x00100954..0x00100A68` | 276 B | `.text` | `BtlAct_ClashStruggleHandler+0x2AC` (`0x001FB90C`) |
| `0x00100BD8..0x00100CA0` | 200 B | `.text` | `StgGrid_ApplyUnlocks+0x54` (`0x0025FCA4`) |
| `0x00104F80..0x001051C8` | 584 B | `.text` | `ADXF_LoadPartitionNw` (`0x002694C0`) |
| `0x00109E38..0x00109EDC` | 164 B | `.text` | `BtlLoad_StepInitial+0x204` (`0x00127E44`), `BtlLoad_StepInitial+0x244` (`0x00127E84`) |
| `0x0013B310..0x0013B7F4` | 1,252 B | `.text` | `EftBlade_Update+0xB4` (`0x0019C8B4`) |
| `0x0013B828..0x0013B8C0` | 152 B | `.text` | `EftBlast_Update+0x254` (`0x00155EB4`) |
| `0x0013B910..0x0013BAFC` | 492 B | `.text` | `EftSurf_DrawTriOt+0x1BC` (`0x0013B36C`), `EftSurf_DrawTriOt+0x41C` (`0x0013B5CC`), `EftSurf_DrawTriOtEx+0xF8` (`0x0013BA00`), `EftSurf_DrawTriOtEx+0x10C` (`0x0013BA14`) (+2) |
| `0x0013BB90..0x0013BF34` | 932 B | `.text` | `EftSurf_DrawTriOt+0x5EC` (`0x0013B79C`) |
| `0x0019BFF0..0x0019C04C` | 92 B | `.text` | `EftSurf_DrawTriOtEx+0x3C` (`0x0013B944`), `EftSurf_DrawTriOtEx+0xCC` (`0x0013B9D4`), `EftBlade_FindDef+0x38` (`0x0019D238`) |
| `0x002058E0..0x002058E8` | 8 B | `.text` | `EftSurf_DrawTriOtEx+0x4D0` (`0x0013BDD8`), `sceMkdir+0x150` (`0x002B7138`), `sceChstat+0x1DC` (`0x002B7CAC`), `sceChstat+0x1EC` (`0x002B7CBC`) |
| `0x00249C60..0x00249CD4` | 116 B | `.text` | `BtlLoad_StepChara+0x24` (`0x001278D4`) |
| `0x0025F4C8..0x0025F4D0` | 8 B | `.text` | `StgGrid_MoveLeft+0x40` (`0x0025F440`) |
| `0x0025F570..0x0025F578` | 8 B | `.text` | `StgGrid_MoveLeft+0x20` (`0x0025F420`) |
| `0x00269F48..0x00269F64` | 28 B | `.text` | `StgGrid_MoveRight+0x28` (`0x0025F3C0`) |

## 4. Auditoria de Tabelas AFS / Slots (Mod vs BT3)

### Arquivos AFS no Mod
| Arquivo AFS | Tamanho | Formato | Total Slots | Slots Não-Vazios | Payload Total | Diretório Nomes? |
|---|---:|---|---:|---:|---:|---|
| `DATA/PAK3BR0.AFS` | 14.0 KB | `BETA5-PTINFO` | 1 | 1 | 10.0 KB | Não |
| `DATA/PAK3BR1.AFS` | 1.44 GB | `BETA5-PTINFO` | 1,844 | 1,844 | 1.44 GB | Não |
| `DATA/PAK3BR2.AFS` | 1.43 GB | `BETA5-PTINFO` | 65,201 | 65,201 | 1.43 GB | Não |
| `DATA/PAK3BR3.AFS` | 976.03 MB | `BETA5-PTINFO` | 6,450 | 6,450 | 975.68 MB | Não |
| `DATA/PAK3BR4.AFS` | 419.57 MB | `BETA5-PTINFO` | 3,960 | 3,960 | 419.35 MB | Não |

### Arquivos AFS na Base (`BT3`)
| Arquivo AFS | Tamanho | Formato | Total Slots | Slots Não-Vazios | Payload Total |
|---|---:|---|---:|---:|---:|
| `DATA/PZS3US0.AFS` | 14.0 KB | `CRI-AFS` | 1 | 1 | 8.4 KB |
| `DATA/PZS3US1.AFS` | 1.36 GB | `CRI-AFS` | 3,399 | 3,399 | 1.36 GB |
| `DATA/PZS3US2.AFS` | 1.14 GB | `CRI-AFS` | 65,201 | 65,201 | 1.05 GB |

- **Total de slots AFS (Mod vs BT3):** `77,456` vs `68,601` (delta `+8,855`)

## 5. Próximo Passo para Port em C (`port/src/btbr_patches.c`)
- Conferir os code caves em `code_caves_disasm.txt` e portar cada função/tabela alterada para os hooks de `port/include/btbr_patches.h` e `port/src/btbr_patches.c`.
- Ajustar `BTBR_MAX_CHARS`, `BTBR_MAX_STAGES`, `BTBR_MAX_BGM` e `BTBR_MAX_COSTUMES` conforme as tabelas reais extraídas.
