-- DragonRage Sparking! ZERO Battle VFX (with DragonRage Golden-Cyan Signature)
-- 100% deterministic math (zero math.random -> safe for online/rollback & CrossPlay).
-- Brings cinematic Sparking! ZERO battle atmosphere to BT3 & BT4:
--   1. Super Kamehameha / Beam Bursts: sky darkening + volumetric energy bounce (bt3.look),
--      radial anime speed lines (white/cyan + subtle DragonRage gold accent), concentric
--      expanding shockwave rings, and wind-whipped grass silhouettes along the lower edge;
--   2. High-Speed Dash & Ki Charge: golden-cyan speed streaks + ground dust & swaying grass kickup;
--   3. Melee Impacts & Combo Barrages: crisp anime starburst flashes, curved white shockwave
--      arcs, and expanding warm ochre dust/smoke clouds on heavy hits.

local sin, cos, sqrt, floor, min, max, pi = math.sin, math.cos, math.sqrt, math.floor, math.min, math.max, math.pi
local function clamp01(v) return v < 0 and 0 or v > 1 and 1 or v end

-- Deterministic pseudo-random in [0, 1]
local function hash01(n)
    local x = sin(n * 127.1 + 311.7) * 43758.5453123
    return x - floor(x)
end

local function rgba(r, g, b, a)
    local A = floor(255 * clamp01(a) + 0.5)
    local R = floor(r); R = R < 0 and 0 or R > 255 and 255 or R
    local G = floor(g); G = G < 0 and 0 or G > 255 and 255 or G
    local B = floor(b); B = B < 0 and 0 or B > 255 and 255 or B
    return (R << 24) | (G << 16) | (B << 8) | A
end

-- Per-side tracked fight telemetry
local st = { {}, {} }
local beamAt, beamSide, beamKind = -10, 1, 0 -- beamKind: 1 super cyan, 2 ultimate gold-cyan
local dashEnergy = 0
local chargeEnergy = 0
local lastBattle = false

-- Pool of up to 8 short-lived impact bursts (starburst + slash arc + dust puffs)
local bursts = {}
local burstSeq = 0

local function spawn_burst(now, heavy, side, combo)
    burstSeq = burstSeq + 1
    local h1 = hash01(burstSeq * 17.3 + side * 5.1)
    local h2 = hash01(burstSeq * 31.7 + combo * 3.7)
    -- Place around mid-action arena zone without ever covering the HUD bars at top
    local nx = (side == 1 and 0.54 or 0.46) + (h1 - 0.5) * 0.24
    local ny = 0.50 + (h2 - 0.5) * 0.22
    local ang = (hash01(burstSeq * 53.1) - 0.5) * pi * 1.4
    bursts[(burstSeq % 8) + 1] = {
        at = now,
        heavy = heavy,
        nx = nx,
        ny = ny,
        ang = ang,
        seed = burstSeq,
    }
end

