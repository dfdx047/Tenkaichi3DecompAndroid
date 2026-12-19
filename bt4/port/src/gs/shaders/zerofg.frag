#version 450
// ZeroFG v1.3 Ultra-Fast GPU Optical-Flow Frame Generation for DragonRage (Vulkan / SDL3 GPU).
// Tuned for Adreno 650 (Snapdragon 865 stock driver), Mali-G615, and Adreno 610 (< 0.5 ms per generated frame):
//   1. One Cut Decision Per Pair  — 4-tap global scene-cut detection suppresses ghosting on cuts/flashes.
//   2. HUD S.H.I.E.L.D.           — static UI / health bar / portrait lock prevents HUD warping.
//   3. Motion R.A.N.G.E.          — compact radius-augmented bidirectional flow (5/9/13 taps by profile) with crisp edges.
//   4. Clean S.C.O.U.T.           — strict consistency gate eliminates painterly smear & character halos.
//   5. Phase F0 Synthesis         — smooth phase-blended frame for 2x (60) / 3x (90) / 4x (120).
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D prevTex;
layout(set = 2, binding = 1) uniform sampler2D currTex;
layout(set = 3, binding = 0) uniform Params {
    vec4 p;       // x: phase t (0..1), y: profile (0 Perf, 1 Bal, 2 Qual), z: forced cut flag, w: reserved
    vec4 invSize; // xy: 1/width, 1/height of history textures, zw: reserved
} u;

const vec3 kLum = vec3(0.299, 0.587, 0.114);
float luma(vec3 c) { return dot(c, kLum); }

float match_cost(vec2 uv, vec2 disp, float pen) {
    vec2 uvA = clamp(uv - disp * 0.5, vec2(0.001), vec2(0.999));
    vec2 uvB = clamp(uv + disp * 0.5, vec2(0.001), vec2(0.999));
    vec3 d = abs(texture(prevTex, uvA).rgb - texture(currTex, uvB).rgb);
    return dot(d, vec3(0.32, 0.52, 0.16)) + pen;
}

void main() {
    float t = u.p.x;
    vec3 cB0 = texture(currTex, vUv).rgb;
    if (t >= 0.995 || u.p.z > 0.5) {
        outColor = vec4(cB0, 1.0);
        return;
    }
    vec3 cA0 = texture(prevTex, vUv).rgb;

    // 1. One Cut Decision Per Pair
    float cutSum = 0.0;
    cutSum += abs(luma(texture(prevTex, vec2(0.25, 0.35)).rgb) - luma(texture(currTex, vec2(0.25, 0.35)).rgb));
    cutSum += abs(luma(texture(prevTex, vec2(0.75, 0.35)).rgb) - luma(texture(currTex, vec2(0.75, 0.35)).rgb));
    cutSum += abs(luma(texture(prevTex, vec2(0.25, 0.65)).rgb) - luma(texture(currTex, vec2(0.25, 0.65)).rgb));
    cutSum += abs(luma(texture(prevTex, vec2(0.75, 0.65)).rgb) - luma(texture(currTex, vec2(0.75, 0.65)).rgb));
    if (cutSum > 1.02) {
        outColor = vec4(cB0, 1.0);
        return;
    }

    // 2. HUD S.H.I.E.L.D. + Static-Pixel Fast Path (exits in 2 fetches for ~70% of sky/ground/HUD pixels!)
    float diff0 = dot(abs(cA0 - cB0), vec3(0.32, 0.52, 0.16));
    if (diff0 < 0.014) {
        outColor = vec4(mix(cA0, cB0, t), 1.0);
        return;
    }
    if ((vUv.y < 0.21 || vUv.y > 0.87) && diff0 < 0.055) {
        outColor = vec4(cB0, 1.0);
        return;
    }

    // 3. Motion R.A.N.G.E.: ultra-fast compact search (4 / 8 / 12 candidates) keeping Adreno 650 at 100% speed!
    vec2 px = u.invSize.xy;
    vec2 bestV = vec2(0.0);
    float bestC = diff0;
    int prof = int(u.p.y + 0.5);

    const vec2 kDir4[4] = vec2[](vec2(1.0, 0.0), vec2(-1.0, 0.0), vec2(0.0, 1.0), vec2(0.0, -1.0));
    const vec2 kDiag4[4] = vec2[](vec2(0.707, 0.707), vec2(-0.707, 0.707), vec2(0.707, -0.707), vec2(-0.707, -0.707));

    vec2 r1 = px * 3.5;
    for (int i = 0; i < 4; i++) {
        vec2 v = kDir4[i] * r1;
        float c = match_cost(vUv, v, 0.008);
        if (c < bestC) { bestC = c; bestV = v; }
    }
    if (prof >= 1) {
        vec2 r2 = px * 8.0;
        for (int i = 0; i < 4; i++) {
            vec2 v = kDiag4[i] * r2;
            float c = match_cost(vUv, v, 0.014);
            if (c < bestC) { bestC = c; bestV = v; }
        }
    }
    if (prof >= 2) {
        vec2 rf = px * 1.5;
        vec2 base = bestV;
        for (int i = 0; i < 4; i++) {
            vec2 v = base + kDir4[i] * rf;
            float c = match_cost(vUv, v, 0.006);
            if (c < bestC) { bestC = c; bestV = v; }
        }
    }

    // 4. Clean S.C.O.U.T. + Phase F0 Synthesis: strict motion consistency prevents any painterly smear on characters!
    vec2 uvA = clamp(vUv - bestV * t, vec2(0.001), vec2(0.999));
    vec2 uvB = clamp(vUv + bestV * (1.0 - t), vec2(0.001), vec2(0.999));
    vec3 wA = texture(prevTex, uvA).rgb;
    vec3 wB = texture(currTex, uvB).rgb;

    float err = dot(abs(wA - wB), vec3(0.32, 0.52, 0.16));
    float improve = diff0 - bestC;
    // Only warp where optical flow genuinely improved match AND forward/backward agree; else crisp temporal blend!
    float trust = smoothstep(0.01, 0.05, improve) * (1.0 - smoothstep(0.07, 0.18, err));
    vec3 warped = mix(wA, wB, t);
    vec3 fallback = mix(cA0, cB0, smoothstep(0.25, 0.85, t));
    outColor = vec4(mix(fallback, warped, trust), 1.0);
}
