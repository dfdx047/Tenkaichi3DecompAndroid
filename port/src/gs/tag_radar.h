// Dragon Radar of the Tag Team HUD: a heading-up minimap of the fight, drawn from the HUD snapshot only.
// The viewer is the red arrow in the middle; enemies are blinking yellow dots with a trail showing how fast and
// where they move. Up on the radar is ahead of the viewer's camera. Presentation only: nothing here feeds the game.
// (Header only, so the offline preview in port/tests/tagradar draws with the same code as the game.)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "imgui.h"
#include "../../../include/battle/tag_hud_data.h"

namespace tagradar {

// The battle clock behind TagHudState.frame, in ticks per second.
constexpr float kTicks = 30.0f;
// World units in a metre: BT3's adult Goku is about 20.6 units tall (his model file), taken as 1.75 m.
constexpr float kUnitsPerMetre = 11.8f;
constexpr float kMinRange = 250.0f;    // units from the middle to the rim, at the closest zoom
constexpr float kJump = 60.0f;         // units in one tick: a vanish or a stage change, not a speed
constexpr float kHeight = 30.0f;       // above or below by more than this gets a chevron

struct Track {
    float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0;
    int frame = -1;
};
struct State {
    Track track[TAG_HUD_MAX];
    float range = kMinRange;
    float right[2] = {1, 0}, ahead[2] = {0, 1};
};
struct Layout { ImVec2 centre; float r; };

inline Layout layout(ImVec2 begin, ImVec2 end, float sy, int sizePercent, int liftPercent) {
    float h = end.y - begin.y, w = end.x - begin.x;
    float r = std::min(56.0f * sy, std::min(h * 0.19f, w * 0.16f)) * sizePercent / 100.0f;
    r = std::min(r, std::min(h, w) * 0.30f);
    float margin = r * 0.16f;
    float cy = end.y - margin - r * 1.12f - h * liftPercent / 100.0f;
    cy = std::max(cy, begin.y + margin + r * 1.25f);
    return {ImVec2(begin.x + margin + r * 1.12f, cy), r};
}

inline void follow(Track &t, const TagHudActor &a, int frame) {
    int dt = frame - t.frame;
    if (t.frame >= 0 && dt == 0) return; // the same snapshot drawn again
    float dx = a.wx - t.x, dy = a.wy - t.y, dz = a.wz - t.z;
    if (t.frame < 0 || dt < 0 || dt > 15 || std::sqrt(dx * dx + dy * dy + dz * dz) > kJump * dt) {
        t.vx = t.vy = t.vz = 0;
    } else {
        float k = kTicks / dt, mix = 0.45f;
        t.vx += (dx * k - t.vx) * mix; t.vy += (dy * k - t.vy) * mix; t.vz += (dz * k - t.vz) * mix;
    }
    t.x = a.wx; t.y = a.wy; t.z = a.wz; t.frame = frame;
}

inline void label(ImDrawList *d, ImVec2 mid, float size, ImU32 color, const char *s) {
    ImFont *font = ImGui::GetFont();
    ImVec2 box = font->CalcTextSizeA(size, 10000, 0, s);
    ImVec2 p(mid.x - box.x * 0.5f, mid.y - box.y * 0.5f);
    for (int dx : {-1, 1}) for (int dy : {-1, 1}) d->AddText(font, size, ImVec2(p.x + dx, p.y + dy), IM_COL32(0, 0, 0, 235), s);
    d->AddText(font, size, p, color, s);
}

// The casing and the green glass with its square grid, as the Dragon Radar of the series.
inline void body(ImDrawList *d, ImVec2 c, float r) {
    d->AddCircleFilled(ImVec2(c.x + r * 0.05f, c.y + r * 0.07f), r * 1.12f, IM_COL32(0, 0, 0, 90), 64);
    // the crown button
    d->AddRectFilled(ImVec2(c.x - r * 0.17f, c.y - r * 1.27f), ImVec2(c.x + r * 0.17f, c.y - r * 1.02f), IM_COL32(150, 156, 166, 255), r * 0.07f);
    d->AddRect(ImVec2(c.x - r * 0.17f, c.y - r * 1.27f), ImVec2(c.x + r * 0.17f, c.y - r * 1.02f), IM_COL32(35, 38, 45, 255), r * 0.07f, 0, r * 0.025f);
    d->AddCircleFilled(c, r * 1.12f, IM_COL32(120, 127, 138, 255), 64);
    d->AddCircleFilled(ImVec2(c.x - r * 0.02f, c.y - r * 0.03f), r * 1.085f, IM_COL32(222, 226, 233, 255), 64);
    d->AddCircleFilled(c, r * 1.035f, IM_COL32(68, 74, 84, 255), 64);
    d->AddCircleFilled(c, r, IM_COL32(18, 104, 52, 232), 64);
    d->AddCircleFilled(ImVec2(c.x, c.y - r * 0.08f), r * 0.82f, IM_COL32(60, 170, 80, 55), 64);
    const ImU32 grid = IM_COL32(8, 46, 24, 215);
    for (int k = -3; k <= 3; k++) {
        float o = k * r * 0.285f, half = std::sqrt(std::max(0.0f, r * r - o * o));
        d->AddLine(ImVec2(c.x + o, c.y - half), ImVec2(c.x + o, c.y + half), grid, std::max(1.0f, r * 0.018f));
        d->AddLine(ImVec2(c.x - half, c.y + o), ImVec2(c.x + half, c.y + o), grid, std::max(1.0f, r * 0.018f));
    }
}

inline void sweep(ImDrawList *d, ImVec2 c, float r, unsigned long long ms) {
    float t = (ms % 1800) / 1800.0f;
    d->AddCircle(c, r * t, IM_COL32(170, 255, 170, (int)(110 * (1 - t))), 48, std::max(1.0f, r * 0.03f));
}

inline void arrow(ImDrawList *d, ImVec2 c, float r, float angle) { // angle: 0 up, clockwise
    float s = std::sin(angle), k = std::cos(angle);
    auto at = [&](float x, float y) { return ImVec2(c.x + (x * k - y * s) * r, c.y + (x * s + y * k) * r); };
    ImVec2 tip = at(0, -0.17f), left = at(-0.115f, 0.125f), notch = at(0, 0.058f), right = at(0.115f, 0.125f);
    ImVec2 edge[4] = {tip, right, notch, left};
    d->AddPolyline(edge, 4, IM_COL32(35, 0, 0, 255), ImDrawFlags_Closed, std::max(2.0f, r * 0.075f));
    d->AddTriangleFilled(tip, right, notch, IM_COL32(238, 38, 30, 255));
    d->AddTriangleFilled(tip, notch, left, IM_COL32(255, 72, 55, 255));
}

struct Blip {
    float x, y;        // radar units: 1 is the rim; y down the screen
    float vx, vy;      // the same, per second
    float up;          // height above the viewer, world units
    float speed;       // metres per second
    bool enemy, down, target;
    int phase;
};

inline void blip(ImDrawList *d, ImVec2 c, float r, const Blip &b, unsigned long long ms, int speedMode) {
    float x = b.x, y = b.y, m = std::sqrt(x * x + y * y);
    bool outside = m > 0.90f;
    if (outside) { x *= 0.90f / m; y *= 0.90f / m; }
    ImVec2 p(c.x + x * r, c.y + y * r);
    float dot = r * (b.enemy ? 0.078f : 0.052f);
    if (b.down) {
        for (int s : {-1, 1}) d->AddLine(ImVec2(p.x - dot, p.y - s * dot), ImVec2(p.x + dot, p.y + s * dot), IM_COL32(175, 180, 175, 255), r * 0.04f);
        return;
    }
    float v = std::sqrt(b.vx * b.vx + b.vy * b.vy);
    bool moving = b.speed > 1.0f;
    if (speedMode && moving && !outside && v > 0.001f) { // where it came from in the last third of a second
        float len = std::clamp(v * 0.9f, 0.13f, 0.46f);
        float ux = b.vx / v, uy = b.vy / v;
        for (int k = 4; k >= 1; k--) {
            float f = len * k / 4.0f;
            float tx = x - ux * f, ty = y - uy * f;
            if (tx * tx + ty * ty > 0.94f) continue;
            d->AddCircleFilled(ImVec2(c.x + tx * r, c.y + ty * r), dot * (0.80f - 0.11f * k),
                               b.enemy ? IM_COL32(255, 232, 90, 235 - 38 * k) : IM_COL32(120, 200, 255, 210 - 38 * k), 12);
        }
        d->AddLine(p, ImVec2(p.x + ux * (dot + len * r * 0.45f), p.y + uy * (dot + len * r * 0.45f)),
                   IM_COL32(255, 255, 215, 220), std::max(1.0f, r * 0.025f));
    }
    if (b.enemy) { // blinking: never quite gone, so a dot cannot be missed between two blinks
        float wave = 0.5f + 0.5f * std::sin(((ms + b.phase * 130ULL) % 700) / 700.0f * 6.2831853f);
        float a = 0.30f + 0.70f * wave;
        d->AddCircleFilled(p, dot * (1.55f + 0.55f * wave), IM_COL32(255, 235, 60, (int)(70 * a)), 20);
        d->AddCircleFilled(p, dot * 1.22f, IM_COL32(20, 40, 5, (int)(230 * a)), 20);
        d->AddCircleFilled(p, dot, IM_COL32(255, 226, 30, (int)(255 * a)), 20);
        d->AddCircleFilled(ImVec2(p.x - dot * 0.28f, p.y - dot * 0.3f), dot * 0.34f, IM_COL32(255, 255, 220, (int)(255 * a)), 10);
        if (b.target) d->AddCircle(p, dot * 1.9f, IM_COL32(255, 255, 255, 215), 24, std::max(1.0f, r * 0.024f));
    } else {
        d->AddCircleFilled(p, dot * 1.25f, IM_COL32(0, 20, 30, 235), 16);
        d->AddCircleFilled(p, dot, IM_COL32(90, 190, 255, 255), 16);
    }
    if (std::fabs(b.up) > kHeight) { // above or below the viewer
        float s = b.up > 0 ? -1.0f : 1.0f, ox = p.x + dot * 2.1f, oy = p.y;
        ImVec2 a(ox, oy + s * dot * 0.95f), l(ox - dot * 0.75f, oy - s * dot * 0.35f), e(ox + dot * 0.75f, oy - s * dot * 0.35f);
        d->AddTriangle(a, l, e, IM_COL32(0, 20, 0, 255), std::max(2.0f, r * 0.04f));
        d->AddTriangleFilled(a, l, e, IM_COL32(255, 255, 255, 240));
    }
}

// The number goes under the dot, kept inside the glass.
inline void number(ImDrawList *d, ImVec2 c, float r, const Blip &b) {
    float x = b.x, y = b.y, m = std::sqrt(x * x + y * y);
    if (m > 0.90f) { x *= 0.90f / m; y *= 0.90f / m; }
    char s[24];
    snprintf(s, sizeof(s), "%d", (int)std::lround(b.speed * 3.6f));
    y += y > 0.62f ? -0.19f : 0.20f;
    label(d, ImVec2(c.x + x * r * 0.94f, c.y + y * r), std::max(10.0f, r * 0.19f), IM_COL32(255, 248, 190, 255), s);
}

inline void draw(ImDrawList *d, State &st, const TagHudState &s, const TagHudView &view, Layout at,
                 unsigned long long ms, int speedMode, bool allies) {
    int me = view.actor;
    if (me < 0 || me >= s.count) return;
    const TagHudActor &self = s.actors[me];
    ImVec2 c = at.centre;
    float r = at.r;
    float rl = std::hypot(view.camRight[0], view.camRight[1]), al = std::hypot(view.camAhead[0], view.camAhead[1]);
    if (rl > 1e-5f && al > 1e-5f) { // (looking straight down leaves no ground direction: the last one is kept)
        st.right[0] = view.camRight[0] / rl; st.right[1] = view.camRight[1] / rl;
        st.ahead[0] = view.camAhead[0] / al; st.ahead[1] = view.camAhead[1] / al;
    }
    auto side = [&](float x, float z) { return x * st.right[0] + z * st.right[1]; };
    auto fore = [&](float x, float z) { return x * st.ahead[0] + z * st.ahead[1]; };

    float far = 0;
    bool shown[TAG_HUD_MAX] = {};
    for (int i = 0; i < s.count && i < TAG_HUD_MAX; i++) {
        const TagHudActor &a = s.actors[i];
        follow(st.track[i], a, s.frame);
        if (i == me || a.eliminated || a.absent || a.fusedInto >= 0) continue;
        if (a.team == self.team && !allies) continue;
        shown[i] = true;
        if (a.team != self.team) far = std::max(far, std::hypot(a.wx - self.wx, a.wz - self.wz));
    }
    float want = std::max(kMinRange, std::ceil(far * 1.2f / 50.0f) * 50.0f);
    st.range += (want - st.range) * (want > st.range ? 0.14f : 0.035f); // opens quickly, closes gently

    body(d, c, r);
    sweep(d, c, r, ms);
    Blip list[TAG_HUD_MAX];
    int n = 0, enemies = 0;
    float nearestAt = 1e30f;
    for (int i = 0; i < s.count && i < TAG_HUD_MAX; i++) {
        if (!shown[i]) continue;
        const TagHudActor &a = s.actors[i];
        const Track &t = st.track[i];
        float dx = a.wx - self.wx, dz = a.wz - self.wz;
        Blip &b = list[n];
        b.x = side(dx, dz) / st.range; b.y = -fore(dx, dz) / st.range;
        b.vx = side(t.vx, t.vz) / st.range; b.vy = -fore(t.vx, t.vz) / st.range;
        b.up = self.wy - a.wy; // +y is down in the game
        b.speed = a.down ? 0 : std::sqrt(t.vx * t.vx + t.vy * t.vy + t.vz * t.vz) / kUnitsPerMetre;
        b.enemy = a.team != self.team; b.down = a.down != 0; b.target = i == self.target; b.phase = i;
        if (b.enemy && !b.down) {
            enemies++;
            float dist = std::sqrt(dx * dx + dz * dz + b.up * b.up);
            nearestAt = std::min(nearestAt, dist);
        }
        n++;
    }
    for (int k = 0; k < n; k++) blip(d, c, r, list[k], ms, speedMode);
    arrow(d, c, r, std::atan2(side(std::sin(self.heading), std::cos(self.heading)),
                              fore(std::sin(self.heading), std::cos(self.heading))));
    if (speedMode == 2)
        for (int k = 0; k < n; k++)
            if (list[k].enemy && !list[k].down && list[k].speed > 1.0f) number(d, c, r, list[k]);
    d->AddCircle(c, r, IM_COL32(6, 34, 16, 255), 64, std::max(1.0f, r * 0.035f));
    d->AddBezierCubic(ImVec2(c.x - r * 0.80f, c.y - r * 0.30f), ImVec2(c.x - r * 0.60f, c.y - r * 0.82f),
                      ImVec2(c.x - r * 0.10f, c.y - r * 0.95f), ImVec2(c.x + r * 0.28f, c.y - r * 0.88f),
                      IM_COL32(230, 255, 235, 70), std::max(1.0f, r * 0.05f));
    // under the glass: how many enemies stand, how far the nearest is, and (with numbers on) the unit
    char info[64];
    if (!enemies) snprintf(info, sizeof(info), "0");
    else snprintf(info, sizeof(info), speedMode == 2 ? "%d  \xc2\xb7  %d m  \xc2\xb7  km/h" : "%d  \xc2\xb7  %d m",
                  enemies, (int)std::lround(nearestAt / kUnitsPerMetre));
    ImFont *font = ImGui::GetFont();
    float size = std::max(10.0f, r * 0.19f);
    ImVec2 box = font->CalcTextSizeA(size, 10000, 0, info);
    ImVec2 mid(c.x, c.y + r * 0.995f);
    d->AddRectFilled(ImVec2(mid.x - box.x * 0.5f - size * 0.5f, mid.y - size * 0.62f),
                     ImVec2(mid.x + box.x * 0.5f + size * 0.5f, mid.y + size * 0.62f), IM_COL32(12, 20, 16, 235), size * 0.6f);
    label(d, mid, size, IM_COL32(190, 255, 190, 255), info);
}

// A staged fight, for the settings preview and the offline pictures.
inline void staged(TagHudState &s, float seconds) {
    s = TagHudState();
    s.active = 1; s.shown = 1; s.count = 6; s.frame = (int)(seconds * kTicks);
    for (int i = 0; i < s.count; i++) { s.actors[i].team = i < 3 ? 0 : 1; s.actors[i].fusedInto = -1; s.actors[i].target = -1; s.actors[i].wy = -20; }
    auto put = [&](int i, float x, float z, float y) { s.actors[i].wx = x; s.actors[i].wz = z; s.actors[i].wy = y; };
    put(0, 0, 0, -20); s.actors[0].heading = 0.5f * std::sin(seconds * 0.8f); s.actors[0].target = 3;
    put(1, -90, -50 + 25 * std::sin(seconds), -20);
    put(2, 110, -90, -20);
    put(3, 70 * std::sin(seconds * 1.1f), 150 + 45 * std::cos(seconds * 1.1f), -20);
    put(4, -170 + 40 * std::fmod(seconds, 7.0f), 40 * std::sin(seconds * 2.0f), -75);
    put(5, 150, -60 - 130 * std::sin(seconds * 0.5f), 35);
    TagHudView &v = s.view[0];
    v.visible = 1; v.actor = 0; v.camRight[0] = 1; v.camAhead[1] = 1;
}

inline void demo(ImDrawList *d, ImVec2 c, float r, unsigned long long ms, int speedMode, bool allies) {
    static State st;
    static TagHudState s;
    staged(s, (ms % 100000) / 1000.0f);
    draw(d, st, s, s.view[0], {c, r}, ms, speedMode, allies);
}

} // namespace tagradar
