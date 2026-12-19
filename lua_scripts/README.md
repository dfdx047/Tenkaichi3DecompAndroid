# Scripts Lua Oficiais — DragonRage (BT3 & BT4)

Esta pasta reúne os scripts Lua compatíveis com o **DragonRage** no **Budokai Tenkaichi 3** e **Budokai Tenkaichi 4** (100% independentes entre si e seguros para o modo Online/Rollback).

## Como instalar no celular
1. Baixe o arquivo `.zip` do script desejado nesta pasta (ou um arquivo `mod.lua` avulso).
2. Abra o **DragonRage** → escolha **BT3** ou **BT4** → **Mais** → **Mods** → aba **Scripts**.
3. Toque em **+ Adicionar** e selecione o `.zip` (ou `.lua`) baixado.
4. Ative ou desative o script pela chave na própria aba **Scripts**.

## Scripts incluídos
- `modern_hud.zip` — Barra de vida e HUD estilo Sparking! ZERO / BT3 Rebuild.
- `modern_camera.zip` — Câmera de batalha mais aberta e dinâmica.
- `modern_look.zip` — Ajustes de iluminação 3D (`bt3.look`).
- `skill_list.zip` — Lista rápida de golpes/skills na tela.
- `example_hud.zip` — Modelo base mínimo para criar seu próprio HUD em Lua.
- `example_camera.zip` — Modelo base mínimo para criar sua própria câmera em Lua.
- `sparking_vfx.zip` — Experimento 2D de efeitos de rajada (com atlas PNG + `bt3.image`).

## Como criar seu próprio script (`mod.lua`)
Crie uma pasta (ex.: `meu_mod/`) com um arquivo `mod.lua` (e opcionalmente imagens `.png`) e compacte em `.zip`:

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

function mod.on_frame(game)
  -- Lógica por frame e iluminação 3D via bt3.look{ energy = ..., rim = ... }
end

function mod.on_hud(hud, game)
  -- Desenho na tela: hud.text, hud.image, hud.band, hud.poly, hud.glow, hud.portrait
end

function mod.on_camera(cam, game)
  -- Ajuste opcional de distância/ângulo de câmera
end

return mod
```
