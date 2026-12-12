#pragma once

// Expects the SceneBlock of Scene.glsl, u_ShadowMap and u_SpotShadowMap.

float SampleCascade(int InCascade, vec2 InUV, float InDepth) {
    float tapStep = u_ShadowParams.w;
    float lit = 0.0;
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            vec2 offset = (vec2(x, y) - 1.5) * tapStep;
            lit += texture(u_ShadowMap, vec4(InUV + offset, float(InCascade), InDepth));
        }
    }
    return lit / 16.0;
}

/** 1 where the sun reaches InWorldPosition, 0 where it is fully occluded. The cascades are ordered
 *  near to far, so the first one the point falls into is also the sharpest one covering it. */
float SunShadow(vec3 InWorldPosition, vec3 InNormal) {
    int cascadeCount = int(u_ShadowParams.z);
    // Keeping the whole filter kernel inside the cascade, rather than only its center, is what
    // stops the border from clamping its outermost taps.
    float border = 1.0 - 3.0 * u_ShadowParams.w;

    for (int cascade = 0; cascade < cascadeCount; cascade++) {
        vec3 offsetPosition = InWorldPosition + InNormal * (u_ShadowParams.y * u_CascadeTexelSizes[cascade]);
        vec4 shadowClip = u_ShadowMatrices[cascade] * vec4(offsetPosition, 1.0);
        vec3 projected = shadowClip.xyz / shadowClip.w;

        if (any(greaterThan(abs(projected.xy), vec2(border))) || projected.z < 0.0 || projected.z > 1.0) {
            continue;
        }
        return SampleCascade(cascade, projected.xy * 0.5 + 0.5, projected.z - u_ShadowParams.x);
    }
    return 1.0;
}

float RangeAttenuation(float InDistanceSquared, float InRadius) {
    float radius = max(InRadius, 1e-3);
    float window = clamp(1.0 - (InDistanceSquared * InDistanceSquared) / pow(radius, 4.0), 0.0, 1.0);
    return (window * window) / InDistanceSquared;
}

vec3 PointLighting(vec3 InWorldPosition, vec3 InNormal) {
    vec3 result = vec3(0.0);
    int count = int(u_PointLightCount);
    for (int i = 0; i < count; i++) {
        vec3 toLight = u_PointLightPositions[i].xyz - InWorldPosition;
        float distanceSquared = max(dot(toLight, toLight), 1e-4);
        float lambert = max(dot(InNormal, toLight * inversesqrt(distanceSquared)), 0.0);

        result += u_PointLightColors[i].rgb * lambert * RangeAttenuation(distanceSquared, u_PointLightPositions[i].w);
    }
    return result;
}

float SpotShadow(int InLight, vec3 InWorldPosition, vec3 InNormal) {
    vec4 params = u_SpotShadowParams[InLight];
    if (params.x < 0.0) {
        return 1.0;
    }
    int layer = int(params.x);
    float distanceToLight = distance(InWorldPosition, u_SpotLightPositions[InLight].xyz);
    vec4 shadowClip = u_SpotShadowMatrices[layer] * vec4(InWorldPosition + InNormal * (params.z * distanceToLight), 1.0);
    if (shadowClip.w <= 0.0) {
        return 1.0;
    }
    vec3 projected = shadowClip.xyz / shadowClip.w;
    if (any(greaterThan(abs(projected.xy), vec2(1.0))) || projected.z > 1.0) {
        return 1.0;
    }

    vec2 uv = projected.xy * 0.5 + 0.5;
    float lit = 0.0;
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            vec2 offset = (vec2(x, y) - 1.5) * params.w;
            lit += texture(u_SpotShadowMap, vec4(uv + offset, float(layer), projected.z - params.y));
        }
    }
    return lit / 16.0;
}

float SpotAttenuation(int InLight, vec3 InWorldPosition, vec3 InNormal, out vec3 OutToLight) {
    vec3 toLight = u_SpotLightPositions[InLight].xyz - InWorldPosition;
    float distanceSquared = max(dot(toLight, toLight), 1e-4);
    OutToLight = toLight * inversesqrt(distanceSquared);

    float cone = smoothstep(u_SpotLightDirections[InLight].w, u_SpotLightColors[InLight].a,
                            dot(-OutToLight, u_SpotLightDirections[InLight].xyz));
    if (cone <= 0.0) {
        return 0.0;
    }
    return cone * RangeAttenuation(distanceSquared, u_SpotLightPositions[InLight].w)
                * SpotShadow(InLight, InWorldPosition, InNormal);
}

vec3 SpotLighting(vec3 InWorldPosition, vec3 InNormal) {
    vec3 result = vec3(0.0);
    int count = int(u_SpotLightCount);
    for (int i = 0; i < count; i++) {
        vec3 toLight;
        float attenuation = SpotAttenuation(i, InWorldPosition, InNormal, toLight);
        result += u_SpotLightColors[i].rgb * max(dot(InNormal, toLight), 0.0) * attenuation;
    }
    return result;
}

vec3 SunLighting(vec3 InWorldPosition, vec3 InNormal) {
    float lambert = max(dot(InNormal, -u_SunDirection.xyz), 0.0);
    return u_SunColor.rgb * lambert * SunShadow(InWorldPosition, InNormal);
}

vec3 AmbientLighting(vec3 InNormal) {
    vec3 weights = InNormal * InNormal;
    return weights.x * (InNormal.x >= 0.0 ? u_AmbientCube[0].rgb : u_AmbientCube[1].rgb)
         + weights.y * (InNormal.y >= 0.0 ? u_AmbientCube[2].rgb : u_AmbientCube[3].rgb)
         + weights.z * (InNormal.z >= 0.0 ? u_AmbientCube[4].rgb : u_AmbientCube[5].rgb);
}

vec3 ShadeSurface(vec3 InBaseColor, vec3 InNormal, vec3 InWorldPosition) {
    vec3 normal = normalize(InNormal);
    vec3 light = SunLighting(InWorldPosition, normal) + PointLighting(InWorldPosition, normal)
               + SpotLighting(InWorldPosition, normal);
    return InBaseColor * (light + AmbientLighting(normal));
}
