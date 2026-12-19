#pragma once

#include "/Shaders/Deferred/Common.glsl"
#include "/Shaders/PBR/DefaultLit.glsl"

bool ReadDefaultLitSurface(out PbrSurface OutSurface) {
    GBufferTexel texel;
    if (!ReadGBuffer(texel) || !IsDefaultLit(texel)) {
        return false;
    }
    OutSurface = EvaluateMaterial(texel.Albedo, texel.Material.r, texel.Material.g, texel.Material.b, texel.Material.a,
                                  texel.Normal, texel.WorldPosition);
    return true;
}
