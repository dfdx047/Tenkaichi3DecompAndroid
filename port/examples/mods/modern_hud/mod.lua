-- Modern HUD (Tenkaichi Remastered / Neo-Arcade): drawn over the picture in place of the game's gauges,
-- faces, timer and combo counter, respecting every BT3 health/ki/max-power/blast-stock rule:
--   - Slanted dark-steel + gold metallic portrait frame holding the selected fighter's real portrait;
--   - Multi-layer BT3 health bar (10000 HP/bar, up to 7 layers) with next-layer underlay, red damage trail,
--     hit shake, low-HP pulse, and colored layer diamonds underneath;
--   - Segmented electric-cyan Ki bar (20000 Ki/bar) with spent-Ki red trail, Max Power charge surge,
--     and animated procedural lightning arcs + electric glow while in Full Power (powered_up);
--   - Blast Stock / Level counter badge with stylized number and glowing charge orbs;
--   - Cohesive Neo-Arcade status chips, combo plate and timer.

local sin, cos, sqrt, floor, ceil, min, max, pi = math.sin, math.cos, math.sqrt, math.floor, math.ceil, math.min, math.max, math.pi
local function clamp01(v) return v < 0 and 0 or v > 1 and 1 or v end

-- ------------------------------------------------------------------------------------------------- layout
-- Compact scale matching the original HUD footprint (units of hud.h / 940; mirrored automatically for P2).
local kBarX0, kBarX1 = 186, 566
local kBarY0, kBarY1 = 22, 48
local kBarSlant = 16
local kKiX0, kKiY0, kKiY1 = 176, 68, 86
local kKiSlant = 10
local kFaceX, kFaceY, kArtW = 94, 82, 210

-- Health bar colours by remaining layers including active bar (1 = last): dark, light
local kBar = {
    { { 232, 52, 40 }, { 255, 132, 92 } },  -- 1 red
    { { 245, 132, 20 }, { 255, 204, 96 } }, -- 2 orange
    { { 236, 202, 26 }, { 255, 245, 138 } }, -- 3 yellow
    { { 36, 198, 68 }, { 156, 255, 118 } }, -- 4 green
    { { 28, 196, 180 }, { 148, 255, 238 } }, -- 5 teal
    { { 40, 140, 245 }, { 150, 210, 255 } }, -- 6 blue
    { { 150, 90, 245 }, { 214, 180, 255 } }, -- 7 violet
}
local OUTLINE = { 6, 10, 20, 0.95 }
local LOST = { 228, 28, 28, 0.95 }
local kKiCol = { { 165, 242, 255 }, { 28, 162, 245 } }
local kMpCol = { { 210, 248, 255 }, { 48, 145, 255 } }
local kStatColour = { { 232, 70, 52 }, { 70, 200, 255 }, { 120, 150, 255 }, { 255, 210, 60 } }
local kStatName = { "attack", "speed", "defence", "ki" }
local kStatShort = { "ATK", "SPD", "DEF", "KI" }
local kMsgLabel = { [0] = "combo-counter/0/0", "combo-max-power/0/0", "combo-lock-on/0/0", "combo-first-attack/0/0", "combo-boost/0/0" }
local kMsgEnglish = { [0] = "Counter!", "MAX POWER!", "Lock on", "First Attack!", "BOOST!" }
local kMsgColour = { [0] = { 255, 120, 30 }, { 40, 160, 255 }, { 255, 170, 30 }, { 235, 70, 40 }, { 255, 140, 20 } }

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

-- Four-corner plate (clockwise from top-left)
local function plate(hud, a, b, c, d, ca, cb, cc, cd)
    hud.band({ a, b }, { d, c }, { ca, cb }, { cd, cc })
end

-- Slanted rectangle (top edge shifted toward screen middle by `slant`)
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

