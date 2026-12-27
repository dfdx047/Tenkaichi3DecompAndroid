# Status da Preparação — DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios)

Data: 2026-12-24  
Branch: `main` (**commits exclusivamente locais — `git push` NÃO executado**)

---

## 1. Resumo Executivo

Toda a infraestrutura da launcher, da engine nativa isolada (`libbtbr.so`) e da ferramenta automatizada de auditoria/diff binário MIPS (`tools/btbr_elf_diff.py`) está **100% pronta** para receber a ISO de **Dragon Ball Super: Budokai Tenkaichi — Versão Brasileira (Beta 5)** da **MaxBound Studios**, com **zero regressão** em **BT2 (`libbt2.so`)**, **BT3 (`libbt3.so`)** e **BT4 (`libbt4dec.so`)**.

---

## 2. Commits Locais e Arquivos Criados/Alterados

| Commit (local `main`) | Escopo | Principais Arquivos |
|---|---|---|
| `6b55d7ab` | **Etapa 1 — 4º Slot Oficial na Launcher (`BTBR`)** | `Game.kt`, `GamePaths.kt` (isolamento automático em `btbr/`), `IsoVerifier.kt`, `GameDataInstaller.kt`, `BtbrActivity.kt`, `AndroidManifest.xml`, `AppViewModel.kt`, `MainActivity.kt`, `GameActivity.kt`, `WelcomeScreen.kt`, `HomeScreen.kt`, `SettingsScreen.kt`, `Theme.kt`, `Type.kt`, `GameStyle.kt`, `PadTheme.kt`, `OverlayDrawer.kt`, `UnifiedPerfOverlay.kt`, `LauncherAudio.kt`, `RetroAchievements.kt`, `drawable-nodpi/welcome_art_btbr.webp`, `values{,-pt,-es}/strings_btbr.xml` (41 chaves idênticas nos 3 idiomas) |
| `13006964` | **Etapa 3 — Ferramenta de Diff ELF + AFS** | `tools/btbr_elf_diff.py`, `.gitignore` (`!/tools/btbr_elf_diff.py`, `/android/app/src/main/assets/btbr/`) |
| `842fc7f9` | **Etapa 2 — Engine Nativa Isolada (`libbtbr.so`)** | `port/include/btbr_patches.h`, `port/src/btbr_patches.c`, `port/src/plat_mem.c`, `port/src/headless.c`, `port/tools/android.py` (`--target btbr` com `-DDRAGONRAGE_BTBR=1`), `android/app/src/main/cpp/loader.c` (`:btbr -> libbtbr.so`), `android/app/build.gradle.kts` (`keepDebugSymbols += "**/libbtbr.so"`) |

---

## 3. Verificação da Engine Nativa (`libbtbr.so`) e Zero Regressão

- **Compilação isolada (`BT3_SKELETON=1 python3 port/tools/android.py --target btbr compile link loader install`):**
  - `458 of 458 sources; 0 failed`
  - `libbtbr.so` (`arm64-v8a`, 21.4 MB) instalada em `android/app/src/main/jniLibs/arm64-v8a/libbtbr.so`
  - Tabelas próprias (`libbt3.so.dat`, `libbt3.so.rel`, `libbt3.so.mem`, `engine/`) isoladas em `android/app/src/main/assets/btbr/`
  - 10 símbolos `Btbr_*` exportados em `libbtbr.so` (`Btbr_Init`, `Btbr_IsActive`, `Btbr_GetBuildTag`, `Btbr_GetTableLimits`, `Btbr_HookSelectCharCostume`, `Btbr_HookBattleFrame`, `Btbr_HookAiDodgePortal`, `Btbr_HookBeamClash`, `Btbr_HookCameraUpdate`, `Btbr_HookMenuDragon`)
  - **0 símbolos `Btbr_*` em `libbt3.so`** (`llvm-nm` limpo)
- **Integridade byte-a-byte das engines existentes (SHA-256 inalterados antes e depois):**
  - `libbt2.so`: `ccdcd6b30cdb948569181e8139404783d3a2c0f216534f226b7f574101e403ca`
  - `libbt3.so`: `640954509326fd57984605cfe9c184a231b5abb3f0ed865faee3f0333f7a1a84`
  - `libbt4dec.so`: `f2d47739e4edee9f16b1f87617bb2709ef2e01a41e56b4055a7c7d5a91280594`
  - `libdatachannel.so`: `743958b6e100b58696241cc9b6f21839ffa3b4e8ccf89bafc4df9376409a8673`
  - `libbtbr.so` (nova): `86927f3d0132f1a08b306e84a0e1b10f50ec0befd227fd000a74064950ea6611`
- **APK gerado e arquivado:**
  - `APK/teste/DragonRage-btbr-prep-debug.apk` (350 MB, assinado com `dragonrage-test.jks` para atualização por cima sem perda de saves)
  - Verificado via `unzip -l`: contém `libbt2.so`, `libbt2online.so`, `libbt3.so`, `libbt4dec.so`, `libbtbr.so`, `libdatachannel.so`, `libmain.so`, `libSDL3.so` e `assets/btbr/libbt3.so.{dat,mem,rel}`.

---

## 4. Autoteste da Ferramenta `tools/btbr_elf_diff.py`

