#include "DeferredLightPass.h"
#include "RHI/Buffer.h"
#include "RHI/FrameBuffer.h"
#include "RHI/Sampler.h"
#include "RHI/Shader.h"
#include "Rendering/GBuffer.h"
#include "Rendering/RenderPipeline.h"
#include "Rendering/ShaderLibrary.h"
#include "Rendering/ShaderTemplate.h"

PipelineDesc DeferredLightPass::DescribeGBufferRead(FrameBuffer& InTarget, FrameBuffer& InGBuffer, Shader& InShader,
                                                    Sampler& InSampler, const RenderContext& InContext) {
    PipelineDesc desc;
    desc.Target = &InTarget;
    desc.Shader = &InShader;
    desc.Buffers.Add(InContext.SceneUniforms);
    desc.ImageBindings.Add({ ShaderTemplate::ShadowMapBinding, InContext.ShadowMap, InContext.ShadowSampler });
    desc.ImageBindings.Add({ ShaderTemplate::SpotShadowMapBinding, InContext.SpotShadowMap, InContext.SpotShadowSampler });

    const FrameBufferDesc& gbuffer = InGBuffer.GetDesc();
    for (int32_t attachment = 0; attachment < GBufferLayout::AttachmentCount; attachment++) {
        desc.ImageBindings.Add({ GBufferLayout::GetBinding(attachment), gbuffer.ColorAttachments[attachment], &InSampler });
    }
    desc.ImageBindings.Add({ GBufferLayout::DepthBinding, gbuffer.DepthAttachment, &InSampler });
    return desc;
}

void DeferredLightPass::Initialize() {
    m_Shader = ShaderLibrary::CreateShader(GetShaderKey());
    m_Sampler = Sampler::Create({ FilterMode::Nearest, FilterMode::Nearest,
                                  AddressMode::Clamp, AddressMode::Clamp, AddressMode::Clamp });
}

void DeferredLightPass::Execute(const RenderContext& InContext) {
    RenderStage* geometry = GetStage()->GetPipeline()->FindStage(RenderStageName::DeferredGeometry);
    FrameBuffer* gbuffer = geometry ? geometry->GetTarget() : nullptr;
    if (!gbuffer || !m_Shader) {
        return;
    }
    m_Quad.Draw(DescribeGBufferRead(*GetStage()->GetTarget(), *gbuffer, *m_Shader, *m_Sampler, InContext));
}

uint32_t DeferredShadingModelPass::CollectShadingModelMask(const RenderStage& InStage) {
    uint32_t mask = 0;
    for (const SharedObjectPtr<RenderPass>& pass : InStage.GetPasses()) {
        const DeferredShadingModelPass* model = pass->As<DeferredShadingModelPass>();
        if (model && model->IsEnabled()) {
            mask |= model->GetShadingModelMask();
        }
    }
    return mask & 0xFFu;
}
