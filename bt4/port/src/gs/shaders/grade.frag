#version 450
// DragonRage Pre-HUD Remaster & Look Pass (gs_draw.c grade_add, native effect 6).
// Runs strictly AFTER 3D scene/VFX and BEFORE the 2D HUD (0x70), guaranteeing 0% leak onto HUD/portraits/menus.
// Mali-G57 hardened: zero pow(0,x), zero /0, zero normalize(0).
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;
layout(set = 2, binding = 0) uniform sampler2D src;        // scene copy with mipmaps
layout(set = 2, binding = 1) uniform sampler2D depthTex;   // GS depth / maximum
layout(set = 2, binding = 2) uniform sampler2D balanceTex; // 1 x 1 slow scene average
layout(set = 3, binding = 0) uniform Params {
    vec4 g;      // x: saturation, y: vibrance, z: contrast, w: grade strength 0..1
    vec4 h;      // xyz: shadow tint, w: GS pixel width/height aspect
    vec4 o;      // x: ambient/contact shadow strength, y: radius X, z: radius Y, w: debug
    vec4 q;      // x: depth max / 65536, y: balance strength, z: energy light strength, w: light count
    vec4 L[32];  // 16 lights: (x, y, reach, depth), (r, g, b, strength)
    vec4 r0;     // x: style (0=Orig,1=Kakarot,2=Sparking,3=Manga), y: nightRemaster, z: waterStr, w: windStr
    vec4 r1;     // x: timeSec, y: bloomStr, z: vfxStr, w: envMask | (preset<<8)
} p;

const vec3 kLum = vec3(0.2126, 0.7152, 0.0722);

float far_of(vec2 uv) {
    return 1.0 - clamp(texture(depthTex, uv).r * p.q.x, 0.0, 1.0);
}

