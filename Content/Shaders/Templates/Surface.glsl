#shadergraph "Surface"
#shadingmodel "Default Lit"

#blend (Opaque, Alpha, Additive, Multiply)
#cull (Back, Front, None)
#depth (TestWrite, Test, Write, None)
#renderpath (Deferred, Forward)
#frontface Clockwise
#flags (StaticSurface, SkeletalSurface)

#type vert
#gen_buffers(vert)

void main() {
    #property(WorldPositionOffset_, "WorldPositionOffset", vec3, vec3(0.0))

    mat4 objectToWorld = sg_ObjectToWorld();
    vec4 worldPosition = objectToWorld * vec4(a_Position, 1.0);
    worldPosition.xyz += WorldPositionOffset_;
    gl_Position = u_ViewProjection * worldPosition;

    v_Color = a_Color;
    v_UV = a_UV;
    v_WorldPosition = worldPosition.xyz;
    v_Normal = mat3(transpose(inverse(objectToWorld))) * a_Normal;
}

#type frag
#gen_buffers(frag)
#include "/Shaders/PBR/DefaultLit.glsl"
#include "/Shaders/Common/Encoding.glsl"
#include "/Shaders/Common/Dither.glsl"

void main() {
    #property(BaseColor_, "BaseColor", Color, vec4(0.8, 0.8, 0.8, 1.0))
    #property(Metallic_, "Metallic", float, 0.0)
    #property(Roughness_, "Roughness", float, 0.5)
    #property(Specular_, "Specular", float, 0.5)
    #property(Normal_, "Normal", vec3, vec3(0.0, 0.0, 1.0))
    #property(AmbientOcclusion_, "AmbientOcclusion", float, 1.0)
    #property(Emissive_, "Emissive", Color, vec4(0.0, 0.0, 0.0, 1.0))
    #property(Opacity_, "Opacity", float, 1.0)
    #property(ShadingMask_, "ShadingMask", uint, 0)

    float opacity = BaseColor_.a * Opacity_;
    vec3 normal = PerturbNormal(gl_FrontFacing ? v_Normal : -v_Normal, v_WorldPosition, v_UV, Normal_);

#ifdef SG_DEFERRED
    if (opacity < DitherThreshold(gl_FragCoord.xy)) {
        discard;
    }
    outAlbedo = vec4(BaseColor_.rgb, 1.0);
    outNormal = vec4(EncodeNormal(normal), 1.0);
    outEmissive = vec4(Emissive_.rgb, 1.0);
    outMaterial = vec4(Metallic_, Roughness_, Specular_, AmbientOcclusion_);
    outCustomData = vec4(0.0);
    outShadingMask = min(ShadingMask_, 255u);
#else
    PbrSurface surface = EvaluateMaterial(BaseColor_.rgb, Metallic_, Roughness_, Specular_, AmbientOcclusion_,
                                          normal, v_WorldPosition);
    outColor = vec4(ShadeDefaultLit(surface) + Emissive_.rgb, opacity);
#endif
    outNodeId = PackNodeId(u_ShaderData.NodeId);
}
