#blend Alpha
#depth None

#type vert
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;

layout(location = 1) out vec4 v_Color;
layout(location = 2) out vec2 v_UV;

layout(binding = 0) uniform UIProjection { mat4 u_Projection; };

void main() {
    gl_Position = u_Projection * vec4(a_Position, 1.0);
    v_Color = a_Color;
    v_UV = a_UV;
}

#type frag
layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outNodeId;

layout(location = 1) in vec4 v_Color;
layout(location = 2) in vec2 v_UV;

layout(binding = 16) uniform sampler2D u_Texture;

vec3 LinearToSrgb(vec3 InColor) {
    return mix(InColor * 12.92, 1.055 * pow(InColor, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, InColor));
}

void main() {
    vec4 texel = texture(u_Texture, v_UV);
    outColor = vec4(LinearToSrgb(texel.rgb), texel.a) * v_Color;
    outNodeId = vec4(0.0);
}
