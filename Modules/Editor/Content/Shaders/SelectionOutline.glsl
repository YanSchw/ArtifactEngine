#blend Alpha
#depth None
#cull None

#type vert
layout(location = 0) in vec3 a_Position;

void main() {
    gl_Position = vec4(a_Position, 1.0);
}

#type frag
layout(binding = 0, std140) uniform OutlineBlock {
    vec4 u_OutlineColor;
};
layout(binding = 16) uniform sampler2D u_SelectionDepth;
layout(binding = 17) uniform sampler2D u_SceneDepth;

layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outNodeId;

const int OutlineWidth = 2;
const float DepthEpsilon = 0.005;

bool IsBorder(ivec2 InTexel) {
    ivec2 lastTexel = textureSize(u_SelectionDepth, 0) - 1;
    for (int y = -OutlineWidth; y <= OutlineWidth; y++) {
        for (int x = -OutlineWidth; x <= OutlineWidth; x++) {
            ivec2 neighbor = clamp(InTexel + ivec2(x, y), ivec2(0), lastTexel);
            if (texelFetch(u_SelectionDepth, neighbor, 0).r < 1.0) {
                return true;
            }
        }
    }
    return false;
}

void main() {
    ivec2 texel = ivec2(gl_FragCoord.xy);
    float selectionDepth = texelFetch(u_SelectionDepth, texel, 0).r;
    float sceneDepth = texelFetch(u_SceneDepth, texel, 0).r;

    float tolerance = (1.0 - selectionDepth) * DepthEpsilon + fwidth(selectionDepth);
    bool selected = selectionDepth < 1.0;
    bool occluded = selectionDepth - sceneDepth > tolerance;
    bool dither = (texel.x + texel.y) % 2 == 0;

    bool visible = selected ? occluded && dither : IsBorder(texel);
    if (!visible) {
        discard;
    }
    outColor = selected ? vec4(0.0, 0.0, 0.0, 1.0) : u_OutlineColor;
    outNodeId = vec4(0.0);
}
