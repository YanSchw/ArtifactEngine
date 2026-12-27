#pragma once
#include "CoreMinimal.h"
#include "Common/Types.h"
#include "Image.h"
#include "FrameBuffer.gen.h"

struct FrameBufferDesc {
    ARTIFACT_STRUCT();

    PROPERTY()
    uint32_t Width = 1;

    PROPERTY()
    uint32_t Height = 1;

    PROPERTY()
    Array<SharedObjectPtr<ImageView>> ColorAttachments;

    PROPERTY()
    SharedObjectPtr<ImageView> DepthAttachment;

    /** Multisample count every attachment is rendered with. */
    SampleCount Samples = SampleCount::None;

    Vec4 ClearColor = Vec4(0.1f, 0.1f, 0.1f, 1.0f);

    Array<Vec4> ClearColors;

    /** Begin keeps what the attachments hold instead of clearing them. Not for multisampled targets. */
    bool LoadContents = false;

    Vec4 GetClearColor(int32_t InAttachment) const {
        return InAttachment < ClearColors.Size() ? ClearColors[InAttachment] : ClearColor;
    }
};

class FrameBuffer : public Object {
public:
    ARTIFACT_CLASS();
    virtual ~FrameBuffer() = default;

    const FrameBufferDesc& GetDesc() const { return m_Desc; }

    SampleCount GetSamples() const { return m_Desc.Samples; }
    bool IsMultisampled() const { return ::IsMultisampled(m_Desc.Samples); }

    /** Starts a render pass on this framebuffer, which clears it. */
    void Begin();

    /** Reads back one 4 byte texel of a color attachment. Stalls the GPU! */
    uint32_t ReadPixelUint(int32_t InAttachment, uint32_t InX, uint32_t InY) const;
    float ReadDepth(uint32_t InX, uint32_t InY) const;

    static SharedObjectPtr<FrameBuffer> Create(const FrameBufferDesc& InFrameBufferDesc);

    static SampleCount GetMaxSupportedSampleCount();
protected:
    FrameBufferDesc m_Desc;
};
