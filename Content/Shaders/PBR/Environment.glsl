#pragma once

#include "/Shaders/Common/Lighting.glsl"
#include "/Shaders/PBR/BRDF.glsl"
#include "/Shaders/PBR/Material.glsl"

vec3 SpecularDominantDirection(vec3 InNormal, vec3 InReflection, float InRoughness) {
    float alpha = InRoughness * InRoughness;
    return normalize(mix(InNormal, InReflection, (1.0 - alpha) * (sqrt(1.0 - alpha) + alpha)));
}

float SpecularOcclusion(float InNoV, float InAmbientOcclusion, float InRoughness) {
    float alpha = InRoughness * InRoughness;
    return clamp(pow(InNoV + InAmbientOcclusion, alpha) - 1.0 + InAmbientOcclusion, 0.0, 1.0);
}

vec3 CalculateDiffuseIBL(PbrSurface InSurface, vec3 InSpecularAlbedo) {
    vec3 kD = (1.0 - InSpecularAlbedo) * (1.0 - InSurface.Metallic);
    return kD * InSurface.BaseColor * AmbientLighting(InSurface.Normal);
}

vec3 CalculateSpecularIBL(PbrSurface InSurface, vec3 InSpecularAlbedo) {
    vec3 reflection = reflect(-InSurface.View, InSurface.Normal);
    vec3 prefiltered = AmbientLighting(SpecularDominantDirection(InSurface.Normal, reflection, InSurface.Roughness));
    return prefiltered * InSpecularAlbedo;
}

vec3 CalculateIndirectLighting(PbrSurface InSurface) {
    vec2 brdf = EnvironmentBRDF(InSurface.NoV, InSurface.Roughness);
    vec3 specularAlbedo = InSurface.F0 * brdf.x + brdf.y;
    float specularOcclusion = SpecularOcclusion(InSurface.NoV, InSurface.AmbientOcclusion, InSurface.Roughness);
    return CalculateDiffuseIBL(InSurface, specularAlbedo) * InSurface.AmbientOcclusion
         + CalculateSpecularIBL(InSurface, specularAlbedo) * specularOcclusion;
}
