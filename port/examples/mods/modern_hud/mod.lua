-- Modern HUD (Sparking! ZERO & BT3 Rebuild): active across all battle modes.
-- Respects every BT3/BT4 gameplay rule (100% deterministic math, zero math.random -> safe for online/rollback):
--   - hud_style == 0: Original PS2 HUD
--   - hud_style == 1: Authentic Sparking! ZERO HUD (clean floating portrait, sleek white-rimmed translucent
--                     glass trapezoid HP bar with teal-cyan-to-emerald gradient & vivid red damage trail,
--                     top life-stock ticks, slim angled cyan Ki bar, crisp white Blast Stock number below
--                     portrait, clean dark angled white-rimmed timer box, sleek HITS/damage combo readout)
--   - hud_style == 2: BT3 Rebuild HUD (metallic slate hexagon timer, crisp portrait, slim metallic HP bar,
--                     5-segment metallic Ki housing, golden-rimmed Blast Stock badge)

local sin, cos, sqrt, floor, ceil, min, max, pi, atan = math.sin, math.cos, math.sqrt, math.floor, math.ceil, math.min, math.max, math.pi, math.atan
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
    local inK = an.comboOn and clamp01((now - (an.comboAt or now)) / 0.14) or 1 - clamp01((now - (an.comboOutAt or -10)) / 0.24)
    local msgT = now - (an.msgAt or -10)
    local msgOn = an.msgAt ~= nil and msgT < 1.35
    if inK <= 0 and not msgOn then return end
    local x0, y0 = 166, 120
    local keep = alphaAll
    if inK > 0 then
        alphaAll = keep * inK
        local slide = (1 - inK) * -28
        local d0, d1 = rgba(10, 16, 26, 0.58), rgba(10, 16, 26, 0.0)
        plate(hud, { v.X(x0 + 10 + slide), v.Y(y0) }, { v.X(x0 + 196 + slide), v.Y(y0) },
              { v.X(x0 + 184 + slide), v.Y(y0 + 66) }, { v.X(x0 + slide), v.Y(y0 + 66) }, d0, d1, d1, d0)
        local pop = 1 + 0.18 * (1 - clamp01((now - (an.popAt or 0)) / 0.16))
        text_fx(hud, v, tostring(min(999, an.hits or 0)), x0 + 14 + slide, y0 + 38, 44 * U * pop,
                rgba(240, 252, 255, 1), rgba(142, 232, 255, 1), rgba(6, 12, 22, 0.92), 0.08)
        local word = (bt3.label("combo-hits/0/0") or "HITS"):upper()
        text_fx(hud, v, word, 7, y0 + 36, 17 * U, rgba(220, 242, 255, 0.98), rgba(130, 212, 248, 0.95),
                rgba(6, 10, 18, 0.92), 0.09, true)
        -- Thin crisp Sparking! ZERO divider line between HITS and damage
        hud.line(v.X(x0 + 10 + slide), v.Y(y0 + 44), v.X(x0 + 150 + slide), v.Y(y0 + 44), rgba(215, 238, 255, 0.55), 1.2 * U)
        if (an.dmgTo or 0) > 0 then
            local dmg = min(99999, floor(shown_damage(an, now) + 0.5))
            local loc = bt3.locale()
            local dot = loc == "es" or loc == "pt"
            local t = dmg >= 1000 and string.format("%d%s%03d", dmg // 1000, dot and "." or ",", dmg % 1000) or tostring(dmg)
            text_fx(hud, v, t, x0 + 16 + slide, y0 + 62, 19 * U, rgba(255, 255, 255, 1),
                    rgba(205, 234, 255, 0.96), rgba(6, 10, 18, 0.94), 0.09)
            text_fx(hud, v, loc == "pt" and "DANO" or (loc == "es" and "DAÑO" or "DAMAGE"), 6, y0 + 61, 12 * U,
                    rgba(195, 224, 245, 0.92), rgba(145, 190, 225, 0.88), rgba(6, 10, 18, 0.94), 0.10, true)
        end
    end
    if msgOn then
        local a = msgT < 0.1 and msgT / 0.1 or msgT > 1.25 and (1.35 - msgT) / 0.1 or 1
        alphaAll = keep * clamp01(a)
        local slide = (1 - clamp01(msgT / 0.1)) * -22
        local by, bw = y0 + 74, 220
        local c = kMsgColour[an.msg or 0]
        plate(hud, { v.X(x0 + 8 + slide), v.Y(by) }, { v.X(x0 + bw + slide), v.Y(by) },
              { v.X(x0 + bw - 8 + slide), v.Y(by + 28) }, { v.X(x0 + slide), v.Y(by + 28) },
              col(c, 1, 0.72), col(c, 1, 0), col(c, 1, 0), col(c, 1, 0.72))
        local msg = bt3.label(kMsgLabel[an.msg or 0]) or kMsgEnglish[an.msg or 0]
        text_fx(hud, v, msg, x0 + 14 + slide, by + 21, 21 * U, rgba(255, 255, 255, 1),
                rgba(216, 242, 255, 1), rgba(8, 12, 20, 0.94), 0.09)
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
-- Faithful to real Dragon Ball: Sparking! ZERO HUD:
--   - Compact dark translucent angled square timer box at top-center with crisp thin pure-white border & clean white ∞ / digits;
--   - Clean floating real character portrait at top-left / top-right (NO opaque black cover!);
--   - Sleek white-rimmed translucent glass trapezoid HP bar (teal-cyan -> mint-emerald gradient, vivid red damage trail);
--   - Stacked thin life-stock ticks cleanly above the HP bar;
--   - Slim angled cyan Ki bar tucked directly underneath HP (electric cyan-gold glow & subtle sparks in Sparking! mode);
--   - Crisp bold slightly-italic white Blast Stock number directly below portrait with slim progress bar.
local function draw_timer_sz(hud, timer, now)
    if not timer then return end
    local cx, w, h, sl, top = W / 2, 92 * U, 60 * U, 5 * U, 8 * U
    local a = { cx - w / 2, top }
    local b = { cx + w / 2, top }
    local c = { cx + w / 2 - sl, top + h }
    local d = { cx - w / 2 + sl, top + h }
    -- Subtle drop shadow
    local sh = rgba(0, 0, 0, 0.36)
    plate(hud, { a[1], a[2] + 3 * U }, { b[1], b[2] + 3 * U }, { c[1], c[2] + 3 * U }, { d[1], d[2] + 3 * U }, sh, sh, sh, sh)
    -- Dark smoky translucent glass fill + crisp pure-white border
    plate(hud, a, b, c, d, rgba(12, 16, 24, 0.72), rgba(12, 16, 24, 0.72), rgba(6, 10, 16, 0.80), rgba(6, 10, 16, 0.80))
    hud.path({ a, b, c, d }, rgba(244, 250, 255, 0.92), 2.0 * U, true)
    if timer.clock and timer.value < 0 then
        local pts, r = {}, 24 * U
        for i = 0, 63 do
            local t = 2 * pi * i / 64
            local dd = 1 + sin(t) * sin(t)
            local x, y = r * cos(t) / dd, r * sin(t) * cos(t) / dd * 1.22
            pts[#pts + 1] = { cx + x, top + h * 0.50 + y }
        end
        hud.path(pts, rgba(6, 10, 18, 0.85), 7.5 * U, true)
        hud.path(pts, rgba(250, 252, 255, 1), 3.8 * U, true)
        return
    end
    local t = timer.value > 999 and 999 or timer.value < 0 and 0 or timer.value
    local low = timer.clock and t < 10
    local pulse = low and (0.75 + 0.25 * sin(now * 9)) or 1
    hud.text(cx, top + h * 0.78, tostring(t),
             low and rgba(255, 195, 185, pulse) or rgba(252, 254, 255, 1), 40 * U, "center", {
        bottom = low and rgba(255, 74, 54, pulse) or rgba(226, 238, 250, 1),
        outline = rgba(6, 10, 18, 0.92), outline_size = 40 * U * 0.08, lean = 0.06, baseline = true,
    })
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
        an.mp = rawMp
    end
    if hp < an.lastHp then an.hitAt = now end
    an.lastHp = hp
    if hp < an.trail - 0.5 then
        if now - (an.hitAt or 0) > 0.42 then
            an.trail = max(an.trail - max(2600, (an.trail - hp) * 3.2) * dt, hp)
        end
    else
        an.trail = hp
    end
    an.ki = an.ki + (rawKi - an.ki) * clamp01(dt * 15)
    if rawKi < an.lastKi then an.kiAt = now end
    an.lastKi = rawKi
    if rawKi < an.kiTrail - 0.5 then
        if now - (an.kiAt or 0) > 0.85 then
            an.kiTrail = max(an.kiTrail - max(15000, (an.kiTrail - rawKi) * 3) * dt, rawKi)
        end
    else
        an.kiTrail = rawKi
    end
    an.blast = an.blast + (rawBlast - an.blast) * clamp01(dt * 12)
    an.mp = an.mp + (rawMp - an.mp) * clamp01(dt * 14)

    local mp = f.powered_up and true or false
    local lowHp = hp > 0 and hp <= 10000
    local fb = floor(now * 14)

    -- Hit shake on the gauge cluster
    local shake = (now - (an.hitAt or -10)) < 0.22 and (1 - (now - an.hitAt) / 0.22) * 2.8 or 0
    local w = v
    if shake > 0 then
        w = view(right, cos(now * 75) * shake * U * 0.45 * (right and -1 or 1), sin(now * 92) * shake * U * 0.55)
    end

    -- 1. CLEAN FLOATING CHARACTER PORTRAIT (Sparking! ZERO signature — NO black box hiding the fighter!)
    local px0, py0, px1, py1 = 6, 2, 160, 134
    if mp then
        local gp = 0.78 + 0.22 * sin(now * 18)
        hud.glow(v.X(84), v.Y(70), 116 * U, rgba(56, 215, 255, 0.36 * gp), rgba(20, 110, 255, 0.0))
        hud.glow(v.X(310), v.Y(50), 260 * U, rgba(44, 200, 255, 0.24 * gp), rgba(20, 110, 255, 0.0))
    else
        hud.glow(v.X(84), v.Y(68), 98 * U, rgba(6, 12, 22, 0.34), rgba(6, 12, 22, 0.0))
    end

    if bt3.setting("portraits") ~= false then
        local wx0, wx1 = v.X(px0), v.X(px1)
        hud.portrait(side, v.X(82), v.Y(74), 196 * U, 0, {
            face = true, flip = right, tint = rgba(255, 255, 255, 1),
            window = { x0 = min(wx0, wx1), y0 = v.Y(py0 - 10), x1 = max(wx0, wx1), y1 = v.Y(py1) },
            fade = { x = v.X(82), y = v.Y(68), r0 = 56 * U, r1 = 104 * U },
        })
    end

    -- 2. SLEEK SPARKING! ZERO TRANSLUCENT GLASS TRAPEZOID HP BAR
    local x0, x1 = 148, 506
    local y0, y1 = 30, 52
    local slL, slR = 16, 6
    local len = x1 - x0

    -- Thin stacked life-stock ticks RIGHT ABOVE the HP bar (like Sparking! ZERO)
    local extras = max(0, bars - 1)
    if extras > 0 then
        local pipW, pipGap = 28, 6
        for i = 1, extras do
            local bx0 = x0 + slL + 6 + (i - 1) * (pipW + pipGap)
            local bx1 = bx0 + pipW
            local lit = i < left
            if lit then
                local pc = kBarSZ[min(i + 1, #kBarSZ)]
                slant_box(hud, w, bx0, 17, bx1, 23, 5,
                          col(pc[2], 1.05, 0.96), col(pc[1], 0.96, 0.96),
                          rgba(240, 252, 255, 0.72), 1.0)
            else
                slant_box(hud, w, bx0, 17, bx1, 23, 5,
                          rgba(14, 20, 30, 0.56), rgba(10, 14, 22, 0.64),
                          rgba(220, 236, 250, 0.34), 0.9)
            end
        end
    end

    -- Dark smoky translucent glass track
    sz_trap(hud, w, x0, y0, x1, y1, slL, slR,
            rgba(10, 15, 24, 0.58), rgba(10, 15, 24, 0.52),
            rgba(6, 10, 18, 0.68), rgba(6, 10, 18, 0.64))

    local barPart = left > 0 and clamp01((hp - (left - 1) * 10000) / 10000) or 0
    if hp > 0 and left == 1 and barPart < 0.016 then barPart = 0.016 end

    -- Underlay of next health bar layer
    if left > 1 then
        local uc = kBarSZ[left - 1]
        sz_trap(hud, w, x0 + 1.5, y0 + 1.5, x1 - 1.5, y1 - 1.5, slL - 1.5, slR - 1,
                col(uc[1], 0.45, 0.82), col(uc[1], 0.38, 0.76),
                col(uc[1], 0.32, 0.80), col(uc[1], 0.40, 0.85))
    end

    -- Vivid crimson-red damage trail (exactly like Sparking! ZERO)
    local trailPart = left > 0 and clamp01((an.trail - (left - 1) * 10000) / 10000) or 0
    if trailPart > barPart + 0.002 then
        local tx1 = x0 + len * trailPart
        local tSlR = slL + (slR - slL) * trailPart
        sz_trap(hud, w, x0 + 1.5, y0 + 1.5, tx1, y1 - 1.5, slL - 1.5, tSlR,
                rgba(250, 48, 44, 0.96), rgba(242, 34, 34, 0.96),
                rgba(186, 14, 18, 0.96), rgba(206, 20, 24, 0.96))
    end

    -- Active HP fill (teal-cyan -> mint-emerald gradient on healthy bars)
    if barPart > 0.002 and left > 0 then
        local xe = x0 + len * barPart
        local fSlR = slL + (slR - slL) * barPart
        local hpFlash = lowHp and (0.86 + 0.14 * sin(now * 14)) or 1
        local c = kBarSZ[left]
        local cLeftTop = col(c[2], hpFlash, 0.98)
        local cRightTop = col(c[1], hpFlash * 1.12, 0.98)
        local cLeftBot = col(c[1], hpFlash * 0.96, 0.98)
        local cRightBot = col(c[1], hpFlash * 0.84, 0.98)
        sz_trap(hud, w, x0 + 1.5, y0 + 1.5, xe, y1 - 1.5, slL - 1.5, fSlR,
                cLeftTop, cRightTop, cRightBot, cLeftBot)
        -- Clean glass specular highlight along top third
        sz_trap(hud, w, x0 + 5, y0 + 2.2, xe - 1, y0 + 8.5, slL * 0.45, fSlR * 0.45,
                rgba(255, 255, 255, 0.34), rgba(255, 255, 255, 0.22),
                rgba(255, 255, 255, 0.03), rgba(255, 255, 255, 0.03))
        if mp then
            local shU = (now * 0.90) % 1.0
            local shX = x0 + len * barPart * shU
            if shX + 36 < xe then
                slant_box(hud, w, shX, y0 + 1.5, shX + 36, y1 - 1.5, 10,
                          rgba(255, 255, 255, 0.34), rgba(145, 246, 255, 0.22))
            end
        end
    end

    -- Crisp thin pure-white/silver Sparking! ZERO outer rim drawn ON TOP of the HP bar
    local hpRim = mp and mix(rgba(155, 248, 255, 1), rgba(255, 240, 155, 1), 0.35 + 0.35 * sin(now * 16))
                  or (lowHp and mix(rgba(244, 250, 255, 0.92), rgba(255, 92, 76, 0.98), 0.45 + 0.45 * sin(now * 12))
                      or rgba(242, 248, 255, 0.92))
    do
        local a, b, c, d = sz_trap_pts(w, x0, y0, x1, y1, slL, slR)
        hud.path({ a, b, c, d }, hpRim, 2.0 * U, true)
    end

    -- 3. SLIM ANGLED SPARKING! ZERO KI BAR DIRECTLY UNDERNEATH HP
    local kx0, kx1 = 158, 476
    local ky0, ky1 = 58, 70
    local kSlL, kSlR = 9, 4
    local kLen = kx1 - kx0
    local kiMax = (f.ki_max or 0) > 0 and f.ki_max or 100000
    local kiBars = min(max((kiMax + 19999) // 20000, 1), 8)
    local kiFrac = mp and clamp01(an.mp) or clamp01(an.ki / (kiBars * 20000))
    local kiTrailFrac = mp and 0 or clamp01(an.kiTrail / (kiBars * 20000))

    -- Translucent dark Ki track
    sz_trap(hud, w, kx0, ky0, kx1, ky1, kSlL, kSlR,
            rgba(10, 15, 24, 0.58), rgba(10, 15, 24, 0.50),
            rgba(6, 10, 18, 0.68), rgba(6, 10, 18, 0.62))

    -- Spent-Ki crimson trail
    if kiTrailFrac > kiFrac + 0.004 then
        local tx1 = kx0 + kLen * kiTrailFrac
        local tSl = kSlL + (kSlR - kSlL) * kiTrailFrac
        sz_trap(hud, w, kx0 + 1, ky0 + 1, tx1, ky1 - 1, kSlL - 1, tSl,
                rgba(244, 64, 52, 0.92), rgba(210, 32, 30, 0.92),
                rgba(170, 18, 22, 0.92), rgba(190, 24, 28, 0.92))
    end

    -- Continuous sleek Sparking! ZERO Ki fill (ice-cyan-blue, turning golden-cyan plasma in Sparking!)
    if kiFrac > 0.003 then
        local fx1 = kx0 + kLen * kiFrac
        local fSl = kSlL + (kSlR - kSlL) * kiFrac
        if mp then
            local pw = 0.5 + 0.5 * sin(now * 20)
            local cTop = mix(rgba(255, 238, 128, 1), rgba(176, 248, 255, 1), 0.35 + 0.35 * pw)
            local cBot = rgba(36, 174, 255, 1)
            sz_trap(hud, w, kx0 + 1, ky0 + 1, fx1, ky1 - 1, kSlL - 1, fSl, cTop, rgba(240, 254, 255, 1), cBot, cBot)
        else
            local overcharge = (not mp and an.mp > 0.004)
            local cLT = overcharge and rgba(255, 244, 152, 1) or rgba(168, 244, 255, 0.98)
            local cRT = overcharge and rgba(255, 220, 88, 1) or rgba(214, 250, 255, 1)
            local cLB = overcharge and rgba(244, 162, 32, 0.98) or rgba(42, 174, 248, 0.98)
            local cRB = overcharge and rgba(235, 132, 20, 0.98) or rgba(68, 212, 255, 0.98)
            sz_trap(hud, w, kx0 + 1, ky0 + 1, fx1, ky1 - 1, kSlL - 1, fSl, cLT, cRT, cRB, cLB)
        end
        sz_trap(hud, w, kx0 + 3, ky0 + 1.5, fx1 - 1, ky0 + 4.8, kSlL * 0.4, fSl * 0.4,
                rgba(255, 255, 255, 0.36), rgba(255, 255, 255, 0.24),
                rgba(255, 255, 255, 0.02), rgba(255, 255, 255, 0.02))
    end

    -- Subtle crisp divider notches for the 5 Ki bars
    for i = 1, kiBars - 1 do
        local u = i / kiBars
        local nx = kx0 + kLen * u
        local nSl = kSlL + (kSlR - kSlL) * u
        hud.line(w.X(nx + nSl), w.Y(ky0 + 1), w.X(nx), w.Y(ky1 - 1), rgba(10, 16, 26, 0.72), 1.4 * U)
    end

    -- Crisp thin silver-white border on Ki bar
    do
        local a, b, c, d = sz_trap_pts(w, kx0, ky0, kx1, ky1, kSlL, kSlR)
        hud.path({ a, b, c, d }, mp and rgba(168, 248, 255, 0.96) or rgba(226, 240, 252, 0.82), 1.5 * U, true)
    end

    -- 4. CRISP BOLD WHITE BLAST STOCK NUMBER UNDERNEATH PORTRAIT (Identical to Sparking! ZERO `0`)
    local stock = max(0, an.blast / 100000)
    local count = min(max(floor(stock + 0.001), 0), 99)
    local most = min(max((f.blast_max or 0) // 100000, 1), 7)
    local part = (count >= most and most > 0) and 1 or clamp01(stock - count)
    local fullStock = count >= most and most > 0
    local numPulse = fullStock and (0.86 + 0.14 * sin(now * 10)) or 1

    local bx, by = 52, 166
    hud.text(v.X(bx), v.Y(by), tostring(count),
             mp and rgba(214, 250, 255, 1) or col({ 252, 254, 255 }, numPulse, 1), 44 * U, "center", {
        bottom = mp and rgba(118, 232, 255, 1) or col({ 214, 232, 248 }, numPulse, 1),
        outline = rgba(6, 10, 18, 0.92), outline_size = 44 * U * 0.08, lean = 0.14, baseline = true,
    })
    -- Slim translucent charge gauge right beneath the Skill Count digit
    local gx0, gx1, gy0, gy1 = bx - 22, bx + 22, by + 6, by + 10.5
    slant_box(hud, v, gx0, gy0, gx1, gy1, 3, rgba(10, 16, 24, 0.62), rgba(8, 12, 20, 0.70), rgba(220, 238, 252, 0.55), 0.9)
    if part > 0.02 then
        slant_box(hud, v, gx0 + 1, gy0 + 0.8, gx0 + 1 + (gx1 - gx0 - 2) * part, gy1 - 0.8, 2.5,
                  mp and rgba(145, 248, 255, 1) or rgba(246, 252, 255, 0.98),
                  mp and rgba(48, 184, 255, 1) or rgba(120, 224, 255, 0.96))
    end

    -- 5. REFINED SPARKING! ENERGY SPARKS & LIGHTNING (only when powered_up / Sparking! mode is active)
    if mp then
        local exEnd = kx0 + kLen * max(0.25, an.mp)
        local kyMid = (ky0 + ky1) * 0.5
        jagged_lightning(hud, w, kx0, kyMid, exEnd, kyMid, 8, fb, 1,
                         rgba(38, 205, 255, 0.42), rgba(140, 246, 255, 0.94), rgba(252, 255, 255, 1), 4.2, 1.9, 0.9, true)
        jagged_lightning(hud, w, x0 + 12, y0 - 2, x1, y0 - 2, 6.5, fb, 2,
                         rgba(255, 212, 72, 0.34), rgba(155, 244, 255, 0.86), rgba(255, 255, 255, 1), 3.4, 1.5, 0.8, false)
        for sp = 1, 8 do
            local u = (sp * 0.193 + now * 0.72) % 1.0
            local spx = 148 + ((sp * 47.3 + sin(now * 5 + sp) * 12) % 356)
            local spy = 74 - u * 54
            local sr = (1.4 + 1.2 * (1 - u)) * U
            local sa = sin(pi * u)
            local sc = (sp % 3 ~= 0) and rgba(135, 246, 255, 0.84 * sa) or rgba(255, 232, 118, 0.84 * sa)
            hud.disc(v.X(spx), v.Y(spy), sr * 1.8, sc)
            hud.disc(v.X(spx), v.Y(spy), sr * 0.8, rgba(255, 255, 255, sa))
        end
    end

    draw_stats(hud, v, f, an, dt, 162, 78)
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
    local fb = floor(now * 14)
    local hitT = now - (an.hitAt or -10)
    local shk = (hitT >= 0 and hitT < 0.20) and sin(hitT * 85) * (1 - hitT / 0.20) * 5.0 * U or 0
    local w = view(right, shk, 0)

    -- 1. Clean Portrait (BT3 Rebuild style: crisp cutout on subtle dark backing + small dark Blast Stock circle)
    local px0, py0, px1, py1 = 12, 4, 130, 110
    if bt3.setting("portraits") ~= false then
        hud.glow(v.X((px0 + px1) * 0.5), v.Y((py0 + py1) * 0.5), 78 * U,
                 mp and rgba(55, 205, 255, 0.34) or rgba(12, 18, 30, 0.46), rgba(0, 0, 0, 0))
        local wx0, wx1 = v.X(px0), v.X(px1)
        hud.portrait(side, v.X(72), v.Y(64), 174 * U, 0, {
            face = true, flip = right, tint = rgba(255, 255, 255, 1),
            window = { x0 = min(wx0, wx1), y0 = v.Y(py0 - 8), x1 = max(wx0, wx1), y1 = v.Y(py1) },
            fade = { x = v.X(72), y = v.Y(58), r0 = 44 * U, r1 = 88 * U },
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

    slant_box(hud, w, rx0 - 3, ry0 - 3, rx1 + 3, ry1 + 3, rSl,
              rgba(22, 30, 44, 0.96), rgba(10, 15, 24, 0.98),
              mp and rgba(110, 232, 255, 0.96) or rgba(145, 166, 194, 0.94), 2.0)
    if left > 1 then
        local under = kBar[left - 1]
        slant_box(hud, w, rx0, ry0, rx1, ry1, rSl - 1, col(under[1], 0.48, 0.95), col(under[1], 0.28, 0.95))
    end
    if trailFill > hpFill + 0.002 then
        slant_box(hud, w, rx0, ry0, rx0 + bw * trailFill, ry1, rSl - 1,
                  rgba(240, 52, 42, 0.96), rgba(164, 18, 18, 0.96))
    end
    if hpFill > 0 then
        local c = kBar[max(1, left)]
        local fx1 = rx0 + bw * hpFill
        slant_box(hud, w, rx0, ry0, fx1, ry1, rSl - 1, col(c[2], 1.04, 1), col(c[1], 0.96, 1))
        slant_box(hud, w, rx0 + 3, ry0 + 2, fx1 - 1, ry0 + 7.5, 4,
                  rgba(255, 255, 255, 0.36), rgba(255, 255, 255, 0.04))
    end

    -- 3. Dark metallic Ki housing underneath HP bar with 5 slanted bars
    local kx0, ky0, ky1, kSl = 126, 54, 92, 12
    local kiBars = 5
    local segW, segGap = 24, 5
    local houseW = kiBars * segW + (kiBars - 1) * segGap + 18
    slant_box(hud, w, kx0 - 4, ky0 - 2, kx0 + houseW, ky1 + 3, kSl,
              rgba(18, 28, 44, 0.95), rgba(8, 14, 24, 0.98),
              mp and rgba(96, 228, 255, 0.96) or rgba(126, 148, 178, 0.90), 1.8)
    local kiPerBar = 10000
    for i = 0, kiBars - 1 do
        local sx0 = kx0 + 7 + i * (segW + segGap)
        local sx1 = sx0 + segW
        local fBar = clamp01((an.ki - i * kiPerBar) / kiPerBar)
        local tBar = clamp01((an.kiTrail - i * kiPerBar) / kiPerBar)
        slant_box(hud, w, sx0, ky0 + 4, sx1, ky1 - 8, 7,
                  rgba(24, 34, 52, 0.92), rgba(14, 20, 32, 0.96), rgba(90, 110, 138, 0.55), 1.0)
        if tBar > fBar + 0.01 then
            slant_box(hud, w, sx0 + 1, ky0 + 5, sx0 + 1 + (segW - 2) * tBar, ky1 - 9, 6,
                      rgba(218, 52, 42, 0.85), rgba(148, 22, 22, 0.85))
        end
        if mp then
            local pw = 0.5 + 0.5 * sin(now * 16 - i * 0.6)
            slant_box(hud, w, sx0 + 1, ky0 + 5, sx1 - 1, ky1 - 9, 6,
                      mix(rgba(255, 224, 88, 1), rgba(120, 242, 255, 1), 0.4 + 0.4 * pw),
                      rgba(34, 166, 252, 1))
        elseif fBar > 0.01 then
            local fx1 = sx0 + 1 + (segW - 2) * fBar
            local isGold = (i >= 3)
            slant_box(hud, w, sx0 + 1, ky0 + 5, fx1, ky1 - 9, 6,
                      isGold and rgba(255, 232, 118, 1) or rgba(235, 246, 255, 1),
                      isGold and rgba(242, 152, 26, 1) or rgba(140, 198, 248, 1))
        end
    end
    local subW = houseW - 14
    slant_box(hud, w, kx0 + 5, ky1 - 5, kx0 + 5 + subW, ky1 - 1, 3,
              rgba(14, 20, 32, 0.95), rgba(10, 14, 24, 0.95))
    local subFill = mp and an.mp or clamp01(an.ki / (kiPerBar * kiBars))
    if subFill > 0.01 then
        slant_box(hud, w, kx0 + 5, ky1 - 5, kx0 + 5 + subW * subFill, ky1 - 1, 3,
                  mp and rgba(96, 236, 255, 1) or rgba(248, 204, 52, 1),
                  mp and rgba(30, 150, 255, 1) or rgba(224, 134, 18, 1))
    end

    -- 4. Small crisp dark Blast Stock circle with golden rim at bottom of portrait
    local stock = max(0, an.blast / 100000)
    local count = min(max(floor(stock + 0.001), 0), 99)
    local most = min(max((f.blast_max or 0) // 100000, 1), 7)
    local part = (count >= most and most > 0) and 1 or clamp01(stock - count)
    local ocx, ocy = 48, 108
    hud.disc(v.X(ocx), v.Y(ocy), 20 * U, rgba(8, 12, 20, 0.98))
    hud.circle(v.X(ocx), v.Y(ocy), 18.5 * U, mp and rgba(96, 236, 255, 1) or rgba(248, 194, 44, 0.98), 2.4 * U)
    if part > 0.02 then
        arc_path(hud, v, ocx, ocy, 21.5, -90, -90 + 360 * part, rgba(120, 234, 255, 0.96), 2.2)
    end
    hud.text(v.X(ocx), v.Y(ocy + 10), tostring(count), rgba(255, 250, 224, 1), 28 * U, "center", {
        bottom = rgba(255, 206, 72, 1), outline = rgba(6, 10, 18, 0.98), outline_size = 28 * U * 0.09, baseline = true,
    })

    if mp then
        jagged_lightning(hud, w, kx0, (ky0 + ky1) * 0.5, kx0 + houseW, (ky0 + ky1) * 0.5, 8, fb, 1,
                         rgba(30, 200, 255, 0.42), rgba(120, 242, 255, 0.92), rgba(255, 255, 255, 1), 4.0, 1.8, 0.9, true)
    end

    draw_stats(hud, v, f, an, dt, 148, 104)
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
