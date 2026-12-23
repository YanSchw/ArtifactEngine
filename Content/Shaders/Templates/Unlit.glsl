#shadergraph "Surface"
#shadingmodel "Unlit"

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
#include "/Shaders/Common/Encoding.glsl"
#include "/Shaders/Common/ShadingMask.glsl"

void main() {
    #property(BaseColor_, "BaseColor", Color, vec4(0.8, 0.8, 0.8, 1.0))

#ifdef SG_DEFERRED
    outAlbedo = vec4(0.0);
    outNormal = vec4(EncodeNormal(v_Normal), 1.0);
    outEmissive = vec4(BaseColor_.rgb, 1.0);
    outMaterial = vec4(0.0);
    outCustomData = vec4(0.0);
    outShadingMask = UnlitShadingMask;
#else
    outColor = BaseColor_;
#endif
    outNodeId = PackNodeId(u_ShaderData.NodeId);
}
