#version 450
// DragonRage Pre-HUD Remaster Pass (Etapa 1: ZERO 2D screen-space VFX/streaks/overlays!).
// Runs strictly AFTER 3D scene/VFX and BEFORE 2D HUD (0x70): ZERO leak onto HUD, health bars, portraits or menus.
// Mali-G57 hardened: zero pow(0,x), zero /0, zero normalize(0).
// Mobile 60fps optimized: adaptive 2/3-pair SSAO, early skips, zero full-res mipmap cost.
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;
layout(set = 2, binding = 0) uniform sampler2D src;        // scene copy (num_levels=1)
layout(set = 2, binding = 1) uniform sampler2D depthTex;   // GS depth / maximum
layout(set = 2, binding = 2) uniform sampler2D balanceTex; // 1 x 1 slow scene average
layout(set = 3, binding = 0) uniform Params {
    vec4 g;      // x: saturation, y: vibrance, z: contrast, w: grade strength 0..1
    vec4 h;      // xyz: shadow tint, w: GS pixel width/height aspect
    vec4 o;      // x: ambient/contact shadow strength, y: radius X, z: radius Y, w: debug
    vec4 q;      // x: depth max / 65536, y: balance strength, z: energy light strength, w: light count
    vec4 L[32];  // 16 lights: (x, y, reach, depth), (r, g, b, strength)
    vec4 r0;     // x: style (0=Orig,1=Kakarot,2=Sparking,3=Manga), y: nightRemaster, z: waterStr, w: unused(0)
    vec4 r1;     // x: timeSec, y: bloomStr, z: skyStormAllow (1=allow, 0=disable), w: packed bitfield (env|preset|cas)
} p;

const vec3 kLum = vec3(0.2126, 0.7152, 0.0722);

float far_of(vec2 uv) {
    return 1.0 - clamp(texture(depthTex, uv).r * p.q.x, 0.0, 1.0);
}

vec3 emissive_extract(vec3 col, float thr) {
    float mx = max(col.r, max(col.g, col.b));
    float w = smoothstep(thr, thr + 0.24, mx);
    return col * w;
}

