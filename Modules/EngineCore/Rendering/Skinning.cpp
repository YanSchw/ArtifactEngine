#include "Skinning.h"
#include "RHI/Buffer.h"
#include "RHI/RenderingAPI.h"

void Skinning::AddInfluence(Vec4& InOutIndices, Vec4& InOutWeights, int32_t InBone, float InWeight) {
    if (InWeight <= 0.0f) {
        return;
    }
    int32_t weakest = 0;
    for (int32_t i = 1; i < SkeletalVertex::MaxInfluences; i++) {
        weakest = InOutWeights[i] < InOutWeights[weakest] ? i : weakest;
    }
    if (InWeight > InOutWeights[weakest]) {
        InOutIndices[weakest] = (float)InBone;
        InOutWeights[weakest] = InWeight;
    }
}

void Skinning::NormalizeInfluences(Vec4& InOutIndices, Vec4& InOutWeights) {
    const float total = InOutWeights.x + InOutWeights.y + InOutWeights.z + InOutWeights.w;
    if (total <= 0.0f) {
        InOutIndices = Vec4(0.0f);
        InOutWeights = Vec4(1.0f, 0.0f, 0.0f, 0.0f);
        return;
    }
    InOutWeights /= total;
}

Mat4 Skinning::SkinMatrix(const SkeletalVertex& InVertex, const Array<Mat4>& InSkinMatrices) {
    Mat4 result(0.0f);
    for (int32_t i = 0; i < SkeletalVertex::MaxInfluences; i++) {
        const int32_t bone = (int32_t)InVertex.BoneIndices[i];
        if (InVertex.BoneWeights[i] > 0.0f && bone >= 0 && bone < InSkinMatrices.Size()) {
            result += InSkinMatrices[bone] * InVertex.BoneWeights[i];
        }
    }
    return result;
}

void BoneMatrixBuffer::Upload(const Array<Mat4>& InSkinMatrices) {
    if (!RenderingAPI::GetInstance()) {
        return;
    }
    if (!m_Buffer) {
        m_Buffer = UniformBuffer::Create(Skinning::BoneMatricesBinding, sizeof(Mat4) * Skinning::MaxBones);
    }
    const int32_t count = InSkinMatrices.Size() < Skinning::MaxBones ? InSkinMatrices.Size() : Skinning::MaxBones;
    if (count > 0) {
        m_Buffer->UploadData(InSkinMatrices.Data(), sizeof(Mat4) * count);
    }
}
