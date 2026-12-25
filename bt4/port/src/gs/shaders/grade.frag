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

    // 1. Ultra-Fast Contact Shadows & Selective Depth SSAO (2 pairs Leve / 3 pairs Ultra — 60fps locked!)
    if (p.o.x > 0.0) {
        float lum0 = dot(c0, kLum);
        if (isSky < 0.5 && lum0 < 0.82) {
            const vec2 kDisc[3] = vec2[](
                vec2(0.32, 0.14), vec2(-0.22, 0.56), vec2(0.72, -0.46)
            );
            int tapPairs = (presetLvl >= 2) ? 3 : 2;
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

        if (isSky > 0.5 && isWhiteVoid < 0.85) {
            // 4A. Smooth 16-bit PS2 sky debanding (strictly sky-to-sky neighbors so mountain silhouettes stay razor sharp!)
            vec2 pxS = 1.6 / texSz;
            float dL = step(0.995, far_of(vUv - vec2(pxS.x, 0.0)));
            float dR = step(0.995, far_of(vUv + vec2(pxS.x, 0.0)));
            vec3 sL = textureLod(src, vUv - vec2(pxS.x, 0.0), 0.0).rgb;
            vec3 sR = textureLod(src, vUv + vec2(pxS.x, 0.0), 0.0).rgb;
            float wSum = 2.0 + dL + dR;
            vec3 smoothSky = (c * 2.0 + sL * dL + sR * dR) / wSum;
            float dither = (sky_hash(floor(gl_FragCoord.xy)) - 0.5) * (1.2 / 255.0);
            c = mix(c, smoothSky, 0.55 * skyStr) + dither;

            // Subtle atmospheric zenith depth & warm horizon luminescence on Day/Sunset
            float horizonBand = smoothstep(0.10, 0.52, sUv.y) * (1.0 - smoothstep(0.55, 0.82, sUv.y));
            float zenithBand = 1.0 - smoothstep(0.0, 0.34, sUv.y);
            if (isDaySunset > 0.05) {
                vec3 zenithTint = mix(vec3(0.86, 0.94, 1.12), vec3(0.94, 0.88, 1.06), isSunset);
                vec3 horizGlow = mix(vec3(0.08, 0.12, 0.16), vec3(0.16, 0.09, 0.04), isSunset);
                c = mix(c, c * zenithTint, zenithBand * 0.28 * isDaySunset * skyStr);
                c += horizGlow * horizonBand * 0.38 * isDaySunset * skyStr;

                // 4B. Subtle volumetric high-altitude cloud drift in 3D dome perspective (never washes original clouds!)
                if (sUv.y < 0.60) {
                    float perspY = 1.0 / max(0.20 + (0.62 - sUv.y) * 1.45, 0.16);
                    vec2 domeUv = vec2((sUv.x - 0.5) * (1.4 + perspY * 0.85), perspY * 1.15);
                    float drift = p.r1.x * 0.028;
                    float n1 = sky_noise(domeUv * 1.9 + vec2(drift, drift * 0.22));
                    float n2 = sky_noise(domeUv * 4.1 - vec2(drift * 1.6, -drift * 0.35));
                    float cloud = smoothstep(0.54, 0.84, n1 * 0.68 + n2 * 0.32);
                    float cloudFade = (1.0 - smoothstep(0.36, 0.58, sUv.y)) * smoothstep(0.02, 0.14, sUv.y);
                    // Attenuate where PS2 sky already has bright clouds so we add wispy depth, not whiteout!
                    float clearMask = 1.0 - smoothstep(0.68, 0.90, maxC0);
                    vec3 cloudCol = mix(vec3(0.96, 0.98, 1.0), vec3(1.0, 0.82, 0.64), isSunset);
                    c = mix(c, cloudCol, cloud * cloudFade * clearMask * 0.24 * isDaySunset * skyStr);
                }

                // 4C-1. Soft atmospheric sun halo where bright solar sky regions exist
                float sunHot = smoothstep(0.76, 0.96, maxC0) * (1.0 - smoothstep(0.45, 0.72, sUv.y));
                vec3 sunCol = mix(vec3(1.0, 0.96, 0.84), vec3(1.0, 0.76, 0.42), isSunset);
                c += sunCol * sunHot * 0.14 * isDaySunset * skyStr;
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
                // Soft cinematic moonlight sky glow around bright moon patches on Night maps
                float moonHot = smoothstep(0.42, 0.78, maxC0) * isNightSky;
                c += vec3(0.58, 0.74, 1.0) * moonHot * 0.18 * skyStr;
            }
        } else if (isSky < 0.5 && here > 0.76 && isWhiteVoid < 0.5 && isSpaceSky < 0.5) {
            // 4D. Soft atmospheric horizon haze uniting distant arena rim seamlessly into sky horizon!
            float hazeT = smoothstep(0.78, 0.985, here) * (1.0 - smoothstep(0.58, 0.86, sUv.y));
            vec3 dayHaze = mix(vec3(0.56, 0.76, 0.96), vec3(0.95, 0.68, 0.52), smoothstep(0.06, 0.20, avg.r - avg.b));
            vec3 hazeCol = mix(dayHaze, vec3(0.11, 0.17, 0.30), nightFactor);
            c = mix(c, hazeCol, hazeT * 0.22 * skyStr);
        }
    }

    // 3. Dynamic Ki / Beam / Aura Lighting projected onto fighters & terrain (ZERO fake 2D circles/rings/arcs!)
    if (p.q.z > 0.0 && p.q.w > 0.5) {
        vec3 light = vec3(0.0);
        float totalEnergy = 0.0;
        int maxL = (presetLvl >= 2) ? 10 : 6;
        int n = min(int(p.q.w), maxL);
        for (int i = 0; i < 10; i++) {
            if (i >= n) break;
            vec4 a = p.L[i * 2];
            vec4 col = p.L[i * 2 + 1];
            float str = clamp(col.w / 40.0, 0.25, 1.0);
            totalEnergy += str * smoothstep(26.0, 95.0, a.z);
            vec2 d = (gs - a.xy) * vec2(p.h.w, 1.0);
            float d2 = dot(d, d);
            float reach = a.z * (2.6 + 0.55 * nightFactor) + 26.0;
            float fall = exp(-d2 / max(reach * reach, 1.0) * 2.05);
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

    // 4. Living Water (flat-plane ocean/lake mask: ripples, sky/Ki reflection, specular & shore foam)
    if (p.r0.z > 0.01 && isSky < 0.5 && here > 0.045 && sUv.y > 0.30) {
        float blueWater = smoothstep(0.10, 0.28, c0.b - c0.r) * smoothstep(0.02, 0.14, c0.b - c0.g * 0.85) *
                          smoothstep(0.18, 0.42, c0.b) * (1.0 - smoothstep(0.28, 0.56, c0.r));
        float tealWater = smoothstep(0.08, 0.24, c0.g - c0.r) * smoothstep(0.06, 0.20, c0.b - c0.r) *
                          (1.0 - smoothstep(0.24, 0.48, c0.r)) * smoothstep(0.22, 0.45, c0.g);
        float chromaMask = clamp(max(blueWater, tealWater * 0.80), 0.0, 1.0);
        if (chromaMask > 0.04) {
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

                vec3 kiWaterRefl = vec3(0.0);
                if (p.q.w > 0.5) {
                    vec4 la = p.L[0];
                    vec4 lc = p.L[1];
                    vec2 dw = (gs - la.xy) * vec2(p.h.w, 1.0);
                    float distW = sqrt(dot(dw, dw) + 1.0);
                    float rFall = exp(-distW / max(la.z * 3.0 + 48.0, 16.0));
                    kiWaterRefl = lc.rgb * rFall * 0.30 * clamp(lc.w / 32.0, 0.0, 1.0);
                }

                float fresnel = clamp(0.18 + (1.0 - smoothstep(0.28, 0.88, sUv.y)) * 0.45, 0.0, 0.65);
                vec3 skyRefl = mix(vec3(0.48, 0.76, 1.0), vec3(0.20, 0.32, 0.54), nightFactor);
                c = mix(c, c * 0.86 + skyRefl * 0.32, waterMask * fresnel * 0.40);
                c += wave * vec3(0.050, 0.082, 0.105) * waterMask;
                c += kiWaterRefl * (0.65 + 0.35 * max(wave, 0.0)) * waterMask;

                float glint = clamp(wave * 0.5 + 0.5, 0.0, 1.0);
                float g2 = glint * glint;
                float spec = smoothstep(0.75, 0.98, g2 * g2);
                vec3 specCol = mix(vec3(1.0, 0.97, 0.88), vec3(0.76, 0.88, 1.0), nightFactor);
                c += specCol * spec * 0.36 * waterMask;

                float shoreDiff = abs(here - dUp);
                float shore = smoothstep(0.0025, 0.012, shoreDiff) * (1.0 - smoothstep(0.018, 0.045, shoreDiff));
                float foamWave = 0.65 + 0.35 * sin(wp.x * 3.0 + t * 3.2);
                c = mix(c, mix(vec3(0.86, 0.96, 1.0), vec3(0.55, 0.68, 0.85), nightFactor), shore * foamWave * 0.46 * waterMask);
            }
        }
    }

    // 5. Pure Native-Effect Surgical HDR Bloom (100% anchored to actual rendered scene luminance — ZERO 2D overlays!)
    if (p.r1.y > 0.01) {
        float peak0 = max(c0.r, max(c0.g, c0.b));
        float sat0 = peak0 - min(c0.r, min(c0.g, c0.b));
        // Trigger on bright native energy/beams/auras/explosions or night emissives; never wash out normal daylight sky
        if ((peak0 > 0.62 && isSky < 0.5) || (peak0 > 0.86 && sat0 > 0.12)) {
            vec2 r1Off = p.o.yz * 0.28;
            vec2 r2Off = p.o.yz * 0.68;
            float thr = mix(0.70, 0.60, nightFactor);
            vec3 ring1 = (
                emissive_extract(textureLod(src, vUv + vec2( r1Off.x,  r1Off.y), 0.0).rgb, thr) +
                emissive_extract(textureLod(src, vUv + vec2(-r1Off.x,  r1Off.y), 0.0).rgb, thr) +
                emissive_extract(textureLod(src, vUv + vec2( r1Off.x, -r1Off.y), 0.0).rgb, thr) +
                emissive_extract(textureLod(src, vUv + vec2(-r1Off.x, -r1Off.y), 0.0).rgb, thr)
            ) * 0.25;
            vec3 bloomSum = ring1 * 0.65;
            if (presetLvl >= 2) {
                vec3 ring2 = (
                    emissive_extract(textureLod(src, vUv + vec2( r2Off.x, 0.0), 0.0).rgb, thr + 0.04) +
                    emissive_extract(textureLod(src, vUv + vec2(-r2Off.x, 0.0), 0.0).rgb, thr + 0.04) +
                    emissive_extract(textureLod(src, vUv + vec2(0.0,  r2Off.y), 0.0).rgb, thr + 0.04) +
                    emissive_extract(textureLod(src, vUv + vec2(0.0, -r2Off.y), 0.0).rgb, thr + 0.04)
                ) * 0.25;
                bloomSum += ring2 * 0.35;
            }
            float skyAtten = 1.0 - isSky * 0.55;
            c += min(bloomSum * (p.r1.y * 0.42 * skyAtten), vec3(0.32));
        }
    }

    // 6. Neutral Scene Cast Balance (gentle on night maps so blue-night ambiance stays authentic)
    if (p.q.y > 0.0) {
        float al = max(avgL, 0.02);
        float nightReduce = 1.0 - 0.55 * nightFactor;
        float k = p.q.y * nightReduce * (1.0 - smoothstep(0.55, 0.80, avgL)) *
                  (1.0 - smoothstep(0.60, 0.90, max(c.r, max(c.g, c.b))));
        vec3 corr = clamp(mix(vec3(1.0), vec3(al) / max(avg, vec3(0.02)), k), vec3(0.86), vec3(1.14));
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

    // 8. Subtle Contrast-Adaptive Micro-Sharpening (CAS) strictly on 3D geometry (zero ringing, zero HUD leak)
    if (casOn != 0 && isSky < 0.5 && presetLvl >= 2) {
        vec2 pxStep = 1.0 / texSz;
        vec3 nL = textureLod(src, vUv - vec2(pxStep.x, 0.0), 0.0).rgb;
        vec3 nR = textureLod(src, vUv + vec2(pxStep.x, 0.0), 0.0).rgb;
        vec3 nU = textureLod(src, vUv - vec2(0.0, pxStep.y), 0.0).rgb;
        vec3 nD = textureLod(src, vUv + vec2(0.0, pxStep.y), 0.0).rgb;
        vec3 avgN = (nL + nR + nU + nD) * 0.25;
        vec3 diff = clamp(c0 - avgN, vec3(-0.07), vec3(0.07));
        c += diff * 0.30;
    }

    outColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
