#pragma once

const float MinPerceptualRoughness = 0.045;

struct PbrSurface {
    vec3 BaseColor;
    float Metallic;
    float Roughness;
    float AmbientOcclusion;
    vec3 F0;
    vec3 Normal;
    vec3 WorldPosition;
    vec3 View;
    float NoV;
};

vec3 CalculateF0(vec3 InBaseColor, float InMetallic, float InSpecular) {
    return mix(vec3(0.08 * InSpecular), InBaseColor, InMetallic);
}

vec3 DirectionToViewer(vec3 InWorldPosition) {
    vec4 clip = u_ViewProjection * vec4(InWorldPosition, 1.0);
    vec2 ndc = clip.xy / clip.w;
    vec4 nearPoint = u_InverseViewProjection * vec4(ndc, 0.0, 1.0);
    vec4 farPoint = u_InverseViewProjection * vec4(ndc, 1.0, 1.0);
    vec3 toViewer = nearPoint.xyz / nearPoint.w - farPoint.xyz / farPoint.w;
    float lengthSquared = dot(toViewer, toViewer);
    return lengthSquared > 1e-12 ? toViewer * inversesqrt(lengthSquared) : normalize(u_CameraPosition.xyz - InWorldPosition);
}

PbrSurface EvaluateMaterial(vec3 InBaseColor, float InMetallic, float InRoughness, float InSpecular,
                            float InAmbientOcclusion, vec3 InNormal, vec3 InWorldPosition) {
    PbrSurface surface;
    surface.BaseColor = max(InBaseColor, vec3(0.0));
    surface.Metallic = clamp(InMetallic, 0.0, 1.0);
    surface.Roughness = clamp(InRoughness, MinPerceptualRoughness, 1.0);
    surface.AmbientOcclusion = clamp(InAmbientOcclusion, 0.0, 1.0);
    surface.F0 = CalculateF0(surface.BaseColor, surface.Metallic, clamp(InSpecular, 0.0, 1.0));
    surface.WorldPosition = InWorldPosition;
    surface.View = DirectionToViewer(InWorldPosition);

    float normalLengthSquared = dot(InNormal, InNormal);
    surface.Normal = normalLengthSquared > 1e-12 ? InNormal * inversesqrt(normalLengthSquared) : surface.View;
    surface.NoV = clamp(abs(dot(surface.Normal, surface.View)) + 1e-5, 0.0, 1.0);
    return surface;
}

vec3 PerturbNormal(vec3 InNormal, vec3 InWorldPosition, vec2 InUV, vec3 InTangentNormal) {
    vec3 normal = normalize(InNormal);
    vec3 positionDx = dFdx(InWorldPosition);
    vec3 positionDy = dFdy(InWorldPosition);
    vec2 uvDx = dFdx(InUV);
    vec2 uvDy = dFdy(InUV);

    vec3 dyPerp = cross(positionDy, normal);
    vec3 dxPerp = cross(normal, positionDx);
    float orientation = dot(normal, cross(positionDx, positionDy)) < 0.0 ? -1.0 : 1.0;
    vec3 tangent = (dyPerp * uvDx.x + dxPerp * uvDy.x) * orientation;
    vec3 bitangent = (dyPerp * uvDx.y + dxPerp * uvDy.y) * orientation;
    float frameScale = max(dot(tangent, tangent), dot(bitangent, bitangent));
    if (frameScale < 1e-30 || dot(InTangentNormal, InTangentNormal) < 1e-12) {
        return normal;
    }

    float inverseScale = inversesqrt(frameScale);
    return normalize(mat3(tangent * inverseScale, bitangent * inverseScale, normal) * InTangentNormal);
}
