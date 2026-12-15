// Emitted once per stage by ShaderGraph declarations, so no #pragma once.

float sg_Hash(vec2 InCell) {
    vec3 p = fract(vec3(InCell.xyx) * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

vec2 sg_Hash2(vec2 InCell) {
    vec3 p = fract(vec3(InCell.xyx) * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yzx + 33.33);
    return fract((p.xx + p.yz) * p.zy);
}

float sg_ValueNoise(vec2 InPosition) {
    vec2 cell = floor(InPosition);
    vec2 f = fract(InPosition);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(sg_Hash(cell), sg_Hash(cell + vec2(1.0, 0.0)), u.x),
               mix(sg_Hash(cell + vec2(0.0, 1.0)), sg_Hash(cell + vec2(1.0, 1.0)), u.x), u.y);
}

float sg_GradientDot(vec2 InCell, vec2 InFraction, vec2 InCorner) {
    return dot(sg_Hash2(InCell + InCorner) * 2.0 - 1.0, InFraction - InCorner);
}

float sg_GradientNoise(vec2 InPosition) {
    vec2 cell = floor(InPosition);
    vec2 f = fract(InPosition);
    vec2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    float bottom = mix(sg_GradientDot(cell, f, vec2(0.0, 0.0)), sg_GradientDot(cell, f, vec2(1.0, 0.0)), u.x);
    float top = mix(sg_GradientDot(cell, f, vec2(0.0, 1.0)), sg_GradientDot(cell, f, vec2(1.0, 1.0)), u.x);
    return clamp(mix(bottom, top, u.y) * 0.7071 + 0.5, 0.0, 1.0);
}

float sg_VoronoiNoise(vec2 InPosition) {
    vec2 cell = floor(InPosition);
    vec2 f = fract(InPosition);
    float nearest = 8.0;
    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            vec2 corner = vec2(float(x), float(y));
            vec2 offset = corner + sg_Hash2(cell + corner) - f;
            nearest = min(nearest, dot(offset, offset));
        }
    }
    return sqrt(nearest);
}
