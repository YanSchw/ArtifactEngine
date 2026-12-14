#shadergraph "Deferred Decal"

#blend Alpha
#cull Front
#depth None
#renderpath Decal
#frontface Clockwise
#flags (StaticSurface)

#type vert
#gen_buffers(vert)

layout(location = 5) flat out mat4 v_WorldToDecal;

void main() {
    mat4 decalToWorld = sg_ObjectToWorld();
    gl_Position = u_ViewProjection * decalToWorld * vec4(a_Position, 1.0);
    v_WorldToDecal = inverse(decalToWorld);
}

#type frag
#gen_buffers(frag)
#include "/Shaders/Common/Encoding.glsl"
#include "/Shaders/Common/Dither.glsl"

layout(location = 5) flat in mat4 v_WorldToDecal;

void main() {
    ivec2 texel = ivec2(gl_FragCoord.xy);
    float depth = texelFetch(u_GBufferDepth, texel, 0).r;
    vec2 ndc = gl_FragCoord.xy / vec2(textureSize(u_GBufferDepth, 0)) * 2.0 - 1.0;
    vec4 world = u_InverseViewProjection * vec4(ndc, depth, 1.0);
    sg_DecalWorldPosition = world.xyz / world.w;

    vec3 surfaceNormal = normalize(cross(dFdx(sg_DecalWorldPosition), dFdy(sg_DecalWorldPosition)));
    bool facesCamera = dot(surfaceNormal, u_CameraPosition.xyz - sg_DecalWorldPosition) >= 0.0;
    sg_DecalSurfaceNormal = facesCamera ? surfaceNormal : -surfaceNormal;

    vec3 local = (v_WorldToDecal * vec4(sg_DecalWorldPosition, 1.0)).xyz;
    sg_DecalUV = vec2(local.x, -local.y) * 0.5 + 0.5;

    #property(BaseColor_, "BaseColor", Color, vec4(0.8, 0.8, 0.8, 1.0))
    #property(Normal_, "Normal", vec3, vec3(0.0, 0.0, 1.0))
    #property(NormalOpacity_, "NormalOpacity", float, 0.0)
    #property(Emissive_, "Emissive", Color, vec4(0.0, 0.0, 0.0, 1.0))
    #property(EmissiveOpacity_, "EmissiveOpacity", float, 0.0)
    #property(Opacity_, "Opacity", float, 1.0)
    #property(RequiredShadingMask_, "RequiredShadingMask", float, 0.0)
    #property(ExcludedShadingMask_, "ExcludedShadingMask", float, 0.0)

    uint shadingMask = texelFetch(u_GBufferShadingMask, texel, 0).r;
    uint required = ToShadingMask(RequiredShadingMask_);
    bool targeted = (shadingMask & required) == required && (shadingMask & ToShadingMask(ExcludedShadingMask_)) == 0u;
    bool inside = depth < 1.0 && all(lessThanEqual(abs(local), vec3(1.0)));

    float threshold = DitherThreshold(gl_FragCoord.xy);
    float albedo = step(threshold, Opacity_ * BaseColor_.a);
    float normal = step(threshold, Opacity_ * NormalOpacity_);
    float emissive = step(threshold, Opacity_ * EmissiveOpacity_);
    if (!inside || !targeted || albedo + normal + emissive == 0.0) {
        discard;
    }

    mat3 decalAxes = transpose(mat3(v_WorldToDecal));
    vec3 worldNormal = normalize(decalAxes[0]) * Normal_.x + normalize(decalAxes[1]) * Normal_.y
                     - normalize(decalAxes[2]) * Normal_.z;

    outAlbedo = vec4(BaseColor_.rgb, albedo);
    outNormal = vec4(EncodeNormal(worldNormal), normal);
    outEmissive = vec4(Emissive_.rgb, emissive);
}
