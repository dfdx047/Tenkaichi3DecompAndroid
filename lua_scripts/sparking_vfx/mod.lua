-- Sparking! ZERO Beam VFX v3.0 (Ultra-Lightweight, BT3 & BT4)
-- Renders authentic Sparking! ZERO beam/blast effects (charge spiral swirl, fiery plasma aura,
-- distant concentric spiral vortex, razor-sharp white anime speed lines "rasgos de luz",
-- and subtle backlit bottom grass) for ALL beam/blast Supers & Ultimates.
-- Optimized for mobile GPUs: compact 512px PNG atlases (<3.2 MB VRAM), <60 triangles total,
-- zero full-screen overdraw, and strict caster-on-screen gating so it NEVER glitches on victims.

local mod = {
    name    = "Sparking! ZERO Beam VFX",
    version = "3.0",
    author  = "DragonRage",
    about   = "Efeitos de rajada estilo Sparking! ZERO (carga em espiral, aura de plasma, vortice distante e rasgos de luz) otimizados para celulares.",
    settings = {
        { id = "intensity",   label = "Intensidade (%)",        type = "slider", min = 40, max = 130, step = 10, default = 100,
          tip = "Opacidade e brilho geral dos efeitos de rajada." },
        { id = "speed_lines", label = "Rasgos de luz (linhas)", type = "toggle", default = true,
          tip = "Linhas radiais brancas de velocidade estilo anime durante a rajada." },
        { id = "vortex",      label = "Vortice e espiral",      type = "toggle", default = true,
          tip = "Redemoinho de carga ao redor do personagem e espiral na ponta do raio." },
        { id = "grass",       label = "Silhueta de grama",      type = "toggle", default = true,
          tip = "Grama escura iluminada na borda inferior da tela durante o golpe." },
    },
}

local abs, cos, sin, floor, min, max, sqrt = math.abs, math.cos, math.sin, math.floor, math.min, math.max, math.sqrt
local PI2 = math.pi * 2.0

-- Lightweight 512x512 (2x2 frames) & 512x64 RGBA PNG sprites
local img_swirl  = bt3.image("charge_swirl.png")
local img_vortex = bt3.image("target_vortex.png")
local img_flare  = bt3.image("base_flare.png")
local img_grass  = bt3.image("grass_edge.png")

local PALETTES = {
    cyan = {
        swirl  = { 105, 232, 255 },
        flare  = {  42, 156, 255 },
        vortex = { 130, 242, 255 },
        streak = {  85, 208, 255 },
        rim    = 0x48C8FFFF,
    },
    gold = {
        swirl  = { 255, 232, 115 },
        flare  = { 255, 192,  35 },
        vortex = { 255, 242, 145 },
        streak = { 255, 224,  90 },
        rim    = 0xFFD848FF,
    },
    violet = {
        swirl  = { 218, 128, 255 },
        flare  = { 178,  68, 255 },
        vortex = { 235, 168, 255 },
        streak = { 210, 115, 255 },
        rim    = 0xC868FFFF,
    },
    crimson = {
        swirl  = { 255, 118, 118 },
        flare  = { 255,  50,  64 },
        vortex = { 255, 158, 148 },
        streak = { 255,  98,  98 },
        rim    = 0xFF5560FF,
    },
    emerald = {
        swirl  = { 112, 255, 168 },
        flare  = {  48, 228, 108 },
        vortex = { 158, 255, 198 },
        streak = {  98, 248, 148 },
        rim    = 0x55FF98FF,
    },
}

local function rgba(r, g, b, a)
    local rr = floor(max(0, min(255, r)))
    local gg = floor(max(0, min(255, g)))
    local bb = floor(max(0, min(255, b)))
    local aa = floor(max(0, min(255, a * 255)))
    return rr * 16777216 + gg * 65536 + bb * 256 + aa
end

local function clamp(v, lo, hi)
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end

local function lerp(a, b, t)
    return a + (b - a) * t
end

