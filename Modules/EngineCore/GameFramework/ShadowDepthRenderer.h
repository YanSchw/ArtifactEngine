#pragma once
#include "CoreMinimal.h"
#include "Object/Pointer.h"

class FrameBuffer;
class Node;
class Pipeline;
class Shader;
class SkeletalMeshNode;
class UniformBuffer;
class World;

/** Draws StaticMeshNodes and SkeletalMeshNodes into one depth target. */
class ShadowDepthRenderer {
public:
    static constexpr const char* ShaderKey = "/Shaders/ShadowDepth.glsl";
    static constexpr const char* SkinnedShaderKey = "/Shaders/ShadowDepthSkinned.glsl";

    bool Initialize(const SharedObjectPtr<FrameBuffer>& InTarget);
    void Release();

    FrameBuffer* GetTarget() const { return m_Target.Get(); }

    void Record(World& InWorld, const Mat4& InViewProjection);
    void Record(const Array<Node*>& InNodes, const Mat4& InViewProjection);

private:
    Pipeline* ResolveSkinnedPipeline(SkeletalMeshNode& InNode, UniformBuffer& InBones);
    void RetireReleasedSkinnedCasters();

    struct SkinnedCaster {
        WeakObjectPtr<Object> Node;
        WeakObjectPtr<Object> Bones;
        SharedObjectPtr<Pipeline> Instance;
    };

    struct RetiredPipeline {
        SharedObjectPtr<Pipeline> Instance;
        uint64_t Frame = 0;
    };

    SharedObjectPtr<FrameBuffer> m_Target;
    SharedObjectPtr<Shader> m_Shader;
    SharedObjectPtr<Shader> m_SkinnedShader;
    SharedObjectPtr<UniformBuffer> m_Buffer;
    SharedObjectPtr<Pipeline> m_Pipeline;
    Array<SkinnedCaster> m_SkinnedCasters;
    Array<RetiredPipeline> m_RetiredPipelines;
};
