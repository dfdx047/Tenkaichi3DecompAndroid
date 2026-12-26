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
    vec4 r0;     // x: style (0=Orig,1=Kakarot,2=Sparking,3=Manga), y: nightRemaster, z: waterStr, w: skyboxStr
    vec4 r1;     // x: timeSec, y: bloomStr, z: skyStormAllow (1=allow, 0=disable), w: packed bitfield (env|preset|cas)
    vec4 pic;    // x: 512.0/sTW, y: 448.0/sTH, z: sTW, w: sTH (fixes 512x512 vs 1024x1024 target coordinates)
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
    // Unpack Remaster bitfield cleanly
    int wBits     = int(p.r1.w + 0.5);
    int envInt    = wBits & 255;
    int presetLvl = (wBits >> 8) & 3;
    int casOn     = (wBits >> 10) & 1;

    // Skip D32_FLOAT depth fetch completely when no depth-dependent effect is enabled!
    bool needDepth = (p.o.x > 0.0) || (p.o.w > 0.5) || (p.r0.w > 0.01) || (abs(p.r0.z) > 0.01) ||
                     (p.q.z > 0.0 && p.q.w > 0.5) || (casOn != 0 && presetLvl >= 2);
    float here = needDepth ? far_of(vUv) : 0.25;
    float isSky = needDepth ? step(0.9999, here) : 0.0;
    float ao = 1.0;

    // 1. Ultra-Fast Foreground Contact Shadows & Selective Depth SSAO (1 diagonal pair, foreground only — 50% less depth bandwidth!)
    if (p.o.x > 0.0) {
        float lum0 = dot(c0, kLum);
        if (isSky < 0.5 && here < 0.38 && lum0 < 0.80) {
            float scale = clamp(0.05 / max(here, 0.002), 0.35, 1.8);
            float invHere = 1.0 / max(here, 0.0005);
            vec2 off = vec2(0.32, 0.28) * p.o.yz * scale;
            float r1 = (here - far_of(vUv + off)) * invHere;
            float r2 = (here - far_of(vUv - off)) * invHere;
            float spread = max(abs(r1), abs(r2));
            float crease = (r1 + r2) * 0.5;
            float sym = crease / max(spread, 1e-5);
            float valid = 1.0 - smoothstep(0.06, 0.15, spread);
            float contact = 1.0 - smoothstep(0.008, 0.022, spread);
            float hit = smoothstep(0.0015, 0.012, crease) * valid;
            float occ = hit * max(smoothstep(0.65, 0.90, sym), contact);
            float rawOcc = clamp(occ * 1.15 + hit * contact * 0.35, 0.0, 1.0) * (1.0 - smoothstep(0.24, 0.38, here));
            ao = 1.0 - p.o.x * rawOcc;
            float glow = max(c0.r, max(c0.g, c0.b)) * 0.5 + lum0 * 0.5;
            ao = mix(ao, 1.0, smoothstep(0.58, 0.80, glow));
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

    vec3 avg = (p.q.y > 0.0 || p.r0.y > 0.01) ? texture(balanceTex, vec2(0.5)).rgb : vec3(0.5);
    float avgL = dot(avg, kLum);
    vec2 texSz = max(vec2(textureSize(src, 0)), vec2(1.0));
    vec2 picUv = max(p.pic.xy, vec2(0.01));
    vec2 sUv = clamp(vUv / picUv, 0.0, 1.0);
    vec2 gs = sUv * vec2(512.0, 448.0);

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

    // 2B. Etapa 4 — Artifact-Free Ultra-Light Skybox Remaster (0 extra texture taps, strictly cleared sky!)
    // Zero neighbor sampling, zero hard depth-cutoff fog bands -> 100% clean on all custom BT3/BT4/BTBR stages!
    if (p.r0.w > 0.01 && isSky > 0.5) {
        float skyStr = p.r0.w;
        float skyLum = dot(c0, kLum);
        float minC0 = min(c0.r, min(c0.g, c0.b));
        float maxC0 = max(c0.r, max(c0.g, c0.b));
        float isWhiteVoid = smoothstep(0.84, 0.94, minC0);
        float isSpaceSky = smoothstep(0.10, 0.035, skyLum) * (1.0 - smoothstep(0.09, 0.19, maxC0));
        float isNightSky = clamp(max(nightFactor, smoothstep(0.20, 0.09, skyLum) * (1.0 - isSpaceSky)), 0.0, 1.0);
        float isSunset = smoothstep(0.08, 0.22, c0.r - c0.b) * (1.0 - isNightSky);
        float isDaySunset = (1.0 - isWhiteVoid) * (1.0 - isSpaceSky) * (1.0 - isNightSky * 0.90);
        float notSunBillboard = 1.0 - smoothstep(0.70, 0.90, maxC0);

        if (isWhiteVoid < 0.85) {
            // Subtle zero-tap 16-bit sky debanding dither
            float dither = (sky_hash(floor(gl_FragCoord.xy)) - 0.5) * (1.0 / 255.0);
            c += dither;

            // Gentle upper-sky clouds strictly on blue/sunset daytime skies (never on dark/custom stages!)
            if (isDaySunset > 0.15 && sUv.y < 0.44 && notSunBillboard > 0.05) {
                float perspY = 1.0 / max(0.24 + (0.56 - sUv.y) * 1.4, 0.18);
                vec2 domeUv = vec2((sUv.x - 0.5) * (1.35 + perspY * 0.80), perspY * 1.1);
                float drift = p.r1.x * 0.022;
                float n1 = sky_noise(domeUv * 1.9 + vec2(drift, drift * 0.20));
                float n2 = sky_noise(domeUv * 4.0 - vec2(drift * 1.4, -drift * 0.30));
                float cloud = smoothstep(0.58, 0.86, n1 * 0.68 + n2 * 0.32);
                float cloudFade = (1.0 - smoothstep(0.28, 0.44, sUv.y)) * smoothstep(0.02, 0.12, sUv.y);
                vec3 cloudCol = mix(vec3(0.96, 0.98, 1.0), vec3(1.0, 0.86, 0.72), isSunset);
                c = mix(c, cloudCol, cloud * cloudFade * notSunBillboard * 0.12 * isDaySunset * skyStr);
            }

            // Crisp twinkling starfield strictly on pure dark Night & Outer Space skies
            float starSky = clamp(max(isSpaceSky, isNightSky * (1.0 - smoothstep(0.11, 0.20, skyLum))), 0.0, 1.0);
            if (starSky > 0.10 && sUv.y < 0.60) {
                vec2 starGrid = sUv * vec2(165.0, 92.0);
                vec2 sCell = floor(starGrid);
                vec2 sFrac = fract(starGrid) - 0.5;
                float sRnd = sky_hash(sCell);
                if (sRnd > 0.972) {
                    vec2 sOff = (vec2(sky_hash(sCell + 7.1), sky_hash(sCell + 19.3)) - 0.5) * 0.55;
                    float sDist = length(sFrac - sOff);
                    float starCore = 1.0 - smoothstep(0.06, 0.24, sDist);
                    float twinkle = 0.70 + 0.30 * sin(p.r1.x * (1.8 + sRnd * 3.0) + sRnd * 40.0);
                    vec3 starTint = mix(vec3(0.84, 0.92, 1.0), vec3(1.0, 0.95, 0.84), fract(sRnd * 37.0));
                    c += starTint * (starCore * twinkle * (0.48 + 0.42 * isSpaceSky) * starSky * skyStr);
                }
            }
        }
    }

    // 3. Localized Dynamic Ki / Beam Lighting (strict foreground proximity — ZERO sweeping light over distant mountains!)
    if (p.q.z > 0.0 && p.q.w > 0.5) {
        float fgMask = 1.0 - smoothstep(0.24, 0.44, here);
        if (isSky > 0.5 || fgMask > 0.01) {
            vec3 light = vec3(0.0);
            float totalEnergy = 0.0;
            int maxL = (presetLvl >= 2) ? 6 : 4;
            int n = min(int(p.q.w), maxL);
            for (int i = 0; i < 6; i++) {
                if (i >= n) break;
                vec4 a = p.L[i * 2];
                vec4 col = p.L[i * 2 + 1];
                float str = clamp(col.w / 48.0, 0.20, 0.90);
                totalEnergy += str * smoothstep(28.0, 95.0, a.z);
                if (isSky > 0.5) continue;
                vec2 d = (gs - a.xy) * vec2(p.h.w, 1.0);
                float d2 = dot(d, d);
                float reach = a.z * (1.8 + 0.45 * nightFactor) + 18.0;
                float r2 = max(reach * reach, 1.0);
                if (d2 > r2 * 2.6) continue;
                float fall = exp(-d2 / r2 * 2.25);
                float there = 1.0 - a.w;
                // Absolute depth difference (NEVER divided by far depth -> zero bleed onto distant mountains!)
                float dz = abs(here - there);
                float near = (1.0 - smoothstep(0.012, 0.055, dz)) * fgMask;
                light += col.rgb * fall * near * str;
            }
            float self = max(c.r, max(c.g, c.b));
            light *= 1.0 - smoothstep(0.72, 0.92, self) * 0.85;
            if (isSky > 0.5) {
                float stormAllow = clamp(p.r1.z, 0.0, 1.0);
                float skyDim = clamp(totalEnergy * p.q.z * 0.18 * stormAllow, 0.0, 0.36) * (1.0 - smoothstep(0.65, 0.92, self));
                c *= mix(vec3(1.0), vec3(0.48, 0.58, 0.82), skyDim);
            } else {
                float nightBoost = 1.0 + 0.95 * nightFactor;
                c += (c * 1.35 + 0.03) * light * (p.q.z * nightBoost);
            }
        }
    }

    // 4. Living Water (STRICTLY verified water stages: Islands/Kame House ocean or Namek emerald sea — ZERO white blotches on dry grass!)
    if (abs(p.r0.z) > 0.01 && isSky < 0.5 && here > 0.08 && sUv.y > 0.36) {
        float waterStr = abs(p.r0.z);
        float chromaMask;
        if (p.r0.z < 0.0) {
            // Planet Namek: emerald-green sea ONLY (strictly rejects Namek's cyan-blue grass!)
            chromaMask = smoothstep(0.06, 0.18, c0.g - c0.b) * smoothstep(0.14, 0.30, c0.g - c0.r) *
                         (1.0 - smoothstep(0.20, 0.36, c0.r)) * smoothstep(0.22, 0.42, c0.g);
        } else {
            // Islands / Kame House: deep ocean blue ONLY
            chromaMask = smoothstep(0.14, 0.32, c0.b - c0.r) * smoothstep(0.05, 0.18, c0.b - c0.g * 0.90) *
                         smoothstep(0.20, 0.44, c0.b) * (1.0 - smoothstep(0.22, 0.44, c0.r));
        }
        if (chromaMask > 0.08) {
            float dUp   = far_of(vUv + vec2(0.0, -p.o.z * 0.65));
            float dDown = far_of(vUv + vec2(0.0,  p.o.z * 0.65));
            float dL    = far_of(vUv + vec2(-p.o.y * 0.55, 0.0));
            float dR    = far_of(vUv + vec2( p.o.y * 0.55, 0.0));
            float invH = 1.0 / max(here, 0.005);
            float horizSlope = abs(dL - dR) * invH;
            float flatHoriz  = 1.0 - smoothstep(0.010, 0.032, horizSlope);
            float vertRecede = smoothstep(0.0012, 0.0065, (dUp - dDown) * invH) * step(here + 0.0003, dUp);
            float waterMask = chromaMask * flatHoriz * vertRecede * smoothstep(0.08, 0.16, here) * waterStr;
            if (waterMask > 0.03) {
                float t = p.r1.x;
                float persp = 1.0 / max(1.0 - here * 0.52, 0.30);
                vec2 wp = vec2(sUv.x * 16.0, (sUv.y - 0.24) * 20.0 * persp);
                float w1 = sin(wp.x * 1.13 + wp.y * 1.91 + t * 1.85);
                float w2 = sin(wp.x * -0.77 + wp.y * 2.63 - t * 1.45 + w1 * 0.65);
                float wave = w1 * 0.58 + w2 * 0.42;

                float fresnel = clamp(0.10 + (1.0 - smoothstep(0.36, 0.88, sUv.y)) * 0.24, 0.0, 0.34);
                vec3 skyRefl = mix(vec3(0.46, 0.74, 0.98), vec3(0.18, 0.30, 0.50), nightFactor);
                c = mix(c, c * 0.94 + skyRefl * 0.16, waterMask * fresnel * 0.28);
                c += wave * vec3(0.018, 0.028, 0.038) * waterMask;

                float spec = smoothstep(0.82, 0.99, wave);
                vec3 specCol = mix(vec3(1.0, 0.97, 0.90), vec3(0.74, 0.86, 1.0), nightFactor);
                c += specCol * spec * 0.11 * waterMask;
            }
        }
    }

    // 5. Pure Native-Effect Surgical HDR Bloom (strictly saturated emissive Ki/SSJ energy — skips white floors/walls!)
    if (p.r1.y > 0.01) {
        float peak0 = max(c0.r, max(c0.g, c0.b));
        float sat0 = peak0 - min(c0.r, min(c0.g, c0.b));
        if (peak0 > 0.82 && sat0 > 0.14 && isSky < 0.5) {
            vec2 r1Off = p.o.yz * 0.36;
            float thr = mix(0.78, 0.66, nightFactor);
            vec3 bloomSum = (
                emissive_extract(textureLod(src, vUv + vec2( r1Off.x,  r1Off.y), 0.0).rgb, thr) +
                emissive_extract(textureLod(src, vUv + vec2(-r1Off.x,  r1Off.y), 0.0).rgb, thr) +
                emissive_extract(textureLod(src, vUv + vec2( r1Off.x, -r1Off.y), 0.0).rgb, thr) +
                emissive_extract(textureLod(src, vUv + vec2(-r1Off.x, -r1Off.y), 0.0).rgb, thr)
            ) * 0.25;
            c += min(bloomSum * (p.r1.y * 0.34), vec3(0.24));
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

        // Soft filmic highlight shoulder rolloff (preserves clean detail in bright energy & hair; zero blotchy terrain banding!)
        float peak = max(c.r, max(c.g, c.b));
        if (peak > 0.88) {
            float softPeak = 0.88 + (peak - 0.88) / (1.0 + (peak - 0.88) * 1.65);
            c *= softPeak / max(peak, 1e-4);
        }
        c = mix(a, clamp(c, 0.0, 1.0), p.g.w);
    }

    // 8. Fast 2-tap Diagonal Micro-Sharpening (CAS) strictly on foreground 3D fighters (here < 0.36, zero ringing)
    if (casOn != 0 && isSky < 0.5 && here < 0.36 && presetLvl >= 2) {
        vec2 pxStep = 1.0 / texSz;
        vec3 nA = textureLod(src, vUv - pxStep, 0.0).rgb;
        vec3 nB = textureLod(src, vUv + pxStep, 0.0).rgb;
        vec3 avgN = (nA + nB) * 0.5;
        vec3 diff = clamp(c0 - avgN, vec3(-0.06), vec3(0.06));
        c += diff * 0.26;
    }

    outColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
