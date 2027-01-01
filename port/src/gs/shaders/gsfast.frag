// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

#version 450
// Specialized FP16 (mediump) fast-path fragment shader for 3D modulated textured draws
// without discard, frag-depth, sprite grid snapping, FBA, or >0x80 pre-multiply.
// Keeps highp strictly for perspective UV division; runs all color/alpha math in FP16.
layout(location = 0) in mediump vec4 vColor;
layout(location = 1) in highp vec3 vStq;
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
    const mediump float k = 255.0 / 128.0;
    highp vec2 uv = vStq.xy / vStq.z;
    mediump vec4 t = texture(tex, uv);
    mediump vec3 rgb = t.rgb * vColor.rgb * k;
    mediump float a = vColor.a * k;
    if (p.mode.z != 0) a = (t.a * k) * a;
    outColor = vec4(clamp(rgb, 0.0, 1.0), clamp(a, 0.0, 1.0));
    outAux = vec4(clamp(a * (128.0 / 255.0), 0.0, 1.0), 0.0, 0.0, 1.0);
}