local function pick_palette(move_name)
    if not move_name or move_name == "" then return PALETTES.cyan end
    local n = string.lower(move_name)
    if n:find("final flash") or n:find("masenko") or n:find("dodon") or n:find("tri%-beam")
        or n:find("kikoho") or n:find("burning") or n:find("hellzone") or n:find("heat dome")
        or n:find("electric") or n:find("golden") or n:find("solar") or n:find("finish buster")
        or n:find("shining") or n:find("yellow") or n:find("brave") or n:find("double sunday")
        or n:find("scatter") or n:find("bomber") or n:find("super explosive") then
        return PALETTES.gold
    end
    if n:find("galick") or n:find("garlic") or n:find("special beam") or n:find("makanko")
        or n:find("black") or n:find("rose") or n:find("guilty") or n:find("dark")
        or n:find("evil") or n:find("dirty") or n:find("death ball") or n:find("revenge")
        or n:find("hell") or n:find("chaos") or n:find("purple") or n:find("violet")
        or n:find("finger") or n:find("present") or n:find("saturday") or n:find("weekend")
        or n:find("vice") then
        return PALETTES.violet
    end
    if n:find("kaioken") or n:find("x10") or n:find("x4") or n:find("times")
        or n:find("death beam") or n:find("supernova") or n:find("nova") or n:find("crusher")
        or n:find("planet") or n:find("crimson") or n:find("red") or n:find("prominence")
        or n:find("tyrant") or n:find("emperor") or n:find("vanishing") or n:find("flame")
        or n:find("blood") or n:find("magma") or n:find("inferno") or n:find("blaze") then
        return PALETTES.crimson
    end
    if n:find("omega") or n:find("eraser") or n:find("gigantic") or n:find("blaster")
        or n:find("broly") or n:find("green") or n:find("emerald") or n:find("photon")
        or n:find("android") or n:find("wild") or n:find("acid") then
        return PALETTES.emerald
    end
    return PALETTES.cyan
end

-- Exact beam/blast action IDs from src/battle/btl_act_f.c (BT3 & BT4 identical!):
--   0x106..0x11A = Beam / WarpBeam / LongBeam / ChargeBeam / RepeatBeam / QuickBeam / QuickLongBeam
--   0x130..0x132 + anim 0x16C/0x16E/0x170 = Beam Clash struggle
local function classify_beam_phase(f, act_age)
    local act = f.action or 0
    local anim = f.anim or 0

    if act >= 0x130 and act <= 0x132 then
        if anim == 0x16C or anim == 0x16E or anim == 0x170 then
            return "fire", 3
        end
        return nil, 0
    end

    if act < 0x106 or act > 0x11A then
        return nil, 0
    end

    local slot = 3 + ((act - 0x106) % 3)

    if anim >= 0x105 and anim < 0x16B then
        local off = (anim - 0x105) % 0x22
        local step = (off < 21) and (off % 7) or off
        if step == 0 or step == 1 then
            return "charge", slot
        elseif step == 2 then
            return "flash", slot
        elseif step == 3 or step == 4 or step == 5 then
            return "fire", slot
        elseif step == 6 then
            return "end", slot
        end
    end

    if act >= 0x115 then
        return (act_age < 0.22) and "flash" or "fire", slot
    end
    if act_age < 0.70 then
        return "charge", slot
    elseif act_age < 0.95 then
        return "flash", slot
    end
    return "fire", slot
end

local st = {
    last_t       = 0,
    active_side  = 0,
    phase        = "none",
    act_start_t  = 0,
    fire_start_t = 0,
    charge_alpha = 0,
    fire_alpha   = 0,
    flash_alpha  = 0,
    palette      = PALETTES.cyan,
    cx = 0.62, cy = 0.68,
    tx = 0.36, ty = 0.28,
    dir_x = -0.24, dir_y = -0.34,
    has_pos = false,
}

-- 22 crisp anime radial speed lines (1 triangle each via hud.poly = 22 triangles total!)
local RAYS = {}
do
    local count = 22
    for i = 1, count do
        local a = ((i - 0.5) / count) * PI2 + sin(i * 12.9898) * 0.055
        RAYS[i] = {
            ca    = cos(a),
            sa    = sin(a),
            r_in  = 0.23 + abs(sin(i * 7.31)) * 0.16,
            width = 2.6 + abs(cos(i * 4.17)) * 3.6,
            alpha = 0.80 + abs(sin(i * 3.73)) * 0.18,
            phase = i * 1.618,
        }
    end
end

-- 6 lightweight floating energy specks for charge phase (hud.disc, ultra cheap)
local ORBS = {}
do
    for i = 1, 6 do
        ORBS[i] = {
            x0    = 0.14 + ((i * 0.6180339) % 1.0) * 0.72,
            y0    = 0.22 + ((i * 0.3819660 + 0.15) % 1.0) * 0.58,
            rad   = 2.8 + (i % 3) * 1.4,
            speed = 0.6 + (i % 3) * 0.2,
            phase = i * 2.13,
        }
    end
