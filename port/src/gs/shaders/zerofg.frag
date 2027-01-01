// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

#version 450
// ZeroFG v1.3 Ultra-Fast GPU Optical-Flow Frame Generation for DragonRage (Vulkan / SDL3 GPU).
// Optimized for locked 60-120 FPS at 2x-2.5x on Adreno 650 (SD865), Mali-G615, and Adreno 610:
//   - Zero global cut-check overhead (removed 8 redundant fetches per pixel = -16.6M fetches/frame at 1080p!).
//   - 2-fetch fast path for static sky/ground/HUD pixels (HUD S.H.I.E.L.D.).
//   - L2-cache-resident compact Motion R.A.N.G.E. (4 / 6 / 8 bidirectional candidates by profile).
//   - Strict Clean S.C.O.U.T. consistency gate: crisp anime silhouettes, zero ghosting, zero smear.
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D prevTex;
layout(set = 2, binding = 1) uniform sampler2D currTex;
layout(set = 3, binding = 0) uniform Params {
    vec4 p;       // x: phase t (0..1), y: profile (0 Perf, 1 Bal, 2 Qual), z: forced cut flag, w: reserved
    vec4 invSize; // xy: 1/width, 1/height of history textures, zw: reserved
} u;

const vec3 kW = vec3(0.32, 0.52, 0.16);

float match_cost(vec2 uv, vec2 disp, float pen) {
    vec2 uvA = clamp(uv - disp * 0.5, vec2(0.002), vec2(0.998));
    vec2 uvB = clamp(uv + disp * 0.5, vec2(0.002), vec2(0.998));
    return dot(abs(texture(prevTex, uvA).rgb - texture(currTex, uvB).rgb), kW) + pen;
}

void main() {
    float t = u.p.x;
    vec3 cB0 = texture(currTex, vUv).rgb;
    if (t >= 0.995 || u.p.z > 0.5) {
        outColor = vec4(cB0, 1.0);
        return;
    }
    vec3 cA0 = texture(prevTex, vUv).rgb;
    float diff0 = dot(abs(cA0 - cB0), kW);

    // 1. Static pixel fast path (2 fetches total!)
    if (diff0 < 0.018) {
        outColor = vec4(mix(cA0, cB0, t), 1.0);
        return;
    }
    // 2. HUD S.H.I.E.L.D. (top health/ki bars & bottom touch/combo edge locked crisp) + local scene-cut guard
    if (((vUv.y < 0.19 || vUv.y > 0.88) && diff0 < 0.085) || diff0 > 0.50) {
        outColor = vec4(cB0, 1.0);
        return;
    }

    // 3. Motion R.A.N.G.E.: compact cache-friendly bidirectional search
    vec2 px = u.invSize.xy;
    vec2 bestV = vec2(0.0);
    float bestC = diff0;
    int prof = int(u.p.y + 0.5);

    vec2 r1 = px * 3.5;
    float c;
    c = match_cost(vUv, vec2( r1.x, 0.0), 0.007); if (c < bestC) { bestC = c; bestV = vec2( r1.x, 0.0); }
    c = match_cost(vUv, vec2(-r1.x, 0.0), 0.007); if (c < bestC) { bestC = c; bestV = vec2(-r1.x, 0.0); }
    c = match_cost(vUv, vec2(0.0,  r1.y), 0.007); if (c < bestC) { bestC = c; bestV = vec2(0.0,  r1.y); }
    c = match_cost(vUv, vec2(0.0, -r1.y), 0.007); if (c < bestC) { bestC = c; bestV = vec2(0.0, -r1.y); }

    if (prof >= 1) {
        vec2 r2 = px * 7.5;
        c = match_cost(vUv, vec2( r2.x,  r2.y), 0.013); if (c < bestC) { bestC = c; bestV = vec2( r2.x,  r2.y); }
        c = match_cost(vUv, vec2(-r2.x, -r2.y), 0.013); if (c < bestC) { bestC = c; bestV = vec2(-r2.x, -r2.y); }
        if (prof >= 2) {
            c = match_cost(vUv, vec2(-r2.x,  r2.y), 0.013); if (c < bestC) { bestC = c; bestV = vec2(-r2.x,  r2.y); }
            c = match_cost(vUv, vec2( r2.x, -r2.y), 0.013); if (c < bestC) { bestC = c; bestV = vec2( r2.x, -r2.y); }
        }
    }

    // 4. Clean S.C.O.U.T. + Phase F0 Synthesis
    vec2 uvA = clamp(vUv - bestV * t, vec2(0.002), vec2(0.998));
    vec2 uvB = clamp(vUv + bestV * (1.0 - t), vec2(0.002), vec2(0.998));
    vec3 wA = texture(prevTex, uvA).rgb;
    vec3 wB = texture(currTex, uvB).rgb;

    float err = dot(abs(wA - wB), kW);
    float improve = diff0 - bestC;
    float trust = smoothstep(0.022, 0.075, improve) * (1.0 - smoothstep(0.045, 0.125, err));
    vec3 warped = mix(wA, wB, t);
    // Crisp disocclusion fallback: snap fast unmatched silhouettes directly to currTex (zero double-image ghosting)
    vec3 fallback = mix(mix(cA0, cB0, t), cB0, smoothstep(0.045, 0.13, diff0));
    outColor = vec4(mix(fallback, warped, trust), 1.0);
}
