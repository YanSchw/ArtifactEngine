#include "ShadowDepthRenderer.h"

#include "Assets/Mesh.h"
#include "Assets/SkeletalMesh.h"
#include "SkeletalMeshNode.h"
#include "StaticMeshNode.h"
#include "World.h"
#include "RHI/Buffer.h"
#include "RHI/FrameBuffer.h"
#include "RHI/Pipeline.h"
#include "RHI/RenderingAPI.h"
#include "RHI/RenderingCommand.h"
#include "Rendering/ShaderLibrary.h"
#include "RHI/VertexBuffer.h"

bool ShadowDepthRenderer::Initialize(const SharedObjectPtr<FrameBuffer>& InTarget) {
    Release();

    m_Shader = ShaderLibrary::CreateShader(ShaderKey);
    if (!m_Shader.Get() || !InTarget.Get()) {
        return false;
    }
    m_SkinnedShader = ShaderLibrary::CreateShader(SkinnedShaderKey);

    m_Target = InTarget;
    m_Buffer = UniformBuffer::Create(0, sizeof(Mat4));

    PipelineDesc pipelineDesc;
    pipelineDesc.Target = m_Target;
    pipelineDesc.Shader = m_Shader;
    pipelineDesc.Buffers.Add(m_Buffer);
    m_Pipeline = Pipeline::Create(pipelineDesc);
    return true;
}

void ShadowDepthRenderer::Release() {
    m_SkinnedCasters.Clear();
    m_RetiredPipelines.Clear();
    m_Pipeline = nullptr;
    m_Buffer = nullptr;
    m_Target = nullptr;
}

void ShadowDepthRenderer::Record(World& InWorld, const Mat4& InViewProjection) {
    Array<Node*> casters;
    for (Node* node : InWorld.GetAllNodes()) {
        StaticMeshNode* staticMesh = node->As<StaticMeshNode>();
        SkeletalMeshNode* skeletalMesh = node->As<SkeletalMeshNode>();
        if ((staticMesh && staticMesh->DoesCastShadow()) || (skeletalMesh && skeletalMesh->DoesCastShadow())) {
            casters.Add(node);
        }
    }
    Record(casters, InViewProjection);
}

void ShadowDepthRenderer::Record(const Array<Node*>& InNodes, const Mat4& InViewProjection) {
    if (!m_Pipeline.Get()) {
        return;
    }
    RetireReleasedSkinnedCasters();

    void* mapped = m_Buffer->MapData(sizeof(Mat4), 0);
    memcpy(mapped, &InViewProjection, sizeof(Mat4));
    m_Buffer->UnmapData();

    RenderCommandQueue& renderQueue = RenderingAPI::GetInstance()->GetRenderQueue();
    renderQueue.Push(RenderCommandType::BeginRenderPass, CmdBeginRenderPass{ m_Target });

    for (Node* node : InNodes) {
        StaticMeshNode* staticMesh = node->As<StaticMeshNode>();
        if (!staticMesh || !staticMesh->IsEnabled()) {
            continue;
        }

        Mesh* mesh = staticMesh->GetMesh();
        VertexBuffer* vertexBuffer = mesh ? mesh->GetVertexBuffer() : nullptr;
        if (!vertexBuffer) {
            continue;
        }

        renderQueue.Push(RenderCommandType::BindPipeline, CmdBindPipeline{ m_Pipeline });
        renderQueue.Push(RenderCommandType::SetShaderData, CmdSetShaderData{ staticMesh->GetPerMeshShaderData() });
        vertexBuffer->Draw();
    }

    if (!m_SkinnedShader.Get()) {
        return;
    }
    for (Node* node : InNodes) {
        SkeletalMeshNode* skeletalMesh = node->As<SkeletalMeshNode>();
        if (!skeletalMesh || !skeletalMesh->IsEnabled()) {
            continue;
        }

        SkeletalMesh* mesh = skeletalMesh->GetMesh();
        VertexBuffer* vertexBuffer = mesh ? mesh->GetVertexBuffer() : nullptr;
        UniformBuffer* bones = vertexBuffer ? skeletalMesh->UpdateBoneMatrices() : nullptr;
        Pipeline* pipeline = bones ? ResolveSkinnedPipeline(*skeletalMesh, *bones) : nullptr;
        if (!pipeline) {
            continue;
        }

        renderQueue.Push(RenderCommandType::BindPipeline, CmdBindPipeline{ pipeline });
        renderQueue.Push(RenderCommandType::SetShaderData, CmdSetShaderData{ skeletalMesh->GetPerMeshShaderData() });
        vertexBuffer->Draw();
    }
}

Pipeline* ShadowDepthRenderer::ResolveSkinnedPipeline(SkeletalMeshNode& InNode, UniformBuffer& InBones) {
    SkinnedCaster* caster = nullptr;
    for (SkinnedCaster& candidate : m_SkinnedCasters) {
        caster = candidate.Node.Get() == &InNode ? &candidate : caster;
    }
    if (caster && caster->Bones.Get() != &InBones) {
        caster->Instance = nullptr;
    }
    if (!caster) {
        m_SkinnedCasters.Add(SkinnedCaster{ &InNode, &InBones, nullptr });
        caster = &m_SkinnedCasters[m_SkinnedCasters.Last()];
    }
    caster->Bones = &InBones;

    if (!caster->Instance.Get()) {
        PipelineDesc pipelineDesc;
        pipelineDesc.Target = m_Target;
        pipelineDesc.Shader = m_SkinnedShader;
        pipelineDesc.VertexLayout = SkeletalVertex::GetLayout();
        pipelineDesc.Buffers.Add(m_Buffer);
        pipelineDesc.Buffers.Add(&InBones);
        caster->Instance = Pipeline::Create(pipelineDesc);
    }
    return caster->Instance.Get();
}

void ShadowDepthRenderer::RetireReleasedSkinnedCasters() {
    RenderingAPI* api = RenderingAPI::GetInstance();
    const uint64_t completed = api->GetCompletedFrames();
    m_RetiredPipelines.Filter([completed](const RetiredPipeline& InRetired) { return InRetired.Frame > completed; });

    for (int32_t i = m_SkinnedCasters.Size() - 1; i >= 0; i--) {
        if (!m_SkinnedCasters[i].Node.Get()) {
            m_RetiredPipelines.Add({ m_SkinnedCasters[i].Instance, api->GetSubmittedFrames() + 1 });
            m_SkinnedCasters.RemoveAt(i);
        }
    }
}