-- Deterministic procedural lightning arc (zero math.random -> safe for rollback/netplay)
local function electric_bolt(hud, v, x0, x1, yMid, amp, now, seed, cOuter, cCore, wOuter, wCore)
    if x1 <= x0 + 6 then return end
    local segs = 14
    local pts = {}
    for i = 0, segs do
        local u = i / segs
        local x = x0 + (x1 - x0) * u
        local env = sin(pi * u)
        local v1 = sin(u * 23.0 + now * 28.0 + seed * 3.1)
        local v2 = cos(u * 47.0 - now * 41.0 + seed * 7.3)
        local v3 = sin(u * 71.0 + now * 63.0 + seed * 1.7)
        local dy = (v1 * 0.5 + v2 * 0.35 + v3 * 0.25) * amp * (0.3 + 0.7 * env)
        pts[#pts + 1] = { v.X(x), v.Y(yMid + dy) }
    end
    hud.path(pts, cOuter, wOuter * U, false)
    hud.path(pts, cCore, wCore * U, false)
end

local function text_fx(hud, v, t, x, baseY, size, top, bot, line, lineK, follow)
    hud.text(follow and x * U or v.X(x), v.Y(baseY), t, top, size, v.right and "right" or "left", {
        bottom = bot, outline = line, outline_size = size * (lineK or 0.08), lean = 0.16, baseline = true,
        after = follow and not v.right, before = follow and v.right,
    })
end

-- ------------------------------------------------------------------------------------------------- animation state
local anim = { {}, {} }
local enterAt, leaveAt, wasOn, last = 0, -10, false, nil

local function draw_stats(hud, v, f, an, dt)
    an.stat = an.stat or { 0, 0, 0, 0 }
    local n = 0
    for k = 1, 4 do
        local st = f.status and f.status[kStatName[k]] or 0
        local on = st ~= 0
        an.stat[k] = an.stat[k] + ((on and 1 or 0) - an.stat[k]) * clamp01(dt * 10)
        if an.stat[k] >= 0.02 then
            an.up = an.up or {}
            if on then an.up[k] = st > 0 end
            local up = an.up[k]
            local a = an.stat[k]
            local x, sz = 184 + n * 38, 28
            local y = 132
            n = n + 1
            local keep = alphaAll
            alphaAll = alphaAll * a
            local c = kStatColour[k]
            local p0, p1, p2, p3 = slant_pts(v, x, y, x + sz, y + sz, 6)
            local back = rgba(10, 18, 34, 0.88)
            plate(hud, p0, p1, p2, p3, back, back, back, back)
            hud.path({ p0, p1, p2, p3 }, col(c, 1, up and 0.92 or 0.48), 1.5 * U, true)
            local ts = 18 * U
            hud.text(v.X(x + 3 + sz / 2), v.Y(y + sz / 2) - ts * 0.5, kStatShort[k],
                     up and rgba(255, 255, 255, 1) or rgba(155, 160, 175, 0.9), ts, "center",
                     { outline = rgba(4, 10, 24, 0.92), outline_size = 1.2 * U, fit = (sz - 6) * U })
            local ax, ay, ar = v.X(x + sz + 2), v.Y(y + (up and 5 or sz - 5)), 5.5 * U
            local t0 = up and { ax, ay - ar } or { ax, ay + ar }
            local t1 = up and { ax + ar, ay + ar * 0.7 } or { ax + ar, ay - ar * 0.7 }
            local t2 = up and { ax - ar, ay + ar * 0.7 } or { ax - ar, ay - ar * 0.7 }
            hud.poly({ t0, t1, t2 }, up and rgba(92, 255, 122, 1) or rgba(255, 75, 58, 1))
            hud.path({ t0, t1, t2 }, rgba(4, 10, 24, 0.92), 1.4 * U, true)
            alphaAll = keep
        end
    end
end

local function shown_damage(an, now)
    local t = an.dmgFor and an.dmgFor > 0 and clamp01((now - an.dmgAt) / an.dmgFor) or 1
    return (an.dmgFrom or 0) + ((an.dmgTo or 0) - (an.dmgFrom or 0)) * t
end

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
    local x0, y0 = 190, 180
    local keep = alphaAll
    if inK > 0 then
        alphaAll = keep * inK
        local slide = (1 - inK) * -40
        local d0, d1 = rgba(10, 18, 34, 0.82), rgba(10, 18, 34, 0)
        plate(hud, { v.X(x0 + 14 + slide), v.Y(y0) }, { v.X(x0 + 236 + slide), v.Y(y0) }, { v.X(x0 + 222 + slide), v.Y(y0 + 82) },
              { v.X(x0 + slide), v.Y(y0 + 82) }, d0, d1, d1, d0)
        local gd = rgba(242, 198, 82, 0.96)
        plate(hud, { v.X(x0 + 14 + slide), v.Y(y0) }, { v.X(x0 + 20 + slide), v.Y(y0) }, { v.X(x0 + 6 + slide), v.Y(y0 + 82) },
              { v.X(x0 + slide), v.Y(y0 + 82) }, gd, gd, gd, gd)
        local pop = 1 + 0.22 * (1 - clamp01((now - (an.popAt or 0)) / 0.18))
        text_fx(hud, v, tostring(min(999, an.hits or 0)), x0 + 26 + slide, y0 + 52, 58 * U * pop, rgba(255, 246, 200, 1),
                rgba(255, 178, 30, 1), rgba(32, 12, 4, 0.95), 0.07)
        local word = (bt3.label("combo-hits/0/0") or "HITS"):upper()
        text_fx(hud, v, word, 8, y0 + 50, 21 * U, rgba(255, 255, 255, 1), rgba(255, 212, 120, 1), rgba(32, 12, 4, 0.95), nil, true)
        if (an.dmgTo or 0) > 0 then
            local dmg = min(99999, floor(shown_damage(an, now) + 0.5))
            local loc = bt3.locale()
            local dot = loc == "es" or loc == "pt"
            local t = dmg >= 1000 and string.format("%d%s%03d", dmg // 1000, dot and "." or ",", dmg % 1000) or tostring(dmg)
            text_fx(hud, v, t, x0 + 30 + slide, y0 + 76, 23 * U, rgba(255, 255, 255, 1), rgba(169, 226, 255, 1), rgba(4, 10, 28, 0.95))
            text_fx(hud, v, loc == "pt" and "DANO" or (loc == "es" and "DAÑO" or "DAMAGE"), 8, y0 + 75, 14 * U, rgba(207, 232, 255, 1),
                    rgba(143, 184, 232, 1), rgba(4, 10, 28, 0.95), nil, true)
        end
    end
    if msgOn then
        local a = msgT < 0.1 and msgT / 0.1 or msgT > 1.3 and (1.4 - msgT) / 0.1 or 1
        alphaAll = keep * clamp01(a)
        local slide = (1 - clamp01(msgT / 0.1)) * -30
        local by, bw = y0 + 92, 244
        local c = kMsgColour[an.msg or 0]
        plate(hud, { v.X(x0 + 10 + slide), v.Y(by) }, { v.X(x0 + bw + slide), v.Y(by) }, { v.X(x0 + bw - 10 + slide), v.Y(by + 32) },
              { v.X(x0 + slide), v.Y(by + 32) }, col(c, 1, 0.95), col(c, 1, 0), col(c, 1, 0), col(c, 1, 0.95))
        local msg = bt3.label(kMsgLabel[an.msg or 0]) or kMsgEnglish[an.msg or 0]
        text_fx(hud, v, msg, x0 + 18 + slide, by + 24, 24 * U, rgba(255, 255, 255, 1), rgba(255, 241, 200, 1), rgba(28, 8, 4, 0.92))
    end
    alphaAll = keep
end

local function draw_timer(hud, timer, now)
    if not timer then return end
    local cx, w, h, sl, top = W / 2, 128 * U, 58 * U, 14 * U, 8 * U
    local a, b, c, d = { cx - w / 2, top }, { cx + w / 2, top }, { cx + w / 2 - sl, top + h }, { cx - w / 2 + sl, top + h }
    local function dn(p) return { p[1], p[2] + 3 * U } end
    local sh = rgba(0, 0, 0, 0.4)
    plate(hud, dn(a), dn(b), dn(c), dn(d), sh, sh, sh, sh)
    plate(hud, a, b, c, d, rgba(22, 34, 58, 0.96), rgba(22, 34, 58, 0.96), rgba(9, 16, 30, 0.96), rgba(9, 16, 30, 0.96))
    hud.path({ a, b, c, d }, rgba(235, 192, 76, 0.92), 1.8 * U, true)
    hud.line(cx - w / 2 + sl + 6 * U, top + h + 4 * U, cx + w / 2 - sl - 6 * U, top + h + 4 * U, rgba(96, 224, 255, 0.92), 2.2 * U)
    if timer.clock and timer.value < 0 then
        local pts, r = {}, 30 * U
        for i = 0, 63 do
            local t = 2 * pi * i / 64
            local dd = 1 + sin(t) * sin(t)
            local x, y = r * cos(t) / dd, r * sin(t) * cos(t) / dd * 1.25
            pts[#pts + 1] = { cx + x - 0.16 * y, top + h * 0.5 + y }
        end
        hud.path(pts, rgba(6, 12, 26, 0.95), 10 * U, true)
        hud.path(pts, rgba(255, 240, 190, 1), 4.5 * U, true)
        return
    end
    local t = timer.value > 999 and 999 or timer.value < 0 and 0 or timer.value
    local low = timer.clock and t < 10
    local pulse = low and 0.75 + 0.25 * sin(now * 9) or 1
    hud.text(cx, 54 * U, tostring(t), low and rgba(255, 210, 200, pulse) or rgba(255, 248, 220, 1), 48 * U, "center", {
        bottom = low and rgba(255, 85, 58, pulse) or rgba(238, 194, 78, 1), outline = rgba(6, 12, 26, 0.95),
        outline_size = 48 * U * 0.08, lean = 0.16, baseline = true,
    })
end

local function draw_side(hud, side, right, f, an, now)
    local v = view(right)
    local hpMax = (f.hp_max or 0) > 0 and f.hp_max or 10000
    local hp = min(max(f.hp or 0, 0), hpMax)
    local bars = min(max((hpMax + 9999) // 10000, 1), 7)
    local left = hp > 0 and min((hp + 9999) // 10000, 7) or 0
    local rawKi = max(f.ki or 0, 0)
    local rawBlast = max(f.blast or 0, 0)
    local rawMp = clamp01((f.max_power or 0) / 30000)

    -- Clamp dt to [0, 0.1] so pause/background never jumps animations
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
    local lowHp = hp > 0 and hp <= 10000
    local goldBase = rgba(238, 194, 78, 0.96)
    local goldHi = rgba(255, 240, 168, 1)
    local elecCyan = rgba(105, 236, 255, 1)
    local trimCol = mp and mix(goldBase, elecCyan, 0.35 + 0.25 * sin(now * 18))
                    or (lowHp and mix(goldBase, rgba(255, 72, 56, 1), 0.35 + 0.35 * sin(now * 12)) or goldBase)

    -- Soft corner shade for crisp contrast over bright skies
    hud.glow(v.X(90), v.Y(48), 520 * U, rgba(6, 12, 26, 0.52), rgba(6, 12, 26, 0.16))

    -- 1. PORTRAIT HOUSING (Template 1 Neo-Arcade slanted steel + gold metallic trim)
    local pSlant = 36
    local px0, py0, px1, py1 = 22, 16, 152, 118
    slant_box(hud, v, px0 - 4, py0 - 4, px1 + 4, py1 + 4, pSlant, rgba(16, 24, 42, 0.96), rgba(8, 14, 26, 0.98), trimCol, 2.4)
    slant_box(hud, v, px0 + 1, py0 + 1, px1 - 1, py1 - 1, pSlant - 2, rgba(22, 34, 58, 0.92), rgba(10, 18, 34, 0.95), rgba(70, 125, 185, 0.55), 1.0)

    -- Real selected character portrait inside the frame
    if bt3.setting("portraits") then
        local wx0, wx1 = v.X(px0 + 4), v.X(px1 + pSlant - 4)
        hud.portrait(side, v.X(kFaceX), v.Y(kFaceY), kArtW * U, 0, {
            face = true, flip = right, tint = rgba(255, 255, 255, 1),
            window = { x0 = min(wx0, wx1), y0 = v.Y(py0 - 10), x1 = max(wx0, wx1), y1 = v.Y(py1 - 2) },
            fade = { x = v.X(kFaceX + 4), y = v.Y(kFaceY - 6), r0 = 46 * U, r1 = 96 * U },
        })
    end
    -- Re-stroke top gold rim over portrait bottom edge for clean framing
    do
        local a, b, c, d = slant_pts(v, px0 - 4, py0 - 4, px1 + 4, py1 + 4, pSlant)
        hud.path({ a, b, c, d }, trimCol, 2.4 * U, true)
    end

    -- Hit shake on the bars cluster
    local shake = (now - (an.hitAt or -10)) < 0.25 and (1 - (now - an.hitAt) / 0.25) * 3.0 or 0
    local w = v
    if shake > 0 then
        w = view(right, cos(now * 70) * shake * U * 0.4 * (right and -1 or 1), sin(now * 90) * shake * U * 0.6)
    end

    -- 2. HEALTH BAR (multi-layer BT3 rules + Neo-Arcade chamfered steel/gold housing)
    local x0, x1 = kBarX0, kBarX1
    local len = x1 - x0
    slant_box(hud, w, x0 - 8, kBarY0 - 6, x1 + 14, kBarY1 + 6, kBarSlant + 2, rgba(16, 24, 40, 0.96), rgba(8, 14, 26, 0.98), trimCol, 2.2)
    slant_box(hud, w, x0, kBarY0, x1, kBarY1, kBarSlant, rgba(6, 10, 20, 0.96), rgba(6, 10, 20, 0.96), rgba(OUTLINE[1], OUTLINE[2], OUTLINE[3], OUTLINE[4]), 1.0)

    local barPart = left > 0 and clamp01((hp - (left - 1) * 10000) / 10000) or 0
    -- BT3 rule: minimum visible sliver on the last bar while fighter is still alive (hp > 0)
    if hp > 0 and left == 1 and barPart < 0.018 then barPart = 0.018 end

    -- Underlying next bar layer (exact BT3 multi-layer rule)
    if left > 1 then
        slant_box(hud, w, x0, kBarY0 + 1.5, x1, kBarY1 - 1.5, kBarSlant - 1,
                  col(kBar[left - 1][2], 0.72, 1), col(kBar[left - 1][1], 0.68, 1))
    end

    -- Red damage trail
    local trailPart = left > 0 and clamp01((an.trail - (left - 1) * 10000) / 10000) or 0
    if trailPart > barPart + 0.002 then
        slant_box(hud, w, x0, kBarY0 + 1.5, x0 + len * trailPart, kBarY1 - 1.5, kBarSlant - 1,
                  rgba(255, 86, 66, 0.96), rgba(LOST[1], LOST[2], LOST[3], LOST[4]))
    end

    -- Active health layer + top glossy sheen
    if barPart > 0.002 and left > 0 then
        local xe = x0 + len * barPart
        local hpFlash = lowHp and (0.85 + 0.15 * sin(now * 14)) or 1
        slant_box(hud, w, x0, kBarY0 + 1.5, xe, kBarY1 - 1.5, kBarSlant - 1,
                  col(kBar[left][2], hpFlash, 1), col(kBar[left][1], hpFlash, 1))
        slant_box(hud, w, x0 + 4, kBarY0 + 2, xe - 1, kBarY0 + 8.5, 4,
                  rgba(255, 255, 255, 0.34), rgba(255, 255, 255, 0.06))
    end

    -- Layer indicator diamonds right below the health bar (bars 1 .. bars-1)
    for i = 0, bars - 2 do
        local n = i + 1
        local dx = x0 + 10 + i * 22
        local dy = kBarY1 + 11.5
        local pts = {
            { w.X(dx + 7), w.Y(dy - 4.5) },
            { w.X(dx + 15), w.Y(dy) },
            { w.X(dx + 7), w.Y(dy + 4.5) },
            { w.X(dx - 1), w.Y(dy) },
        }
        if n < left then
            hud.poly(pts, col(kBar[n][2], 1, 1))
            hud.path(pts, rgba(8, 14, 24, 0.95), 1.2 * U, true)
        else
            hud.poly(pts, rgba(16, 24, 40, 0.88))
            hud.path(pts, rgba(72, 92, 124, 0.65), 1.0 * U, true)
        end
    end

    -- 3. KI / ENERGY BAR (segmented electric cyan + FULL POWER LIGHTNING!)
    local kiMax = (f.ki_max or 0) > 0 and f.ki_max or 100000
    local kiBars = min(max((kiMax + 19999) // 20000, 1), 8)
    local totalKiW = 310
    local segGap = 5
    local segW = (totalKiW - (kiBars - 1) * segGap) / kiBars
    local kiVal = an.ki / 20000
    local mpCells = an.mp * kiBars

    if mp then
        local gp = 0.72 + 0.28 * sin(now * 22)
        hud.glow(w.X(kKiX0 + totalKiW * 0.5), w.Y((kKiY0 + kKiY1) * 0.5), 190 * U,
                 rgba(55, 210, 255, 0.42 * gp), rgba(30, 145, 255, 0.0))
    end

    local pulse = mp and (0.86 + 0.14 * sin(now * 16)) or 1
    local charge = (not mp and an.mp > 0.004) and (0.82 + 0.18 * sin(now * 20)) or 1

    for i = 0, kiBars - 1 do
        local sx0 = kKiX0 + i * (segW + segGap)
        local sx1 = sx0 + segW
        local fill = mp and clamp01(mpCells - i) or clamp01(kiVal - i)
        local mpOv = mp and 0 or clamp01(mpCells - i)
        local lost = mp and 0 or clamp01(an.kiTrail / 20000 - i)
        local on = fill >= 0.999
        local bCol = (mp or on or mpOv > 0.01) and rgba(125, 238, 255, 0.95) or rgba(72, 108, 150, 0.8)

        slant_box(hud, w, sx0, kKiY0, sx1, kKiY1, kKiSlant, rgba(8, 16, 32, 0.92), rgba(6, 12, 24, 0.95), bCol, (mp or on) and 1.6 or 1.1)

        if lost > fill + 0.01 then
            slant_box(hud, w, sx0 + 1.5, kKiY0 + 2, sx0 + 1.5 + (segW - 3) * lost, kKiY1 - 2, kKiSlant - 1.5,
                      rgba(255, 86, 66, 0.95), rgba(LOST[1], LOST[2], LOST[3], LOST[4]))
        end
        if fill > 0.01 then
            local c0, c1
            if mp then
                local gMix = 0.35 * (0.5 + 0.5 * sin(now * 20 + i))
                c0 = mix(rgba(155, 246, 255, 1), rgba(255, 238, 140, 1), gMix)
                c1 = col({ 34, 172, 255 }, pulse, 1)
            else
                c0, c1 = col(kKiCol[1], 1, 1), col(kKiCol[2], 1, 1)
            end
            slant_box(hud, w, sx0 + 1.5, kKiY0 + 2, sx0 + 1.5 + (segW - 3) * fill, kKiY1 - 2, kKiSlant - 1.5, c0, c1)
        end
        if mpOv > 0.01 then
            slant_box(hud, w, sx0 + 1.5, kKiY0 + 2, sx0 + 1.5 + (segW - 3) * mpOv, kKiY1 - 2, kKiSlant - 1.5,
                      col(kMpCol[1], charge, 1), col(kMpCol[2], charge, 1))
        end
    end

    -- Electric lightning arcs while in Full Power!
    if mp then
        local exEnd = kKiX0 + totalKiW * max(0.18, an.mp) + 12
        local yMid = (kKiY0 + kKiY1) * 0.5
        electric_bolt(hud, w, kKiX0 - 4, exEnd, yMid - 2, 10, now, 1, rgba(50, 215, 255, 0.85), rgba(242, 252, 255, 1), 3.4, 1.4)
        electric_bolt(hud, w, kKiX0 + 10, exEnd + 6, yMid + 3, 9, now, 2, rgba(255, 224, 108, 0.8), rgba(255, 252, 232, 1), 2.6, 1.1)
        electric_bolt(hud, w, x0 + 10, x0 + 180, kBarY0 - 4, 6.5, now, 3, rgba(80, 226, 255, 0.78), rgba(245, 253, 255, 0.95), 2.2, 0.9)
    end

    -- 4. BLAST STOCK / LEVEL METER (stylized number emblem + glowing charge orbs)
    local stock = max(0, an.blast / 100000)
    local count = min(max(floor(stock + 0.001), 0), 99)
    local most = min(max((f.blast_max or 0) // 100000, 1), 7)
    local part = (count >= most and most > 0) and 1 or clamp01(stock - count)
    local fullStock = count >= most and most > 0
    local numPulse = fullStock and (0.84 + 0.16 * sin(now * 10)) or 1

    local nx0, ny0, nx1, ny1 = 128, 96, 174, 126
    slant_box(hud, v, nx0, ny0, nx1, ny1, 12, rgba(20, 38, 68, 0.96), rgba(10, 20, 38, 0.98), trimCol, 2.0)
    hud.text(v.X((nx0 + nx1) * 0.5 + 5), v.Y(ny1 - 4), tostring(count),
             col({ 255, 248, 210 }, numPulse, 1), 34 * U, "center", {
        bottom = col({ 242, 194, 74 }, numPulse, 1), outline = rgba(6, 12, 24, 0.95),
        outline_size = 34 * U * 0.08, lean = 0.16, baseline = true,
    })

    -- Orbs bar right beside the level number
    local orbSlots = most > 5 and most or 5
    local orbStep = orbSlots > 5 and 20 or 24
    local obx0, oby0, obx1, oby1 = nx1 + 6, ny0 + 4, nx1 + 18 + orbSlots * orbStep, ny1 - 2
    slant_box(hud, v, obx0, oby0, obx1, oby1, 9, rgba(12, 20, 36, 0.92), rgba(8, 14, 26, 0.95), trimCol, 1.5)
    local orbCy = (oby0 + oby1) * 0.5
    local orbR = orbSlots > 5 and 6.5 or 7.5
    for i = 0, orbSlots - 1 do
        local ocx = obx0 + 16 + i * orbStep
        if i < count then
            hud.disc(v.X(ocx), v.Y(orbCy), orbR * U, rgba(42, 188, 255, 1))
            hud.disc(v.X(ocx), v.Y(orbCy), orbR * 0.45 * U, rgba(235, 252, 255, 1))
            hud.circle(v.X(ocx), v.Y(orbCy), orbR * U, rgba(205, 246, 255, 0.95), 1.2 * U)
        elseif i == count and part > 0.02 then
            hud.disc(v.X(ocx), v.Y(orbCy), orbR * U, rgba(16, 28, 48, 0.95))
            hud.disc(v.X(ocx), v.Y(orbCy), orbR * part * U, rgba(65, 205, 255, 0.9))
            hud.circle(v.X(ocx), v.Y(orbCy), orbR * U, rgba(95, 175, 230, 0.85), 1.1 * U)
        else
            hud.disc(v.X(ocx), v.Y(orbCy), orbR * U, rgba(14, 22, 38, 0.92))
            hud.circle(v.X(ocx), v.Y(orbCy), orbR * U, rgba(66, 90, 122, 0.72), 1.0 * U)
        end
    end

    draw_stats(hud, v, f, an, dt)
    draw_combo(hud, v, f, an, now)
end

return {
    name = "Modern HUD (Tenkaichi Remastered)",
    version = "2.0",
    author = "Dragon Rage",
    description = "Template 1 Neo-Arcade HUD: moldura aço/ouro com retrato real do personagem, vida em camadas com losangos, Ki segmentado com efeito elétrico em Full Power e medidor de Nível/Blast Stock com orbes.",
    settings = {
        { id = "opacity", label = "Opacity", type = "slider", min = 30, max = 100, step = 5, default = 100 },
        { id = "timer", label = "Draw the timer", type = "toggle", default = true,
          tip = "Off: the game's own timer stays." },
        { id = "combo", label = "Draw the combo counter", type = "toggle", default = true,
          tip = "Off: the game's own counter and messages stay." },
        { id = "portraits", label = "Show portraits", type = "toggle", default = true,
          tip = "The fighters' real portraits inside the metallic frame." },
    },

    on_hud = function(hud, game)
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
                draw_side(hud, side, place == 1, f, anim[side], now)
            end
        end
        if drawTimer then draw_timer(hud, game.timer, now) end
    end,
}
