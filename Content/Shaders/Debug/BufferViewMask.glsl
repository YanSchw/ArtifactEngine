#blend Opaque
#depth None
#cull None

#type vert
layout(location = 0) in vec3 a_Position;

void main() {
    gl_Position = vec4(a_Position, 1.0);
}

#type frag
layout(binding = 16) uniform usampler2D u_Buffer;

layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outNodeId;

void main() {
    uint mask = texelFetch(u_Buffer, ivec2(gl_FragCoord.xy), 0).r;
    vec3 color = vec3(0.0);
    if (mask != 0u) {
        uint hash = mask * 2654435761u;
        color = vec3(uvec3(hash, hash >> 8, hash >> 16) & 255u) / 255.0 * 0.75 + 0.25;
    }
    outColor = vec4(color, 1.0);
    outNodeId = vec4(0.0);
}
