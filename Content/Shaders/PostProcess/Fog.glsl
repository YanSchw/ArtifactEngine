#blend Opaque
#depth None
#cull None

#type vert
layout(location = 0) in vec3 a_Position;

void main() {
    gl_Position = vec4(a_Position, 1.0);
}

#type frag
#include "/Shaders/Common/Scene.glsl"

layout(binding = 1, std140) uniform FogBlock {
    float u_FogIntensity;
    float u_FogStartDistance;
    float u_FogInverseDistanceRange;
    float u_FogEndDistance;
    float u_FogHeightEnabled;
    float u_FogBaseHeight;
    float u_FogInverseHeightRange;
    float u_FogSkyIntensity;
    float u_FogSunScattering;
    float u_FogSunScatteringExponent;
    float u_FogBrightness;
    float u_FogPadding;
    vec4 u_FogDistanceLut[64];
    vec4 u_FogHeightLut[16];
};
layout(binding = 16) uniform sampler2D u_Source;
layout(binding = 17) uniform sampler2D u_Depth;

layout(location = 0) out vec4 outColor;

vec4 SampleDistanceLut(float InTime) {
    float position = clamp(InTime, 0.0, 1.0) * 63.0;
    int index = int(floor(position));
    return mix(u_FogDistanceLut[index], u_FogDistanceLut[min(index + 1, 63)], position - float(index));
}

float HeightLutEntry(int InIndex) {
    return u_FogHeightLut[InIndex / 4][InIndex % 4];
}

float SampleHeightLut(float InTime) {
    float position = clamp(InTime, 0.0, 1.0) * 63.0;
    int index = int(floor(position));
    return mix(HeightLutEntry(index), HeightLutEntry(min(index + 1, 63)), position - float(index));
}

void main() {
    ivec2 texel = ivec2(gl_FragCoord.xy);
    vec3 color = texelFetch(u_Source, texel, 0).rgb;
    float depth = texelFetch(u_Depth, texel, 0).r;
    bool sky = depth >= 1.0;

    vec2 ndc = gl_FragCoord.xy / vec2(textureSize(u_Depth, 0)) * 2.0 - 1.0;
    vec4 world = u_InverseViewProjection * vec4(ndc, depth, 1.0);
    vec3 toPoint = world.xyz / world.w - u_CameraPosition.xyz;
    float distanceToPoint = length(toPoint);
    vec3 direction = distanceToPoint > 1e-5 ? toPoint / distanceToPoint : vec3(0.0, 0.0, -1.0);
    if (sky) {
        distanceToPoint = u_FogEndDistance;
    }

    vec4 fog = SampleDistanceLut((distanceToPoint - u_FogStartDistance) * u_FogInverseDistanceRange);
    float opacity = fog.a * u_FogIntensity;
    if (u_FogHeightEnabled > 0.5) {
        float height = u_CameraPosition.y + direction.y * distanceToPoint;
        opacity *= SampleHeightLut((height - u_FogBaseHeight) * u_FogInverseHeightRange);
    }
    if (sky) {
        opacity *= u_FogSkyIntensity;
    }

    vec3 fogColor = fog.rgb * u_FogBrightness;
    if (u_FogSunScattering > 0.0) {
        float towardsSun = max(dot(direction, -u_SunDirection.xyz), 0.0);
        fogColor += u_SunColor.rgb * u_FogSunScattering * pow(towardsSun, u_FogSunScatteringExponent);
    }
    outColor = vec4(mix(color, fogColor, clamp(opacity, 0.0, 1.0)), 1.0);
}