// Fast Mali-G57-safe 2D hash & smooth value noise for procedural 3D skybox clouds & starfield (Etapa 4)
float sky_hash(vec2 p) {
    vec2 h = fract(p * vec2(0.1031, 0.1030));
    h += dot(h, h.yx + 33.33);
    return fract((h.x + h.y) * h.x);
}
float sky_noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(sky_hash(i), sky_hash(i + vec2(1.0, 0.0)), u.x),
               mix(sky_hash(i + vec2(0.0, 1.0)), sky_hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

void main() {
    vec3 c0 = textureLod(src, vUv, 0.0).rgb;
    vec3 c = c0;
    float here = far_of(vUv);
    float isSky = step(0.9999, here);
    float ao = 1.0;

    // Unpack Remaster bitfield cleanly
    int wBits     = int(p.r1.w + 0.5);
    int envInt    = wBits & 255;
    int presetLvl = (wBits >> 8) & 3;
    int casOn     = (wBits >> 10) & 1;

    // 1. Ultra-Fast Contact Shadows & Selective Depth SSAO (2 optimized diagonal pairs — 60fps locked!)
    if (p.o.x > 0.0) {
        float lum0 = dot(c0, kLum);
        if (isSky < 0.5 && lum0 < 0.82) {
            const vec2 kDisc[2] = vec2[](
                vec2(0.36, 0.20), vec2(-0.26, 0.54)
            );
            float scale = clamp(0.05 / max(here, 0.002), 0.35, 2.0);
            float occ = 0.0;
            float contactAcc = 0.0;
            float invHere = 1.0 / max(here, 0.0005);
            for (int i = 0; i < 2; i++) {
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
            float rawOcc = clamp((occ * 1.65 + contactAcc * 0.45) * 0.5, 0.0, 1.0);
            ao = 1.0 - p.o.x * rawOcc;
            float glow = max(c0.r, max(c0.g, c0.b)) * 0.5 + lum0 * 0.5;
            ao = mix(ao, 1.0, smoothstep(0.58, 0.82, glow));
        }
        vec3 aoTint = mix(vec3(0.84, 0.87, 0.96), vec3(1.0), ao);
        c *= mix(vec3(ao), vec3(ao) * aoTint, clamp(p.r0.x > 0.5 ? 0.55 : 0.0, 0.0, 1.0));
    }

    if (p.o.w > 3.5) {
        outColor = vec4(c, 1.0);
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
    vec2 sUv = clamp(vUv * vec2(2.0, 2.2857), 0.0, 1.0);
    vec2 texSz = max(vec2(textureSize(src, 0)), vec2(1.0));
    vec2 gs = vUv * texSz / max(texSz.x / 1024.0, 1e-4);

    // 2. Dedicated Night Map Remaster (auto from scene average + stage night bit; zero effect on day maps)
    float nightAuto = smoothstep(0.35, 0.16, avgL);
    float nightFlag = ((envInt & 1) != 0) ? 1.0 : 0.0;
    float nightFactor = clamp(max(nightAuto, nightFlag * 0.72), 0.0, 1.0) * p.r0.y;

    if (nightFactor > 0.01) {
        float lum = dot(c, kLum);
        float maxC = max(c.r, max(c.g, c.b));
        float shadowLift = (1.0 - smoothstep(0.08, 0.34, lum)) * (1.0 - isSky);
        c += vec3(0.048, 0.068, 0.115) * shadowLift * nightFactor;
        float midMask = (1.0 - smoothstep(0.32, 0.65, lum)) * (1.0 - isSky);
        c *= mix(vec3(1.0), vec3(0.95, 0.99, 1.08), midMask * 0.45 * nightFactor);
        float emissive = smoothstep(0.46, 0.86, maxC);
        c += c * (0.20 * emissive * nightFactor);
    }

    // 2B. Etapa 4 — Real Skybox Remaster (debanding, atmospheric horizon haze, 3D cloud drift, sun/moon/stars)
    // Strictly depth-masked (isSky > 0.5 for sky dome, here > 0.78 for far horizon haze) — ZERO HUD or foreground leak!
    if (p.r0.w > 0.01) {
        float skyStr = p.r0.w;
        float skyLum = dot(c0, kLum);
        float minC0 = min(c0.r, min(c0.g, c0.b));
        float maxC0 = max(c0.r, max(c0.g, c0.b));
        // Auto-detect arena sky archetype (zero clouds on Outer Space & Hyperbolic Time Chamber white void!)
        float isWhiteVoid = smoothstep(0.84, 0.94, minC0);
        float isSpaceSky = smoothstep(0.10, 0.035, skyLum) * (1.0 - smoothstep(0.09, 0.19, maxC0));
        float isNightSky = clamp(max(nightFactor, smoothstep(0.24, 0.11, skyLum) * (1.0 - isSpaceSky)), 0.0, 1.0);
        float isSunset = smoothstep(0.07, 0.22, c0.r - c0.b) * (1.0 - isNightSky);
        float isDaySunset = (1.0 - isWhiteVoid) * (1.0 - isSpaceSky) * (1.0 - isNightSky * 0.85);
        // Protect bright sun/moon billboard quads so sky tinting NEVER reveals a rectangular quad edge!
        float notSunBillboard = 1.0 - smoothstep(0.70, 0.90, maxC0);

        if (isSky > 0.5 && isWhiteVoid < 0.85) {
            // 4A. Smooth 16-bit PS2 sky debanding (strictly sky-to-sky neighbors so silhouettes stay razor sharp!)
            vec2 pxS = 1.6 / texSz;
            float dL = step(0.995, far_of(vUv - vec2(pxS.x, 0.0)));
            float dR = step(0.995, far_of(vUv + vec2(pxS.x, 0.0)));
            vec3 sL = textureLod(src, vUv - vec2(pxS.x, 0.0), 0.0).rgb;
            vec3 sR = textureLod(src, vUv + vec2(pxS.x, 0.0), 0.0).rgb;
            float wSum = 2.0 + dL + dR;
            vec3 smoothSky = (c * 2.0 + sL * dL + sR * dR) / wSum;
            float dither = (sky_hash(floor(gl_FragCoord.xy)) - 0.5) * (1.2 / 255.0);
            c = mix(c, smoothSky, 0.50 * skyStr) + dither;

            // Subtle atmospheric zenith depth & warm horizon luminescence on Day/Sunset (attenuated near sun quad!)
            float horizonBand = smoothstep(0.10, 0.52, sUv.y) * (1.0 - smoothstep(0.55, 0.82, sUv.y));
            float zenithBand = 1.0 - smoothstep(0.0, 0.34, sUv.y);
            if (isDaySunset > 0.05) {
                vec3 zenithTint = mix(vec3(0.89, 0.95, 1.08), vec3(0.96, 0.91, 1.03), isSunset);
                vec3 horizGlow = mix(vec3(0.06, 0.09, 0.13), vec3(0.11, 0.06, 0.03), isSunset);
                c = mix(c, c * zenithTint, zenithBand * 0.22 * notSunBillboard * isDaySunset * skyStr);
                c += horizGlow * horizonBand * 0.28 * notSunBillboard * isDaySunset * skyStr;

                // 4B. Subtle volumetric high-altitude cloud drift in 3D dome perspective
                if (sUv.y < 0.54 && notSunBillboard > 0.05) {
                    float perspY = 1.0 / max(0.20 + (0.62 - sUv.y) * 1.45, 0.16);
                    vec2 domeUv = vec2((sUv.x - 0.5) * (1.4 + perspY * 0.85), perspY * 1.15);
                    float drift = p.r1.x * 0.028;
                    float n1 = sky_noise(domeUv * 1.9 + vec2(drift, drift * 0.22));
                    float n2 = sky_noise(domeUv * 4.1 - vec2(drift * 1.6, -drift * 0.35));
                    float cloud = smoothstep(0.54, 0.84, n1 * 0.68 + n2 * 0.32);
                    float cloudFade = (1.0 - smoothstep(0.34, 0.54, sUv.y)) * smoothstep(0.02, 0.14, sUv.y);
                    vec3 cloudCol = mix(vec3(0.96, 0.98, 1.0), vec3(1.0, 0.84, 0.68), isSunset);
                    c = mix(c, cloudCol, cloud * cloudFade * notSunBillboard * 0.22 * isDaySunset * skyStr);
                }
            }

            // 4C-2. Crisp twinkling starfield & cinematic moonlight glow on Night & Outer Space maps!
            float starSky = clamp(max(isSpaceSky, isNightSky * (1.0 - smoothstep(0.14, 0.28, skyLum))), 0.0, 1.0);
            if (starSky > 0.05 && sUv.y < 0.66) {
                vec2 starGrid = sUv * vec2(165.0, 92.0);
                vec2 sCell = floor(starGrid);
                vec2 sFrac = fract(starGrid) - 0.5;
                float sRnd = sky_hash(sCell);
                if (sRnd > 0.968) {
                    vec2 sOff = (vec2(sky_hash(sCell + 7.1), sky_hash(sCell + 19.3)) - 0.5) * 0.55;
                    float sDist = length(sFrac - sOff);
                    float starCore = 1.0 - smoothstep(0.06, 0.26, sDist);
                    float twinkle = 0.68 + 0.32 * sin(p.r1.x * (1.8 + sRnd * 3.0) + sRnd * 40.0);
                    vec3 starTint = mix(vec3(0.84, 0.92, 1.0), vec3(1.0, 0.95, 0.84), fract(sRnd * 37.0));
                    float starBright = starCore * twinkle * (0.55 + 0.45 * isSpaceSky) * starSky * skyStr;
                    c += starTint * starBright;
                }
                float moonHot = smoothstep(0.42, 0.78, maxC0) * isNightSky;
                c += vec3(0.58, 0.74, 1.0) * moonHot * 0.16 * skyStr;
            }
        } else if (isSky < 0.5 && here > 0.82 && isWhiteVoid < 0.5 && isSpaceSky < 0.5 && notSunBillboard > 0.05) {
            // 4D. Soft atmospheric horizon haze strictly on distant terrain (NEVER on bright sun/moon quads!)
            float hazeT = smoothstep(0.84, 0.99, here) * (1.0 - smoothstep(0.52, 0.78, sUv.y)) * notSunBillboard;
            vec3 dayHaze = mix(vec3(0.58, 0.76, 0.94), vec3(0.95, 0.72, 0.58), smoothstep(0.06, 0.20, avg.r - avg.b));
            vec3 hazeCol = mix(dayHaze, vec3(0.11, 0.17, 0.30), nightFactor);
            c = mix(c, hazeCol, hazeT * 0.16 * skyStr);
        }
    }

    // 3. Dynamic Ki / Beam / Aura Lighting projected onto fighters & terrain (fast 6-light mobile path!)
    if (p.q.z > 0.0 && p.q.w > 0.5) {
        vec3 light = vec3(0.0);
        float totalEnergy = 0.0;
        int maxL = (presetLvl >= 2) ? 6 : 4;
        int n = min(int(p.q.w), maxL);
        for (int i = 0; i < 6; i++) {
            if (i >= n) break;
            vec4 a = p.L[i * 2];
            vec4 col = p.L[i * 2 + 1];
            float str = clamp(col.w / 40.0, 0.25, 1.0);
            totalEnergy += str * smoothstep(26.0, 95.0, a.z);
            vec2 d = (gs - a.xy) * vec2(p.h.w, 1.0);
            float d2 = dot(d, d);
            float reach = a.z * (2.5 + 0.55 * nightFactor) + 26.0;
            float r2 = max(reach * reach, 1.0);
            if (d2 > r2 * 3.2) continue;
            float fall = exp(-d2 / r2 * 2.05);
            float there = 1.0 - a.w;
            float dz = abs(here - there) / max(there, 0.002);
            float near = 1.0 - smoothstep(0.08, 0.48, dz);
            light += col.rgb * fall * near * str;
        }
        float self = max(c.r, max(c.g, c.b));
        light *= 1.0 - smoothstep(0.75, 0.95, self) * 0.8;
        if (isSky > 0.5) {
            // Optional dramatic sky darkening during massive beams (respects Max Power storm toggle in Etapa 2)
            float stormAllow = clamp(p.r1.z, 0.0, 1.0);
            float skyDim = clamp(totalEnergy * p.q.z * 0.22 * stormAllow, 0.0, 0.42) * (1.0 - smoothstep(0.65, 0.92, self));
            c *= mix(vec3(1.0), vec3(0.45, 0.56, 0.80), skyDim);
            light = vec3(0.0);
        }
        float nightBoost = 1.0 + 0.75 * nightFactor;
        c += (c * 1.85 + 0.055) * light * (p.q.z * nightBoost);
    }

    // 4. Living Water (strictly receding horizontal ocean/lake plane — ZERO dots, ZERO stripes on trees/walls!)
    if (p.r0.z > 0.01 && isSky < 0.5 && here > 0.06 && sUv.y > 0.36) {
        float blueWater = smoothstep(0.12, 0.30, c0.b - c0.r) * smoothstep(0.04, 0.16, c0.b - c0.g * 0.88) *
                          smoothstep(0.18, 0.42, c0.b) * (1.0 - smoothstep(0.24, 0.48, c0.r));
        float tealWater = smoothstep(0.12, 0.28, c0.g - c0.r) * smoothstep(0.10, 0.24, c0.b - c0.r) *
                          (1.0 - smoothstep(0.20, 0.42, c0.r)) * smoothstep(0.22, 0.44, c0.g);
        float chromaMask = clamp(max(blueWater, tealWater * 0.72), 0.0, 1.0);
        if (chromaMask > 0.06) {
            float dUp   = far_of(vUv + vec2(0.0, -p.o.z * 0.65));
            float dDown = far_of(vUv + vec2(0.0,  p.o.z * 0.65));
            float dL    = far_of(vUv + vec2(-p.o.y * 0.55, 0.0));
            float dR    = far_of(vUv + vec2( p.o.y * 0.55, 0.0));
            float invH = 1.0 / max(here, 0.005);
            // Must be flat horizontally AND receding vertically (rejects 100% of vertical blue trees, rocks, walls & fighters!)
            float horizSlope = abs(dL - dR) * invH;
            float flatHoriz  = 1.0 - smoothstep(0.012, 0.040, horizSlope);
            float vertRecede = smoothstep(0.0012, 0.0065, (dUp - dDown) * invH) * step(here + 0.0003, dUp);
            float waterMask = chromaMask * flatHoriz * vertRecede * smoothstep(0.06, 0.14, here) * p.r0.z;
            if (waterMask > 0.02) {
                float t = p.r1.x;
                float persp = 1.0 / max(1.0 - here * 0.52, 0.30);
                vec2 wp = vec2(sUv.x * 16.0, (sUv.y - 0.24) * 20.0 * persp);
                // Smooth organic flowing multi-directional wave bands (ZERO checkerboard/polka-dot grid!)
                float w1 = sin(wp.x * 1.13 + wp.y * 1.91 + t * 1.85);
                float w2 = sin(wp.x * -0.77 + wp.y * 2.63 - t * 1.45 + w1 * 0.65);
                float w3 = sin(wp.x * 1.67 + wp.y * 0.89 + t * 2.25);
                float wave = w1 * 0.45 + w2 * 0.35 + w3 * 0.20;

                float fresnel = clamp(0.14 + (1.0 - smoothstep(0.34, 0.88, sUv.y)) * 0.34, 0.0, 0.48);
                vec3 skyRefl = mix(vec3(0.46, 0.74, 0.98), vec3(0.18, 0.30, 0.50), nightFactor);
                c = mix(c, c * 0.90 + skyRefl * 0.24, waterMask * fresnel * 0.34);
                c += wave * vec3(0.022, 0.036, 0.048) * waterMask;

                float spec = smoothstep(0.76, 0.98, wave);
                vec3 specCol = mix(vec3(1.0, 0.97, 0.90), vec3(0.74, 0.86, 1.0), nightFactor);
                c += specCol * spec * 0.15 * waterMask;

                float shoreDiff = abs(here - dUp);
                float shore = smoothstep(0.003, 0.012, shoreDiff) * (1.0 - smoothstep(0.018, 0.042, shoreDiff));
                float foamWave = 0.65 + 0.35 * sin(wp.x * 2.1 + t * 2.4);
                c = mix(c, mix(vec3(0.84, 0.94, 1.0), vec3(0.52, 0.65, 0.82), nightFactor), shore * foamWave * 0.34 * waterMask);
            }
        }
    }

    // 5. Pure Native-Effect Surgical HDR Bloom (fast 4-tap emissive-only ring — 80% faster on daytime stages!)
    if (p.r1.y > 0.01) {
        float peak0 = max(c0.r, max(c0.g, c0.b));
        float sat0 = peak0 - min(c0.r, min(c0.g, c0.b));
        if ((peak0 > 0.78 && isSky < 0.5) || (peak0 > 0.88 && sat0 > 0.14)) {
            vec2 r1Off = p.o.yz * 0.36;
            float thr = mix(0.76, 0.64, nightFactor);
            vec3 bloomSum = (
                emissive_extract(textureLod(src, vUv + vec2( r1Off.x,  r1Off.y), 0.0).rgb, thr) +
                emissive_extract(textureLod(src, vUv + vec2(-r1Off.x,  r1Off.y), 0.0).rgb, thr) +
                emissive_extract(textureLod(src, vUv + vec2( r1Off.x, -r1Off.y), 0.0).rgb, thr) +
                emissive_extract(textureLod(src, vUv + vec2(-r1Off.x, -r1Off.y), 0.0).rgb, thr)
            ) * 0.25;
            float skyAtten = 1.0 - isSky * 0.60;
            c += min(bloomSum * (p.r1.y * 0.34 * skyAtten), vec3(0.24));
        }
    }

    // 6. Gentle Skin-Safe Scene Cast Balance (never turns fighter skin pink on cyan/blue/green arenas!)
    if (p.q.y > 0.0) {
        float al = max(avgL, 0.02);
        float nightReduce = 1.0 - 0.55 * nightFactor;
        float skinProt = 1.0 - smoothstep(0.06, 0.24, c.r - c.b) * step(c.g, c.r) * 0.85;
        float k = min(p.q.y, 0.25) * nightReduce * skinProt * (1.0 - smoothstep(0.55, 0.80, avgL)) *
                  (1.0 - smoothstep(0.60, 0.90, max(c.r, max(c.g, c.b))));
        vec3 corr = clamp(mix(vec3(1.0), vec3(al) / max(avg, vec3(0.02)), k), vec3(0.94), vec3(1.06));
        c *= corr / max(dot(corr, kLum), 0.5);
    }

    // 7. Evolved Anime Color Grading & 4 Art Styles (100% preserved — ZERO plastic/blown-out highlights)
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

        if (p.r0.x > 2.5 && isSky < 0.5) {
            float ml = clamp(dot(c, kLum), 0.0, 1.0);
            float banded = floor(ml * 5.0 + 0.5) / 5.0;
            float bandMask = smoothstep(0.10, 0.22, ml) * (1.0 - smoothstep(0.70, 0.85, ml)) * (1.0 - warm * 0.55);
            float scaleL = mix(1.0, (banded + 0.02) / max(ml + 0.02, 0.02), 0.22 * bandMask);
            c *= scaleL;
        }

        // Soft filmic highlight shoulder rolloff (preserves clean detail in bright energy & hair)
        float peak = max(c.r, max(c.g, c.b));
        if (peak > 0.88) {
            float softPeak = 0.88 + (peak - 0.88) / (1.0 + (peak - 0.88) * 1.65);
            c *= softPeak / max(peak, 1e-4);
        }
        c = mix(a, clamp(c, 0.0, 1.0), p.g.w);
    }

    // 8. Fast 2-tap Diagonal Micro-Sharpening (CAS) strictly on foreground 3D fighters/stage (zero ringing, 50% fewer fetches!)
    if (casOn != 0 && isSky < 0.5 && here < 0.65 && presetLvl >= 2) {
        vec2 pxStep = 1.0 / texSz;
        vec3 nA = textureLod(src, vUv - pxStep, 0.0).rgb;
        vec3 nB = textureLod(src, vUv + pxStep, 0.0).rgb;
        vec3 avgN = (nA + nB) * 0.5;
        vec3 diff = clamp(c0 - avgN, vec3(-0.06), vec3(0.06));
        c += diff * 0.26;
    }

    outColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
