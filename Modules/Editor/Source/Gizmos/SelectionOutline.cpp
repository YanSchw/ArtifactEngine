#include "SelectionOutline.h"
#include "UI/EditorStyle.h"
#include "GameFramework/CameraNode.h"
#include "RHI/Buffer.h"
#include "RHI/FrameBuffer.h"
#include "RHI/Image.h"
#include "RHI/RenderingAPI.h"
#include "RHI/Sampler.h"
#include "RHI/Shader.h"
#include "Rendering/RenderPipeline.h"
#include "Rendering/ShaderLibrary.h"

SelectionOutline::SelectionOutline() {
    m_Shader = ShaderLibrary::CreateShader("/Shaders/SelectionOutline.glsl");
    m_UniformBuffer = UniformBuffer::Create(0, sizeof(Vec4));
    m_Sampler = Sampler::Create({ FilterMode::Nearest, FilterMode::Nearest,
                                  AddressMode::Clamp, AddressMode::Clamp, AddressMode::Clamp });
}

void SelectionOutline::EnsureTarget(uint32_t InWidth, uint32_t InHeight) {
    if (FrameBuffer* current = m_DepthRenderer.GetTarget()) {
        if (current->GetDesc().Width == InWidth && current->GetDesc().Height == InHeight) {
            return;
        }
        RenderingAPI::GetInstance()->WaitIdle();
    }
    FrameBufferDesc desc;
    desc.Width = InWidth;
    desc.Height = InHeight;
    desc.DepthAttachment = ImageView::CreateAttachment(InWidth, InHeight, ImageFormat::Depth32F,
                                                       ImageUsage::DepthStencil | ImageUsage::Sampled);
    m_DepthRenderer.Initialize(FrameBuffer::Create(desc));
}

void SelectionOutline::RenderDepth(const Array<Node*>& InNodes, const CameraNode& InCamera, uint32_t InWidth, uint32_t InHeight) {
    EnsureTarget(InWidth, InHeight);
    m_DepthRenderer.Record(InNodes, InCamera.GetViewProjectionMatrix());
}

void SelectionOutline::Draw(const RenderPipeline& InPipeline) {
    RenderStage* sceneStage = InPipeline.FindStage(RenderStageName::Forward);
    if (!sceneStage || !m_DepthRenderer.GetTarget() || !m_Shader) {
        return;
    }
    void* mapped = m_UniformBuffer->MapData(sizeof(Vec4), 0);
    memcpy(mapped, &EditorStyle::AccentBright, sizeof(Vec4));
    m_UniformBuffer->UnmapData();

    PipelineDesc desc;
    desc.Target = InPipeline.GetFrameBuffer();
    desc.Shader = m_Shader;
    desc.Buffers.Add(m_UniformBuffer);
    desc.ImageBindings.Add({ 16, m_DepthRenderer.GetTarget()->GetDesc().DepthAttachment, m_Sampler });
    desc.ImageBindings.Add({ 17, sceneStage->GetTarget()->GetDesc().DepthAttachment, m_Sampler });
    m_Quad.Draw(desc);
}
