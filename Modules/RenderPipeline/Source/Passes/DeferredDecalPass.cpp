#include "DeferredDecalPass.h"
#include "Assets/Material.h"
#include "Rendering/FrameBuffer.h"
#include "Rendering/GBuffer.h"
#include "Rendering/Pipeline.h"
#include "Rendering/RenderStage.h"
#include "Rendering/RenderingAPI.h"
#include "Rendering/Sampler.h"
#include "Rendering/Shader.h"
#include "Rendering/VertexBuffer.h"
#include "GameFramework/World.h"
#include "GameFramework/DecalNode.h"
#include <algorithm>

static SharedObjectPtr<VertexBuffer> CreateUnitCube() {
    Array<Vertex> vertices;
    for (int32_t corner = 0; corner < 8; corner++) {
        const Vec3 position((corner & 1) ? 1.0f : -1.0f, (corner & 2) ? 1.0f : -1.0f, (corner & 4) ? 1.0f : -1.0f);
        vertices.Add({ position, Vec3(1.0f), Vec2(0.0f), position });
    }

    Array<uint32_t> indices;
    for (int32_t axis = 0; axis < 3; axis++) {
        const int32_t u = 1 << ((axis + 1) % 3);
        const int32_t v = 1 << ((axis + 2) % 3);
        for (int32_t side = 0; side < 2; side++) {
            const int32_t base = side ? 1 << axis : 0;
            uint32_t quad[4] = { (uint32_t)base, (uint32_t)(base | u), (uint32_t)(base | u | v), (uint32_t)(base | v) };
            Vec3 outward(0.0f);
            outward[axis] = side ? 1.0f : -1.0f;
            const Vec3 normal = glm::cross(vertices[quad[1]].Position - vertices[quad[0]].Position,
                                           vertices[quad[2]].Position - vertices[quad[0]].Position);
            if (glm::dot(normal, outward) < 0.0f) {
                std::swap(quad[1], quad[3]);
            }
            for (uint32_t index : { quad[0], quad[1], quad[2], quad[0], quad[2], quad[3] }) {
                indices.Add(index);
            }
        }
    }
    return VertexBuffer::Create(vertices, indices);
}

void DeferredDecalPass::Initialize() {
    m_Cube = CreateUnitCube();
    m_Sampler = Sampler::Create({ FilterMode::Nearest, FilterMode::Nearest,
                                  AddressMode::Clamp, AddressMode::Clamp, AddressMode::Clamp });
}

FrameBuffer* DeferredDecalPass::EnsureTarget(FrameBuffer& InGBuffer) {
    const FrameBufferDesc& gbuffer = InGBuffer.GetDesc();
    bool current = m_Target.Get() != nullptr;
    for (int32_t attachment = 0; current && attachment < GBufferLayout::DecalAttachmentCount; attachment++) {
        current = m_Target->GetDesc().ColorAttachments[attachment].Get() == gbuffer.ColorAttachments[attachment].Get();
    }
    if (!current) {
        FrameBufferDesc desc;
        desc.Width = gbuffer.Width;
        desc.Height = gbuffer.Height;
        desc.LoadContents = true;
        for (int32_t attachment = 0; attachment < GBufferLayout::DecalAttachmentCount; attachment++) {
            desc.ColorAttachments.Add(gbuffer.ColorAttachments[attachment]);
        }
        m_Target = FrameBuffer::Create(desc);
    }
    return m_Target.Get();
}

void DeferredDecalPass::Execute(const RenderContext& InContext) {
    FrameBuffer* gbuffer = GetStage()->GetTarget();
    if (!InContext.World || !gbuffer) {
        return;
    }

    Array<DecalNode*> decals;
    for (Node* node : InContext.World->GetAllNodes()) {
        DecalNode* decal = node->As<DecalNode>();
        Material* material = decal && decal->IsEnabled() ? decal->GetMaterial() : nullptr;
        if (material && material->IsReadyToRender() && material->GetShader()->GetRenderState().Path == RenderPath::Decal) {
            decals.Add(decal);
        }
    }
    if (decals.IsEmpty()) {
        return;
    }
    std::stable_sort(decals.Data(), decals.Data() + decals.Size(),
                     [](DecalNode* InA, DecalNode* InB) { return InA->GetSortOrder() < InB->GetSortOrder(); });

    FrameBuffer* target = EnsureTarget(*gbuffer);
    const FrameBufferDesc& gbufferDesc = gbuffer->GetDesc();
    const Array<SampledImageBinding> gbufferImages = {
        { GBufferLayout::ShadingMaskBinding, gbufferDesc.ColorAttachments[GBufferLayout::ShadingMask], m_Sampler },
        { GBufferLayout::DepthBinding, gbufferDesc.DepthAttachment, m_Sampler },
    };

    target->Begin();
    RenderCommandQueue& renderQueue = RenderingAPI::GetInstance()->GetRenderQueue();
    for (DecalNode* decal : decals) {
        Pipeline* pipeline = m_Pipelines.Resolve(*decal->GetMaterial(), *target, InContext,
                                                 ShaderGraphFlag::StaticSurface, nullptr, {}, gbufferImages);
        if (!pipeline) {
            continue;
        }
        pipeline->Bind();
        renderQueue.Push(RenderCommandType::SetShaderData, CmdSetShaderData{ decal->GetShaderData() });
        m_Cube->Draw();
    }
}