-- Wind-whipped silhouetted grass blades & dust along the lower screen edge (Sparking! ZERO signature)
local function draw_grass_kickup(hud, W, H, U, now, intensity, windDir, beamBoost)
    if intensity <= 0.04 then return end
    local count = floor(14 + 14 * intensity)
    local baseY = H + 4 * U
    for i = 1, count do
        local u = (i - 0.5) / count
        local jitter = (hash01(i * 13.7) - 0.5) * (W / count) * 0.75
        local x0 = u * W + jitter
        local hBlade = (26 + 44 * hash01(i * 29.3)) * U * (0.55 + 0.55 * intensity)
        local sway = sin(now * (14 + 6 * hash01(i * 7.1)) + i * 1.9) * 14 * U * intensity
        local bend = (windDir * (28 + 38 * intensity) * U) + sway
        local xMid = x0 + bend * 0.42
        local yMid = baseY - hBlade * 0.54
        local xTip = x0 + bend
        local yTip = baseY - hBlade
        local baseW = (4.2 + 3.2 * hash01(i * 41.1)) * U
        -- Deep backlit silhouette with subtle cyan-gold rim tint during beams
        local cDark = beamBoost > 0.2
            and rgba(10, 24, 46, 0.74 * intensity)
            or rgba(12, 22, 18, 0.66 * intensity)
        local cTip = beamBoost > 0.2
            and rgba(52, 148, 210, 0.58 * intensity)
            or rgba(36, 78, 52, 0.48 * intensity)
        hud.poly({
            { x0 - baseW, baseY },
            { x0 + baseW, baseY },
            { xMid + baseW * 0.45, yMid },
            { xTip, yTip },
            { xMid - baseW * 0.45, yMid },
        }, cDark)
        hud.line(xMid, yMid, xTip, yTip, cTip, 1.4 * U)
    end
    -- Rising ground dust & debris flecks swept upward by the shockwave
    local flecks = floor(8 + 10 * intensity)
    for k = 1, flecks do
        local prog = (now * (1.35 + 0.7 * hash01(k * 19.1)) + hash01(k * 73.3)) % 1.0
        local fx = hash01(k * 43.7 + floor(now * 1.5) * 0.1) * W + windDir * prog * 140 * U
        local fy = H - prog * (115 + 90 * intensity) * U
        local fa = sin(pi * prog) * 0.55 * intensity
        local fr = (2.2 + 3.0 * (1 - prog)) * U
        local fc = beamBoost > 0.2
            and rgba(160, 232, 255, fa)
            or rgba(210, 184, 132, fa)
        hud.disc(fx, fy, fr, fc)
    end
end

-- Super Kamehameha / Beam Burst: radial anime speed lines + concentric expanding shockwave rings
local function draw_beam_fx(hud, W, H, U, now, k, kind)
    if k <= 0.02 then return end
    local cx, cy = W * 0.50, H * 0.47
    local maxR = sqrt(W * W + H * H) * 0.58

    -- Subtle atmospheric edge darkening so the beam pops dramatically
    local edgeH = H * 0.18
    local vigTop = rgba(4, 12, 28, 0.34 * k)
    local vigZero = rgba(4, 12, 28, 0.0)
    hud.band({ { 0, 0 }, { W, 0 } }, { { 0, edgeH }, { W, edgeH } }, { vigTop, vigTop }, { vigZero, vigZero })
    hud.band({ { 0, H - edgeH }, { W, H - edgeH } }, { { 0, H }, { W, H } }, { vigZero, vigZero }, { vigTop, vigTop })

    -- Concentric expanding shockwave rings (3 staggered waves; cyan-white + subtle DragonRage gold inner corona)
    local ringCount = 3
    for rIdx = 1, ringCount do
        local u = ((now * 1.65) + (rIdx - 1) / ringCount) % 1.0
        local rad = (48 + u * 310) * U
        local ra = sin(pi * u) * 0.68 * k
        if ra > 0.02 then
            local cOuter = (kind == 2 and rIdx == 2)
                and rgba(255, 214, 96, ra * 0.72)
                or rgba(86, 218, 255, ra * 0.78)
            local cInner = rgba(235, 252, 255, ra)
            hud.circle(cx, cy, rad, cOuter, (6.5 * (1.0 - 0.5 * u)) * U)
            hud.circle(cx, cy, rad * 0.96, cInner, (2.2 * (1.0 - 0.4 * u)) * U)
        end
    end

    -- Radial anime speed lines snapping around the screen perimeter (never obscuring the center duel)
    local fb = floor(now * 20)
    local lines = 34
    for i = 1, lines do
        local a = (2 * pi * i / lines) + (hash01(i * 11.3 + fb * 7.7) - 0.5) * 0.09
        local ca, sa = cos(a), sin(a)
        local innerR = (210 + 135 * hash01(i * 23.1 + fb * 13.9)) * U
        local outerR = maxR
        local x0, y0 = cx + ca * innerR, cy + sa * innerR
        local x1, y1 = cx + ca * outerR, cy + sa * outerR
        local la = (0.36 + 0.50 * hash01(i * 37.7 + fb * 5.3)) * k
        local isGold = (i % 7 == 0) -- DragonRage subtle golden-amber signature accent
        local cLine = isGold
            and rgba(255, 224, 118, la * 0.85)
            or ((i % 2 == 0) and rgba(242, 252, 255, la) or rgba(104, 224, 255, la * 0.90))
        local th = (1.3 + 2.0 * hash01(i * 47.9 + fb * 3.1)) * U
        hud.line(x0, y0, x1, y1, cLine, th)
    end
