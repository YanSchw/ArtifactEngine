#frontface Clockwise

#type vert
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Color;
layout(location = 2) in vec2 a_UV;
layout(location = 3) in vec3 a_Normal;

layout(binding = 0) uniform UBO {
    mat4 u_ViewProjection;
};

layout(push_constant) uniform GizmoData {
    mat4 WorldTransform;
    vec4 Color;
    uint NodeId;
} u_Gizmo;

layout(location = 1) out vec3 v_Normal;

void main() {
    gl_Position = u_ViewProjection * u_Gizmo.WorldTransform * vec4(a_Position, 1.0);
    v_Normal = mat3(u_Gizmo.WorldTransform) * a_Normal;
}

#type frag
layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outNodeId;

layout(location = 1) in vec3 v_Normal;

layout(push_constant) uniform GizmoData {
    mat4 WorldTransform;
    vec4 Color;
    uint NodeId;
} u_Gizmo;

void main() {
    vec3 normal = normalize(v_Normal);
    float lambert = max(dot(normal, normalize(vec3(0.4, 0.85, 0.35))), 0.0);
    outColor = vec4(u_Gizmo.Color.rgb * (0.45 + 0.55 * lambert), u_Gizmo.Color.a);

    uint id = u_Gizmo.NodeId;
    outNodeId = vec4(float(id & 0xFFu),
                     float((id >> 8) & 0xFFu),
                     float((id >> 16) & 0xFFu),
                     float((id >> 24) & 0xFFu)) / 255.0;
}
