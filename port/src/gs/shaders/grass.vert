#version 450
// Genuine 3D Grass Shell Texturing vertex shader (Etapa 3 — ZERO 2D screen-space drawing!).
// Verified live VU4 stage coordinate convention on RP5: 10.0 stage units = 1.0 meter, UP = -Y!
// Extrudes flat upward-facing stage terrain triangles in real 3D world space using hardware instancing (gl_InstanceIndex),
// with organic multi-wave 3D wind displacement (proportional to height^2) and combat Ki wind surge.
layout(location = 0) in vec4 inPos;
layout(location = 1) in vec4 inColor; // 0..255 as floats
layout(location = 2) in vec4 inSt;
layout(location = 0) out mediump vec4 vColor;
layout(location = 1) out highp vec3 vStq;
layout(location = 2) out highp vec3 vWorld; // xy = world XZ (10 units = 1m), z = shell height (0..1)
layout(location = 3) out mediump vec4 vInfo; // x = wind gust wave (-1..1), y = maxDist, z = kiSurge, w = 0
layout(set = 1, binding = 0) uniform U {
    mat4 boneA, boneB;
    vec4 pivotA, pivotB;
    mat4 screen;         // VU memory 0..3 (real 3D MVP, automatically interpolated by Zero-FG!)
    vec4 light;
    vec4 color0;         // x: numLayers (3 or 5), y: bladeHeight (2.4..3.2 = 24..32cm), z: windTimeSec, w: windStrength
    vec4 color1;         // x: windDirX, y: windDirZ, z: combatKiSurge, w: maxDist (450..680 = 45..68m)
    vec4 misc;           // x, y: XYOFFSET in pixels, z: depth maximum
    vec4 light2;
    vec4 target;         // x: GS pixels per texel of the target
} u;
void main() {
    float layers = max(u.color0.x, 1.0);
    float h = clamp((float(gl_InstanceIndex) + 1.0) / layers, 0.05, 1.0);
    vec3 p = inPos.xyz;
    float t = u.color0.z;
    float wStr = u.color0.w;
    float kiSurge = u.color1.z;

    // Organic world-space wind gust waves (10 units = 1 meter; ~12m rolling gusts sweeping across the 3D field!)
    float ph1 = p.x * 0.052 + p.z * 0.036 + t * 2.35;
    float ph2 = p.x * 0.125 - p.z * 0.105 + t * 3.75;
    float gust = sin(ph1) * 0.65 + cos(ph2) * 0.35;
    float bend = (h * h) * (0.55 + 1.25 * wStr + 1.55 * kiSurge);
    vec2 wDir = u.color1.xy;
    p.x += (wDir.x * (0.52 + 0.55 * gust) + sin(ph2) * 0.30) * bend;
    p.z += (wDir.y * (0.52 + 0.55 * gust) + cos(ph1) * 0.30) * bend;
    // Genuine 3D vertical extrusion UPWARD along world -Y (24..32 cm ankle-high anime grass!)
    p.y -= h * u.color0.y;

    vec4 s = u.screen * vec4(p, 1.0);
    float tx = u.target.x > 0.0 ? 512.0 * u.target.x : 512.0;
    gl_Position = vec4((s.x - u.misc.x * s.w) / tx - s.w,
                       s.w - (s.y - u.misc.y * s.w) / tx,
                       s.z / max(abs(u.misc.z), 1.0),
                       s.w);
    if (s.w > 0.0 && u.misc.z > 0.0) {
        gl_Position.z = (floor(s.z / s.w) + 0.5) / u.misc.z * s.w;
    }
    vColor = clamp(floor(inColor), 0.0, 255.0) / 255.0;
    vStq = vec3(inSt.xy, 1.0);
    vWorld = vec3(inPos.x, inPos.z, h);
    vInfo = vec4(gust, max(u.color1.w, 120.0), kiSurge, 0.0);
}