end

-- High-speed dash / Ki charge border streaks
local function draw_dash_streaks(hud, W, H, U, now, k, golden)
    if k <= 0.04 then return end
    local cx, cy = W * 0.5, H * 0.52
    local maxR = sqrt(W * W + H * H) * 0.56
    local fb = floor(now * 16)
    local lines = 18
    for i = 1, lines do
        local a = (2 * pi * i / lines) + (hash01(i * 19.7 + fb * 5.1) - 0.5) * 0.14
        local ca, sa = cos(a), sin(a)
        local innerR = (290 + 110 * hash01(i * 31.3 + fb * 9.7)) * U
        local x0, y0 = cx + ca * innerR, cy + sa * innerR
        local x1, y1 = cx + ca * maxR, cy + sa * maxR
        local la = (0.24 + 0.34 * hash01(i * 13.1 + fb * 7.3)) * k
        local c = golden
            and ((i % 3 == 0) and rgba(255, 244, 180, la) or rgba(255, 206, 68, la * 0.88))
            or ((i % 3 == 0) and rgba(255, 226, 120, la * 0.72) or rgba(120, 232, 255, la * 0.85))
        hud.line(x0, y0, x1, y1, c, (1.4 + 1.4 * hash01(i * 29.1)) * U)
    end
end