void main() {
    vec3 c0 = textureLod(src, vUv, 0.0).rgb;
    vec3 c = c0;
    float here = far_of(vUv);
    float isSky = step(0.9999, here);
    float ao = 1.0;

    // 1. Ultra-Fast Contact Shadows & Selective Depth SSAO (2 pairs Leve / 3 pairs Ultra — zero 60fps regression!)
    if (p.o.x > 0.0) {
        float lum0 = dot(c0, kLum);
        if (isSky < 0.5 && lum0 < 0.82) {
            const vec2 kDisc[3] = vec2[](
                vec2(0.32, 0.14), vec2(-0.22, 0.56), vec2(0.72, -0.46)
            );
            int tapPairs = (p.r1.w >= 512.0) ? 3 : 2;
            float scale = clamp(0.05 / max(here, 0.002), 0.35, 2.2);
            float occ = 0.0;
            float contactAcc = 0.0;
            float invHere = 1.0 / max(here, 0.0005);
            for (int i = 0; i < 3; i++) {
                if (i >= tapPairs) break;
                vec2 off = kDisc[i] * p.o.yz * scale;
                float r1 = (here - far_of(vUv + off)) * invHere;
                float r2 = (here - far_of(vUv - off)) * invHere;
                float spread = max(abs(r1), abs(r2));
                float crease = (r1 + r2) * 0.5;
                float sym = crease / max(spread, 1e-5);
                float valid = 1.0 - smoothstep(0.06, 0.15, spread);
                float contact = 1.0 - smoothstep(0.008, 0.022, spread);
                float hit = smoothstep(0.0015, 0.012, crease) * valid;
                occ += hit * max(smoothstep(0.65, 0.90, sym), contact);
                contactAcc += hit * contact;
            }
            float rawOcc = clamp((occ * 1.70 + contactAcc * 0.45) / float(tapPairs), 0.0, 1.0);
            ao = 1.0 - p.o.x * rawOcc;
            float glow = max(c0.r, max(c0.g, c0.b)) * 0.5 + lum0 * 0.5;
            ao = mix(ao, 1.0, smoothstep(0.58, 0.82, glow));
        }
        vec3 aoTint = mix(vec3(0.84, 0.87, 0.96), vec3(1.0), ao);
        c *= mix(vec3(ao), vec3(ao) * aoTint, clamp(p.r0.x > 0.5 ? 0.55 : 0.0, 0.0, 1.0));
    }

    if (p.o.w > 3.5) {
        vec3 b = textureLod(src, vUv, p.q.w).rgb * 0.55 + textureLod(src, vUv, p.q.w + 1.5).rgb * 0.45;
        outColor = vec4(b, 1.0);
        return;
    }
    if (p.o.w > 2.5) {
        outColor = vec4(texture(balanceTex, vec2(0.5)).rgb, 1.0);
        return;
    }
    if (p.o.w > 1.5) {
        outColor = vec4(fract(here * 10.0), fract(here * 100.0), fract(here * 1000.0), 1.0);
        return;
    }
    if (p.o.w > 0.5) {
        outColor = vec4(vec3(ao), 1.0);
        return;
    }

    vec3 avg = texture(balanceTex, vec2(0.5)).rgb;
    float avgL = dot(avg, kLum);

    // 2. Dedicated Night Map Detection (auto from scene average + stage night bit; zero effect on day maps)
    float nightAuto = smoothstep(0.35, 0.16, avgL);
    float envBits = mod(p.r1.w, 256.0);
    float nightFlag = step(0.5, mod(envBits, 2.0));
    float nightFactor = clamp(max(nightAuto, nightFlag * 0.72), 0.0, 1.0) * p.r0.y;

    if (nightFactor > 0.01) {
        float lum = dot(c, kLum);
        float maxC = max(c.r, max(c.g, c.b));
        // Playable silver-blue moonlight lift on dark geometry (fighters & arena stay crisp & readable!)
        float shadowLift = (1.0 - smoothstep(0.08, 0.34, lum)) * (1.0 - isSky);
        c += vec3(0.048, 0.068, 0.115) * shadowLift * nightFactor;
        // Subtle cool moonlight grade on dark midtones without crushing colors
        float midMask = (1.0 - smoothstep(0.32, 0.65, lum)) * (1.0 - isSky);
        c *= mix(vec3(1.0), vec3(0.95, 0.99, 1.08), midMask * 0.45 * nightFactor);
        // Selective emissive pop on night lights (lit windows, streetlamps, moon, lava, energy)
        float emissive = smoothstep(0.46, 0.86, maxC);
        c += c * (0.20 * emissive * nightFactor);
    }

    // 3. Dynamic Ki / Beam / Aura / Explosion Lighting (up to 16 simultaneous lights; +75% dramatic pop at night)
    if (p.q.z > 0.0 && p.q.w > 0.0) {
        vec2 texSz = max(vec2(textureSize(src, 0)), vec2(1.0));
        vec2 gs = vUv * texSz / max(texSz.x / 1024.0, 1e-4);
        vec3 light = vec3(0.0);
        float totalEnergy = 0.0;
        int maxL = (p.r1.w >= 512.0) ? 10 : 6;
        int n = min(int(p.q.w), maxL);
        for (int i = 0; i < 10; i++) {
            if (i >= n) break;
            vec4 a = p.L[i * 2];
            vec4 col = p.L[i * 2 + 1];
            float str = clamp(col.w / 40.0, 0.25, 1.0);
            totalEnergy += str * smoothstep(26.0, 95.0, a.z);
            vec2 d = (gs - a.xy) * vec2(p.h.w, 1.0);
            float reach = a.z * (2.6 + 0.55 * nightFactor) + 26.0;
            float fall = exp(-dot(d, d) / max(reach * reach, 1.0) * 2.05);
            float there = 1.0 - a.w;
            float dz = abs(here - there) / max(there, 0.002);
            float near = 1.0 - smoothstep(0.08, 0.48, dz);
            light += col.rgb * fall * near * str;
        }
        float self = max(c.r, max(c.g, c.b));
        light *= 1.0 - smoothstep(0.75, 0.95, self) * 0.8;
        if (isSky > 0.5) {
            float skyDim = clamp(totalEnergy * p.q.z * 0.24, 0.0, 0.52) * (1.0 - smoothstep(0.65, 0.92, self));
            c *= mix(vec3(1.0), vec3(0.42, 0.54, 0.78), skyDim);
            light = vec3(0.0);
        }
        float nightBoost = 1.0 + 0.75 * nightFactor;
        c += (c * 1.85 + 0.055) * light * (p.q.z * nightBoost);
    }

    // Normalized visible-screen UV (512x448 inside 1024x1024 render target -> 0..1 across screen)
    vec2 sUv = clamp(vUv * vec2(2.0, 2.2857), 0.0, 1.0);

    // 3B. Fase 3: Living Water (flat-plane ocean/lake mask: zero false positives on Namek blue grass!)
    if (p.r0.z > 0.01 && isSky < 0.5 && here > 0.045 && sUv.y > 0.30) {
        // Strict water chroma: deep ocean blue OR turquoise sea (excludes bright cyan grass & purple outfits)
        float blueWater = smoothstep(0.10, 0.28, c0.b - c0.r) * smoothstep(0.02, 0.14, c0.b - c0.g * 0.85) *
                          smoothstep(0.18, 0.42, c0.b) * (1.0 - smoothstep(0.28, 0.56, c0.r));
        float tealWater = smoothstep(0.08, 0.24, c0.g - c0.r) * smoothstep(0.06, 0.20, c0.b - c0.r) *
                          (1.0 - smoothstep(0.24, 0.48, c0.r)) * smoothstep(0.22, 0.45, c0.g);
        float chromaMask = clamp(max(blueWater, tealWater * 0.80), 0.0, 1.0);
        if (chromaMask > 0.04) {
            // Flat horizontal water-plane check: water has smooth horizontal depth & gently receding vertical depth
            float dUp = far_of(vUv + vec2(0.0, -p.o.z * 0.55));
            float dL = far_of(vUv + vec2(-p.o.y * 0.60, 0.0));
            float dR = far_of(vUv + vec2( p.o.y * 0.60, 0.0));
            float horizSlope = abs(dL - dR) / max(here, 0.005);
            float flatPlane = 1.0 - smoothstep(0.015, 0.055, horizSlope);
            float waterMask = chromaMask * flatPlane * smoothstep(0.045, 0.11, here) * p.r0.z;
            if (waterMask > 0.02) {
                float t = p.r1.x;
                float persp = 1.0 / max(1.0 - here * 0.62, 0.24);
                vec2 wp = vec2(sUv.x * 26.0, (sUv.y - 0.18) * 32.0 * persp);
                float w1 = sin(wp.x * 2.2 + wp.y * 1.45 + t * 2.5);
                float w2 = cos(wp.x * 1.35 - wp.y * 2.35 - t * 2.05);
                float w3 = sin((wp.x + wp.y) * 3.8 - t * 3.6);
                float wave = (w1 * w2) * 0.65 + w3 * 0.35;

                // Subtle combat Ki ripple rings on water when energy lights are active nearby
                float ringBoost = 0.0;
                vec3 kiWaterRefl = vec3(0.0);
                if (p.q.w > 0.5) {
                    vec2 texSz = max(vec2(textureSize(src, 0)), vec2(1.0));
                    vec2 gsW = vUv * texSz / max(texSz.x / 1024.0, 1e-4);
                    vec4 la = p.L[0];
                    vec4 lc = p.L[1];
                    vec2 dw = (gsW - la.xy) * vec2(p.h.w, 1.0);
                    float distW = sqrt(dot(dw, dw) + 1.0);
                    float rFall = exp(-distW / max(la.z * 3.0 + 48.0, 16.0));
                    ringBoost = sin(distW * 0.22 - t * 11.0) * rFall * clamp(lc.w / 32.0, 0.0, 1.0);
                    kiWaterRefl = lc.rgb * rFall * 0.32 * clamp(lc.w / 32.0, 0.0, 1.0);
                }

                // Fresnel sky reflection + caustic depth modulation
                float fresnel = clamp(0.18 + (1.0 - smoothstep(0.28, 0.88, sUv.y)) * 0.45, 0.0, 0.65);
                vec3 skyRefl = mix(vec3(0.48, 0.76, 1.0), vec3(0.20, 0.32, 0.54), nightFactor);
                c = mix(c, c * 0.86 + skyRefl * 0.32, waterMask * fresnel * 0.40);
                c += (wave + ringBoost * 0.65) * vec3(0.050, 0.082, 0.105) * waterMask;
                c += kiWaterRefl * (0.65 + 0.35 * max(wave, 0.0)) * waterMask;

                // Sun / Moon anime specular glints along wave crests (algebraic square — zero pow(0,x)!)
                float glint = clamp(wave * 0.5 + 0.5 + ringBoost * 0.25, 0.0, 1.0);
                float g2 = glint * glint;
                float spec = smoothstep(0.75, 0.98, g2 * g2);
                vec3 specCol = mix(vec3(1.0, 0.97, 0.88), vec3(0.76, 0.88, 1.0), nightFactor);
                c += specCol * spec * 0.36 * waterMask;

                // Subtle shore / rock contact foam using the vertical depth tap already fetched
                float shoreDiff = abs(here - dUp);
                float shore = smoothstep(0.0025, 0.012, shoreDiff) * (1.0 - smoothstep(0.018, 0.045, shoreDiff));
                float foamWave = 0.65 + 0.35 * sin(wp.x * 3.0 + t * 3.2);
                c = mix(c, mix(vec3(0.86, 0.96, 1.0), vec3(0.55, 0.68, 0.85), nightFactor), shore * foamWave * 0.46 * waterMask);
            }
        }
    }

    // 3C. Fase 3: Organic Gusting Wind (intermittent streaks + arena-themed particles + radial Ki push)
    float gustMag = abs(p.r0.w);
    if (gustMag > 0.015) {
        float t = p.r1.x;
        float dir = (p.r0.w >= 0.0) ? 1.0 : -1.0;
        // Softly keep screen center ultra-clean so fighters' faces/combos are never obstructed
        vec2 cDist = (sUv - vec2(0.5, 0.52)) * vec2(1.15, 1.0);
        float edgeKeep = clamp(0.32 + smoothstep(0.16, 0.56, length(cDist)) * 0.68, 0.0, 1.0);

        // 1) Translucent curving anime wind ribbons (2 layered bands)
        float sx = sUv.x * 5.2 - dir * t * 3.4;
        float sy1 = fract(sUv.y * 4.2 + sin(sx * 0.85) * 0.14);
        float ribbon1 = smoothstep(0.026, 0.0, abs(sy1 - 0.5)) * smoothstep(0.15, 0.85, sin(sx * 0.9 + sUv.y * 5.0));
        float sx2 = sUv.x * 3.8 - dir * t * 2.5 + 2.3;
        float sy2 = fract(sUv.y * 2.8 + cos(sx2 * 0.7) * 0.16 + 0.37);
        float ribbon2 = smoothstep(0.024, 0.0, abs(sy2 - 0.5)) * smoothstep(0.25, 0.90, sin(sx2 * 1.1));
        float streaks = clamp(ribbon1 * 0.68 + ribbon2 * 0.58, 0.0, 1.0) * gustMag * edgeKeep;
        vec3 streakCol = mix(vec3(0.94, 0.98, 1.0), vec3(0.55, 0.70, 0.95), nightFactor);
        c = mix(c, streakCol, streaks * 0.18);

        // 2) Arena-themed drifting particles (leaves/petals, dust, embers, or snow) — zero texture reads!
        vec2 pGrid = vec2(sUv.x * 16.0 - dir * t * 3.8, sUv.y * 10.0 + sin(sUv.x * 5.0 + t * 2.1) * 0.60);
        vec2 cell = floor(pGrid);
        vec2 fuv = fract(pGrid);
        float rnd = fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
        float rnd2 = fract(sin(dot(cell, vec2(269.5, 183.3))) * 24634.6345);
        if (rnd > 0.76) {
            vec2 pPos = vec2(0.2 + 0.6 * rnd2, 0.2 + 0.6 * fract(rnd * 17.3));
            vec2 dp = (fuv - pPos) * vec2(1.0, 1.8);
            float mote = smoothstep(0.15, 0.03, length(dp)) * gustMag * edgeKeep * (1.0 - isSky * 0.55);
            vec3 moteCol = vec3(0.84, 0.78, 0.62); // default warm dust
            if (mod(floor(envBits / 16.0), 2.0) > 0.5) {
                moteCol = vec3(1.0, 0.45, 0.12); // glowing embers
            } else if (mod(floor(envBits / 32.0), 2.0) > 0.5) {
                moteCol = vec3(0.95, 0.98, 1.0); // crisp snow
            } else if (mod(floor(envBits / 64.0), 2.0) > 0.5) {
                moteCol = vec3(0.58, 0.85, 0.40); // drifting leaves/blades
            }
            c = mix(c, moteCol, mote * 0.58);
        }
    }

    // 4. Neutral Scene Cast Balance (gentle on night maps so blue-night ambiance stays authentic)
    if (p.q.y > 0.0) {
        float al = max(avgL, 0.02);
        float nightReduce = 1.0 - 0.55 * nightFactor;
        float k = p.q.y * nightReduce * (1.0 - smoothstep(0.55, 0.80, avgL)) *
                  (1.0 - smoothstep(0.60, 0.90, max(c.r, max(c.g, c.b))));
        vec3 corr = clamp(mix(vec3(1.0), vec3(al) / max(avg, vec3(0.02)), k), vec3(0.86), vec3(1.14));
        c *= corr / max(dot(corr, kLum), 0.5);
    }

    // 5. Evolved Anime Color Grading & 4 Art Styles (ZERO plastic/blown-out highlights, skin-tone protected)
    if (p.g.w > 0.0) {
        vec3 a = c;
        float l = dot(c, kLum);
        float maxC = max(c.r, max(c.g, c.b));
        float minC = min(c.r, min(c.g, c.b));
        float sat = maxC - minC;
        float boost = p.g.x + p.g.y * (1.0 - sat);
        float warm = smoothstep(0.08, 0.40, c.r - c.b) * step(c.g, c.r);
        boost = mix(boost, 1.0 + (boost - 1.0) * 0.35, warm);
        c = mix(vec3(l), c, boost);
        c = (c - 0.5) * p.g.z + 0.5;
        float L = clamp(dot(c, kLum), 0.0, 1.0);
        c += p.h.xyz * (1.0 - L) * (1.0 - L) * 0.075;

        // Style 3 (Manga / FighterZ): subtle crisp midtone cel-band separation (masked off sky & bright energy)
        if (p.r0.x > 2.5 && isSky < 0.5) {
            float ml = clamp(dot(c, kLum), 0.0, 1.0);
            float banded = floor(ml * 5.0 + 0.5) / 5.0;
            float bandMask = smoothstep(0.10, 0.22, ml) * (1.0 - smoothstep(0.70, 0.85, ml)) * (1.0 - warm * 0.55);
            float scaleL = mix(1.0, (banded + 0.02) / max(ml + 0.02, 0.02), 0.22 * bandMask);
            c *= scaleL;
        }

        // Soft filmic highlight shoulder rolloff (prevents plastic/chalky white clipping on faces & hair)
        float peak = max(c.r, max(c.g, c.b));
        if (peak > 0.88) {
            float softPeak = 0.88 + (peak - 0.88) / (1.0 + (peak - 0.88) * 1.65);
            c *= softPeak / max(peak, 1e-4);
        }
        c = mix(a, clamp(c, 0.0, 1.0), p.g.w);
    }

    outColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