end

-- Draw one frame (0..3) from a compact 2x2 (512x512) PNG sprite atlas
local function draw_atlas2x2(hud, img, frame_idx, cx, cy, w, h, tint, flip)
    if not img then return end
    local idx = floor(frame_idx) % 4
    local col = idx % 2
    local row = floor(idx / 2)
    local u0 = col * 0.5
    local v0 = row * 0.5
    hud.image(img, cx - w * 0.5, cy - h * 0.5, w, h, {
        u0 = u0, v0 = v0, u1 = u0 + 0.5, v1 = v0 + 0.5,
        tint = tint,
        flip = flip or false,
    })
end

function mod.on_frame(s)
    local now = s.time or 0
    local dt = now - st.last_t
    if dt <= 0 or dt > 0.2 then dt = 1.0 / 60.0 end
    st.last_t = now

    if not s.battle or s.split or not s.fighters or not s.fighters[1] or not s.fighters[2] then
        st.active_side  = 0
        st.phase        = "none"
        st.charge_alpha = 0
        st.fire_alpha   = 0
        st.flash_alpha  = 0
        st.has_pos      = false
        return
    end

    local found_side = 0
    local found_phase = nil
    local found_slot = 3
    local order = (st.active_side == 2) and { 2, 1 } or { 1, 2 }

    for _, side in ipairs(order) do
        local f = s.fighters[side]
        -- STRICT CASTER-ON-SCREEN GATE: never draw fake speed lines or vortex when camera cuts to victim!
        if f and f.on_screen then
            local age = (st.active_side == side) and (now - st.act_start_t) or 0
            local ph, slot = classify_beam_phase(f, age)
            if ph and ph ~= "end" then
                found_side  = side
                found_phase = ph
                found_slot  = slot
                break
            end
        end
    end

    if found_side > 0 then
        local caster = s.fighters[found_side]
        local foe    = s.fighters[3 - found_side]

        if st.active_side ~= found_side then
            st.active_side  = found_side
            st.act_start_t  = now
            st.fire_start_t = 0
            st.has_pos      = false
            local mv = caster.moves and caster.moves[found_slot]
            st.palette = pick_palette(mv and mv.name or "")
        end

        if (found_phase == "flash" or found_phase == "fire") and st.fire_start_t == 0 then
            st.fire_start_t = now
        end
        st.phase = found_phase

        local ncx = clamp(caster.sx or 0.62, 0.14, 0.86)
        local ncy = clamp(caster.sy or 0.68, 0.24, 0.84)
        local ntx, nty
        -- Use exact projected foe screen direction whenever available (even slightly off-screen),
        -- and remember last known direction so the distant vortex NEVER flips behind the caster's back!
        if foe and foe.sx ~= nil and foe.sy ~= nil then
            local raw_dx = foe.sx - ncx
            local raw_dy = foe.sy - ncy
            local raw_d  = sqrt(raw_dx * raw_dx + raw_dy * raw_dy)
            if raw_d > 0.08 then
                -- Clamp target vortex cleanly inside the visible beam corridor in front of caster
                local dist = clamp(raw_d, 0.22, 0.48)
                st.dir_x = (raw_dx / raw_d) * dist
                st.dir_y = (raw_dy / raw_d) * dist
            end
        elseif not st.has_pos then
            st.dir_x = (ncx >= 0.5) and -0.26 or 0.26
            st.dir_y = -0.28
        end
        ntx = clamp(ncx + st.dir_x, 0.10, 0.90)
        nty = clamp(ncy + st.dir_y, 0.14, 0.72)

        if not st.has_pos then
            st.cx, st.cy = ncx, ncy
            st.tx, st.ty = ntx, nty
            st.has_pos = true
        else
            local sm = min(1.0, dt * 16.0)
            st.cx = lerp(st.cx, ncx, sm)
            st.cy = lerp(st.cy, ncy, sm)
            st.tx = lerp(st.tx, ntx, sm)
            st.ty = lerp(st.ty, nty, sm)
        end
    else
        st.active_side = 0
        st.phase = "fade"
    end

    local target_charge = (st.phase == "charge") and 1.0 or 0.0
    local target_fire   = (st.phase == "flash" or st.phase == "fire") and 1.0 or 0.0
    local fire_age      = (st.fire_start_t > 0) and (now - st.fire_start_t) or 99
    local target_flash  = (st.phase == "flash" or (target_fire > 0 and fire_age < 0.26)) and clamp(1.0 - fire_age / 0.30, 0, 1) or 0.0

    st.charge_alpha = lerp(st.charge_alpha, target_charge, min(1.0, dt * (target_charge > st.charge_alpha and 12.0 or 14.0)))
    st.fire_alpha   = lerp(st.fire_alpha,   target_fire,   min(1.0, dt * (target_fire   > st.fire_alpha   and 18.0 or 10.0)))
    st.flash_alpha  = lerp(st.flash_alpha,  target_flash,  min(1.0, dt * 22.0))

    if st.charge_alpha < 0.015 then st.charge_alpha = 0 end
    if st.fire_alpha   < 0.015 then st.fire_alpha   = 0 end
    if st.flash_alpha  < 0.015 then st.flash_alpha  = 0 end

    -- Gentle 3D rim/energy polish WITHOUT heavy energy_light pass (prevents white-screen blowout AND keeps 60 FPS!)
    local k = clamp((bt3.setting("intensity") or 100) / 100.0, 0.4, 1.3)
    local energy_boost = max(st.charge_alpha * 22.0, st.fire_alpha * 34.0) * min(k, 1.0)
    if energy_boost > 2.0 then
        bt3.look({
            energy    = floor(energy_boost),
            rim       = floor(max(st.charge_alpha * 18.0, st.fire_alpha * 30.0) * min(k, 1.0)),
            rim_color = st.palette.rim,
            vivid     = floor(st.fire_alpha * 12.0),
        })
    end
