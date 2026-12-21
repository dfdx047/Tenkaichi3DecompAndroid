-- Modern HUD (Template 3 V3 Epico — Aura Saiyajin): active across all battle modes.
-- Respects every BT3/BT4 gameplay rule:
--   - Slanted Anime Ink portrait frame holding the selected fighter's real portrait;
--   - Continuous multi-layer health bar (solid green at start, no cuts, 10000 HP/bar up to 7 layers,
--     next layer underlay, red damage trail, hit shake, 1 HP minimum sliver, thin layer pips underneath);
--   - Template 3 Ki bar (golden-amber bars 1..3 -> electric cyan bars 4..5, spent-Ki red trail, Max Power surge);
--   - Epic Full Power (powered_up): forked multi-branch lightning bolts across the entire HUD (Ki bar,
--     HP bar top, portrait frame), white-hot plasma spine, starburst at active tip, golden top rail ticks,
--     energized cyan wing cap, sweeping diagonal energy sheen, rotating segmented orb ring, and rising sparks
--     (100% deterministic math, zero math.random -> safe for rollback/online/CrossPlay);
--   - Template 3 Blast Stock / Level orb with radial charge arc and centered number.

local sin, cos, sqrt, floor, ceil, min, max, pi, atan = math.sin, math.cos, math.sqrt, math.floor, math.ceil, math.min, math.max, math.pi, math.atan
local function clamp01(v) return v < 0 and 0 or v > 1 and 1 or v end

-- Deterministic pseudo-random in [-1, 1] for crisp anime lightning (zero math.random)
local function hash01(n)
    local x = sin(n * 127.1 + 311.7) * 43758.5453123
    return (x - floor(x)) * 2.0 - 1.0
end

-- ------------------------------------------------------------------------------------------------- layout
-- Compact scale matching the original HUD footprint (units of hud.h / 940; mirrored for P2).
local kBarX0, kBarX1 = 186, 566
local kBarY0, kBarY1 = 22, 48
local kBarSlant = 18
local kKiX0, kKiY0, kKiY1 = 192, 70, 90
local kKiSlant = 11
local kFaceX, kFaceY, kArtW = 94, 82, 210

-- Health bar colours by remaining layers including active bar (1 = last): dark, light
local kBar = {
    { { 226, 46, 36 }, { 255, 118, 84 } },  -- 1 red
    { { 242, 128, 18 }, { 255, 206, 92 } }, -- 2 orange
    { { 234, 198, 22 }, { 255, 246, 134 } }, -- 3 yellow
    { { 34, 194, 62 }, { 146, 255, 108 } }, -- 4 green
    { { 28, 196, 180 }, { 148, 255, 238 } }, -- 5 teal
    { { 40, 140, 245 }, { 150, 210, 255 } }, -- 6 blue
    { { 150, 90, 245 }, { 214, 180, 255 } }, -- 7 violet
}
local INK = { 8, 10, 14, 0.98 }
local LOST = { 212, 24, 24, 0.96 }
local kMpCol = { { 215, 250, 255 }, { 48, 152, 255 } }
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
        X = right and function(x) return W - x * U + dx + viewportX end or function(x) return x * U + dx + viewportX end,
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

-- Arc drawn as polyline (for orb radial progress & rotating Full Power energy ring)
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

-- Epic Dragon Ball forked lightning bolt (snaps ~14 times/sec like anime lightning)
local function jagged_lightning(hud, v, x0, y0, x1, y1, amp, fb, seed, cGlow, cMid, cCore, wGlow, wMid, wCore, branches)
    local dx, dy = x1 - x0, y1 - y0
    local dist = sqrt(dx * dx + dy * dy)
    if dist < 8 then return end
    local nx, ny = -dy / dist, dx / dist
    local segs = max(6, min(16, floor(dist / 22)))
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
            if hash01(i * 31.1 + seed * 11.7 + fb * 13.3) > 0.05 then
                local bx, by = raw[i][1], raw[i][2]
                local side = hash01(i * 7.7 + seed * 3.3 + fb * 5.1) >= 0 and 1 or -1
                local blen = amp * (0.8 + 0.7 * math.abs(hash01(i * 43.3 + fb * 19.1)))
                local ang = baseAng + side * (0.55 + 0.45 * math.abs(hash01(i * 23.9 + seed)))
                local mx = bx + cos(ang) * blen * 0.55 + nx * side * amp * 0.22
                local my = by + sin(ang) * blen * 0.55 + ny * side * amp * 0.22
                local ex = bx + cos(ang + side * 0.25) * blen
                local ey = by + sin(ang + side * 0.25) * blen
                local bpts = { { v.X(bx), v.Y(by) }, { v.X(mx), v.Y(my) }, { v.X(ex), v.Y(ey) } }
                hud.path(bpts, cGlow, max(1.2, wGlow * 0.52) * U, false)
                hud.path(bpts, cMid, max(0.8, wMid * 0.55) * U, false)
                hud.path(bpts, cCore, max(0.5, wCore * 0.55) * U, false)
            end
        end
    end
end

