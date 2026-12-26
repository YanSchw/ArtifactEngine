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

void main() {
    outColor = v_Color * texture(u_Texture, v_UV);
    outNodeId = vec4(0.0);
}
