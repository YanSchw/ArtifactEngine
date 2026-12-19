#pragma once

#include "/Shaders/Common/Lighting.glsl"
#include "/Shaders/PBR/BRDF.glsl"
#include "/Shaders/PBR/Material.glsl"

const float LightIntensityToIrradiance = PI;

vec3 CalculateDirectLighting(PbrSurface InSurface, vec3 InToLight, vec3 InLightColor) {
    float NoL = dot(InSurface.Normal, InToLight);
    if (NoL <= 0.0) {
        return vec3(0.0);
    }

    vec3 halfSum = InToLight + InSurface.View;
    float halfLengthSquared = dot(halfSum, halfSum);
    vec3 H = halfLengthSquared > 1e-12 ? halfSum * inversesqrt(halfLengthSquared) : InSurface.Normal;
    float NoH = max(dot(InSurface.Normal, H), 0.0);
    float VoH = max(dot(InSurface.View, H), 0.0);

    vec3 F = FresnelSchlick(VoH, InSurface.F0);
    vec3 diffuse = CalculateDiffuseBRDF(InSurface.BaseColor, F, InSurface.Metallic);
    vec3 specular = CalculateSpecularBRDF(NoL, InSurface.NoV, NoH, F, InSurface.Roughness);
    return (diffuse + specular) * InLightColor * (LightIntensityToIrradiance * NoL);
}

vec3 CalculateDirectionalLight(PbrSurface InSurface) {
    vec3 light = CalculateDirectLighting(InSurface, normalize(-u_SunDirection.xyz), u_SunColor.rgb);
    if (all(lessThanEqual(light, vec3(0.0)))) {
        return light;
    }
    return light * SunShadow(InSurface.WorldPosition, InSurface.Normal);
}

vec3 CalculatePointLights(PbrSurface InSurface) {
    vec3 result = vec3(0.0);
    int count = int(u_PointLightCount);
    for (int i = 0; i < count; i++) {
        vec3 toLight = u_PointLightPositions[i].xyz - InSurface.WorldPosition;
        float distanceSquared = max(dot(toLight, toLight), 1e-4);
        float attenuation = RangeAttenuation(distanceSquared, u_PointLightPositions[i].w);
        result += CalculateDirectLighting(InSurface, toLight * inversesqrt(distanceSquared),
                                          u_PointLightColors[i].rgb * attenuation);
    }
    return result;
}

vec3 CalculateSpotLights(PbrSurface InSurface) {
    vec3 result = vec3(0.0);
    int count = int(u_SpotLightCount);
    for (int i = 0; i < count; i++) {
        vec3 toLight;
        float attenuation = SpotAttenuation(i, InSurface.WorldPosition, InSurface.Normal, toLight);
        if (attenuation > 0.0) {
            result += CalculateDirectLighting(InSurface, toLight, u_SpotLightColors[i].rgb * attenuation);
        }
    }
    return result;
}