end

function mod.on_hud(hud, s)
    if not s.battle or s.split then return end
    local ca = st.charge_alpha
    local fa = st.fire_alpha
    local fl = st.flash_alpha
    if ca <= 0.015 and fa <= 0.015 and fl <= 0.015 then return end

    local k = clamp((bt3.setting("intensity") or 100) / 100.0, 0.4, 1.3)
    local use_lines  = bt3.setting("speed_lines") ~= false
    local use_vortex = bt3.setting("vortex") ~= false
    local use_grass  = bt3.setting("grass") ~= false

    local w, h = hud.w, hud.h
    local now = s.time or 0
    local pal = st.palette

    local cx, cy = st.cx * w, st.cy * h
    local tx, ty = st.tx * w, st.ty * h
    -- Anchor plasma flare right behind caster's chest & hands (above waist cy)
    local ox = lerp(cx, tx, 0.08)
    local oy = lerp(cy, ty, 0.08) - h * 0.085

    -- Lightweight sky-edge contrast dim ONLY on upper 42% (avoids full-screen pixel overdraw!)
    local dim = max(ca * 0.30, fa * 0.24) * min(k, 1.1)
    if dim > 0.02 then
        local c_top = rgba(2, 9, 22, dim)
        local c_zero = rgba(2, 9, 22, 0)
        hud.gradient(0, 0, w, h * 0.42, c_top, c_top, c_zero, c_zero)
    end

    -- 1. CHARGE PHASE (User Image 2): Single wide misty swirling vortex around caster + 6 tiny light specks
    if ca > 0.015 then
        if use_vortex and img_swirl then
            local pulse = 1.0 + 0.04 * sin(now * 8.0)
            local sw = h * 1.16 * pulse
            local sh = h * 0.68 * pulse
            local sw_tint = rgba(pal.swirl[1], pal.swirl[2], pal.swirl[3], clamp(ca * 0.84 * k, 0, 0.94))
            draw_atlas2x2(hud, img_swirl, now * 12.0, cx, cy + h * 0.04, sw, sh, sw_tint, false)
        end

        for i = 1, #ORBS do
            local o = ORBS[i]
            local oxp = ((o.x0 + 0.03 * sin(now * o.speed + o.phase)) % 1.0) * w
            local oyp = ((o.y0 - 0.04 * (now * o.speed * 0.4)) % 1.0) * h
            local oa  = ca * (0.24 + 0.16 * sin(now * 3.5 + o.phase)) * min(k, 1.0)
            if oa > 0.03 then
                hud.disc(oxp, oyp, o.rad, rgba(220, 248, 255, oa))
            end
        end
    end

    -- 2. INITIAL RELEASE FLASH (Video 00:01): Expanding shockwave ring (1 quad!)
    if fl > 0.03 and use_vortex and img_swirl then
        local prog = 1.0 - fl
        local exp_s = h * (0.85 + prog * 0.85)
        draw_atlas2x2(hud, img_swirl, now * 16.0, ox, oy, exp_s, exp_s * 0.85,
            rgba(pal.vortex[1], pal.vortex[2], pal.vortex[3], fl * 0.65 * min(k, 1.0)), false)
    end

    -- 3. SUSTAINED BEAM PHASE (User Image 1): Distant spiral vortex + hollow plasma flare + crisp white speed lines
    if fa > 0.015 then
        -- 3a. Ethereal concentric spiral vortex right at the distant beam vanishing point (1 quad!)
        if use_vortex and img_vortex then
            local vs = h * (0.42 + 0.025 * sin(now * 14.0))
            local vt = rgba(pal.vortex[1], pal.vortex[2], pal.vortex[3], clamp(fa * 0.92 * k, 0, 0.98))
            draw_atlas2x2(hud, img_vortex, now * 16.0, tx, ty, vs, vs, vt, false)
        end

        -- 3b. Fiery electric plasma flare around caster's shoulders/hands (1 quad, hollow center -> fighter stays 100% crisp!)
        if img_flare then
            local fs = h * (0.58 + 0.03 * sin(now * 20.0))
            local ft = rgba(pal.flare[1], pal.flare[2], pal.flare[3], clamp(fa * 0.68 * k, 0, 0.82))
            draw_atlas2x2(hud, img_flare, now * 18.0, ox, oy, fs, fs, ft, false)
        end

        -- 3c. 6 crisp colored electric sparks shooting radially near the plasma flare (hud.line = 2 tris each!)
        local sr, sg, sb = pal.streak[1], pal.streak[2], pal.streak[3]
        for i = 1, 6 do
            local ang = (i / 6.0) * PI2 + sin(i * 3.1) * 0.25 + floor(now * 14.0) * 0.45
            local dist_t = (now * 2.6 + i * 0.31) % 1.0
            local r0 = h * (0.14 + dist_t * 0.24)
            local r1 = r0 + h * 0.055
            local sa = fa * sin(dist_t * math.pi) * 0.90 * min(k, 1.05)
            if sa > 0.05 then
                local ca_s, sa_s = cos(ang), sin(ang)
                hud.line(ox + ca_s * r0, oy + sa_s * r0, ox + ca_s * r1, oy + sa_s * r1, rgba(sr, sg, sb, sa), 2.2)
            end
        end

        -- 3d. 22 razor-sharp pure white tapered anime speed lines ("rasgos de luz") — 1 triangle per ray (hud.poly)!
        if use_lines then
            local fx = lerp(ox, tx, 0.20)
            local fy = lerp(oy, ty, 0.20)
            local r_out = sqrt(w * w + h * h) * 0.95
            for i = 1, #RAYS do
                local ray = RAYS[i]
                local flick = 0.82 + 0.18 * sin(now * 26.0 + ray.phase)
                local la = fa * ray.alpha * flick * min(k, 1.05)
                if la > 0.05 then
                    local r_in = h * (ray.r_in + 0.025 * sin(now * 18.0 + ray.phase))
                    local x0 = fx + ray.ca * r_in
                    local y0 = fy + ray.sa * r_in
                    local x1 = fx + ray.ca * r_out
                    local y1 = fy + ray.sa * r_out
                    local hw = ray.width * (0.85 + 0.20 * flick)
                    local nx = -ray.sa * hw
                    local ny =  ray.ca * hw
                    hud.poly({ x0, y0, x1 + nx, y1 + ny, x1 - nx, y1 - ny }, rgba(248, 253, 255, la * 0.92))
                end
            end
        end
    end

    -- 4. Subtle backlit grass along very bottom 7.5% (1 lightweight 512x64 quad!)
    if use_grass and img_grass then
        local ga = max(ca * 0.68, fa * 0.86) * min(k, 1.05)
        if ga > 0.03 then
            local gh = h * 0.075
            local sway = sin(now * (fa > 0.2 and 16.0 or 7.0)) * (fa > 0.2 and 5.0 or 2.0)
            hud.image(img_grass, -12 + sway, h - gh + 2, w + 24, gh, {
                tint = rgba(255, 255, 255, clamp(ga, 0, 0.92)),
            })
        end
    end
end

return mod