-- Melee impact starbursts, curved white shockwave arcs, and warm ochre dust/smoke clouds
local function draw_impacts(hud, W, H, U, now, scale)
    for i = 1, 8 do
        local b = bursts[i]
        if b then
            local age = now - b.at
            local dur = b.heavy and 0.42 or 0.24
            if age >= 0 and age < dur then
                local u = age / dur
                local fade = 1.0 - u
                local cx, cy = b.nx * W, b.ny * H

                -- 1. Expanding warm brown/ochre dust & smoke puffs (especially on heavy hits / barrages)
                if b.heavy or u > 0.08 then
                    local puffN = b.heavy and 5 or 3
                    local dustFade = sin(pi * clamp01(u * 1.1)) * (b.heavy and 0.58 or 0.36) * scale
                    for p = 1, puffN do
                        local pa = b.ang + (p - 1) * (2 * pi / puffN) + hash01(b.seed * 7.1 + p * 11.3) * 0.5
                        local dist = (14 + (b.heavy and 72 or 38) * u) * U
                        local px = cx + cos(pa) * dist
                        local py = cy + sin(pa) * dist * 0.78
                        local pr = (14 + (b.heavy and 30 or 16) * u) * U * (0.7 + 0.5 * hash01(b.seed + p * 19.7))
                        hud.glow(px, py, pr * 1.35, rgba(168, 130, 88, dustFade), rgba(112, 84, 54, 0.0))
                    end
                end

                -- 2. Curved white directional impact shockwave arc
                if u < 0.72 then
                    local au = u / 0.72
                    local arcA = (1.0 - au) * 0.86 * scale
                    local arcR = (28 + (b.heavy and 78 or 48) * au) * U
                    local pts = {}
                    for s = 0, 8 do
                        local a = b.ang - 0.85 + 1.70 * (s / 8)
                        pts[#pts + 1] = { cx + cos(a) * arcR, cy + sin(a) * arcR * 0.82 }
                    end
                    hud.path(pts, rgba(145, 232, 255, arcA * 0.55), (5.5 * (1 - 0.5 * au)) * U, false)
                    hud.path(pts, rgba(255, 255, 255, arcA), (2.4 * (1 - 0.4 * au)) * U, false)
                end

                -- 3. Punchy 8-ray anime starburst flash (pure white core + DragonRage golden-cyan accent)
                if u < 0.52 then
                    local su = u / 0.52
                    local sa = (1.0 - su) * scale
                    local rayR = (b.heavy and 82 or 48) * U * (0.45 + 0.75 * su)
                    hud.glow(cx, cy, rayR * 0.85, rgba(255, 234, 152, 0.58 * sa), rgba(255, 196, 68, 0.0))
                    for r = 0, 7 do
                        local ra = b.ang + r * (pi / 4)
                        local mult = (r % 2 == 0) and 1.15 or 0.68
                        local dx, dy = cos(ra) * rayR * mult, sin(ra) * rayR * mult
                        hud.line(cx - dx * 0.25, cy - dy * 0.25, cx + dx, cy + dy,
                                 rgba(255, 218, 96, 0.68 * sa), (3.8 * (1 - su * 0.5)) * U)
                        hud.line(cx - dx * 0.15, cy - dy * 0.15, cx + dx * 0.86, cy + dy * 0.86,
                                 rgba(255, 255, 255, sa), (1.8 * (1 - su * 0.4)) * U)
                    end
                    hud.disc(cx, cy, rayR * 0.22 * (1.0 - su * 0.4), rgba(255, 255, 255, sa))
                end
            end
        end
    end
end

return {
    name = "Sparking! ZERO Battle VFX (DragonRage)",
    version = "1.0",
    author = "Dragon Rage",
    description = "Efeitos cinematograficos de batalha estilo Sparking! ZERO com identidade DragonRage: feixes/Kamehameha com linhas de velocidade e aneis, impactos com starburst/poeira e grama/vento no chao.",
    settings = {
        { id = "intensity", label = "Intensidade VFX", type = "slider", min = 20, max = 100, step = 10, default = 85 },
        { id = "beam_fx", label = "Efeitos de Kamehameha / Feixes", type = "toggle", default = true },
        { id = "impact_fx", label = "Impactos, Starburst e Poeira", type = "toggle", default = true },
        { id = "grass_fx", label = "Grama e Vento no Chao", type = "toggle", default = true },
        { id = "cinematic_look", label = "Iluminacao Energetica GPU (Pesado em Adreno 6xx)", type = "toggle", default = false },
    },

    on_hud = function(hud, game)
        local now = game.time or 0
        local on = game.battle and game.hud_shown
        if not on then
            if lastBattle then
                lastBattle = false
                st = { {}, {} }
                bursts = {}
                beamAt = -10
                dashEnergy = 0
                chargeEnergy = 0
            end
            return
        end
        if not lastBattle then
            lastBattle = true
            st = { {}, {} }
            bursts = {}
            beamAt = -10
            dashEnergy = 0
            chargeEnergy = 0
        end

        local intensity = (bt3.setting("intensity") or 85) / 100.0
        local wantBeam = bt3.setting("beam_fx") ~= false
        local wantImpact = bt3.setting("impact_fx") ~= false
        local wantGrass = bt3.setting("grass_fx") ~= false
        local wantLook = bt3.setting("cinematic_look") == true

        local W, H = hud.w, hud.h
        local U = H / 940.0
        local anyCharge, anyPowered, lowGround, maxSpeed = false, false, false, 0.0
        local windDir = 1.0

        for side = 1, 2 do
            local f = game.fighters and game.fighters[side]
            if f then
                local s = st[side]
                local dt = s.at and (now - s.at) or 0.016
                if dt <= 0.001 or dt > 0.2 then dt = 0.016 end
                s.at = now

                local hp = f.hp or 0
                local ki = f.ki or 0
                local mp = f.max_power or 0
                local hits = f.hud_hits or f.combo_hits or 0
                local hseq = f.hit_seq or 0

                if s.init then
                    -- Detect Super / Ultimate beam launch via sudden Ki expenditure (>= 1.8 Ki bars in one burst)
                    local dKi = ki - s.ki
                    local dMp = mp - s.mp
                    if dKi <= -36000 then
                        beamAt = now
                        beamSide = side
                        beamKind = 1
                    elseif s.powered and not f.powered_up and dMp < -12000 then
                        beamAt = now
                        beamSide = side
                        beamKind = 2
                    end

                    -- Detect melee hits & damage bursts
                    local dHp = hp - s.hp
                    if wantImpact and ((hseq ~= s.hseq and hits >= 1) or dHp <= -220) then
                        local heavy = (dHp <= -720) or (hits >= 4 and (hits % 2 == 1))
                        spawn_burst(now, heavy, side, hits)
                    end

                    -- Compute 3D world speed & ground proximity
                    if f.pos and s.px then
                        local dx = (f.pos.x or 0) - s.px
                        local dy = (f.pos.y or 0) - s.py
                        local dz = (f.pos.z or 0) - s.pz
                        local spd = sqrt(dx * dx + dy * dy + dz * dz) / dt
                        if spd > maxSpeed then
                            maxSpeed = spd
                            windDir = dx >= 0 and -1.0 or 1.0
                        end
                    end
                end

                s.init = true
                s.hp, s.ki, s.mp, s.hseq, s.powered = hp, ki, mp, hseq, f.powered_up and true or false
                if f.pos then
                    s.px, s.py, s.pz = f.pos.x or 0, f.pos.y or 0, f.pos.z or 0
                    if (f.pos.y or 0) < 160 then lowGround = true end
                end
                if f.charging or f.charge_held then anyCharge = true end
                if f.powered_up then anyPowered = true end
            end
        end

        -- Smooth dash & charge energy envelopes
        local dashTarget = (maxSpeed > 420) and clamp01((maxSpeed - 420) / 550) or 0
        dashEnergy = dashEnergy + (dashTarget - dashEnergy) * 0.22
        local chTarget = (anyCharge or anyPowered) and (anyPowered and 0.90 or 0.65) or 0
        chargeEnergy = chargeEnergy + (chTarget - chargeEnergy) * 0.16

        -- Beam burst envelope (2.3s punchy cinematic burst)
        local beamAge = now - beamAt
        local beamK = 0
        if beamAge >= 0 and beamAge < 2.35 then
            if beamAge < 0.14 then
                beamK = beamAge / 0.14
            elseif beamAge > 1.75 then
                beamK = (2.35 - beamAge) / 0.60
            else
                beamK = 1.0
            end
            beamK = clamp01(beamK) * intensity
        end

        -- Apply Sparking! ZERO volumetric energy lighting (skip continuous grade.frag on Lite/weak GPUs like Adreno 610 so 1x 30 FPS stays 100% locked!)
        local isLite = (bt3.app_setting and bt3.app_setting("dr_lite", 0) ~= 0)
        if wantLook and bt3.look and (not isLite or beamK > 0.05) then
            local surge = max(beamK, chargeEnergy * 0.7)
            bt3.look({
                vivid = floor(32 + 18 * surge),
                ambient = 0,
                energy = floor(76 + 24 * surge),
                energy_light = floor(86 + 14 * surge),
                rim = floor(28 + 38 * surge),
                rim_color = anyPowered and 0xFFE47CFF or 0x7AE4FFFF,
            })
        end

        -- Draw battle VFX layers
        if wantBeam and beamK > 0.02 then
            draw_beam_fx(hud, W, H, U, now, beamK, beamKind)
        end
        local streakK = max(dashEnergy * 0.85, chargeEnergy * 0.55) * intensity
        if streakK > 0.05 and beamK < 0.35 then
            draw_dash_streaks(hud, W, H, U, now, streakK, anyPowered or anyCharge)
        end
        if wantImpact then
            draw_impacts(hud, W, H, U, now, intensity)
        end
        if wantGrass and lowGround then
            local gInt = max(beamK * 0.95, max(dashEnergy * 0.80, chargeEnergy * 0.65)) * intensity
            draw_grass_kickup(hud, W, H, U, now, gInt, windDir, beamK)
        end
    end,
}
