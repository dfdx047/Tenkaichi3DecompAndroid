# Official Lua Scripts — Dragon Rage (BT3 & BT4)

> **🇧🇷 Português** · **🇺🇸 English** · **🇪🇸 Español**

---

## 🇧🇷 Português — Scripts Lua Oficiais (BT3 & BT4)

Esta pasta reúne todos os scripts Lua compatíveis com o **Dragon Rage** no **Budokai Tenkaichi 3** e **Budokai Tenkaichi 4**.
Os scripts do **BT3** e do **BT4** funcionam de forma **100% independente** (ativar um script no BT3 não altera o BT4 e vice-versa) e são **seguros no modo Online / Rollback**, pois não alteram a física nem a simulação da luta.

### Como instalar no Android
1. Baixe o arquivo `.zip` do script desejado nesta pasta (ou um arquivo `mod.lua` avulso).
2. Abra o **Dragon Rage** → escolha **BT3** ou **BT4** → **Mais** → **Mods** → aba **Scripts**.
3. Toque em **+ Adicionar** e selecione o `.zip` (ou `.lua`) baixado.
4. Ative ou desative o script pela chave na própria aba **Scripts**.

### Scripts incluídos
| Arquivo `.zip` | Pasta fonte | O que faz |
|---|---|---|
| [`modern_hud.zip`](modern_hud.zip) | [`modern_hud/`](modern_hud/) | Barras de vida e HUD modernas (**Sparking! ZERO** e **BT3 Rebuild** com indicador de carregamento **SPARKING! / MAX POWER!** e retratos dos personagens). |
| [`modern_camera.zip`](modern_camera.zip) | [`modern_camera/`](modern_camera/) | Câmera de batalha mais aberta e dinâmica estilo Sparking! ZERO. |
| [`modern_look.zip`](modern_look.zip) | [`modern_look/`](modern_look/) | Ajustes de iluminação 3D e brilho de aura (`bt3.look`). |
| [`skill_list.zip`](skill_list.zip) | [`skill_list/`](skill_list/) | Lista rápida de golpes/técnicas na tela durante a luta. |
| [`example_hud.zip`](example_hud.zip) | [`example_hud/`](example_hud/) | Modelo mínimo comentado para criar seu próprio HUD em Lua. |
| [`example_camera.zip`](example_camera.zip) | [`example_camera/`](example_camera/) | Modelo mínimo comentado para criar sua própria câmera em Lua. |
| [`sparking_vfx.zip`](sparking_vfx.zip) | [`sparking_vfx/`](sparking_vfx/) | Experimento 2D de efeitos de rajada em Lua (exemplo avançado com atlas PNG + `bt3.image` + `f.anim`). |

### Como criar seu próprio script (`mod.lua`)
1. Crie uma pasta (ex.: `meu_script/`) com um arquivo `mod.lua` (e, se quiser, imagens `.png` na mesma pasta).
2. Compacte em `.zip` (ou importe o `mod.lua` direto se não usar imagens).
3. Principais funções da API disponíveis no Dragon Rage:
   - `mod.on_frame(game)` — lógica por frame e iluminação 3D via `bt3.look{ energy = ..., rim = ... }`.
   - `mod.on_hud(hud, game)` — desenho 2D na tela: `hud.text`, `hud.rect`, `hud.band`, `hud.poly`, `hud.glow`, `hud.portrait`, `hud.image(img, x, y, w, h, ...)`.
   - `mod.on_camera(cam, game)` — ajustes de posição, distância e alvo da câmera.
   - `bt3.image("arquivo.png")` — carrega PNG da pasta do mod automaticamente no Android e PC.
   - Campos de cada lutador (`game.p1` / `game.p2`): `hp`, `max_hp`, `ki`, `max_ki`, `blast_stock`, `powered_up`, `anim` (`BtlAnim_GetId`), `char_id`, `screen_x`, `screen_y`.