local function starburst(hud, v, cx, cy, r, now, cGlow, cCore)
    local rr = r * (0.82 + 0.24 * sin(now * 28))
    local rays = { { 0, 1.35 }, { 90, 0.85 }, { 45, 0.55 }, { 135, 0.55 } }
    for i = 1, 4 do
        local a = rays[i][1] * pi / 180
        local m = rays[i][2]
        local dx, dy = cos(a) * rr * m, sin(a) * rr * m
        hud.line(v.X(cx - dx), v.Y(cy - dy), v.X(cx + dx), v.Y(cy + dy), cGlow, 3.2 * U)
        hud.line(v.X(cx - dx * 0.72), v.Y(cy - dy * 0.72), v.X(cx + dx * 0.72), v.Y(cy + dy * 0.72), cCore, 1.4 * U)
    end
    hud.disc(v.X(cx), v.Y(cy), rr * 0.34 * U, cGlow)
    hud.disc(v.X(cx), v.Y(cy), rr * 0.16 * U, cCore)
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
            local x, sz = 194 + n * 38, 28
            local y = 104
            n = n + 1
            local keep = alphaAll
            alphaAll = alphaAll * a
            local c = kStatColour[k]
            local p0, p1, p2, p3 = slant_pts(v, x, y, x + sz, y + sz, 6)
            local back = rgba(10, 14, 24, 0.9)
            plate(hud, p0, p1, p2, p3, back, back, back, back)
            hud.path({ p0, p1, p2, p3 }, col(c, 1, up and 0.94 or 0.48), 1.6 * U, true)
            local ts = 18 * U
            hud.text(v.X(x + 3 + sz / 2), v.Y(y + sz / 2) - ts * 0.5, kStatShort[k],
                     up and rgba(255, 255, 255, 1) or rgba(155, 160, 175, 0.9), ts, "center",
                     { outline = rgba(6, 8, 14, 0.95), outline_size = 1.2 * U, fit = (sz - 6) * U })
            local ax, ay, ar = v.X(x + sz + 2), v.Y(y + (up and 5 or sz - 5)), 5.5 * U
            local t0 = up and { ax, ay - ar } or { ax, ay + ar }
            local t1 = up and { ax + ar, ay + ar * 0.7 } or { ax + ar, ay - ar * 0.7 }
            local t2 = up and { ax - ar, ay + ar * 0.7 } or { ax - ar, ay - ar * 0.7 }
            hud.poly({ t0, t1, t2 }, up and rgba(92, 255, 122, 1) or rgba(255, 75, 58, 1))
            hud.path({ t0, t1, t2 }, rgba(6, 8, 14, 0.95), 1.4 * U, true)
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
    local x0, y0 = 192, 168
    local keep = alphaAll
    if inK > 0 then
        alphaAll = keep * inK
        local slide = (1 - inK) * -40
        local d0, d1 = rgba(10, 14, 24, 0.85), rgba(10, 14, 24, 0)
        plate(hud, { v.X(x0 + 14 + slide), v.Y(y0) }, { v.X(x0 + 236 + slide), v.Y(y0) }, { v.X(x0 + 222 + slide), v.Y(y0 + 82) },
              { v.X(x0 + slide), v.Y(y0 + 82) }, d0, d1, d1, d0)
        local gd = rgba(255, 210, 72, 0.98)
        plate(hud, { v.X(x0 + 14 + slide), v.Y(y0) }, { v.X(x0 + 20 + slide), v.Y(y0) }, { v.X(x0 + 6 + slide), v.Y(y0 + 82) },
              { v.X(x0 + slide), v.Y(y0 + 82) }, gd, gd, gd, gd)
        local pop = 1 + 0.22 * (1 - clamp01((now - (an.popAt or 0)) / 0.18))
        text_fx(hud, v, tostring(min(999, an.hits or 0)), x0 + 26 + slide, y0 + 52, 58 * U * pop, rgba(255, 248, 200, 1),
                rgba(255, 174, 24, 1), rgba(18, 8, 4, 0.98), 0.08)
        local word = (bt3.label("combo-hits/0/0") or "HITS"):upper()
        text_fx(hud, v, word, 8, y0 + 50, 21 * U, rgba(255, 255, 255, 1), rgba(255, 214, 118, 1), rgba(18, 8, 4, 0.98), nil, true)
        if (an.dmgTo or 0) > 0 then
            local dmg = min(99999, floor(shown_damage(an, now) + 0.5))
            local loc = bt3.locale()
            local dot = loc == "es" or loc == "pt" or loc == "pt-BR"
            local t = dmg >= 1000 and string.format("%d%s%03d", dmg // 1000, dot and "." or ",", dmg % 1000) or tostring(dmg)
            text_fx(hud, v, t, x0 + 30 + slide, y0 + 76, 23 * U, rgba(255, 255, 255, 1), rgba(169, 226, 255, 1), rgba(6, 10, 20, 0.96))
            text_fx(hud, v, loc == "pt" and "DANO" or (loc == "es" and "DAÑO" or "DAMAGE"), 8, y0 + 75, 14 * U, rgba(207, 232, 255, 1),
                    rgba(143, 184, 232, 1), rgba(6, 10, 20, 0.96), nil, true)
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
        text_fx(hud, v, msg, x0 + 18 + slide, by + 24, 24 * U, rgba(255, 255, 255, 1), rgba(255, 241, 200, 1), rgba(18, 8, 4, 0.96))
    end
    alphaAll = keep
end

local function draw_timer(hud, timer, now)
    if not timer then return end
    local cx, w, h, sl, top = W / 2, 128 * U, 58 * U, 14 * U, 8 * U
    local a, b, c, d = { cx - w / 2, top }, { cx + w / 2, top }, { cx + w / 2 - sl, top + h }, { cx - w / 2 + sl, top + h }
    local function dn(p) return { p[1], p[2] + 3 * U } end
    local sh = rgba(0, 0, 0, 0.45)
    plate(hud, dn(a), dn(b), dn(c), dn(d), sh, sh, sh, sh)
    plate(hud, a, b, c, d, rgba(16, 22, 36, 0.96), rgba(16, 22, 36, 0.96), rgba(8, 12, 20, 0.98), rgba(8, 12, 20, 0.98))
    hud.path({ a, b, c, d }, rgba(255, 210, 76, 0.95), 2.2 * U, true)
    hud.line(cx - w / 2 + sl + 6 * U, top + h + 4 * U, cx + w / 2 - sl - 6 * U, top + h + 4 * U, rgba(96, 228, 255, 0.95), 2.2 * U)
    if timer.clock and timer.value < 0 then
        local pts, r = {}, 30 * U
        for i = 0, 63 do
            local t = 2 * pi * i / 64
            local dd = 1 + sin(t) * sin(t)
            local x, y = r * cos(t) / dd, r * sin(t) * cos(t) / dd * 1.25
            pts[#pts + 1] = { cx + x - 0.16 * y, top + h * 0.5 + y }
        end
        hud.path(pts, rgba(6, 10, 18, 0.98), 10 * U, true)
        hud.path(pts, rgba(255, 240, 190, 1), 4.5 * U, true)
        return
    end
    local t = timer.value > 999 and 999 or timer.value < 0 and 0 or timer.value
    local low = timer.clock and t < 10
    local pulse = low and 0.75 + 0.25 * sin(now * 9) or 1
    hud.text(cx, 54 * U, tostring(t), low and rgba(255, 210, 200, pulse) or rgba(255, 248, 220, 1), 48 * U, "center", {
        bottom = low and rgba(255, 85, 58, pulse) or rgba(255, 204, 72, 1), outline = rgba(6, 10, 18, 0.98),
        outline_size = 48 * U * 0.08, lean = 0.16, baseline = true,
    })
end

-- Reserve portraits fit between the ki/status row and the combo counter. Keep
-- every member visible, with the native switch target and recharge gauge.
local function draw_reserves(hud, side, right, f)
    local members = f.members
    if not members or #members < 2 or f.actor then return end
    local v, slot = view(right), 0
    for member, m in ipairs(members) do
        if member ~= f.active and m.present then
            local x, y, size = 242 + slot * 53, 126, 46
            local alive, nextUp = (m.hp or 0) > 0, member == f.next
            local edge = nextUp and rgba(255, 207, 70, 1) or rgba(85, 145, 200, .65)
            local x0, x1 = min(v.X(x), v.X(x + size)), max(v.X(x), v.X(x + size))
            hud.fill(x0, v.Y(y), size * U, size * U, rgba(5, 12, 26, .8))
            hud.portrait(side, x0 + 2 * U, v.Y(y + 2), (size - 4) * U, (size - 4) * U, {
                member = member, head = 1, flip = right,
                tint = alive and rgba(255, 255, 255, 1) or rgba(100, 100, 110, .65),
            })
            hud.rect(x0, v.Y(y), size * U, size * U, edge, (nextUp and 1.5 or .7) * U)
            hud.fill(x0, v.Y(y + size + 2), size * U, 4 * U, rgba(4, 8, 18, .95))
            local hp = clamp01((m.hp or 0) / max(m.hp_max or 1, 1))
            if hp > 0 then
                local filled = size * hp * U
                hud.fill(right and x1 - filled or x0, v.Y(y + size + 2), filled, 4 * U, rgba(80, 220, 125, 1))
            end
            if not alive then hud.line(x0 + 4 * U, v.Y(y + size - 4), x1 - 4 * U, v.Y(y + 4), rgba(200, 80, 70, .8), 1.5 * U) end
            slot = slot + 1
        end
    end
    if slot > 0 then
        local x, y, width = 242, 183, (slot - 1) * 53 + 46
        local x0 = min(v.X(x), v.X(x + width))
        hud.fill(x0, v.Y(y), width * U, 3 * U, rgba(4, 8, 18, .9))
        local ready = clamp01((f.switch_gauge or 0) / 100000)
        local filled = width * ready * U
        if ready > 0 then hud.fill(right and x0 + width * U - filled or x0, v.Y(y), filled, 3 * U, rgba(255, 207, 70, 1)) end
    end
end

local function draw_movable(hud, group, side, draw, ...)
    if hud.place then hud.place(group, side) end
    draw(hud, ...)
    if hud.place then hud.place() end
end

local function draw_side(hud, side, right, f, an, now)
    if hud.place then hud.place(f.actor and "tag_gauges" or "gauges", side) end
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
    local lowHp = hp > 0 and hp <= 10000
    local fb = floor(now * 14)
    local goldRim = rgba(255, 214, 86, 0.98)
    local elecCyan = rgba(110, 240, 255, 1)
    local trimCol = mp and mix(elecCyan, rgba(255, 232, 118, 1), 0.35 + 0.35 * sin(now * 16))
                    or (lowHp and mix(goldRim, rgba(255, 66, 52, 1), 0.4 + 0.4 * sin(now * 12)) or goldRim)

    -- Global Full Power electric aura behind the ENTIRE HUD!
    if mp then
        local gp = 0.78 + 0.22 * sin(now * 20)
        hud.glow(v.X(280), v.Y(64), 340 * U, rgba(35, 195, 255, 0.36 * gp), rgba(20, 120, 255, 0.0))
        hud.glow(v.X(96), v.Y(70), 150 * U, rgba(65, 225, 255, 0.34 * gp), rgba(20, 120, 255, 0.0))
    else
        hud.glow(v.X(96), v.Y(54), 480 * U, rgba(6, 10, 22, 0.52), rgba(6, 10, 22, 0.14))
    end

    -- 1. PORTRAIT FRAME (Anime Ink bold black shell + golden/electric trim, real character portrait inside)
    local pSlant = 34
    local px0, py0, px1, py1 = 22, 16, 150, 118
    slant_box(hud, v, px0 - 6, py0 - 6, px1 + 6, py1 + 6, pSlant, rgba(INK[1], INK[2], INK[3], INK[4]), rgba(INK[1], INK[2], INK[3], INK[4]))
    slant_box(hud, v, px0, py0, px1, py1, pSlant - 1, rgba(18, 24, 38, 0.96), rgba(10, 14, 24, 0.98), trimCol, 2.4)

    if bt3.setting("portraits") then
        local wx0, wx1 = v.X(px0 + 4), v.X(px1 + pSlant - 4)
        hud.portrait(side, v.X(kFaceX), v.Y(kFaceY), kArtW * U, 0, {
            face = true, flip = right, tint = rgba(255, 255, 255, 1),
            window = { x0 = min(wx0, wx1), y0 = v.Y(py0 - 10), x1 = max(wx0, wx1), y1 = v.Y(py1 - 2) },
            fade = { x = v.X(kFaceX + 4), y = v.Y(kFaceY - 6), r0 = 46 * U, r1 = 96 * U },
        })
    end
    do
        local a, b, c, d = slant_pts(v, px0, py0, px1, py1, pSlant - 1)
        hud.path({ a, b, c, d }, trimCol, 2.4 * U, true)
        if mp then
            hud.disc(a[1], a[2], 3.2 * U, rgba(220, 252, 255, 1))
            hud.disc(b[1], b[2], 3.2 * U, rgba(220, 252, 255, 1))
            hud.disc(c[1], c[2], 3.2 * U, rgba(220, 252, 255, 1))
            hud.disc(d[1], d[2], 3.2 * U, rgba(220, 252, 255, 1))
        end
    end

    -- Hit shake on the gauge cluster
    local shake = (now - (an.hitAt or -10)) < 0.25 and (1 - (now - an.hitAt) / 0.25) * 3.0 or 0
    local w = v
    if shake > 0 then
        w = view(right, cos(now * 70) * shake * U * 0.4 * (right and -1 or 1), sin(now * 90) * shake * U * 0.6)
    end

    -- 2. CONTINUOUS HEALTH BAR (solid green at start, NO cuts! Bold Anime Ink + Full Power details)
    local x0, x1 = kBarX0, kBarX1
    local len = x1 - x0
    slant_box(hud, w, x0 - 9, kBarY0 - 6, x1 + 15, kBarY1 + 7, kBarSlant + 2,
              rgba(INK[1], INK[2], INK[3], INK[4]), rgba(INK[1], INK[2], INK[3], INK[4]),
              mp and trimCol or rgba(235, 192, 72, 0.85), 2.0)

    -- Rich Full Power mechanical details on HP housing (golden top ticks + glowing cyan wing cap)
    if mp then
        hud.line(w.X(x0 + kBarSlant), w.Y(kBarY0 - 4), w.X(x1 + kBarSlant + 8), w.Y(kBarY0 - 4), rgba(145, 245, 255, 0.9), 1.6 * U)
        for tk = 0, 5 do
            local tx = x0 + kBarSlant + 24 + tk * 60
            slant_box(hud, w, tx, kBarY0 - 7.5, tx + 14, kBarY0 - 4, 3, rgba(255, 228, 102, 0.96), rgba(242, 182, 42, 0.96))
        end
        slant_box(hud, w, x1 + 4, kBarY0 - 2, x1 + 11, kBarY1 + 2, kBarSlant, rgba(130, 244, 255, 0.94), rgba(40, 185, 255, 0.94))
    end

    slant_box(hud, w, x0, kBarY0, x1, kBarY1, kBarSlant, rgba(12, 16, 26, 0.98), rgba(10, 14, 22, 0.98))

    local barPart = left > 0 and clamp01((hp - (left - 1) * 10000) / 10000) or 0
    if hp > 0 and left == 1 and barPart < 0.018 then barPart = 0.018 end

    if left > 1 then
        slant_box(hud, w, x0, kBarY0 + 1.5, x1, kBarY1 - 1.5, kBarSlant - 1,
                  col(kBar[left - 1][2], 0.72, 1), col(kBar[left - 1][1], 0.65, 1))
    end

    local trailPart = left > 0 and clamp01((an.trail - (left - 1) * 10000) / 10000) or 0
    if trailPart > barPart + 0.002 then
        slant_box(hud, w, x0, kBarY0 + 1.5, x0 + len * trailPart, kBarY1 - 1.5, kBarSlant - 1,
                  rgba(255, 82, 62, 0.98), rgba(LOST[1], LOST[2], LOST[3], LOST[4]))
    end

    if barPart > 0.002 and left > 0 then
        local xe = x0 + len * barPart
        local hpFlash = lowHp and (0.85 + 0.15 * sin(now * 14)) or 1
        slant_box(hud, w, x0, kBarY0 + 1.5, xe, kBarY1 - 1.5, kBarSlant - 1,
                  col(kBar[left][2], hpFlash, 1), col(kBar[left][1], hpFlash, 1))
        slant_box(hud, w, x0 + 4, kBarY0 + 2, xe - 1, kBarY0 + 8.5, 5,
                  rgba(255, 255, 255, 0.36), rgba(255, 255, 255, 0.05))
        -- Sweeping diagonal energy sheen in Full Power!
        if mp then
            local shU = (now * 0.85) % 1.0
            local shX = x0 + len * barPart * shU
            if shX + 32 < xe then
                slant_box(hud, w, shX, kBarY0 + 1.5, shX + 32, kBarY1 - 1.5, kBarSlant - 1,
                          rgba(255, 255, 255, 0.30), rgba(155, 245, 255, 0.24))
            end
        end
    end

    -- Thin Anime Ink layer pips underneath HP bar
    for i = 0, bars - 2 do
        local n = i + 1
        local pxI0 = x0 + 2 + i * 44
        local pxI1 = pxI0 + 38
        local pyI0, pyI1 = kBarY1 + 9, kBarY1 + 14.5
        if n < left then
            slant_box(hud, w, pxI0, pyI0, pxI1, pyI1, 4, col(kBar[n][2], 1, 1), col(kBar[n][1], 1, 1), rgba(INK[1], INK[2], INK[3], INK[4]), 1.3)
        else
            slant_box(hud, w, pxI0, pyI0, pxI1, pyI1, 4, rgba(20, 24, 34, 0.9), rgba(16, 20, 30, 0.9), rgba(INK[1], INK[2], INK[3], INK[4]), 1.2)
        end
    end

    -- 3. TEMPLATE 3 KI / ENERGY BAR (golden-amber bars 1..3 -> electric cyan bars 4..5 + FULL POWER PLASMA!)
    local kiMax = (f.ki_max or 0) > 0 and f.ki_max or 100000
    local kiBars = min(max((kiMax + 19999) // 20000, 1), 8)
    local totalKiW = 306
    local segGap = 4.5
    local segW = (totalKiW - (kiBars - 1) * segGap) / kiBars
    local kiVal = an.ki / 20000
    local mpCells = an.mp * kiBars

    slant_box(hud, w, kKiX0 - 7, kKiY0 - 5, kKiX0 + totalKiW + 8, kKiY1 + 5, kKiSlant + 2,
              rgba(INK[1], INK[2], INK[3], INK[4]), rgba(INK[1], INK[2], INK[3], INK[4]),
              mp and trimCol or rgba(190, 165, 95, 0.65), 1.8)

    local charge = (not mp and an.mp > 0.004) and (0.84 + 0.16 * sin(now * 22)) or 1
    for i = 0, kiBars - 1 do
        local sx0 = kKiX0 + i * (segW + segGap)
        local sx1 = sx0 + segW
        local fill = mp and clamp01(mpCells - i) or clamp01(kiVal - i)
        local mpOv = mp and 0 or clamp01(mpCells - i)
        local lost = mp and 0 or clamp01(an.kiTrail / 20000 - i)
        local cellRim = (mp and fill > 0.01) and rgba(155, 246, 255, 0.95) or rgba(INK[1], INK[2], INK[3], INK[4])

        slant_box(hud, w, sx0, kKiY0, sx1, kKiY1, kKiSlant, rgba(14, 18, 28, 0.96), rgba(10, 14, 22, 0.98), cellRim, 1.4)

        if lost > fill + 0.01 then
            slant_box(hud, w, sx0 + 1.5, kKiY0 + 1.5, sx0 + 1.5 + (segW - 3) * lost, kKiY1 - 1.5, kKiSlant - 1.5,
                      rgba(255, 80, 58, 0.96), rgba(LOST[1], LOST[2], LOST[3], LOST[4]))
        end
        if fill > 0.01 then
            local fx1 = sx0 + 1.5 + (segW - 3) * fill
            if mp then
                local pw = 0.5 + 0.5 * sin(now * 20 + i * 1.1)
                local cTop = mix(rgba(255, 232, 102, 1), rgba(145, 246, 255, 1), 0.35 + 0.35 * pw)
                local cBot = rgba(32, 162, 255, 1)
                slant_box(hud, w, sx0 + 1.5, kKiY0 + 1.5, fx1, kKiY1 - 1.5, kKiSlant - 1.5, cTop, cBot)
                -- White-hot plasma spine inside Ki bar!
                slant_box(hud, w, sx0 + 2, kKiY0 + 7, fx1 - 1, kKiY0 + 12, 3, rgba(245, 253, 255, 0.72), rgba(155, 242, 255, 0.55))
            else
                if i < 3 then
                    slant_box(hud, w, sx0 + 1.5, kKiY0 + 1.5, fx1, kKiY1 - 1.5, kKiSlant - 1.5, rgba(255, 234, 118, 1), rgba(242, 146, 20, 1))
                else
                    slant_box(hud, w, sx0 + 1.5, kKiY0 + 1.5, fx1, kKiY1 - 1.5, kKiSlant - 1.5, rgba(168, 244, 255, 1), rgba(32, 166, 250, 1))
                end
            end
            slant_box(hud, w, sx0 + 3, kKiY0 + 2, fx1 - 1, kKiY0 + 6.5, 3, rgba(255, 255, 255, 0.34), rgba(255, 255, 255, 0.04))
        end
        if mpOv > 0.01 then
            slant_box(hud, w, sx0 + 1.5, kKiY0 + 1.5, sx0 + 1.5 + (segW - 3) * mpOv, kKiY1 - 1.5, kKiSlant - 1.5,
                      col(kMpCol[1], charge, 1), col(kMpCol[2], charge, 1))
        end
    end

    -- 4. TEMPLATE 3 BLAST STOCK / LEVEL ORB (fiery golden orb + rotating Full Power ring)
    local stock = max(0, an.blast / 100000)
    local count = min(max(floor(stock + 0.001), 0), 99)
    local most = min(max((f.blast_max or 0) // 100000, 1), 7)
    local part = (count >= most and most > 0) and 1 or clamp01(stock - count)
    local fullStock = count >= most and most > 0
    local numPulse = fullStock and (0.84 + 0.16 * sin(now * 10)) or 1

    local ocx, ocy = px1 + 6, py1 - 14
    hud.glow(v.X(ocx), v.Y(ocy), 42 * U,
             mp and rgba(65, 225, 255, 0.55) or rgba(255, 172, 32, 0.45), rgba(0, 0, 0, 0))
    hud.disc(v.X(ocx), v.Y(ocy), 26 * U, rgba(INK[1], INK[2], INK[3], INK[4]))
    hud.disc(v.X(ocx), v.Y(ocy), 22 * U, mp and rgba(18, 34, 58, 0.98) or rgba(42, 26, 12, 0.98))
    hud.circle(v.X(ocx), v.Y(ocy), 22 * U, trimCol, 2.2 * U)

    if mp then
        local rot = (now * 140) % 360
        for s = 0, 270, 90 do
            arc_path(hud, v, ocx, ocy, 29, rot + s, rot + s + 52, rgba(130, 244, 255, 0.92), 2.0)
        end
    end
    if part > 0.02 then
        arc_path(hud, v, ocx, ocy, 24, -90, -90 + 360 * part, mp and rgba(245, 253, 255, 1) or rgba(255, 244, 150, 1), 2.8)
    end

    hud.text(v.X(ocx), v.Y(ocy + 12), tostring(count),
             mp and rgba(235, 252, 255, 1) or col({ 255, 248, 210 }, numPulse, 1), 36 * U, "center", {
        bottom = mp and rgba(130, 236, 255, 1) or col({ 255, 198, 68 }, numPulse, 1),
        outline = rgba(6, 10, 18, 0.98), outline_size = 36 * U * 0.08, lean = 0.12, baseline = true,
    })

    -- 5. EPIC FULL POWER FORKED LIGHTNING + STARBURST + RISING SPARKS ACROSS THE ENTIRE HUD!
    if mp then
        local exEnd = kKiX0 + totalKiW * max(0.20, an.mp) + 10
        local kyMid = (kKiY0 + kKiY1) * 0.5
        -- Main raging cyan lightning across entire Ki bar
        jagged_lightning(hud, w, kKiX0 - 8, kyMid - 2, exEnd + 10, kyMid - 1, 12, fb, 1,
                         rgba(25, 195, 255, 0.45), rgba(110, 240, 255, 0.95), rgba(250, 254, 255, 1), 5.6, 2.5, 1.2, true)
        -- Secondary golden Super Saiyan lightning weaving across Ki bar
        jagged_lightning(hud, w, kKiX0 + 6, kyMid + 4, exEnd + 4, kyMid + 3, 10, fb, 2,
                         rgba(255, 196, 40, 0.42), rgba(255, 234, 120, 0.92), rgba(255, 253, 235, 1), 4.4, 2.0, 1.0, true)
        -- High-voltage arc wrapping the ENTIRE top of the HP bar
        jagged_lightning(hud, w, x0 + 8, kBarY0 - 4, x1 + 12, kBarY0 - 3, 9.5, fb, 3,
                         rgba(30, 205, 255, 0.42), rgba(130, 244, 255, 0.92), rgba(250, 254, 255, 1), 4.6, 2.1, 1.0, true)
        -- Electric arc across top of portrait frame
        jagged_lightning(hud, v, px0 + 10, py0 + 5, px1 + 26, py0 - 3, 8.5, fb, 4,
                         rgba(50, 215, 255, 0.40), rgba(175, 248, 255, 0.90), rgba(255, 255, 255, 1), 4.0, 1.8, 0.9, true)
        -- Vertical golden crackle down left edge of portrait frame
        jagged_lightning(hud, v, px0 + pSlant - 3, py0 + 6, px0 - 3, py1 - 4, 8, fb, 5,
                         rgba(255, 205, 55, 0.38), rgba(255, 240, 150, 0.88), rgba(255, 255, 245, 1), 3.8, 1.7, 0.9, false)
        -- Starburst flare at active Ki tip
        starburst(hud, w, exEnd, kyMid, 15, now, rgba(60, 225, 255, 0.78), rgba(255, 255, 255, 1))
        -- Rising electric sparks across the entire HUD
        for sp = 1, 14 do
            local u = (sp * 0.173 + now * 0.65) % 1.0
            local spx = 26 + ((sp * 39.7 + sin(now * 5 + sp) * 14) % 540)
            local spy = 108 - u * 102
            local sr = (1.6 + 1.4 * (1 - u)) * U
            local sa = sin(pi * u)
            local sc = (sp % 3 ~= 0) and rgba(120, 242, 255, 0.85 * sa) or rgba(255, 224, 96, 0.85 * sa)
            hud.disc(v.X(spx), v.Y(spy), sr * 1.9, sc)
            hud.disc(v.X(spx), v.Y(spy), sr * 0.9, rgba(255, 255, 255, sa))
        end
    end

    draw_stats(hud, v, f, an, dt)
    if hud.place then hud.place("combo", side) end
    draw_combo(hud, f.actor and view(right,0,150*U) or v, f, an, now)
    if hud.place then hud.place() end
    if hpMax > 70000 then
        hud.text(v.X(210),v.Y(104),tostring(hp).." / "..tostring(hpMax),rgba(225,245,255,1),20*U,"left")
    end
end

-- Tenkaichi Tag Team distribution, with this mod's own portraits and curves.
-- An ally is a compact gauge, not a second full dashboard or team card.
local function draw_tag_ally(hud,f,y,base,right,floating)
    local oldU=U
    U=base*.58
    local v=view(right,0,y)
    local hp=max(f.hp or 0,0)
    local tier=hp>0 and ceil(hp/10000) or 0
    local part=tier>0 and clamp01((hp-(tier-1)*10000)/10000) or 0
    local c=kBar[min(max(tier,1),#kBar)]
    local under=kBar[min(max(tier-1,1),#kBar)]
    hud.portrait(1,v.X(53),v.Y(64),170*U,0,{
        actor=f.actor,face=true,flip=right,tint=hp>0 and rgba(255,255,255,1) or rgba(92,101,113,.85),
        window={x0=min(v.X(0),v.X(132)),y0=v.Y(0),x1=max(v.X(0),v.X(132)),y1=v.Y(126)},
        fade={x=v.X(55),y=v.Y(54),r0=35*U,r1=76*U},
    })
    local t,b=strip(hud,v,100,407,18,25,18,8,12,rgba(4,10,26,.95),rgba(4,10,26,.95))
    outline(hud,t,b,rgba(0,0,0,.85),1.2*U)
    if tier>1 then strip(hud,v,103,404,21,18,11,7,10,col(under[1],.6,1),col(under[2],.7,1)) end
    if part>0 then strip(hud,v,103,103+301*part,21,18,18-7*part,7,7,col(c[1],1,1),col(c[2],1,1),true,103,404) end
    local ki=hp>0 and clamp01((f.ki or 0)/max(f.ki_max or 100000,1)) or 0
    strip(hud,v,101,397,49,7,7,3,3,rgba(8,17,32,.95),rgba(8,17,32,.95))
    if ki>0 then strip(hud,v,101,101+296*ki,49,7,7,3,3,rgba(255,215,64,1),rgba(237,148,27,1)) end
    hud.text(v.X(102),v.Y(91),hp<=0 and "KO" or tostring(tier),rgba(231,245,255,1),24*U,right and "right" or "left")
    if not floating and (f.hp_max or 0)>70000 then hud.text(v.X(143),v.Y(91),tostring(hp).." / "..tostring(f.hp_max),rgba(211,232,245,1),21*U,right and "right" or "left") end
    U=oldU
end

-- ------------------------------------------------------------------------------------------------- BT3 Rebuild HUD (style == 2)
-- Faithful recreation of the BT3 Rebuild HUD:
--   - Central metallic dark-slate hexagon timer with crisp white digits and thin yellow underline;
--   - Clean portrait frame + small dark Blast Stock circle with golden rim at the bottom-inner corner;
--   - Long slim slanted HP bar with metallic border and extra-bar chevron/trapezoid pips ABOVE the bar;
--   - Dark metallic Ki housing underneath with 5 slanted silver-white/cyan Ki bars and thin charge bar.
local function draw_timer_rebuild(hud, timer, now)
    if not timer then return end
    local cx, w, h, cut, top = W / 2, 118 * U, 48 * U, 14 * U, 10 * U
    local x0, x1, y0, y1, ym = cx - w / 2, cx + w / 2, top, top + h, top + h * 0.5
    local hex = {
        { x0 + cut, y0 }, { x1 - cut, y0 }, { x1, ym },
        { x1 - cut, y1 }, { x0 + cut, y1 }, { x0, ym },
    }
    -- Fill upper & lower trapezoid halves of hexagon
    plate(hud, hex[1], hex[2], hex[3], hex[6],
          rgba(22, 32, 48, 0.96), rgba(22, 32, 48, 0.96), rgba(12, 18, 30, 0.98), rgba(12, 18, 30, 0.98))
    plate(hud, hex[6], hex[3], hex[4], hex[5],
          rgba(12, 18, 30, 0.98), rgba(12, 18, 30, 0.98), rgba(8, 12, 22, 0.98), rgba(8, 12, 22, 0.98))
    hud.path(hex, rgba(145, 166, 196, 0.96), 2.2 * U, true)
    -- Thin yellow accent bar at bottom of timer box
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
    local px0, py0, px1, py1 = 18, 6, 124, 102
    if bt3.setting("portraits") ~= false then
        hud.glow(v.X((px0 + px1) * 0.5), v.Y((py0 + py1) * 0.5), 76 * U,
                 mp and rgba(55, 205, 255, 0.34) or rgba(12, 18, 30, 0.52), rgba(0, 0, 0, 0))
        local wx0, wx1 = v.X(px0), v.X(px1)
        hud.portrait(side, v.X(72), v.Y(64), 166 * U, 0, {
            face = true, flip = right, tint = rgba(255, 255, 255, 1),
            window = { x0 = min(wx0, wx1), y0 = v.Y(py0 - 8), x1 = max(wx0, wx1), y1 = v.Y(py1) },
            fade = { x = v.X(72), y = v.Y(56), r0 = 38 * U, r1 = 82 * U },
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

    -- Extra-bar pips ABOVE the health bar (BT3 Rebuild signature)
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

    -- Metallic outer housing
    slant_box(hud, w, rx0 - 3, ry0 - 3, rx1 + 3, ry1 + 3, rSl,
              rgba(22, 30, 44, 0.96), rgba(10, 15, 24, 0.98),
              mp and rgba(110, 232, 255, 0.96) or rgba(145, 166, 194, 0.94), 2.0)
    -- Next-layer underlay
    if left > 1 then
        local under = kBar[left - 1]
        slant_box(hud, w, rx0, ry0, rx1, ry1, rSl - 1, col(under[1], 0.48, 0.95), col(under[1], 0.28, 0.95))
    end
    -- Damage red trail
    if trailFill > hpFill + 0.002 then
        slant_box(hud, w, rx0, ry0, rx0 + bw * trailFill, ry1, rSl - 1,
                  rgba(240, 52, 42, 0.96), rgba(164, 18, 18, 0.96))
    end
    -- Active HP fill (BT3 Rebuild bright emerald/gold/orange/red)
    if hpFill > 0 then
        local c = kBar[max(1, left)]
        local fx1 = rx0 + bw * hpFill
        slant_box(hud, w, rx0, ry0, fx1, ry1, rSl - 1, col(c[2], 1.04, 1), col(c[1], 0.96, 1))
        -- Clean horizontal specular highlight across top third
        slant_box(hud, w, rx0 + 3, ry0 + 2, fx1 - 1, ry0 + 7.5, 4,
                  rgba(255, 255, 255, 0.36), rgba(255, 255, 255, 0.04))
    end

    -- 3. Dark metallic Ki housing underneath HP bar with 5 slanted bars (BT3 Rebuild signature)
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
    -- Slim bottom Ki / Max Power charge strip inside housing
    local subW = houseW - 14
    slant_box(hud, w, kx0 + 5, ky1 - 5, kx0 + 5 + subW, ky1 - 1, 3,
              rgba(14, 20, 32, 0.95), rgba(10, 14, 24, 0.95))
    local subFill = mp and an.mp or clamp01(an.ki / (kiPerBar * kiBars))
    if subFill > 0.01 then
        slant_box(hud, w, kx0 + 5, ky1 - 5, kx0 + 5 + subW * subFill, ky1 - 1, 3,
                  mp and rgba(96, 236, 255, 1) or rgba(248, 204, 52, 1),
                  mp and rgba(30, 150, 255, 1) or rgba(224, 134, 18, 1))
    end

    -- 4. Small crisp dark Blast Stock circle with golden rim at bottom of portrait (BT3 Rebuild signature)
    local stock = max(0, an.blast / 100000)
    local count = min(max(floor(stock + 0.001), 0), 99)
    local most = min(max((f.blast_max or 0) // 100000, 1), 7)
    local part = (count >= most and most > 0) and 1 or clamp01(stock - count)
    local ocx, ocy = 48, 102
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

    draw_stats(hud, v, f, an, dt)
    draw_combo(hud, v, f, an, now)
end

return {
    name = "Modern HUD (Sparking! ZERO / BT3 Rebuild)",
    version = "3.1",
    author = "Dragon Rage",
    description = "Suporta os 3 estilos do seletor da aba Inicio: Original (PS2), Sparking! ZERO (Aura Saiyajin V3) e BT3 Rebuild.",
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
        hud.hide_game("team")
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
                    draw_side(hud, side, place == 1, f, anim[side], now)
                end
                draw_movable(hud,"team",side,draw_reserves,side,place==1,f)
            end
        end
        if drawTimer then
            if style == 2 then draw_timer_rebuild(hud, game.timer, now)
            else draw_timer(hud, game.timer, now) end
        end
    end,
}
