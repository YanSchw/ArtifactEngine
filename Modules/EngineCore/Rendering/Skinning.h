#pragma once
#include "CoreMinimal.h"
#include "RHI/Vertex.h"

class UniformBuffer;

class Skinning {
public:
    static constexpr uint32_t BoneMatricesBinding = 3;
    static constexpr int32_t MaxBones = 256;

    static void AddInfluence(Vec4& InOutIndices, Vec4& InOutWeights, int32_t InBone, float InWeight);
    static void NormalizeInfluences(Vec4& InOutIndices, Vec4& InOutWeights);

    static Mat4 SkinMatrix(const SkeletalVertex& InVertex, const Array<Mat4>& InSkinMatrices);
};

class BoneMatrixBuffer {
public:
    void Upload(const Array<Mat4>& InSkinMatrices);
    UniformBuffer* GetBuffer() const { return m_Buffer.Get(); }

private:
    SharedObjectPtr<UniformBuffer> m_Buffer;
};
