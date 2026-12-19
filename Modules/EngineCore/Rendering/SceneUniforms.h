#pragma once
#include "Common/Types.h"

/** Mirrors the std140 SceneBlock of /Shaders/Common/Scene.glsl.
 *  Whoever renders a scene fills one of these and uploads it to binding 0. */
struct SceneUniformData {
    static constexpr int32_t ShadowCascadeCount = 4;
    static constexpr int32_t MaxPointLights = 16;
    static constexpr int32_t MaxSpotLights = 16;
    static constexpr int32_t MaxShadowedSpotLights = 8;
    static constexpr int32_t AmbientCubeFaces = 6;

    Mat4 ViewProjection = Mat4(1.0f);
    Mat4 InverseViewProjection = Mat4(1.0f);
    Mat4 ShadowMatrices[ShadowCascadeCount] = { Mat4(1.0f), Mat4(1.0f), Mat4(1.0f), Mat4(1.0f) };

    /** xyz: the world position the scene is viewed from. */
    Vec4 CameraPosition = Vec4(0.0f);

    /** xyz: the direction the sun light travels in. */
    Vec4 SunDirection = Vec4(0.0f, -1.0f, 0.0f, 0.0f);
    /** rgb: color premultiplied by intensity. */
    Color SunColor = Color(0.0f);
    Color AmbientCube[AmbientCubeFaces] = {};

    /** World-space size of one shadow texel, per cascade. */
    Vec4 CascadeTexelSizes = Vec4(0.0f);
    /** x: depth bias, y: normal bias in texels, z: active cascade count, w: shadow map resolution. */
    Vec4 ShadowParams = Vec4(0.0f);

    /** xyz: world position, w: attenuation radius. */
    Vec4 PointLightPositions[MaxPointLights] = {};
    /** rgb: color premultiplied by intensity. */
    Color PointLightColors[MaxPointLights] = {};

    /** xyz: world position, w: attenuation radius. */
    Vec4 SpotLightPositions[MaxSpotLights] = {};
    /** xyz: the direction the light travels in, w: cosine of the outer cone angle. */
    Vec4 SpotLightDirections[MaxSpotLights] = {};
    /** rgb: color premultiplied by intensity, a: cosine of the inner cone angle. */
    Color SpotLightColors[MaxSpotLights] = {};
    /** x: shadow map layer or -1, y: depth bias, z: normal bias per unit of distance, w: filter tap spacing in uv. */
    Vec4 SpotShadowParams[MaxSpotLights] = {};
    Mat4 SpotShadowMatrices[MaxShadowedSpotLights] = {};

    float PointLightCount = 0.0f;
    float Time = 0.0f;
    float SpotLightCount = 0.0f;
    uint32_t ShadingModelMask = 0;
};
