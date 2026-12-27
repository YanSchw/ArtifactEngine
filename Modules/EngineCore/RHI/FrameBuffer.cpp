#include "FrameBuffer.h"
#include "RenderingAPI.h"

SharedObjectPtr<FrameBuffer> FrameBuffer::Create(const FrameBufferDesc& InFrameBufferDesc) {
    AE_ASSERT(RenderingAPI::GetInstance(), "No rendering API instance found!");
    return RenderingAPI::GetInstance()->CreateFrameBuffer(InFrameBufferDesc);
}

void FrameBuffer::Begin() {
    RenderingAPI::GetInstance()->GetRenderQueue().Push(RenderCommandType::BeginRenderPass, CmdBeginRenderPass{ this });
}

uint32_t FrameBuffer::ReadPixelUint(int32_t InAttachment, uint32_t InX, uint32_t InY) const {
    if (InAttachment < 0 || InAttachment >= m_Desc.ColorAttachments.Size()) {
        return 0;
    }
    const Image* image = m_Desc.ColorAttachments[InAttachment]->GetDesc().ImagePtr.Get();
    uint32_t value = 0;
    return image && GetBytesPerPixel(image->GetDesc().Format) == sizeof(value) && image->ReadPixels(InX, InY, 1, 1, &value) ? value : 0;
}

float FrameBuffer::ReadDepth(uint32_t InX, uint32_t InY) const {
    const Image* image = m_Desc.DepthAttachment ? m_Desc.DepthAttachment->GetDesc().ImagePtr.Get() : nullptr;
    float depth = 1.0f;
    return image && image->GetDesc().Format == ImageFormat::Depth32F && image->ReadPixels(InX, InY, 1, 1, &depth) ? depth : 1.0f;
}

SampleCount FrameBuffer::GetMaxSupportedSampleCount() {
    AE_ASSERT(RenderingAPI::GetInstance(), "No rendering API instance found!");
    return RenderingAPI::GetInstance()->GetMaxSupportedSampleCount();
}
