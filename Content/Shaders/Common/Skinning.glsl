layout(binding = 3, std140) uniform BoneBlock {
    mat4 u_BoneMatrices[256];
};

mat4 SkinMatrix(vec4 InBoneIndices, vec4 InBoneWeights) {
    return u_BoneMatrices[int(InBoneIndices.x)] * InBoneWeights.x
         + u_BoneMatrices[int(InBoneIndices.y)] * InBoneWeights.y
         + u_BoneMatrices[int(InBoneIndices.z)] * InBoneWeights.z
         + u_BoneMatrices[int(InBoneIndices.w)] * InBoneWeights.w;
}
