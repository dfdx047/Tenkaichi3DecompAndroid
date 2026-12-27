-- Modern HUD (Sparking! ZERO & BT3 Rebuild): active across all battle modes.
-- Respects every BT3/BT4 gameplay rule (100% deterministic math, zero math.random -> safe for online/rollback):
--   - hud_style == 0: Original PS2 HUD
--   - hud_style == 1: Authentic Sparking! ZERO HUD (clean floating portrait, sleek white-rimmed translucent
--                     glass trapezoid HP bar with teal-cyan-to-emerald gradient & vivid red damage trail,
--                     top life-stock ticks, slim angled cyan Ki bar, crisp white Blast Stock number below
--                     portrait, clean dark angled white-rimmed timer box, sleek HITS/damage combo readout)
--   - hud_style == 2: BT3 Rebuild HUD (metallic slate hexagon timer, crisp portrait, slim metallic HP bar,
--                     5-segment metallic Ki housing, golden-rimmed Blast Stock badge)

local abs, sin, cos, sqrt, floor, ceil, min, max, pi, atan = math.abs, math.sin, math.cos, math.sqrt, math.floor, math.ceil, math.min, math.max, math.pi, math.atan
local function clamp01(v) return v < 0 and 0 or v > 1 and 1 or v end

-- Deterministic pseudo-random in [-1, 1] for anime energy sparks (zero math.random)
local function hash01(n)
    local x = sin(n * 127.1 + 311.7) * 43758.5453123
    return (x - floor(x)) * 2.0 - 1.0
end

-- Health bar colours by remaining layers including active bar (1 = last): dark, light
-- Layer 4+ uses the iconic Sparking! ZERO cyan-teal to bright emerald gradient.
local kBarSZ = {
    { { 214, 34, 34 }, { 255, 96, 76 } },   -- 1 crimson red (critical)
    { { 238, 118, 22 }, { 255, 202, 74 } }, -- 2 warm orange
    { { 218, 204, 28 }, { 196, 246, 108 } },-- 3 lime-yellow
    { { 48, 214, 128 }, { 82, 248, 212 } }, -- 4 teal-cyan -> emerald (Sparking! ZERO signature)
    { { 36, 206, 198 }, { 126, 252, 236 } },-- 5 bright cyan-teal
    { { 44, 152, 248 }, { 142, 222, 255 } },-- 6 sky-blue
    { { 146, 98, 248 }, { 212, 184, 255 } },-- 7 violet
}
local kBar = {
    { { 226, 46, 36 }, { 255, 118, 84 } },  -- 1 red
    { { 242, 128, 18 }, { 255, 206, 92 } }, -- 2 orange
    { { 234, 198, 22 }, { 255, 246, 134 } },-- 3 yellow
    { { 34, 194, 62 }, { 146, 255, 108 } }, -- 4 green
    { { 28, 196, 180 }, { 148, 255, 238 } },-- 5 teal
    { { 40, 140, 245 }, { 150, 210, 255 } },-- 6 blue
    { { 150, 90, 245 }, { 214, 180, 255 } },-- 7 violet
}
local LOST = { 226, 26, 28, 0.96 }
local kStatColour = { { 232, 70, 52 }, { 70, 200, 255 }, { 120, 150, 255 }, { 255, 210, 60 } }
local kStatName = { "attack", "speed", "defence", "ki" }
local kStatShort = { "ATK", "SPD", "DEF", "KI" }
local kMsgLabel = { [0] = "combo-counter/0/0", "combo-max-power/0/0", "combo-lock-on/0/0", "combo-first-attack/0/0", "combo-boost/0/0" }
local kMsgEnglish = { [0] = "Counter!", "SPARKING!", "Lock on", "First Attack!", "BOOST!" }
local kMsgColour = { [0] = { 255, 128, 36 }, { 56, 196, 255 }, { 255, 180, 40 }, { 235, 76, 48 }, { 255, 146, 30 } }

-- ------------------------------------------------------------------------------------------------- colours
local alphaAll = 1

local function rgba(r, g, b, a)
    local A = floor(255 * a * alphaAll + 0.5)
    A = A < 0 and 0 or A > 255 and 255 or A
    local R = floor(r); R = R < 0 and 0 or R > 255 and 255 or R
    local G = floor(g); G = G < 0 and 0 or G > 255 and 255 or G
    local B = floor(b); B = B < 0 and 0 or B > 255 and 255 or B
    return (R << 24) | (G << 16) | (B << 8) | A
end

local function col(c, k, a)
    return rgba(min(255, c[1] * k), min(255, c[2] * k), min(255, c[3] * k), a)
end

local function mix(a, b, t)
    t = clamp01(t)
    local r = 0
    for s = 0, 24, 8 do
        local x, y = (a >> s) & 255, (b >> s) & 255
        r = r | ((floor(x + (y - x) * t + 0.5) & 255) << s)
    end
    return r
end

-- ------------------------------------------------------------------------------------------------- side view
local U, W = 1, 640
local function view(right, dx, dy)
    dx, dy = dx or 0, dy or 0
    return {
        right = right,
        X = right and function(x) return W - x * U + dx end or function(x) return x * U + dx end,
        Y = function(y) return y * U + dy end,
    }
end

local function plate(hud, a, b, c, d, ca, cb, cc, cd)
    hud.band({ a, b }, { d, c }, { ca, cb }, { cd, cc })
end

local function slant_pts(v, x0, y0, x1, y1, slant)
    return { v.X(x0 + slant), v.Y(y0) }, { v.X(x1 + slant), v.Y(y0) }, { v.X(x1), v.Y(y1) }, { v.X(x0), v.Y(y1) }
end

local function slant_box(hud, v, x0, y0, x1, y1, slant, c_top, c_bot, border_col, border_th)
    if x1 <= x0 + 0.1 then return end
    local a, b, c, d = slant_pts(v, x0, y0, x1, y1, slant)
    plate(hud, a, b, c, d, c_top, c_top, c_bot, c_bot)
    if border_col and border_th and border_th > 0 then
        hud.path({ a, b, c, d }, border_col, border_th * U, true)
    end
end

-- Sleek Sparking! ZERO tapered trapezoid (angled left edge near portrait + gentle outward taper on tip)
local function sz_trap_pts(v, x0, y0, x1, y1, slL, slR)
    return { v.X(x0 + slL), v.Y(y0) }, { v.X(x1 + slR), v.Y(y0) }, { v.X(x1), v.Y(y1) }, { v.X(x0), v.Y(y1) }
end

local function sz_trap(hud, v, x0, y0, x1, y1, slL, slR, c_tl, c_tr, c_br, c_bl, border_col, border_th)
    if x1 <= x0 + 0.1 then return end
    local a, b, c, d = sz_trap_pts(v, x0, y0, x1, y1, slL, slR)
    plate(hud, a, b, c, d, c_tl, c_tr, c_br, c_bl)
    if border_col and border_th and border_th > 0 then
        hud.path({ a, b, c, d }, border_col, border_th * U, true)
    end
end

