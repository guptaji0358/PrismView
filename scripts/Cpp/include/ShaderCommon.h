#pragma once

// GLSL snippets shared by more than one shader. Each is inserted after #version.
#define PV_GLSL_VERSION "#version 330 core\n"

// Minimal AgX (Blender's default view transform), after Benjamin Wrensch's fit.
// Takes linear scene colour and returns a display-encoded colour.
#define PV_GLSL_AGX R"(
vec3 agxTonemap(vec3 color) {
    const mat3 inset = mat3(
        0.842479062253094, 0.0423282422610123, 0.0423756549057051,
        0.0784335999999992, 0.878468636469772, 0.0784336,
        0.0792237451477643, 0.0791661274605434, 0.879142973793104);
    const mat3 outset = mat3(
        1.19687900512017, -0.0528968517574562, -0.0529716355144438,
        -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
        -0.0990297440797205, -0.0989611768448433, 1.15107367264116);
    const float minEv = -12.47393;
    const float maxEv = 4.026069;
    vec3 v = inset * max(color, vec3(0.0));
    v = clamp(log2(max(v, vec3(1e-10))), minEv, maxEv);
    v = (v - minEv) / (maxEv - minEv);
    vec3 v2 = v * v;
    vec3 v4 = v2 * v2;
    v = 15.5 * v4 * v2 - 40.14 * v4 * v + 31.96 * v4 - 6.868 * v2 * v
      + 0.4298 * v2 + 0.1191 * v - 0.00232;
    return clamp(outset * v, 0.0, 1.0);
}
)"

// Direction <-> equirectangular texture coordinate.
#define PV_GLSL_EQUIRECT R"(
vec2 dirToEquirectUv(vec3 d, float rotRad) {
    float phi = atan(d.z, d.x) + rotRad;
    float theta = asin(clamp(d.y, -1.0, 1.0));
    return vec2(phi * 0.15915494 + 0.5, 0.5 - theta * 0.31830989);
}
)"