**Confirmado funcionando nas ISOs locais** (`isos/SLUS_219.78.DBZBT4B14REV2ENG.iso` [5,51 GB, ISO9660 real] vs `isos/bt3_gamedata/disc`):

- **Símbolos MIPS carregados do repositório (`config/`):** `8.317`
- **Similaridade global ELF (`SLUS_219.78` vs `SLUS_216.78`):** `99.6557%` (`.text` `99.6202%`, `.rodata` `99.6829%`, `.data` `99.9939%`, `.vutext` `100.0000%`)
- **Overlay `BIN/DBZP.BIN`:** `98.3640%` idêntico
- **Mapeamento cirúrgico:** `461` blocos alterados, `145` hooks de desvio MIPS injetados (`j`/`jal`/`beq`/`bne`), `80` code caves descobertos (17 internos no `.text` + 63 externos em overlay/RAM)
- **Disassembly automático:** gerado via `llvm-objdump` (`/usr/bin/llvm-objdump`) em `reports/btbr_selftest_bt4_vs_bt3/code_caves_disasm.txt`
- **Auditoria AFS (CRI-AFS + DBZ4-IDX):** `116.678` slots no mod (`PZS4US0..3.AFS` via `DBZ4-IDX`) vs `68.601` slots no BT3 (`PZS3US0..2.AFS` via `CRI-AFS`), delta `+48.077`
- **Artefatos do autoteste:** `reports/btbr_selftest_bt4_vs_bt3/SUMMARY.md`, `iso_tree.txt`, `code_caves_disasm.txt`, `hooks_and_caves.json`.

### Comando de 1 linha para rodar assim que a ISO da Beta 5 terminar de baixar

```bash
python3 tools/btbr_elf_diff.py --mod-iso "<CAMINHO_PARA_DBSBT_BETA5.iso>" --bt3-iso isos/bt3_gamedata/disc --bt4-iso isos/SLUS_219.78.DBZBT4B14REV2ENG.iso --out reports/btbr_beta5_audit/
```

*(Caso também tenha a ISO BT3 avulsa em arquivo `.iso`, basta trocar `isos/bt3_gamedata/disc` pelo caminho do `.iso` — o script aceita ambos.)*

---

## 5. Validação em Bancada Real (Xiaomi Mi A3 + AYN Odin 3)

- **Xiaomi Mi A3 (`192.168.1.136:5555`, Adreno 610, tela 20:9 `720x1560`) — INSTALADO POR CIMA (`adb install -r`) E VALIDADO ✅**
  - Saves e configurações anteriores 100% preservados (`versionName=1.2.1`, assinatura compatível).
  - WelcomeScreen com **4 slots** validado em **retrato (20:9)** e **paisagem (20:9)**, navegável por **D-Pad / controle físico** e **touchscreen**, sem cortes ou sobreposições.
  - Diretório isolado criado e verificado no aparelho: `/sdcard/Android/data/com.dfdx047.dragonrage/files/btbr/` (`gamedata/`, `saves/`, `textures/`, `textures_off/`, `modlib/`, `mods/`, `charmods/`, `stages/`, `songs/`, `bt3_settings.txt`, `app_activity.txt`).
  - Telas **Home**, **Mais**, **Texturas**, **Mods**, **Ajustes** (com créditos **MaxBound Studios · Versão Brasileira** e pasta `.../files/btbr`) e seletor de ISO abrindo sem crash.
  - **Regressão BT3 (`libbt3.so`):** carregou via `libmain.so` novo com Vulkan (Adreno 610), **60 FPS (99%)**, zero crashes.
  - **Regressão BT4 (`libbt4dec.so`):** carregou via `libmain.so` novo com Vulkan (Adreno 610), **60 FPS (100%)**, zero crashes.
  - **Prints salvos em `dumps/btbr_prep/imagens/`:**
    - `01_mia3_welcome_4slots.png` / `02_mia3_welcome_btbr_focused.png` / `11a_mia3_welcome_4slots_landscape.png`
    - `03_mia3_btbr_home.png` / `04_mia3_btbr_home_data.png` / `05_mia3_btbr_more.png`
    - `06_mia3_btbr_textures.png` / `07_mia3_btbr_mods.png` / `08_mia3_btbr_settings.png` / `09_mia3_btbr_iso_picker.png`
    - `10_mia3_bt3_regression.png` (BT3 60 FPS) / `11_mia3_bt4_home.png` / `12_mia3_bt4_regression.png` (BT4 60 FPS)
- **AYN Odin 3 (`192.168.1.247:5555`, Adreno 830) — OFFLINE NA REDE / SEM USB DURANTE ESTA SESSÃO ⚠️**
  - `adb connect 192.168.1.247:5555` retornou `No route to host` e não estava conectado via USB (`lsusb` vazio). `fan_mode` não foi tocado e nenhum outro aparelho da rede (como `PTP_N49` ou `RG Cube`) foi acessado.
  - Assim que o Odin 3 estiver ligado na rede ou USB, instale por cima preservando 100% dos saves com:
    ```bash
    adb connect 192.168.1.247:5555 && adb -s 192.168.1.247:5555 install -r APK/teste/DragonRage-btbr-prep-debug.apk
    ```