```lua
local mod = {
  name    = "Meu Script",
  version = "1.0",
  author  = "SeuNome",
  about   = "Descrição curta do script.",
  settings = {
    { id = "ativo", label = "Ativar efeito", type = "toggle", default = true },
  },
}

function mod.on_hud(hud, game)
  if not mod.cfg.ativo or not game.in_battle then return end
  hud.text(24, 96, string.format("HP P1: %d", game.p1.hp), 16, 1, 0.85, 0.2, 1)
end

return mod
```

---

## 🇺🇸 English — Official Lua Scripts (BT3 & BT4)

This folder contains all official Lua scripts compatible with **Dragon Rage** on **Budokai Tenkaichi 3** and **Budokai Tenkaichi 4**.
BT3 and BT4 keep their **Mods & Scripts completely independent**, and all scripts are **Online / Rollback safe** (they never alter combat physics or simulation).

### How to install on Android
1. Download the `.zip` of any script from this folder (or a standalone `mod.lua`).
2. Open **Dragon Rage** → pick **BT3** or **BT4** → **More** → **Mods** → **Scripts** tab.
3. Tap **+ Add** and select the downloaded `.zip` (or `.lua`).
4. Toggle it on or off right inside the **Scripts** tab.

### Included scripts
- [`modern_hud.zip`](modern_hud.zip) — Modern **Sparking! ZERO** & **BT3 Rebuild** HUD (with fighter portraits & live **SPARKING! / MAX POWER!** buildup gauge).
- [`modern_camera.zip`](modern_camera.zip) — Dynamic wide battle camera.
- [`modern_look.zip`](modern_look.zip) — 3D lighting & aura look presets (`bt3.look`).
- [`skill_list.zip`](skill_list.zip) — On-screen quick move/skill reference.
- [`example_hud.zip`](example_hud.zip) / [`example_camera.zip`](example_camera.zip) — Minimal starter templates for building your own Lua HUD or camera script.
- [`sparking_vfx.zip`](sparking_vfx.zip) — Experimental 2D Lua beam VFX sample (demonstrates PNG sprite atlas + `bt3.image` + `f.anim`).

---

## 🇪🇸 Español — Scripts Lua Oficiales (BT3 & BT4)

Esta carpeta reúne los scripts Lua oficiales compatibles con **Dragon Rage** en **Budokai Tenkaichi 3** y **Budokai Tenkaichi 4**.
Los scripts de **BT3** y **BT4** son **100% independientes** entre sí y **seguros en el modo Online / Rollback** (no modifican la física ni la simulación del combate).

### Cómo instalar en Android
1. Descarga el archivo `.zip` del script que quieras desde esta carpeta (o un `mod.lua` suelto).
2. Abre **Dragon Rage** → elige **BT3** o **BT4** → **Más** → **Mods** → pestaña **Scripts**.
3. Toca **+ Añadir** y selecciona el `.zip` (o `.lua`) descargado.
4. Activa o desactiva el script desde la misma pestaña **Scripts**.

### Scripts incluidos
- [`modern_hud.zip`](modern_hud.zip) — HUD moderna (**Sparking! ZERO** y **BT3 Rebuild** con retratos y barra de carga **SPARKING! / MAX POWER!**).
- [`modern_camera.zip`](modern_camera.zip) — Cámara de combate dinámica y más abierta.
- [`modern_look.zip`](modern_look.zip) — Ajustes de iluminación 3D (`bt3.look`).
- [`skill_list.zip`](skill_list.zip) — Lista rápida de técnicas en pantalla.
- [`example_hud.zip`](example_hud.zip) / [`example_camera.zip`](example_camera.zip) — Plantillas mínimas para crear tu propia HUD o cámara en Lua.
- [`sparking_vfx.zip`](sparking_vfx.zip) — Experimento 2D de efectos de rayo en Lua (ejemplo con atlas PNG + `bt3.image` + `f.anim`).
