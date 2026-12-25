#version 450
// DragonRage Complete Remaster Pre-HUD Pass (Fases 2, 3 & 4 — gs_draw.c grade_add, native effect 6).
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
    vec4 r0;     // x: style (0=Orig,1=Kakarot,2=Sparking,3=Manga), y: nightRemaster, z: waterStr, w: windStr*dir
    vec4 r1;     // x: timeSec, y: bloomStr, z: vfxStr, w: packed bitfield (env|preset|cas|tier|destruct|decay)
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

    // Unpack Remaster bitfield cleanly (19-bit exact in fp32 mantissa)
    int wBits      = int(p.r1.w + 0.5);
    int envInt     = wBits & 255;
    int presetLvl  = (wBits >> 8) & 3;
    int casOn      = (wBits >> 10) & 1;
    int burstTier  = (wBits >> 11) & 3;
    int destructOn = (wBits >> 13) & 1;
    float burstDec = float((wBits >> 14) & 31) / 31.0;

    // 1. Ultra-Fast Contact Shadows & Selective Depth SSAO (2 pairs Leve / 3 pairs Ultra — zero 60fps regression!)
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

    // 2. Dedicated Night Map Detection (auto from scene average + stage night bit; zero effect on day maps)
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

    // 3. Dynamic Ki / Beam / Aura Lighting + Fase 4 Emissive HDR Bloom Halo + Evolved VFX & Explosions
    float totalEnergy = 0.0;
    vec3 emissiveHalo = vec3(0.0);
    if (p.q.z > 0.0 && p.q.w > 0.5) {
        vec3 light = vec3(0.0);
        int maxL = (presetLvl >= 2) ? 10 : 6;
        int n = min(int(p.q.w), maxL);
        for (int i = 0; i < 10; i++) {
            if (i >= n) break;
            vec4 a = p.L[i * 2];
            vec4 col = p.L[i * 2 + 1];
            float str = clamp(col.w / 40.0, 0.25, 1.0);
            totalEnergy += str * smoothstep(24.0, 90.0, a.z);
            vec2 d = (gs - a.xy) * vec2(p.h.w, 1.0);
            float d2 = dot(d, d);
            float reach = a.z * (2.6 + 0.55 * nightFactor) + 26.0;
            float fall = exp(-d2 / max(reach * reach, 1.0) * 2.05);
            float there = 1.0 - a.w;
            float dz = abs(here - there) / max(there, 0.002);
            float near = 1.0 - smoothstep(0.08, 0.48, dz);
            light += col.rgb * fall * near * str;

            // Fase 4: Surgical Emissive Energy Halo Bloom (dual-lobe tight incandescent core + soft colored halo)
            if (p.r1.y > 0.01 && col.w > 12.0) {
                float rCore = max(a.z * 0.95 + 10.0, 12.0);
                float rHalo = max(a.z * 2.25 + 24.0, 26.0);
                float coreG = exp(-d2 / (rCore * rCore) * 2.4);
                float wideG = exp(-d2 / (rHalo * rHalo) * 1.9);
                emissiveHalo += (col.rgb * wideG * 0.22 + (col.rgb * 0.7 + vec3(0.35)) * coreG * 0.28) * str;
            }
        }
        float self = max(c.r, max(c.g, c.b));
        light *= 1.0 - smoothstep(0.75, 0.95, self) * 0.8;
        if (isSky > 0.5) {
            float skyDim = clamp(totalEnergy * p.q.z * 0.28, 0.0, 0.56) * (1.0 - smoothstep(0.65, 0.92, self));
            c *= mix(vec3(1.0), vec3(0.40, 0.52, 0.78), skyDim);
            light = vec3(0.0);
        }
        float nightBoost = 1.0 + 0.75 * nightFactor;
        c += (c * 1.85 + 0.055) * light * (p.q.z * nightBoost);

        // Apply surgical emissive halo (clamped cleanly so fighter silhouettes stay crisp during close-up beams!)
        if (p.r1.y > 0.01) {
            float skyMask = 1.0 - isSky * 0.45;
            vec3 cappedHalo = min(emissiveHalo * (p.r1.y * skyMask * (1.0 + 0.35 * nightFactor)), vec3(0.42));
            c += cappedHalo;
        }

        // Fase 4A: Evolved Auras & Beams (SSJ2/3 lightning arcs, shockwave rings, floating pebbles, edge speedlines)
        if (p.r1.z > 0.01) {
            float t = p.r1.x;
            vec4 pa = p.L[0];
            vec4 pc = p.L[1];
            float pStr = clamp(pc.w / 32.0, 0.0, 1.0) * p.r1.z;
            vec2 dp = (gs - pa.xy) * vec2(p.h.w, 1.0);
            float distP = sqrt(dot(dp, dp) + 1.0);

            // 1) Expanding anime shockwave ring on intense charge / Blast 2 / Ultimate
            if (pa.z > 24.0 && pStr > 0.25) {
                float ringPhase = fract(t * 2.1);
                float ringR = (pa.z * 0.8 + 16.0) + ringPhase * (pa.z * 2.2 + 48.0);
                float ringW = max(pa.z * 0.14, 4.5);
                float ring = smoothstep(ringW, 0.0, abs(distP - ringR)) * (1.0 - ringPhase) * pStr;
                c += (pc.rgb * 0.85 + vec3(0.25)) * ring * 0.42;
            }

            // 2) SSJ2/3 Crackling Electric Lightning Arcs around intense aura/energy bursts
            if (pc.w > 18.0 && distP < (pa.z * 1.85 + 42.0)) {
                float ang = atan(dp.y, dp.x + 1e-4);
                float boltFreq = sin(ang * 7.0 + floor(t * 16.0) * 2.3) + cos(ang * 13.0 - floor(t * 20.0) * 3.1) * 0.5;
                float boltR = pa.z * 0.72 + 14.0 + boltFreq * 11.0;
                float arc = smoothstep(2.6, 0.0, abs(distP - boltR)) * smoothstep(0.35, 0.95, abs(sin(ang * 3.0 + floor(t * 14.0))));
                vec3 arcCol = mix(vec3(0.72, 0.94, 1.0), vec3(1.0, 0.98, 0.78), clamp(pc.r - pc.b + 0.5, 0.0, 1.0));
                c += arcCol * arc * pStr * 0.72;
            }

            // 3) Subtle floating ground pebbles rising near base of strong aura charge
            if (pc.w > 16.0 && isSky < 0.5 && distP < (pa.z * 2.1 + 55.0) && dp.y > -12.0) {
                vec2 pebUv = vec2(dp.x * 0.065, dp.y * 0.065 + t * 2.8);
                vec2 pCell = floor(pebUv);
                vec2 pF = fract(pebUv);
                float pr = fract(sin(dot(pCell, vec2(91.7, 217.3))) * 19432.7);
                if (pr > 0.82) {
                    float pm = smoothstep(0.16, 0.04, length(pF - vec2(0.5))) * (1.0 - smoothstep(pa.z, pa.z * 2.1 + 50.0, distP));
                    c = mix(c, vec3(0.42, 0.38, 0.34), pm * pStr * 0.65);
                }
            }

            // 4) Delicate edge speedlines ONLY during massive bursts (soft periphery fade — zero banding stripes!)
            if (totalEnergy > 1.35) {
                vec2 ec = sUv - vec2(0.5);
                float eRad = length(ec);
                float eAng = atan(ec.y, ec.x + 1e-4);
                float rays = smoothstep(0.86, 0.99, abs(sin(eAng * 26.0 + floor(t * 18.0) * 1.7)));
                float edgeMask = smoothstep(0.48, 0.72, eRad) * clamp((totalEnergy - 1.35) * 0.65, 0.0, 1.0);
                c = mix(c, vec3(0.95, 0.98, 1.0), rays * edgeMask * 0.12 * p.r1.z);
            }
        }
    }

    // 3A-Destruct. Fase 4B: Enhanced Destruction & Varied 3-Tier Explosions (dust plumes, rock debris, crater scorch)
    if (destructOn != 0 && burstDec > 0.02 && burstTier > 0 && p.q.w > 0.5) {
        float t = p.r1.x;
        vec4 ba = p.L[0];
        vec4 bc = p.L[1];
        vec2 db = (gs - ba.xy) * vec2(p.h.w, 1.0);
        float distB = sqrt(dot(db, db) + 1.0);
        float tierScale = (burstTier == 3) ? 1.65 : ((burstTier == 2) ? 1.15 : 0.72);
        float expR = (ba.z * 1.2 + 34.0) * tierScale * (1.45 - burstDec * 0.55);

        // Expanding dust & smoke plume ring (Tier 2 & Tier 3)
        if (burstTier >= 2 && distB < expR * 1.35) {
            float angB = atan(db.y, db.x + 1e-4);
            float billow = 0.78 + 0.22 * sin(angB * 8.0 + t * 5.0) * cos(distB * 0.08 - t * 6.0);
            float ringMask = smoothstep(expR * 1.25, expR * 0.45, distB) * smoothstep(expR * 0.15, expR * 0.55, distB);
            vec3 dustCol = (burstTier == 3) ? mix(vec3(0.55, 0.44, 0.36), vec3(1.0, 0.52, 0.18), burstDec * 0.55)
                                            : vec3(0.62, 0.56, 0.48);
            c = mix(c, dustCol, ringMask * billow * burstDec * 0.28 * (1.0 - isSky * 0.4));

            // Subtle radial debris wisps (smooth, zero hard stripes on close-up supers)
            float streakAng = smoothstep(0.90, 0.995, abs(sin(angB * 15.0 + float(burstTier) * 3.1)));
            float streakRad = smoothstep(expR * 1.25, expR * 0.80, distB) * smoothstep(expR * 0.45, expR * 0.75, distB);
            c = mix(c, vec3(0.32, 0.28, 0.24), streakAng * streakRad * burstDec * 0.12);
        }

        // Temporary ground crater scorch shadow under heavy Blast 2 / Ultimate impact (strictly on terrain)
        if (burstTier >= 2 && isSky < 0.5 && distB < expR * 0.65) {
            float crater = smoothstep(expR * 0.65, expR * 0.12, distB) * burstDec;
            float scorch = (burstTier == 3) ? 0.32 : 0.18;
            c *= (1.0 - crater * scorch);
        }
        // Extra outer shock dome on Tier 3 Ultimate
        if (burstTier == 3) {
            float domeR = expR * (1.15 - burstDec * 0.45);
            float dome = smoothstep(9.0, 0.0, abs(distB - domeR)) * burstDec;
            c += (bc.rgb * 0.8 + vec3(0.3)) * dome * 0.48;
        }
    }

    // 3B. Fase 3: Living Water (flat-plane ocean/lake mask: zero false positives on Namek blue grass!)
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

                float ringBoost = 0.0;
                vec3 kiWaterRefl = vec3(0.0);
                if (p.q.w > 0.5) {
                    vec4 la = p.L[0];
                    vec4 lc = p.L[1];
                    vec2 dw = (gs - la.xy) * vec2(p.h.w, 1.0);
                    float distW = sqrt(dot(dw, dw) + 1.0);
                    float rFall = exp(-distW / max(la.z * 3.0 + 48.0, 16.0));
                    ringBoost = sin(distW * 0.22 - t * 11.0) * rFall * clamp(lc.w / 32.0, 0.0, 1.0);
                    kiWaterRefl = lc.rgb * rFall * 0.32 * clamp(lc.w / 32.0, 0.0, 1.0);
                }

                float fresnel = clamp(0.18 + (1.0 - smoothstep(0.28, 0.88, sUv.y)) * 0.45, 0.0, 0.65);
                vec3 skyRefl = mix(vec3(0.48, 0.76, 1.0), vec3(0.20, 0.32, 0.54), nightFactor);
                c = mix(c, c * 0.86 + skyRefl * 0.32, waterMask * fresnel * 0.40);
                c += (wave + ringBoost * 0.65) * vec3(0.050, 0.082, 0.105) * waterMask;
                c += kiWaterRefl * (0.65 + 0.35 * max(wave, 0.0)) * waterMask;

                float glint = clamp(wave * 0.5 + 0.5 + ringBoost * 0.25, 0.0, 1.0);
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

    // 3C. Fase 3: Organic Gusting Wind (intermittent streaks + arena-themed particles)
    float gustMag = abs(p.r0.w);
    if (gustMag > 0.015) {
        float t = p.r1.x;
        float dir = (p.r0.w >= 0.0) ? 1.0 : -1.0;
        vec2 cDist = (sUv - vec2(0.5, 0.52)) * vec2(1.15, 1.0);
        float edgeKeep = clamp(0.32 + smoothstep(0.16, 0.56, length(cDist)) * 0.68, 0.0, 1.0);

        float sx = sUv.x * 5.2 - dir * t * 3.4;
        float sy1 = fract(sUv.y * 4.2 + sin(sx * 0.85) * 0.14);
        float ribbon1 = smoothstep(0.026, 0.0, abs(sy1 - 0.5)) * smoothstep(0.15, 0.85, sin(sx * 0.9 + sUv.y * 5.0));
        float sx2 = sUv.x * 3.8 - dir * t * 2.5 + 2.3;
        float sy2 = fract(sUv.y * 2.8 + cos(sx2 * 0.7) * 0.16 + 0.37);
        float ribbon2 = smoothstep(0.024, 0.0, abs(sy2 - 0.5)) * smoothstep(0.25, 0.90, sin(sx2 * 1.1));
        float streaks = clamp(ribbon1 * 0.68 + ribbon2 * 0.58, 0.0, 1.0) * gustMag * edgeKeep;
        vec3 streakCol = mix(vec3(0.94, 0.98, 1.0), vec3(0.55, 0.70, 0.95), nightFactor);
        c = mix(c, streakCol, streaks * 0.18);

        vec2 pGrid = vec2(sUv.x * 16.0 - dir * t * 3.8, sUv.y * 10.0 + sin(sUv.x * 5.0 + t * 2.1) * 0.60);
        vec2 cell = floor(pGrid);
        vec2 fuv = fract(pGrid);
        float rnd = fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
        float rnd2 = fract(sin(dot(cell, vec2(269.5, 183.3))) * 24634.6345);
        if (rnd > 0.76) {
            vec2 pPos = vec2(0.2 + 0.6 * rnd2, 0.2 + 0.6 * fract(rnd * 17.3));
            vec2 dp = (fuv - pPos) * vec2(1.0, 1.8);
            float mote = smoothstep(0.15, 0.03, length(dp)) * gustMag * edgeKeep * (1.0 - isSky * 0.55);
            vec3 moteCol = vec3(0.84, 0.78, 0.62);
            if ((envInt & 16) != 0)      moteCol = vec3(1.0, 0.45, 0.12);
            else if ((envInt & 32) != 0) moteCol = vec3(0.95, 0.98, 1.0);
            else if ((envInt & 64) != 0) moteCol = vec3(0.58, 0.85, 0.40);
            c = mix(c, moteCol, mote * 0.58);
        }
    }

    // 3D. Fase 4C: Surgical Emissive-Only Local Micro-Bloom (early-skipped on non-emissive pixels!)
    if (p.r1.y > 0.01) {
        float peak0 = max(c0.r, max(c0.g, c0.b));
        if ((peak0 > 0.70 && isSky < 0.5) || peak0 > 0.90) {
            vec2 bOff = p.o.yz * 0.36;
            vec3 s1 = textureLod(src, vUv + vec2( bOff.x,  bOff.y), 0.0).rgb;
            vec3 s2 = textureLod(src, vUv + vec2(-bOff.x,  bOff.y), 0.0).rgb;
            vec3 s3 = textureLod(src, vUv + vec2( bOff.x, -bOff.y), 0.0).rgb;
            vec3 s4 = textureLod(src, vUv + vec2(-bOff.x, -bOff.y), 0.0).rgb;
            vec3 bAvg = (max(s1 - vec3(0.74), vec3(0.0)) + max(s2 - vec3(0.74), vec3(0.0)) +
                         max(s3 - vec3(0.74), vec3(0.0)) + max(s4 - vec3(0.74), vec3(0.0))) * 0.25;
            c += bAvg * (p.r1.y * 0.65);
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

        if (p.r0.x > 2.5 && isSky < 0.5) {
            float ml = clamp(dot(c, kLum), 0.0, 1.0);
            float banded = floor(ml * 5.0 + 0.5) / 5.0;
            float bandMask = smoothstep(0.10, 0.22, ml) * (1.0 - smoothstep(0.70, 0.85, ml)) * (1.0 - warm * 0.55);
            float scaleL = mix(1.0, (banded + 0.02) / max(ml + 0.02, 0.02), 0.22 * bandMask);
            c *= scaleL;
        }

        // Soft filmic highlight shoulder rolloff (prevents plastic/chalky white clipping)
        float peak = max(c.r, max(c.g, c.b));
        if (peak > 0.88) {
            float softPeak = 0.88 + (peak - 0.88) / (1.0 + (peak - 0.88) * 1.65);
            c *= softPeak / max(peak, 1e-4);
        }
        c = mix(a, clamp(c, 0.0, 1.0), p.g.w);
    }

    // 6. Subtle Contrast-Adaptive Micro-Sharpening (CAS) strictly on 3D geometry (zero ringing, zero HUD leak)
    if (casOn != 0 && isSky < 0.5 && presetLvl >= 2) {
        vec2 pxStep = 1.0 / texSz;
        vec3 nL = textureLod(src, vUv - vec2(pxStep.x, 0.0), 0.0).rgb;
        vec3 nR = textureLod(src, vUv + vec2(pxStep.x, 0.0), 0.0).rgb;
        vec3 nU = textureLod(src, vUv - vec2(0.0, pxStep.y), 0.0).rgb;
        vec3 nD = textureLod(src, vUv + vec2(0.0, pxStep.y), 0.0).rgb;
        vec3 avgN = (nL + nR + nU + nD) * 0.25;
        vec3 diff = clamp(c0 - avgN, vec3(-0.08), vec3(0.08));
        c += diff * 0.34;
    }

    outColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