local function arc_path(hud, v, cx, cy, r, a0Deg, a1Deg, c, th)
    local span = a1Deg - a0Deg
    if span <= 1 then return end
    local segs = max(4, floor(span / 12))
    local pts = {}
    for i = 0, segs do
        local a = (a0Deg + span * (i / segs)) * pi / 180
        pts[#pts + 1] = { v.X(cx + cos(a) * r), v.Y(cy + sin(a) * r) }
    end
    hud.path(pts, c, th * U, false)
end

-- Clean anime lightning for Sparking! / Max Power surge
local function jagged_lightning(hud, v, x0, y0, x1, y1, amp, fb, seed, cGlow, cMid, cCore, wGlow, wMid, wCore, branches)
    local dx, dy = x1 - x0, y1 - y0
    local dist = sqrt(dx * dx + dy * dy)
    if dist < 8 then return end
    local nx, ny = -dy / dist, dx / dist
    local segs = max(6, min(14, floor(dist / 24)))
    local pts, raw = {}, {}
    pts[1] = { v.X(x0), v.Y(y0) }
    raw[1] = { x0, y0 }
    for i = 1, segs - 1 do
        local u = i / segs
        local env = sin(pi * u)
        local h = hash01(i * 19.3 + seed * 73.1 + fb * 41.7)
        local h2 = hash01(i * 53.7 + seed * 17.9 + fb * 29.3)
        local off = (h * 0.72 + h2 * 0.28) * amp * (0.25 + 0.75 * env)
        local px = x0 + dx * u + nx * off
        local py = y0 + dy * u + ny * off
        raw[i + 1] = { px, py }
        pts[i + 1] = { v.X(px), v.Y(py) }
    end
    raw[segs + 1] = { x1, y1 }
    pts[segs + 1] = { v.X(x1), v.Y(y1) }
    hud.path(pts, cGlow, wGlow * U, false)
    hud.path(pts, cMid, wMid * U, false)
    hud.path(pts, cCore, wCore * U, false)
    if branches and segs > 4 then
        local baseAng = atan(dy, dx)
        for i = 2, segs - 2, 2 do
            if hash01(i * 31.1 + seed * 11.7 + fb * 13.3) > 0.15 then
                local bx, by = raw[i][1], raw[i][2]
                local side = hash01(i * 7.7 + seed * 3.3 + fb * 5.1) >= 0 and 1 or -1
                local blen = amp * (0.7 + 0.6 * math.abs(hash01(i * 43.3 + fb * 19.1)))
                local ang = baseAng + side * (0.55 + 0.45 * math.abs(hash01(i * 23.9 + seed)))
                local mx = bx + cos(ang) * blen * 0.55 + nx * side * amp * 0.20
                local my = by + sin(ang) * blen * 0.55 + ny * side * amp * 0.20
                local ex = bx + cos(ang + side * 0.25) * blen
                local ey = by + sin(ang + side * 0.25) * blen
                local bpts = { { v.X(bx), v.Y(by) }, { v.X(mx), v.Y(my) }, { v.X(ex), v.Y(ey) } }
                hud.path(bpts, cGlow, max(1.0, wGlow * 0.5) * U, false)
                hud.path(bpts, cMid, max(0.7, wMid * 0.5) * U, false)
                hud.path(bpts, cCore, max(0.5, wCore * 0.5) * U, false)
            end
        end
    end
end

local function text_fx(hud, v, t, x, baseY, size, top, bot, line, lineK, follow)
    hud.text(follow and x * U or v.X(x), v.Y(baseY), t, top, size, v.right and "right" or "left", {
        bottom = bot, outline = line, outline_size = size * (lineK or 0.08), lean = 0.14, baseline = true,
        after = follow and not v.right, before = follow and v.right,
    })
end

-- ------------------------------------------------------------------------------------------------- animation state
local anim = { {}, {} }
local enterAt, leaveAt, wasOn, last = 0, -10, false, nil

local function draw_stats(hud, v, f, an, dt, baseX, baseY)
    an.stat = an.stat or { 0, 0, 0, 0 }
    local n = 0
    local sx0 = baseX or 162
    local sy0 = baseY or 86
    for k = 1, 4 do
        local st = f.status and f.status[kStatName[k]] or 0
        local on = st ~= 0
        an.stat[k] = an.stat[k] + ((on and 1 or 0) - an.stat[k]) * clamp01(dt * 10)
        if an.stat[k] >= 0.02 then
            an.up = an.up or {}
            if on then an.up[k] = st > 0 end
            local up = an.up[k]
            local a = an.stat[k]
            local x, sz = sx0 + n * 34, 24
            local y = sy0
            n = n + 1
            local keep = alphaAll
            alphaAll = alphaAll * a
            local c = kStatColour[k]
            local p0, p1, p2, p3 = slant_pts(v, x, y, x + sz, y + sz, 5)
            local back = rgba(10, 14, 22, 0.72)
            plate(hud, p0, p1, p2, p3, back, back, back, back)
            hud.path({ p0, p1, p2, p3 }, col(c, 1, up and 0.92 or 0.48), 1.4 * U, true)
            local ts = 15 * U
            hud.text(v.X(x + 2.5 + sz / 2), v.Y(y + sz / 2) - ts * 0.5, kStatShort[k],
                     up and rgba(255, 255, 255, 1) or rgba(160, 168, 180, 0.9), ts, "center",
                     { outline = rgba(6, 8, 14, 0.92), outline_size = 1.1 * U, fit = (sz - 4) * U })
            local ax, ay, ar = v.X(x + sz + 1), v.Y(y + (up and 4 or sz - 4)), 4.6 * U
            local t0 = up and { ax, ay - ar } or { ax, ay + ar }
            local t1 = up and { ax + ar, ay + ar * 0.7 } or { ax + ar, ay - ar * 0.7 }
            local t2 = up and { ax - ar, ay + ar * 0.7 } or { ax - ar, ay - ar * 0.7 }
            hud.poly({ t0, t1, t2 }, up and rgba(92, 255, 142, 1) or rgba(255, 75, 58, 1))
            alphaAll = keep
        end
    end
end

local function shown_damage(an, now)
    local t = an.dmgFor and an.dmgFor > 0 and clamp01((now - an.dmgAt) / an.dmgFor) or 1
    return (an.dmgFrom or 0) + ((an.dmgTo or 0) - (an.dmgFrom or 0)) * t
end

-- Authentic Sparking! ZERO combo readout (sleek translucent dark fade, crisp italic white-cyan HITS + damage)
-- Authentic Sparking! ZERO combo readout (sleek dark ribbon + electric cyan outer accent bar + pop-scale italic counter)
local function draw_combo_sz(hud, v, f, an, now)
    if f.hit_seq ~= an.hitSeq then
        an.hitSeq = f.hit_seq
        if (f.hud_hits or 0) >= 2 then
            if not an.comboOn then an.comboAt = now end
            an.comboOn, an.hits, an.popAt = true, f.hud_hits, now
        elseif an.comboOn then
            an.comboOn, an.comboOutAt = false, now
        end
    end
    if (f.hud_damage or -1) >= 0 and f.hud_damage ~= an.dmgTo then
        local shown = shown_damage(an, now)
        an.dmgFrom = (an.comboOn and f.hud_damage > (an.dmgTo or 0)) and shown or 0
        an.dmgTo, an.dmgAt = f.hud_damage, now
        local diff = an.dmgTo - an.dmgFrom
        an.dmgFor = diff > 6000 and min(1.4, diff / 9500) or 0.55
    end
    if f.message_seq ~= an.msgSeq then
        if an.msgSeq ~= nil then
            an.msg = (f.message and f.message >= 0 and f.message < 5) and f.message or 0
            an.msgAt = now
        end
        an.msgSeq = f.message_seq
    end
    local inK = an.comboOn and clamp01((now - (an.comboAt or now)) / 0.13) or 1 - clamp01((now - (an.comboOutAt or -10)) / 0.24)
    local msgT = now - (an.msgAt or -10)
    local msgOn = an.msgAt ~= nil and msgT < 1.35
    if inK <= 0 and not msgOn then return end
    local x0, y0 = 152, 86
    local keep = alphaAll
    if inK > 0 then
        alphaAll = keep * inK
        local slide = (1 - inK) * -26
        local d0, d1 = rgba(8, 14, 26, 0.70), rgba(8, 14, 26, 0.0)
        plate(hud, { v.X(x0 + 10 + slide), v.Y(y0) }, { v.X(x0 + 206 + slide), v.Y(y0) },
              { v.X(x0 + 194 + slide), v.Y(y0 + 62) }, { v.X(x0 + slide), v.Y(y0 + 62) }, d0, d1, d1, d0)
        -- Signature Sparking! ZERO electric cyan outer slanted accent stripe
        local ac0, ac1 = rgba(120, 238, 255, 0.98), rgba(34, 168, 255, 0.92)
        plate(hud, { v.X(x0 + 10 + slide), v.Y(y0) }, { v.X(x0 + 14.5 + slide), v.Y(y0) },
              { v.X(x0 + 4.5 + slide), v.Y(y0 + 62) }, { v.X(x0 + slide), v.Y(y0 + 62) }, ac0, ac0, ac1, ac1)
        local pop = 1 + 0.22 * (1 - clamp01((now - (an.popAt or 0)) / 0.16))
        text_fx(hud, v, tostring(min(999, an.hits or 0)), x0 + 22 + slide, y0 + 36, 40 * U * pop,
                rgba(250, 254, 255, 1), rgba(155, 234, 255, 1), rgba(4, 10, 20, 0.94), 0.08)
        local rawWord = (bt3.label("combo-hits/0/0") or "HITS"):upper()
        local word = (rawWord:sub(-1) == "!") and rawWord or (rawWord .. "!")
        text_fx(hud, v, word, 7, y0 + 34, 15.5 * U, rgba(226, 246, 255, 0.98), rgba(118, 212, 252, 0.96),
                rgba(4, 10, 20, 0.94), 0.09, true)
        hud.line(v.X(x0 + 14 + slide), v.Y(y0 + 41), v.X(x0 + 162 + slide), v.Y(y0 + 41), rgba(185, 232, 255, 0.52), 1.1 * U)
        if (an.dmgTo or 0) > 0 then
            local dmg = min(99999, floor(shown_damage(an, now) + 0.5))
            local loc = bt3.locale()
            local dot = loc == "es" or loc == "pt"
            local t = dmg >= 1000 and string.format("%d%s%03d", dmg // 1000, dot and "." or ",", dmg % 1000) or tostring(dmg)
            text_fx(hud, v, t, x0 + 22 + slide, y0 + 58, 17.5 * U, rgba(255, 255, 255, 1),
                    rgba(205, 236, 255, 0.96), rgba(4, 10, 20, 0.94), 0.09)
            text_fx(hud, v, loc == "pt" and "DANO" or (loc == "es" and "DAÑO" or "DAMAGE"), 6, y0 + 57, 11.5 * U,
                    rgba(195, 226, 248, 0.92), rgba(135, 192, 232, 0.90), rgba(4, 10, 20, 0.94), 0.10, true)
        end
    end
    if msgOn then
        local a = msgT < 0.1 and msgT / 0.1 or msgT > 1.25 and (1.35 - msgT) / 0.1 or 1
        alphaAll = keep * clamp01(a)
        local slide = (1 - clamp01(msgT / 0.1)) * -22
        local by, bw = y0 + 68, 224
        local c = kMsgColour[an.msg or 0]
        plate(hud, { v.X(x0 + 8 + slide), v.Y(by) }, { v.X(x0 + bw + slide), v.Y(by) },
              { v.X(x0 + bw - 8 + slide), v.Y(by + 26) }, { v.X(x0 + slide), v.Y(by + 26) },
              col(c, 1, 0.76), col(c, 1, 0), col(c, 1, 0), col(c, 1, 0.76))
        local msg = bt3.label(kMsgLabel[an.msg or 0]) or kMsgEnglish[an.msg or 0]
        text_fx(hud, v, msg, x0 + 14 + slide, by + 19.5, 19.5 * U, rgba(255, 255, 255, 1),
                rgba(216, 242, 255, 1), rgba(6, 10, 20, 0.94), 0.09)
    end
    alphaAll = keep
end

-- BT3 Rebuild combo readout
local function draw_combo(hud, v, f, an, now)
    if f.hit_seq ~= an.hitSeq then
        an.hitSeq = f.hit_seq
        if (f.hud_hits or 0) >= 2 then
            if not an.comboOn then an.comboAt = now end
            an.comboOn, an.hits, an.popAt = true, f.hud_hits, now
        elseif an.comboOn then
            an.comboOn, an.comboOutAt = false, now
        end
    end
    if (f.hud_damage or -1) >= 0 and f.hud_damage ~= an.dmgTo then
        local shown = shown_damage(an, now)
        an.dmgFrom = (an.comboOn and f.hud_damage > (an.dmgTo or 0)) and shown or 0
        an.dmgTo, an.dmgAt = f.hud_damage, now
        local diff = an.dmgTo - an.dmgFrom
        an.dmgFor = diff > 6000 and min(1.5, diff / 9500) or 0.6
    end
    if f.message_seq ~= an.msgSeq then
        if an.msgSeq ~= nil then
            an.msg = (f.message and f.message >= 0 and f.message < 5) and f.message or 0
            an.msgAt = now
        end
        an.msgSeq = f.message_seq
    end
    local inK = an.comboOn and clamp01((now - (an.comboAt or now)) / 0.15) or 1 - clamp01((now - (an.comboOutAt or -10)) / 0.25)
    local msgT = now - (an.msgAt or -10)
    local msgOn = an.msgAt ~= nil and msgT < 1.4
    if inK <= 0 and not msgOn then return end
    local x0, y0 = 152, 148
    local keep = alphaAll
    if inK > 0 then
        alphaAll = keep * inK
        local slide = (1 - inK) * -36
        local d0, d1 = rgba(10, 14, 24, 0.82), rgba(10, 14, 24, 0)
        plate(hud, { v.X(x0 + 14 + slide), v.Y(y0) }, { v.X(x0 + 230 + slide), v.Y(y0) },
              { v.X(x0 + 216 + slide), v.Y(y0 + 78) }, { v.X(x0 + slide), v.Y(y0 + 78) }, d0, d1, d1, d0)
        local gd = rgba(255, 210, 72, 0.96)
        plate(hud, { v.X(x0 + 14 + slide), v.Y(y0) }, { v.X(x0 + 19 + slide), v.Y(y0) },
              { v.X(x0 + 5 + slide), v.Y(y0 + 78) }, { v.X(x0 + slide), v.Y(y0 + 78) }, gd, gd, gd, gd)
        local pop = 1 + 0.20 * (1 - clamp01((now - (an.popAt or 0)) / 0.18))
        text_fx(hud, v, tostring(min(999, an.hits or 0)), x0 + 24 + slide, y0 + 48, 52 * U * pop, rgba(255, 248, 200, 1),
                rgba(255, 174, 24, 1), rgba(18, 8, 4, 0.96), 0.08)
        local word = (bt3.label("combo-hits/0/0") or "HITS"):upper()
        text_fx(hud, v, word, 8, y0 + 46, 20 * U, rgba(255, 255, 255, 1), rgba(255, 214, 118, 1), rgba(18, 8, 4, 0.96), nil, true)
        if (an.dmgTo or 0) > 0 then
            local dmg = min(99999, floor(shown_damage(an, now) + 0.5))
            local loc = bt3.locale()
            local dot = loc == "es" or loc == "pt"
            local t = dmg >= 1000 and string.format("%d%s%03d", dmg // 1000, dot and "." or ",", dmg % 1000) or tostring(dmg)
            text_fx(hud, v, t, x0 + 28 + slide, y0 + 72, 22 * U, rgba(255, 255, 255, 1), rgba(169, 226, 255, 1), rgba(6, 10, 20, 0.96))
            text_fx(hud, v, loc == "pt" and "DANO" or (loc == "es" and "DAÑO" or "DAMAGE"), 8, y0 + 71, 13 * U, rgba(207, 232, 255, 1),
                    rgba(143, 184, 232, 1), rgba(6, 10, 20, 0.96), nil, true)
        end
    end
    if msgOn then
        local a = msgT < 0.1 and msgT / 0.1 or msgT > 1.3 and (1.4 - msgT) / 0.1 or 1
        alphaAll = keep * clamp01(a)
        local slide = (1 - clamp01(msgT / 0.1)) * -28
        local by, bw = y0 + 88, 236
        local c = kMsgColour[an.msg or 0]
        plate(hud, { v.X(x0 + 10 + slide), v.Y(by) }, { v.X(x0 + bw + slide), v.Y(by) },
              { v.X(x0 + bw - 10 + slide), v.Y(by + 30) }, { v.X(x0 + slide), v.Y(by + 30) },
              col(c, 1, 0.92), col(c, 1, 0), col(c, 1, 0), col(c, 1, 0.92))
        local msg = bt3.label(kMsgLabel[an.msg or 0]) or kMsgEnglish[an.msg or 0]
        text_fx(hud, v, msg, x0 + 16 + slide, by + 23, 22 * U, rgba(255, 255, 255, 1), rgba(255, 241, 200, 1), rgba(18, 8, 4, 0.96))
    end
    alphaAll = keep
end

-- ------------------------------------------------------------------------------------------------- SPARKING! ZERO HUD (style == 1)
-- Pixel-accurate Dragon Ball: Sparking! ZERO HUD matching reference video frames:
--   - Compact inverted dark-navy trapezoid timer box at top-center with crisp thin silver-white rim & bold white ∞ / digits;
--   - Clean floating character portrait at top-left / top-right with curved crescent Blast-Stock progress arc wrapping its bottom-inner edge + bold italic white Skill Count digit;
--   - Ultra-slim swept tapered HP blade (sloping gently upward toward the center timer, dark metallic outline + silver highlight, teal-cyan -> bright lime-emerald fill, vivid crimson damage trail, low-HP heartbeat pulse, tiny colored life-stock micro-bars tucked right above the outer half);
--   - Razor-slim 5-segment Ki bar tucked tightly under HP with live Ki-charging pulse wave & sparks, spent-Ki trail, and blazing Sparking! / Max Power surge animation;
--   - Glowing active Super / Ultimate move label (e.g. Super Kamehameha), live animated Buff/Debuff status indicators, Team reserve pips, and authentic combo banner.
local function draw_timer_sz(hud, timer, now)
    if not timer then return end
    local cx, topW, botW, h, top = W / 2, 82 * U, 62 * U, 40 * U, 6 * U
    local a = { cx - topW / 2, top }
    local b = { cx + topW / 2, top }
    local c = { cx + botW / 2, top + h }
    local d = { cx - botW / 2, top + h }
    local sh = rgba(0, 0, 0, 0.44)
    plate(hud, { a[1], a[2] + 3 * U }, { b[1], b[2] + 3 * U }, { c[1], c[2] + 3 * U }, { d[1], d[2] + 3 * U }, sh, sh, sh, sh)
    plate(hud, a, b, c, d, rgba(14, 22, 38, 0.86), rgba(14, 22, 38, 0.86), rgba(7, 12, 24, 0.92), rgba(7, 12, 24, 0.92))
    hud.path({ a, b, c, d }, rgba(236, 246, 255, 0.90), 1.7 * U, true)
    if timer.clock and timer.value < 0 then
        local pts, r = {}, 18.5 * U
        for i = 0, 56 do
            local t = 2 * pi * i / 56
            local dd = 1 + sin(t) * sin(t)
            local x, y = r * cos(t) / dd, r * sin(t) * cos(t) / dd * 1.18
            pts[#pts + 1] = { cx + x, top + h * 0.50 + y }
        end
        hud.path(pts, rgba(4, 8, 16, 0.88), 6.0 * U, true)
        hud.path(pts, rgba(250, 253, 255, 1), 3.1 * U, true)
        return
    end
    local t = timer.value > 999 and 999 or timer.value < 0 and 0 or timer.value
    local low = timer.clock and t < 10
    local pulse = low and (0.72 + 0.28 * sin(now * 10)) or 1
    hud.text(cx, top + h * 0.78, tostring(t),
             low and rgba(255, 185, 175, pulse) or rgba(252, 254, 255, 1), 30 * U, "center", {
        bottom = low and rgba(255, 62, 46, pulse) or rgba(220, 236, 252, 1),
        outline = rgba(4, 8, 16, 0.94), outline_size = 30 * U * 0.08, lean = 0.06, baseline = true,
    })
end

-- Swept tapered blade helper (outer end at x0/y0..y1, sloping smoothly upward toward sharp inner tip at x1)
local function sz_blade_pts(w, x0, x1, yTop0, yBot0, yTop1, yBot1, frac0, frac1, tipCut)
    local u0, u1 = frac0 or 0, frac1 or 1
    local ax = x0 + (x1 - x0) * u0
    local bx = x0 + (x1 - x0) * u1
    local at = yTop0 + (yTop1 - yTop0) * u0
    local ab = yBot0 + (yBot1 - yBot0) * u0
    local bt = yTop0 + (yTop1 - yTop0) * u1
    local bb = yBot0 + (yBot1 - yBot0) * u1
    local cutL = (u0 <= 0.001) and (tipCut * 0.65) or 0
    local cutR = (u1 >= 0.999) and tipCut or (tipCut * 0.55)
    return { w.X(ax + cutL), w.Y(at) }, { w.X(bx + cutR), w.Y(bt) },
           { w.X(bx), w.Y(bb) }, { w.X(ax), w.Y(ab) }
end

local function sz_blade(hud, w, x0, x1, yTop0, yBot0, yTop1, yBot1, frac0, frac1, tipCut, c0, c1, c2, c3)
    local a, b, c, d = sz_blade_pts(w, x0, x1, yTop0, yBot0, yTop1, yBot1, frac0, frac1, tipCut)
    plate(hud, a, b, c, d, c0, c1, c2, c3)
end

-- Curved crescent Blast-Stock arc hugging the bottom-inner curve of the fighter portrait (exact Sparking! ZERO signature)
local function sz_crescent(hud, v, cx, cy, rIn, rOut, aStart, aEnd, fillFrac, trackCol, rimCol, fillA, fillB, segs)
    local n = segs or 16
    local outerPts, innerPts = {}, {}
    for i = 0, n do
        local u = i / n
        local ang = aStart + (aEnd - aStart) * u
        local cs, sn = cos(ang), sin(ang)
        -- Taper thickness gently at both tips like a sleek crescent blade
        local taper = sin(pi * (0.12 + 0.76 * u))
        local ro = rIn + (rOut - rIn) * (0.35 + 0.65 * taper)
        outerPts[i + 1] = { v.X(cx + cs * ro), v.Y(cy + sn * ro) }
        innerPts[i + 1] = { v.X(cx + cs * rIn), v.Y(cy + sn * rIn) }
    end
    for i = 1, n do
        plate(hud, outerPts[i], outerPts[i + 1], innerPts[i + 1], innerPts[i], trackCol, trackCol, trackCol, trackCol)
    end
    local fSeg = clamp01(fillFrac) * n
    for i = 1, n do
        if fSeg > i - 1 then
            local part = min(1, fSeg - (i - 1))
            local p1 = outerPts[i]
            local p2 = { outerPts[i][1] + (outerPts[i + 1][1] - outerPts[i][1]) * part,
                         outerPts[i][2] + (outerPts[i + 1][2] - outerPts[i][2]) * part }
            local p3 = { innerPts[i][1] + (innerPts[i + 1][1] - innerPts[i][1]) * part,
                         innerPts[i][2] + (innerPts[i + 1][2] - innerPts[i][2]) * part }
            local p4 = innerPts[i]
            local u = (i - 0.5) / n
            local fc = mix(fillA, fillB, u)
            plate(hud, p1, p2, p3, p4, fc, fc, fc, fc)
        end
    end
    hud.path(outerPts, rimCol, 1.35 * U, false)
    hud.path(innerPts, rgba(12, 20, 34, 0.85), 1.1 * U, false)
end

local function draw_side_sz(hud, side, right, f, an, now)
    local v = view(right)
    local hpMax = (f.hp_max or 0) > 0 and f.hp_max or 10000
    local hp = min(max(f.hp or 0, 0), hpMax)
    local bars = min(max((hpMax + 9999) // 10000, 1), 7)
    local left = hp > 0 and min((hp + 9999) // 10000, 7) or 0
    local rawKi = max(f.ki or 0, 0)
    local rawBlast = max(f.blast or 0, 0)
    local rawMp = clamp01((f.max_power or 0) / 30000)

    local dt = an.frameAt and (now - an.frameAt) or 0
    if dt < 0 then dt = 0 elseif dt > 0.1 then dt = 0.1 end
    an.frameAt = now

    local key = ((f.active or 0) << 16) | ((f.chara or 0) + 1)
    if key ~= an.key then
        an.key, an.trail, an.lastHp, an.ki, an.blast = key, hp, hp, rawKi, rawBlast
        an.kiTrail, an.lastKi = rawKi, rawKi
        an.mp, an.lastBars, an.lastStock, an.lastMp = rawMp, left, floor(rawBlast / 100000), false
        an.moveName, an.moveAt = nil, -10
    end
    if hp < an.lastHp then an.hitAt = now end
    if left < (an.lastBars or left) then an.barBreakAt = now end
    an.lastBars = left
    an.lastHp = hp
    if hp < an.trail - 0.5 then
        if now - (an.hitAt or 0) > 0.42 then
            an.trail = max(an.trail - max(2800, (an.trail - hp) * 3.4) * dt, hp)
        end
    else
        an.trail = hp
    end

    -- Detect live Ki charging & Super / Skill / Ultimate activation (triggers move name banner like ref video!)
    local kiDelta = rawKi - (an.lastKi or rawKi)
    local isCharging = (f.charging == true) or (f.charge_held == true and kiDelta > 20) or (kiDelta > 240)
    if isCharging then an.chargeVis = min(1, (an.chargeVis or 0) + dt * 7.5)
    else an.chargeVis = max(0, (an.chargeVis or 0) - dt * 4.5) end

    if kiDelta < -18000 and f.moves then
        local spent = -kiDelta
        local picked = nil
        if an.lastMp and f.moves[5] and f.moves[5].name ~= "" then
            picked = f.moves[5].name
        else
            local bestDiff = 999999
            for k = 3, 4 do
                local mv = f.moves[k]
                if mv and mv.name ~= "" and (mv.cost or 0) > 0 then
                    local df = abs(spent - mv.cost)
                    if df < bestDiff then bestDiff, picked = df, mv.name end
                end
            end
        end
        if picked then an.moveName, an.moveAt = picked, now end
    elseif (rawBlast - (an.lastBlastRaw or rawBlast)) < -95000 and f.moves then
        local spentB = -(rawBlast - (an.lastBlastRaw or rawBlast))
        for k = 1, 2 do
            local mv = f.moves[k]
            if mv and mv.name ~= "" and abs(spentB - (mv.cost or 100000)) < 50000 then
                an.moveName, an.moveAt = mv.name, now
                break
            end
        end
    end
    an.lastBlastRaw = rawBlast
    an.lastMp = f.powered_up == true

    an.ki = an.ki + (rawKi - an.ki) * clamp01(dt * 16)
    if rawKi < an.lastKi then an.kiAt = now end
    an.lastKi = rawKi
    if rawKi < an.kiTrail - 0.5 then
        if now - (an.kiAt or 0) > 0.78 then
            an.kiTrail = max(an.kiTrail - max(16000, (an.kiTrail - rawKi) * 3.4) * dt, rawKi)
        end
    else
        an.kiTrail = rawKi
    end
    an.blast = an.blast + (rawBlast - an.blast) * clamp01(dt * 13)
    an.mp = an.mp + (rawMp - an.mp) * clamp01(dt * 15)

    local stock = max(0, an.blast / 100000)
    local count = min(max(floor(stock + 0.001), 0), 99)
    if count ~= (an.lastStock or count) then
        if count > (an.lastStock or 0) then an.stockUpAt = now end
        an.stockPopAt = now
        an.lastStock = count
    end

    local mp = f.powered_up and true or false
    local lowHp = hp > 0 and hp <= 10000
    local chargeVis = an.chargeVis or 0
    local fb = floor(now * 16)

    -- Hit shake on the gauge cluster
    local shake = (now - (an.hitAt or -10)) < 0.22 and (1 - (now - an.hitAt) / 0.22) * 2.6 or 0
    local w = v
    if shake > 0 then
        w = view(right, cos(now * 78) * shake * U * 0.42 * (right and -1 or 1), sin(now * 94) * shake * U * 0.52)
    end

    -- 1. CLEAN FLOATING CHARACTER PORTRAIT (Exact Sparking! ZERO top-corner framing with animated charge/Sparking! aura)
    local px0, py0, px1, py1 = 4, 2, 134, 122
    if mp then
        local gp = 0.74 + 0.26 * sin(now * 20)
        hud.glow(v.X(68), v.Y(64), 104 * U, rgba(64, 224, 255, 0.42 * gp), rgba(20, 110, 255, 0.0))
        hud.glow(v.X(68), v.Y(64), 68 * U, rgba(255, 224, 110, 0.28 * gp), rgba(255, 160, 40, 0.0))
    elseif chargeVis > 0.05 then
        local gp = (0.65 + 0.35 * sin(now * 22)) * chargeVis
        hud.glow(v.X(68), v.Y(64), 94 * U, rgba(95, 232, 255, 0.34 * gp), rgba(24, 140, 255, 0.0))
    else
        hud.glow(v.X(68), v.Y(62), 86 * U, rgba(4, 10, 20, 0.36), rgba(4, 10, 20, 0.0))
    end

    if bt3.setting("portraits") ~= false then
        local wx0, wx1 = v.X(px0), v.X(px1)
        hud.portrait(side, v.X(68), v.Y(68), 178 * U, 0, {
            face = true, flip = right, tint = rgba(255, 255, 255, 1),
            window = { x0 = min(wx0, wx1), y0 = v.Y(py0 - 10), x1 = max(wx0, wx1), y1 = v.Y(py1) },
            fade = { x = v.X(68), y = v.Y(62), r0 = 48 * U, r1 = 92 * U },
        })
    end
    if f.name and f.name ~= "" then
        hud.text(v.X(132), v.Y(20), f.name, rgba(255, 244, 196, 0.98), 15 * U, right and "right" or "left", {
            bottom = rgba(255, 198, 72, 0.98),
            outline = rgba(4, 8, 18, 0.95), outline_size = 15 * U * 0.14, lean = 0.08, baseline = true,
        })
    end

    -- 2. SIGNATURE CURVED CRESCENT BLAST-STOCK GAUGE AROUND PORTRAIT + BOLD ITALIC SKILL COUNT DIGIT
    local most = min(max((f.blast_max or 0) // 100000, 1), 7)
    local part = (count >= most and most > 0) and 1 or clamp01(stock - count)
    local fullStock = count >= most and most > 0
    local stockFlash = clamp01(1 - (now - (an.stockUpAt or -10)) / 0.45)
    local stockPop = 1 + 0.24 * clamp01(1 - (now - (an.stockPopAt or -10)) / 0.18)

    -- Crescent wraps gracefully along the bottom-inner rim of the portrait (matching ref_00_01_3 / ref_00_07_8!)
    local arcFillA = mp and rgba(135, 248, 255, 1) or rgba(220, 246, 255, 0.98)
    local arcFillB = mp and rgba(255, 232, 118, 1) or rgba(92, 214, 255, 0.98)
    local arcRim = stockFlash > 0.01 and mix(rgba(220, 240, 255, 0.85), rgba(140, 252, 255, 1), stockFlash)
                   or rgba(215, 234, 248, 0.78)
    sz_crescent(hud, v, 68, 66, 52, 60.5, pi * 0.68, pi * 0.08, part,
                rgba(8, 14, 24, 0.74), arcRim, arcFillA, arcFillB, 16)
    if stockFlash > 0.02 then
        hud.glow(v.X(52), v.Y(134), (42 + 26 * (1 - stockFlash)) * U,
                 rgba(120, 244, 255, 0.58 * stockFlash), rgba(40, 160, 255, 0.0))
    end

    local numPulse = fullStock and (0.85 + 0.15 * sin(now * 10)) or 1
    local bx, by = 38, 144
    hud.text(v.X(bx), v.Y(by), tostring(count),
             mp and rgba(218, 252, 255, 1) or col({ 252, 254, 255 }, numPulse, 1), 38 * U * stockPop, "center", {
        bottom = mp and rgba(112, 230, 255, 1) or col({ 210, 232, 250 }, numPulse, 1),
        outline = rgba(4, 8, 18, 0.95), outline_size = 38 * U * 0.09, lean = 0.16, baseline = true,
    })

    -- 3. ULTRA-SLIM SWEPT TAPERED SPARKING! ZERO HP BLADE (Exact match to ref_00_00_2 & ref_00_07_8!)
    local x0, x1 = 128, 536
    local yT0, yB0 = 33, 45.5   -- outer end (near portrait): 12.5px slim!
    local yT1, yB1 = 23, 33.5   -- inner tip (sweeping smoothly up toward center ∞ timer): 10.5px tapered!
    local tipCut = 12

    -- Tiny compact colored extra-life micro-bars tucked right ABOVE the outer half of the HP bar (near portrait!)
    local extras = max(0, bars - 1)
    if extras > 0 then
        local pipW, pipGap = 18, 4
        local brk = clamp01(1 - (now - (an.barBreakAt or -10)) / 0.35)
        for i = 1, extras do
            local pxA = x0 + 16 + (i - 1) * (pipW + pipGap)
            local pxB = pxA + pipW
            local uMid = ((pxA + pxB) * 0.5 - x0) / (x1 - x0)
            local pyBase = yT0 + (yT1 - yT0) * uMid - 8.5
            local lit = i < left
            if lit then
                local pc = kBarSZ[min(i + 1, #kBarSZ)]
                slant_box(hud, w, pxA, pyBase, pxB, pyBase + 4.2, 3.2,
                          col(pc[2], 1.06, 0.98), col(pc[1], 0.98, 0.98),
                          rgba(10, 16, 26, 0.92), 1.0)
            else
                local flash = (i == left and brk > 0.01) and brk or 0
                slant_box(hud, w, pxA, pyBase, pxB, pyBase + 4.2, 3.2,
                          flash > 0 and rgba(255, 110, 88, 0.85 * flash) or rgba(12, 18, 28, 0.56),
                          rgba(8, 12, 22, 0.64), rgba(215, 232, 248, 0.34), 0.85)
            end
        end
    end

    -- Dark metallic outer drop-frame + smoky translucent track
    sz_blade(hud, w, x0 - 2.5, x1 + 2.5, yT0 - 2.2, yB0 + 2.2, yT1 - 2.2, yB1 + 2.2, 0, 1, tipCut,
             rgba(6, 10, 18, 0.82), rgba(6, 10, 18, 0.78), rgba(4, 6, 12, 0.86), rgba(4, 6, 12, 0.84))
    sz_blade(hud, w, x0, x1, yT0, yB0, yT1, yB1, 0, 1, tipCut,
             rgba(14, 20, 32, 0.64), rgba(14, 20, 32, 0.56), rgba(8, 12, 22, 0.74), rgba(8, 12, 22, 0.68))

    local barPart = left > 0 and clamp01((hp - (left - 1) * 10000) / 10000) or 0
    if hp > 0 and left == 1 and barPart < 0.015 then barPart = 0.015 end

    -- Underlay of next health bar layer
    if left > 1 then
        local uc = kBarSZ[left - 1]
        sz_blade(hud, w, x0 + 1, x1 - 1, yT0 + 1, yB0 - 1, yT1 + 1, yB1 - 1, 0, 1, tipCut,
                 col(uc[1], 0.42, 0.82), col(uc[1], 0.36, 0.76),
                 col(uc[1], 0.28, 0.80), col(uc[1], 0.36, 0.85))
    end

    -- Vivid crimson-red damage trail (exactly like P2 Vegeta in ref_00_07_8!)
    local trailPart = left > 0 and clamp01((an.trail - (left - 1) * 10000) / 10000) or 0
    if trailPart > barPart + 0.002 then
        sz_blade(hud, w, x0 + 1, x1 - 1, yT0 + 1, yB0 - 1, yT1 + 1, yB1 - 1, barPart, trailPart, tipCut,
                 rgba(255, 62, 48, 0.98), rgba(242, 28, 28, 0.98),
                 rgba(182, 12, 18, 0.98), rgba(208, 20, 24, 0.98))
    end

    -- Active HP fill (authentic Sparking! ZERO cyan-teal -> bright lime-emerald gradient on healthy bars)
    if barPart > 0.002 and left > 0 then
        local hpFlash = lowHp and (0.82 + 0.18 * sin(now * 16)) or 1
        local c = kBarSZ[left]
        -- Outer near portrait = bright luminous teal-cyan; inner toward center = vibrant mint-lime (like ref_00_00_2!)
        local cOutT = (left >= 3) and rgba(48, 232, 228, 0.98) or col(c[2], hpFlash, 0.98)
        local cInT  = (left >= 3) and rgba(162, 255, 134, 0.98) or col(c[1], hpFlash * 1.12, 0.98)
        local cOutB = (left >= 3) and rgba(18, 174, 198, 0.98) or col(c[1], hpFlash * 0.94, 0.98)
        local cInB  = (left >= 3) and rgba(78, 224, 108, 0.98) or col(c[1], hpFlash * 0.82, 0.98)
        sz_blade(hud, w, x0 + 1, x1 - 1, yT0 + 1, yB0 - 1, yT1 + 1, yB1 - 1, 0, barPart, tipCut,
                 cOutT, cInT, cInB, cOutB)
        -- Sleek top-edge glass specular sheen
        sz_blade(hud, w, x0 + 2, x1 - 2, yT0 + 1.2, yT0 + 5.0, yT1 + 1.2, yT1 + 4.4, 0, barPart, tipCut * 0.7,
                 rgba(255, 255, 255, 0.36), rgba(255, 255, 255, 0.24),
                 rgba(255, 255, 255, 0.02), rgba(255, 255, 255, 0.02))
        if mp then
            local shU = (now * 1.05) % 1.0
            local uA, uB = max(0, shU - 0.09) * barPart, min(1, shU + 0.09) * barPart
            if uB > uA + 0.01 then
                sz_blade(hud, w, x0 + 1, x1 - 1, yT0 + 1, yB0 - 1, yT1 + 1, yB1 - 1, uA, uB, tipCut,
                         rgba(255, 255, 255, 0.42), rgba(155, 248, 255, 0.28),
                         rgba(155, 248, 255, 0.16), rgba(255, 255, 255, 0.30))
            end
        end
    end

    -- Crisp razor-thin silver-white top/outer bevel outline on HP blade
    local hpRim = mp and mix(rgba(162, 248, 255, 1), rgba(255, 236, 145, 1), 0.35 + 0.35 * sin(now * 18))
                  or (lowHp and mix(rgba(232, 244, 255, 0.92), rgba(255, 76, 62, 0.98), 0.5 + 0.5 * sin(now * 14))
                      or rgba(232, 244, 255, 0.88))
    do
        local a, b, c, d = sz_blade_pts(w, x0, x1, yT0, yB0, yT1, yB1, 0, 1, tipCut)
        hud.path({ a, b, c, d }, hpRim, 1.45 * U, true)
    end

    -- 4. RAZOR-SLIM 5-SEGMENT TAPERED KI BAR TUCKED DIRECTLY UNDER HP (WITH LIVE CHARGE & SPARKING! ANIMATIONS!)
    local kx0, kx1 = 136, 488
    local kyT0, kyB0 = 50.0, 57.5
    local kyT1, kyB1 = 41.2, 47.6
    local kTip = 9
    local kiMax = (f.ki_max or 0) > 0 and f.ki_max or 100000
    local kiBars = min(max((kiMax + 19999) // 20000, 1), 8)
    local kiFrac = mp and clamp01(an.mp) or clamp01(an.ki / (kiBars * 20000))
    local kiTrailFrac = mp and 0 or clamp01(an.kiTrail / (kiBars * 20000))

    -- Dark frame + smoky track
    sz_blade(hud, w, kx0 - 1.8, kx1 + 1.8, kyT0 - 1.5, kyB0 + 1.5, kyT1 - 1.5, kyB1 + 1.5, 0, 1, kTip,
             rgba(6, 10, 18, 0.80), rgba(6, 10, 18, 0.74), rgba(4, 6, 12, 0.84), rgba(4, 6, 12, 0.80))
    sz_blade(hud, w, kx0, kx1, kyT0, kyB0, kyT1, kyB1, 0, 1, kTip,
             rgba(12, 18, 30, 0.62), rgba(12, 18, 30, 0.54), rgba(6, 10, 20, 0.72), rgba(6, 10, 20, 0.66))

    -- Spent-Ki crimson-amber drain trail
    if kiTrailFrac > kiFrac + 0.004 then
        sz_blade(hud, w, kx0 + 0.8, kx1 - 0.8, kyT0 + 0.8, kyB0 - 0.8, kyT1 + 0.8, kyB1 - 0.8, kiFrac, kiTrailFrac, kTip,
                 rgba(255, 86, 62, 0.94), rgba(226, 36, 36, 0.94),
                 rgba(176, 18, 22, 0.94), rgba(202, 26, 28, 0.94))
    end

    -- Active Ki fill + LIVE CHARGING WAVE + SPARKING! MAX POWER SURGE
    if kiFrac > 0.003 then
        if mp then
            local pw = 0.5 + 0.5 * sin(now * 22)
            local cTop = mix(rgba(255, 240, 122, 1), rgba(176, 250, 255, 1), 0.35 + 0.35 * pw)
            local cBot = mix(rgba(255, 148, 32, 1), rgba(40, 186, 255, 1), 0.45 + 0.35 * pw)
            sz_blade(hud, w, kx0 + 0.8, kx1 - 0.8, kyT0 + 0.8, kyB0 - 0.8, kyT1 + 0.8, kyB1 - 0.8, 0, kiFrac, kTip,
                     cTop, rgba(255, 254, 210, 1), cBot, cBot)
        else
            local overcharge = (not mp and an.mp > 0.004)
            local chBoost = 1 + 0.22 * chargeVis * (0.5 + 0.5 * sin(now * 26))
            local cLT = overcharge and rgba(255, 244, 152, 1) or col({ 166, 242, 255 }, chBoost, 0.98)
            local cRT = overcharge and rgba(255, 218, 84, 1)  or col({ 226, 252, 255 }, chBoost, 1.0)
            local cLB = overcharge and rgba(244, 158, 28, 0.98) or col({ 38, 170, 248 }, chBoost, 0.98)
            local cRB = overcharge and rgba(235, 128, 18, 0.98) or col({ 82, 218, 255 }, chBoost, 0.98)
            sz_blade(hud, w, kx0 + 0.8, kx1 - 0.8, kyT0 + 0.8, kyB0 - 0.8, kyT1 + 0.8, kyB1 - 0.8, 0, kiFrac, kTip,
                     cLT, cRT, cRB, cLB)
        end
        -- Animated Ki-Charging energy wave sweeping rapidly across the Ki bar whenever charging!
        if chargeVis > 0.04 or mp then
            local spd = mp and 1.65 or 1.35
            local wPos = (now * spd) % 1.0
            local uA = max(0, (wPos - 0.14) * kiFrac)
            local uB = min(kiFrac, (wPos + 0.14) * kiFrac)
            local wAlpha = mp and 0.62 or (0.72 * chargeVis)
            if uB > uA + 0.01 then
                sz_blade(hud, w, kx0 + 0.8, kx1 - 0.8, kyT0 + 0.5, kyB0 - 0.5, kyT1 + 0.5, kyB1 - 0.5, uA, uB, kTip,
                         rgba(255, 255, 255, wAlpha), rgba(205, 252, 255, wAlpha),
                         rgba(140, 240, 255, wAlpha * 0.6), rgba(255, 255, 255, wAlpha * 0.8))
            end
            -- Luminous charge tip glow right at the leading edge of the Ki fill!
            local tipX = kx0 + (kx1 - kx0) * kiFrac
            local tipY = (kyT0 + kyB0) * 0.5 + ((kyT1 + kyB1) * 0.5 - (kyT0 + kyB0) * 0.5) * kiFrac
            hud.glow(w.X(tipX), w.Y(tipY), (mp and 26 or 20) * U,
                     mp and rgba(255, 236, 130, 0.72) or rgba(155, 246, 255, 0.75 * chargeVis),
                     rgba(40, 180, 255, 0.0))
        end
    end

    -- Crisp 5-bar Ki divider notches
    for i = 1, kiBars - 1 do
        local u = i / kiBars
        local nx = kx0 + (kx1 - kx0) * u
        local nt = kyT0 + (kyT1 - kyT0) * u
        local nb = kyB0 + (kyB1 - kyB0) * u
        hud.line(w.X(nx + kTip * 0.55), w.Y(nt + 0.8), w.X(nx), w.Y(nb - 0.8), rgba(8, 12, 22, 0.78), 1.35 * U)
    end

    -- Crisp thin Ki rim (glows cyan when charging, golden-cyan in Sparking!)
    local kiRim = mp and rgba(175, 250, 255, 0.96)
                  or (chargeVis > 0.05 and mix(rgba(218, 234, 248, 0.78), rgba(145, 244, 255, 1), chargeVis)
                      or rgba(218, 234, 248, 0.76))
    do
        local a, b, c, d = sz_blade_pts(w, kx0, kx1, kyT0, kyB0, kyT1, kyB1, 0, 1, kTip)
        hud.path({ a, b, c, d }, kiRim, 1.25 * U, true)
    end

    -- 5. LIVE CHARGING SPARKS & SPARKING! ELECTRIC ARCS
    if mp or chargeVis > 0.12 then
        local spCount = mp and 8 or 4
        local spAlpha = mp and 1.0 or chargeVis
        if mp then
            local endU = max(0.28, an.mp)
            local exEnd = kx0 + (kx1 - kx0) * endU
            local yMid0, yMid1 = (kyT0 + kyB0) * 0.5, (kyT1 + kyB1) * 0.5
            local exY = yMid0 + (yMid1 - yMid0) * endU
            jagged_lightning(hud, w, kx0, yMid0, exEnd, exY, 7, fb, 1,
                             rgba(38, 205, 255, 0.44), rgba(145, 248, 255, 0.94), rgba(255, 255, 255, 1), 3.8, 1.7, 0.85, true)
            -- Glowing SPARKING! badge tucked right under Ki bar
            local spPulse = 0.75 + 0.25 * sin(now * 16)
            hud.text(w.X(kx0 + 8), w.Y(kyB0 + 17), "SPARKING!",
                     rgba(255, 244, 148, spPulse), 13.5 * U, right and "right" or "left", {
                bottom = rgba(120, 242, 255, spPulse),
                outline = rgba(6, 12, 24, 0.95), outline_size = 13.5 * U * 0.11, lean = 0.14, baseline = true,
            })
        end
        for sp = 1, spCount do
            local u = (sp * 0.217 + now * (mp and 0.85 or 1.15)) % 1.0
            local frac = ((sp * 0.371 + sin(now * 6 + sp) * 0.08) % max(0.18, kiFrac))
            local spx = kx0 + (kx1 - kx0) * frac
            local spyBase = kyB0 + (kyB1 - kyB0) * frac
            local spy = spyBase - u * (mp and 36 or 22)
            local sr = (1.3 + 1.1 * (1 - u)) * U
            local sa = sin(pi * u) * spAlpha
            local sc = (mp and sp % 2 == 0) and rgba(255, 232, 118, 0.86 * sa) or rgba(135, 246, 255, 0.86 * sa)
            hud.disc(v.X(spx), v.Y(spy), sr * 1.7, sc)
            hud.disc(v.X(spx), v.Y(spy), sr * 0.75, rgba(255, 255, 255, sa))
        end
    end

    -- 6. TEAM RESERVE INDICATORS (when Team / DP Battle has > 1 fighter)
    if (f.count or 1) > 1 and f.members then
        local tx = 14
        for m = 1, min(f.count, 5) do
            if m ~= (f.active or 1) then
                local mem = f.members[m]
                local alive = mem and (mem.hp or 0) > 0
                local cTop = alive and rgba(135, 236, 255, 0.92) or rgba(52, 60, 74, 0.62)
                local cBot = alive and rgba(42, 152, 238, 0.92) or rgba(28, 34, 44, 0.62)
                slant_box(hud, v, tx, 156, tx + 14, 161.5, 3, cTop, cBot, rgba(8, 14, 24, 0.88), 0.9)
                tx = tx + 18
            end
        end
    end

    -- 7. ACTIVE SUPER / ULTIMATE MOVE NAME LABEL (Matching "Super Kamehameha" in ref_00_00_2!)
    local moveT = now - (an.moveAt or -10)
    if an.moveName and moveT >= 0 and moveT < 2.4 then
        local mA = moveT < 0.14 and (moveT / 0.14) or (moveT > 2.0 and (2.4 - moveT) / 0.4 or 1)
        local mSlide = (1 - clamp01(moveT / 0.16)) * -20
        local keepA = alphaAll
        alphaAll = keepA * clamp01(mA)
        local my = 158
        hud.glow(v.X(96 + mSlide), v.Y(my - 6), 96 * U, rgba(96, 132, 255, 0.34), rgba(40, 60, 180, 0.0))
        hud.text(v.X(16 + mSlide), v.Y(my), an.moveName,
                 rgba(242, 246, 255, 1), 21 * U, right and "right" or "left", {
            bottom = rgba(164, 188, 255, 1),
            outline = rgba(26, 20, 64, 0.94), outline_size = 21 * U * 0.11, lean = 0.08, baseline = true,
        })
        alphaAll = keepA
    end

    -- 8. LIVE BUFF / DEBUFF STATUS BADGES & COMBO COUNTER
    draw_stats(hud, v, f, an, dt, mp and 228 or 146, 62)
    draw_combo_sz(hud, v, f, an, now)
end

-- ------------------------------------------------------------------------------------------------- BT3 Rebuild HUD (style == 2)
local function draw_timer_rebuild(hud, timer, now)
    if not timer then return end
    local cx, w, h, cut, top = W / 2, 118 * U, 48 * U, 14 * U, 10 * U
    local x0, x1, y0, y1, ym = cx - w / 2, cx + w / 2, top, top + h, top + h * 0.5
    local hex = {
        { x0 + cut, y0 }, { x1 - cut, y0 }, { x1, ym },
        { x1 - cut, y1 }, { x0 + cut, y1 }, { x0, ym },
    }
    plate(hud, hex[1], hex[2], hex[3], hex[6],
          rgba(22, 32, 48, 0.96), rgba(22, 32, 48, 0.96), rgba(12, 18, 30, 0.98), rgba(12, 18, 30, 0.98))
    plate(hud, hex[6], hex[3], hex[4], hex[5],
          rgba(12, 18, 30, 0.98), rgba(12, 18, 30, 0.98), rgba(8, 12, 22, 0.98), rgba(8, 12, 22, 0.98))
    hud.path(hex, rgba(145, 166, 196, 0.96), 2.2 * U, true)
    hud.line(x0 + cut + 8 * U, y1 - 5 * U, x1 - cut - 8 * U, y1 - 5 * U, rgba(246, 198, 42, 0.98), 3.0 * U)
    if timer.clock and timer.value < 0 then
        local pts, r = {}, 24 * U
        for i = 0, 48 do
            local t = 2 * pi * i / 48
            local dd = 1 + sin(t) * sin(t)
            local x, y = r * cos(t) / dd, r * sin(t) * cos(t) / dd * 1.15
            pts[#pts + 1] = { cx + x, top + h * 0.44 + y }
        end
        hud.path(pts, rgba(8, 12, 20, 0.96), 7 * U, true)
        hud.path(pts, rgba(245, 250, 255, 1), 3.4 * U, true)
        return
    end
    local t = timer.value > 999 and 999 or timer.value < 0 and 0 or timer.value
    local low = timer.clock and t < 10
    local pulse = low and (0.76 + 0.24 * sin(now * 9)) or 1
    hud.text(cx, top + h * 0.72, tostring(t),
             low and rgba(255, 120, 96, pulse) or rgba(248, 252, 255, 1), 36 * U, "center", {
        bottom = low and rgba(240, 56, 42, pulse) or rgba(212, 224, 240, 1),
        outline = rgba(6, 10, 18, 0.98), outline_size = 36 * U * 0.08, lean = 0.04, baseline = true,
    })
end

local function draw_side_rebuild(hud, side, right, f, an, now)
    local v = view(right)
    local hpMax = (f.hp_max or 0) > 0 and f.hp_max or 10000
    local hp = min(max(f.hp or 0, 0), hpMax)
    local bars = min(max((hpMax + 9999) // 10000, 1), 7)
    local left = hp > 0 and min((hp + 9999) // 10000, 7) or 0
    local rawKi = max(f.ki or 0, 0)
    local rawBlast = max(f.blast or 0, 0)
    local rawMp = clamp01((f.max_power or 0) / 30000)

    local dt = an.frameAt and (now - an.frameAt) or 0
    if dt < 0 then dt = 0 elseif dt > 0.1 then dt = 0.1 end
    an.frameAt = now

    local key = ((f.active or 0) << 16) | ((f.chara or 0) + 1)
    if key ~= an.key then
        an.key, an.trail, an.lastHp, an.ki, an.blast = key, hp, hp, rawKi, rawBlast
        an.kiTrail, an.lastKi = rawKi, rawKi
        an.mp = rawMp
    end
    if hp < an.lastHp then an.hitAt = now end
    an.lastHp = hp
    if hp < an.trail - 0.5 then
        if now - (an.hitAt or 0) > 0.45 then
            an.trail = max(an.trail - max(2500, (an.trail - hp) * 3) * dt, hp)
        end
    else
        an.trail = hp
    end
    an.ki = an.ki + (rawKi - an.ki) * clamp01(dt * 14)
    if rawKi < an.lastKi then an.kiAt = now end
    an.lastKi = rawKi
    if rawKi < an.kiTrail - 0.5 then
        if now - (an.kiAt or 0) > 0.9 then
            an.kiTrail = max(an.kiTrail - max(15000, (an.kiTrail - rawKi) * 3) * dt, rawKi)
        end
    else
        an.kiTrail = rawKi
    end
    an.blast = an.blast + (rawBlast - an.blast) * clamp01(dt * 10)
    an.mp = an.mp + (rawMp - an.mp) * clamp01(dt * 14)

    local mp = f.powered_up and true or false
    local kiMax = (f.ki_max or 0) > 0 and f.ki_max or 100000
    local kiDelta = rawKi - (an.prevRawKi or rawKi)
    an.prevRawKi = rawKi
    local isCharging = (f.charging == true) or (f.charge_held == true and kiDelta > 20) or (kiDelta > 240)
    an.chargeVis = (an.chargeVis or 0) + ((isCharging and 1 or 0) - (an.chargeVis or 0)) * clamp01(dt * 12)
    local cv = an.chargeVis or 0
    -- Live Sparking! / MAX POWER build-up meter: tracks rawMp (0..1) while charging past full Ki!
    local mpBuild = (not mp) and clamp01(rawMp) or 0
    if not mp and isCharging and rawKi >= kiMax - 600 and mpBuild < 0.04 then
        an.mpFake = min(0.95, (an.mpFake or 0) + dt * 0.55)
        mpBuild = max(mpBuild, an.mpFake)
    elseif mp or not isCharging or rawKi < kiMax - 1200 then
        an.mpFake = 0
    end
    local mpCharging = (not mp) and (mpBuild > 0.01)

    local fb = floor(now * 16)
    local hitT = now - (an.hitAt or -10)
    local shk = (hitT >= 0 and hitT < 0.20) and sin(hitT * 85) * (1 - hitT / 0.20) * 5.0 * U or 0
    local hitFlash = (hitT >= 0 and hitT < 0.16) and (1 - hitT / 0.16) or 0
    local w = view(right, shk, 0)

    -- 1. Clean Portrait (BT3 Rebuild style: crisp cutout on subtle dark backing + dynamic charge/Sparking aura)
    local px0, py0, px1, py1 = 12, 4, 130, 110
    if bt3.setting("portraits") ~= false then
        local glowCol = mp and rgba(255, 198, 48, 0.44 + 0.16 * sin(now * 14))
            or mpCharging and rgba(80, 224, 255, 0.30 + 0.30 * mpBuild)
            or (cv > 0.05) and rgba(65, 196, 255, 0.26 * cv)
            or rgba(12, 18, 30, 0.46)
        hud.glow(v.X((px0 + px1) * 0.5), v.Y((py0 + py1) * 0.5), (mp and 92 or (mpCharging and 86 or 78)) * U,
                 glowCol, rgba(0, 0, 0, 0))
        local wx0, wx1 = v.X(px0), v.X(px1)
        hud.portrait(side, v.X(72), v.Y(64), 174 * U, 0, {
            face = true, flip = right, tint = rgba(255, 255, 255, 1),
            window = { x0 = min(wx0, wx1), y0 = v.Y(py0 - 8), x1 = max(wx0, wx1), y1 = v.Y(py1) },
            fade = { x = v.X(72), y = v.Y(58), r0 = 44 * U, r1 = 88 * U },
        })
    end
    if f.name and f.name ~= "" then
        hud.text(v.X(134), v.Y(118), f.name, rgba(255, 244, 196, 0.98), 15 * U, right and "right" or "left", {
            bottom = rgba(255, 198, 72, 0.98),
            outline = rgba(4, 8, 18, 0.95), outline_size = 15 * U * 0.14, lean = 0.06, baseline = true,
        })
    end

    -- 2. Long slim slanted Health Bar + metallic rim + extra-bar pips ABOVE the bar
    local rx0, rx1, ry0, ry1, rSl = 132, 534, 28, 48, 14
    local bw = rx1 - rx0
    local function fill_of(amount)
        if left <= 0 or amount <= 0 then return 0 end
        local base = (left - 1) * 10000
        local topBar = min(hpMax - base, 10000)
        return topBar > 0 and clamp01((amount - base) / topBar) or 0
    end
    local hpFill = fill_of(hp)
    if hp > 0 and hpFill < 0.015 then hpFill = 0.015 end
    local trailFill = fill_of(an.trail)

    local extras = max(0, bars - 1)
    if extras > 0 then
        local pipW, pipGap = 15, 4
        for i = 1, extras do
            local bx0 = rx0 + rSl + (i - 1) * (pipW + pipGap)
            local bx1 = bx0 + pipW
            local lit = i < left
            local lc = kBar[min(i + 1, #kBar)]
            slant_box(hud, w, bx0, 12, bx1, 22, 5,
                      lit and col(lc[2], 1.0, 0.98) or rgba(20, 26, 36, 0.85),
                      lit and col(lc[1], 0.95, 0.98) or rgba(10, 14, 22, 0.90),
                      rgba(140, 160, 188, 0.85), 1.2)
        end
    end

    local hpRim = hitFlash > 0.05 and rgba(255, 110, 96, 0.98)
        or mp and rgba(255, 214, 78, 0.98)
        or mpCharging and rgba(110, 238, 255, 0.98)
        or rgba(145, 166, 194, 0.94)
    slant_box(hud, w, rx0 - 3, ry0 - 3, rx1 + 3, ry1 + 3, rSl,
              rgba(22, 30, 44, 0.96), rgba(10, 15, 24, 0.98), hpRim, 2.1)
    if left > 1 then
        local under = kBar[left - 1]
        slant_box(hud, w, rx0, ry0, rx1, ry1, rSl - 1, col(under[1], 0.48, 0.95), col(under[1], 0.28, 0.95))
    end
    if trailFill > hpFill + 0.002 then
        slant_box(hud, w, rx0, ry0, rx0 + bw * trailFill, ry1, rSl - 1,
                  rgba(246, 56, 44, 0.96), rgba(170, 18, 18, 0.96))
    end
    if hpFill > 0 then
        local c = kBar[max(1, left)]
        local fx1 = rx0 + bw * hpFill
        slant_box(hud, w, rx0, ry0, fx1, ry1, rSl - 1, col(c[2], 1.06, 1), col(c[1], 0.98, 1))
        slant_box(hud, w, rx0 + 3, ry0 + 2, fx1 - 1, ry0 + 7.5, 4,
                  rgba(255, 255, 255, 0.42), rgba(255, 255, 255, 0.04))
        if hitFlash > 0.05 then
            slant_box(hud, w, rx0, ry0, fx1, ry1, rSl - 1,
                      rgba(255, 255, 255, 0.34 * hitFlash), rgba(255, 120, 90, 0.16 * hitFlash))
        end
    end

    -- 3. Dark metallic Ki housing underneath HP bar with TRUE 5 slanted bars (20,000 Ki each = 100,000 total)
    local kx0, ky0, ky1, kSl = 126, 54, 96, 12
    local kiBars = 5
    local segW, segGap = 28, 5
    local houseW = kiBars * segW + (kiBars - 1) * segGap + 18
    local kiRim = mp and rgba(255, 206, 62, 1)
        or mpCharging and mix(rgba(96, 232, 255, 1), rgba(255, 212, 72, 1), mpBuild)
        or (cv > 0.05) and rgba(96, 224, 255, 0.96)
        or rgba(126, 148, 178, 0.90)
    slant_box(hud, w, kx0 - 4, ky0 - 2, kx0 + houseW, ky1 + 3, kSl,
              rgba(18, 28, 44, 0.96), rgba(8, 14, 24, 0.98), kiRim, (mp or mpCharging or cv > 0.05) and 2.2 or 1.8)
    local kiPerBar = 20000
    local sweepX = ((now * 2.2) % 1.35) - 0.18
    for i = 0, kiBars - 1 do
        local sx0 = kx0 + 7 + i * (segW + segGap)
        local sx1 = sx0 + segW
        local fBar = clamp01((an.ki - i * kiPerBar) / kiPerBar)
        local tBar = clamp01((an.kiTrail - i * kiPerBar) / kiPerBar)
        slant_box(hud, w, sx0, ky0 + 4, sx1, ky1 - 12, 7,
                  rgba(24, 34, 52, 0.92), rgba(14, 20, 32, 0.96), rgba(90, 110, 138, 0.55), 1.0)
        if tBar > fBar + 0.01 then
            slant_box(hud, w, sx0 + 1, ky0 + 5, sx0 + 1 + (segW - 2) * tBar, ky1 - 13, 6,
                      rgba(224, 54, 42, 0.88), rgba(154, 22, 22, 0.88))
        end
        if mp then
            local pw = 0.5 + 0.5 * sin(now * 18 - i * 0.7)
            slant_box(hud, w, sx0 + 1, ky0 + 5, sx1 - 1, ky1 - 13, 6,
                      mix(rgba(255, 244, 150, 1), rgba(255, 168, 30, 1), pw),
                      mix(rgba(255, 118, 24, 1), rgba(40, 190, 255, 1), 0.35 + 0.35 * pw))
        elseif fBar > 0.01 then
            local fx1 = sx0 + 1 + (segW - 2) * fBar
            local isGold = (i >= 3)
            local topC = isGold and rgba(255, 238, 128, 1) or rgba(190, 240, 255, 1)
            local botC = isGold and rgba(242, 148, 22, 1) or rgba(46, 158, 248, 1)
            if mpCharging then
                local pulse = 0.5 + 0.5 * sin(now * 20 - i * 0.8)
                topC = mix(topC, rgba(255, 252, 210, 1), 0.35 + 0.45 * mpBuild * pulse)
                botC = mix(botC, rgba(255, 178, 36, 1), 0.25 + 0.55 * mpBuild)
            end
            slant_box(hud, w, sx0 + 1, ky0 + 5, fx1, ky1 - 13, 6, topC, botC)
            -- Crisp specular highlight + charging energy sweep across filled bars!
            slant_box(hud, w, sx0 + 2, ky0 + 6, fx1 - 1, ky0 + 10, 3,
                      rgba(255, 255, 255, 0.44), rgba(255, 255, 255, 0.04))
            if cv > 0.05 then
                local barCenter = (i + 0.5) / kiBars
                local wave = max(0, 1.0 - abs(barCenter - sweepX) * 4.2) * cv
                if wave > 0.05 then
                    slant_box(hud, w, sx0 + 1, ky0 + 5, fx1, ky1 - 13, 6,
                              rgba(255, 255, 255, 0.55 * wave), rgba(120, 236, 255, 0.25 * wave))
                end
            end
        end
    end

    -- Dedicated MAX POWER / SPARKING! build-up & active gauge strip underneath the 5 Ki bars!
    local subW = houseW - 14
    local subY0, subY1 = ky1 - 9, ky1 - 1
    slant_box(hud, w, kx0 + 5, subY0, kx0 + 5 + subW, subY1, 4,
              rgba(10, 16, 28, 0.96), rgba(6, 10, 18, 0.98),
              (mp or mpCharging) and rgba(255, 216, 84, 0.92) or rgba(72, 92, 120, 0.55), 1.0)
    local subFill = mp and an.mp or (mpCharging and mpBuild or clamp01(an.ki / (kiPerBar * kiBars)))
    if subFill > 0.01 then
        local sfEnd = kx0 + 5 + subW * subFill
        local stTop = mp and rgba(255, 246, 152, 1)
            or mpCharging and mix(rgba(110, 242, 255, 1), rgba(255, 224, 88, 1), mpBuild)
            or rgba(96, 212, 255, 0.95)
        local stBot = mp and rgba(255, 118, 22, 1)
            or mpCharging and mix(rgba(36, 164, 255, 1), rgba(255, 138, 20, 1), mpBuild)
            or rgba(32, 124, 224, 0.95)
        slant_box(hud, w, kx0 + 5, subY0, sfEnd, subY1, 4, stTop, stBot)
        -- Bright moving spark flare at the charging tip when building Sparking! or charging Ki
        if mp or mpCharging or cv > 0.1 then
            hud.glow(w.X(sfEnd), w.Y((subY0 + subY1) * 0.5), (mp and 20 or (mpCharging and 18 or 12)) * U,
                     rgba(255, 252, 220, 0.92),
                     mp and rgba(255, 148, 24, 0.38) or rgba(72, 216, 255, 0.35))
        end
    end

    -- Clear Sparking! / MAX POWER progress callout so player ALWAYS sees exact Sparking charge progress!
    if mp then
        local pulseA = 0.82 + 0.18 * sin(now * 16)
        hud.text(w.X(kx0 + houseW + 10), w.Y(ky0 + 28), "MAX POWER!", rgba(255, 244, 152, pulseA), 18 * U,
                 right and "right" or "left", {
                     bottom = rgba(255, 128, 24, pulseA), outline = rgba(12, 10, 18, 0.98),
                     outline_size = 18 * U * 0.11, lean = right and -0.14 or 0.14, baseline = true,
                 })
    elseif mpCharging then
        local pct = floor(mpBuild * 100 + 0.5)
        local pulseA = 0.78 + 0.22 * sin(now * 18)
        hud.text(w.X(kx0 + houseW + 10), w.Y(ky0 + 28), "SPARKING! " .. tostring(pct) .. "%",
                 mix(rgba(140, 242, 255, pulseA), rgba(255, 232, 110, pulseA), mpBuild), 16.5 * U,
                 right and "right" or "left", {
                     bottom = rgba(48, 178, 255, pulseA), outline = rgba(10, 14, 24, 0.96),
                     outline_size = 16.5 * U * 0.11, lean = right and -0.14 or 0.14, baseline = true,
                 })
    end

    -- 4. Small crisp dark Blast Stock circle with golden rim at bottom of portrait
    local stock = max(0, an.blast / 100000)
    local count = min(max(floor(stock + 0.001), 0), 99)
    local most = min(max((f.blast_max or 0) // 100000, 1), 7)
    local part = (count >= most and most > 0) and 1 or clamp01(stock - count)
    local ocx, ocy = 48, 108
    hud.disc(v.X(ocx), v.Y(ocy), 20 * U, rgba(8, 12, 20, 0.98))
    hud.circle(v.X(ocx), v.Y(ocy), 18.5 * U, mp and rgba(255, 206, 62, 1) or rgba(248, 194, 44, 0.98), 2.4 * U)
    if part > 0.02 then
        arc_path(hud, v, ocx, ocy, 21.5, -90, -90 + 360 * part, rgba(120, 234, 255, 0.96), 2.2)
    end
    hud.text(v.X(ocx), v.Y(ocy + 10), tostring(count), rgba(255, 250, 224, 1), 28 * U, "center", {
        bottom = rgba(255, 206, 72, 1), outline = rgba(6, 10, 18, 0.98), outline_size = 28 * U * 0.09, baseline = true,
    })

    -- Electric lightning arcs along the Ki gauge during MAX POWER, Sparking charge, and active Ki charging!
    if mp then
        jagged_lightning(hud, w, kx0, (ky0 + ky1) * 0.5, kx0 + houseW, (ky0 + ky1) * 0.5, 9, fb, 1,
                         rgba(255, 148, 24, 0.48), rgba(255, 234, 118, 0.95), rgba(255, 255, 255, 1), 4.4, 2.0, 1.0, true)
        jagged_lightning(hud, w, kx0 + 6, ky0 + 2, kx0 + houseW - 6, ky1 - 2, 7, fb + 3, 2,
                         rgba(38, 208, 255, 0.36), rgba(140, 246, 255, 0.88), rgba(255, 255, 255, 0.95), 3.0, 1.4, 0.7, true)
    elseif mpCharging then
        local span = houseW * (0.35 + 0.65 * mpBuild)
        jagged_lightning(hud, w, kx0, (ky0 + ky1) * 0.5, kx0 + span, (ky0 + ky1) * 0.5, 7, fb, 1,
                         rgba(30, 200, 255, 0.38 * mpBuild), rgba(130, 244, 255, 0.90), rgba(255, 255, 255, 0.96), 3.6, 1.6, 0.85, true)
    elseif cv > 0.25 then
        local span = houseW * clamp01(an.ki / (kiPerBar * kiBars))
        if span > 20 then
            jagged_lightning(hud, w, kx0 + 4, (ky0 + ky1) * 0.5, kx0 + span, (ky0 + ky1) * 0.5, 5, fb, 1,
                             rgba(36, 184, 255, 0.25 * cv), rgba(128, 236, 255, 0.70 * cv), rgba(255, 255, 255, 0.85 * cv), 2.6, 1.2, 0.65, true)
        end
    end

    draw_stats(hud, v, f, an, dt, 148, 106)
    draw_combo(hud, v, f, an, now)
end

return {
    name = "Modern HUD (Sparking! ZERO / BT3 Rebuild)",
    version = "4.0",
    author = "Dragon Rage",
    description = "Suporta os 3 estilos do seletor da aba Inicio: Original (PS2), Sparking! ZERO fiel e BT3 Rebuild.",
    settings = {
        { id = "opacity", label = "Opacity", type = "slider", min = 30, max = 100, step = 5, default = 100 },
        { id = "timer", label = "Draw the timer", type = "toggle", default = true,
          tip = "Off: the game's own timer stays." },
        { id = "combo", label = "Draw the combo counter", type = "toggle", default = true,
          tip = "Off: the game's own counter and messages stay." },
        { id = "portraits", label = "Show portraits", type = "toggle", default = true,
          tip = "The fighters' real portraits inside the HUD." },
    },

    on_hud = function(hud, game)
        -- Style selector from Launcher Home / In-game menu: 0 = Original PS2, 1 = Sparking! ZERO, 2 = BT3 Rebuild
        local style = (bt3.app_setting and bt3.app_setting("hud_style", 1)) or 1
        if style == 0 then
            wasOn = false
            return
        end
        local now = game.time or 0
        local on = game.battle and game.hud_shown
        if on and not wasOn then
            enterAt = now
            anim = { {}, {} }
        end
        if not on and wasOn then leaveAt = now end
        wasOn = on
        local fade
        if on then
            last = game
            fade = clamp01((now - enterAt) / 0.25)
        elseif now - leaveAt < 0.2 and last then
            game = last
            fade = 1 - (now - leaveAt) / 0.2
        else
            return
        end
        alphaAll = fade * (bt3.setting("opacity") or 100) / 100
        U, W = hud.h / 940, hud.w
        local drawTimer, drawCombo = bt3.setting("timer"), bt3.setting("combo")
        if on then
            hud.hide_game("gauges")
            if drawTimer then hud.hide_game("timer") end
            if drawCombo then hud.hide_game("combo") end
        end
        local swap = game.swapped and 1 or 0
        for place = 0, 1 do
            local side = (place ~ swap) + 1
            local f = game.fighters and game.fighters[side]
            if f then
                if not drawCombo then
                    f = setmetatable({ hud_hits = 0, hud_damage = -1, hit_seq = anim[side].hitSeq, message_seq = anim[side].msgSeq }, { __index = f })
                end
                if style == 2 then
                    draw_side_rebuild(hud, side, place == 1, f, anim[side], now)
                else
                    draw_side_sz(hud, side, place == 1, f, anim[side], now)
                end
            end
        end
        if drawTimer then
            if style == 2 then draw_timer_rebuild(hud, game.timer, now)
            else draw_timer_sz(hud, game.timer, now) end
        end
    end,
}
