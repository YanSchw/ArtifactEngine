#blend Additive
#depth None
#cull None

#type vert
layout(location = 0) in vec3 a_Position;

void main() {
    gl_Position = vec4(a_Position, 1.0);
}

#type frag
#include "/Shaders/Deferred/DefaultLit.glsl"

void main() {
    PbrSurface surface;
    if (!ReadDefaultLitSurface(surface)) {
        discard;
    }
    outColor = vec4(CalculateIndirectLighting(surface), 1.0);
    outNodeId = vec4(0.0);
}
