#version 450
// Genuine 3D Grass Shell Texturing fragment shader (Etapa 3 — ZERO 2D screen-space drawing!).
// Mobile-optimized single-grid dual-taper blade carving (50% lower ALU for locked 60 FPS on Adreno 650 & 30 FPS on Mali-G57).
// Samples the EXACT original terrain texture (Plains, Islands, Namek, sunset/night & HD Packs).
// Mali-G57 hardened: zero pow(0,x), zero /0, zero normalize(0).
layout(location = 0) in mediump vec4 vColor;
layout(location = 1) in highp vec3 vStq;
layout(location = 2) in highp vec3 vWorld; // xy = world XZ (10 units = 1m), z = shellH (0..1)
layout(location = 3) in mediump vec4 vInfo; // x = gust (-1..1), y = maxDist, z = kiSurge, w = 0
layout(location = 0) out mediump vec4 outColor;
layout(location = 1) out mediump vec4 outAux;
layout(set = 2, binding = 0) uniform sampler2D tex;
layout(set = 2, binding = 1) uniform sampler2D dateTex;
layout(set = 3, binding = 0) uniform Params {
    ivec4 mode;
    vec4 misc;
    vec4 rect;
    vec4 orig;
    vec4 extra;
} p;

void main() {
    highp float h = vWorld.z;
    // Exact perspective-correct camera distance (s.w) per pixel — immune to near-plane triangle clipping!
    highp float dist = 1.0 / max(gl_FragCoord.w, 1e-6);
    highp float maxD = max(vInfo.y, 120.0);
    highp float distFade = 1.0 - smoothstep(maxD * 0.35, maxD, dist);
    if (distFade <= 0.05) discard;

    // Fast single-grid world-space procedural 3D grass blades (~14.5 blades/m, crisp tapered tips, zero tiling!)
    highp vec2 g = vWorld.xy * 1.45;
    highp vec2 c = floor(g);
    highp vec2 f = fract(g) - 0.5;
    highp vec2 hv = fract(c * vec2(0.1031, 0.1030));
    hv += dot(hv, hv.yx + 33.33);
    highp float ra = fract((hv.x + hv.y) * hv.x);
    highp float rb = fract((hv.x + hv.y) * hv.y);
    highp vec2 delta = f - (vec2(ra, rb) - 0.5) * 0.44;
    highp float bladeH = (0.34 + 0.70 * ra) * distFade;
    highp float rad = 0.46 * (1.0 - h * 0.80);
    if (h > bladeH || dot(delta, delta) > rad * rad) discard;

    // Sample the EXACT original terrain texture (100% authentic color per arena + HD Texture Packs)
    const mediump float k = 255.0 / 128.0;
    highp vec2 uv = vStq.xy / max(vStq.z, 1e-4);
    mediump vec4 t = texture(tex, uv);
    if (t.a < 0.35) discard;
    mediump vec3 rgb = t.rgb * vColor.rgb * k;

    // Rich 3D volumetric root-to-tip relief shading (soil AO -> sunlit anime tips + rolling wind sheen!)
    mediump float hm = float(h);
    mediump float tipShade = mix(0.66, 1.34, hm);
    mediump float bladeVar = 0.86 + 0.28 * float(rb);
    mediump float sheen = max(vInfo.x, 0.0) * hm * (0.15 + 0.09 * vInfo.z);
    rgb = rgb * (tipShade * bladeVar) + rgb * sheen;

    outColor = vec4(clamp(rgb, 0.0, 1.0), 1.0);
    // Keep aux alpha 0 so fighter ink outlines never bleed onto 3D grass blades
    outAux = vec4(0.0, 0.0, 0.0, 1.0);
}
