#pragma once

#include "/Shaders/PBR/DirectLighting.glsl"
#include "/Shaders/PBR/Environment.glsl"

vec3 ShadeDefaultLit(PbrSurface InSurface) {
    return CalculateDirectionalLight(InSurface) + CalculatePointLights(InSurface) + CalculateSpotLights(InSurface)
         + CalculateIndirectLighting(InSurface);
}
