#include "VulkanFrameBuffer.h"
#include "VulkanImage.h"
#include "Helpers.h"

// Sample counts an attachment of this format can be rendered with, as a VkSampleCountFlags mask.
static VkSampleCountFlags GetSupportedSampleCounts(const VulkanAPI& InVulkanAPI, ImageFormat InFormat, VkImageUsageFlags InUsage) {
    VkImageFormatProperties properties;
    if (vkGetPhysicalDeviceImageFormatProperties(InVulkanAPI.GetPhysicalDevice(),
            VulkanHelpers::ImageFormatToVkFormat(InFormat), VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL,
            InUsage, 0, &properties) != VK_SUCCESS) {
        return VK_SAMPLE_COUNT_1_BIT;
    }
    return properties.sampleCounts;
}

// Halves the requested count until every attachment format supports it. SampleCount's values are
// the sample counts themselves, which is exactly what VkSampleCountFlagBits encodes.
static SampleCount ClampSampleCount(const VulkanAPI& InVulkanAPI, const FrameBufferDesc& InDesc) {
    if (!IsMultisampled(InDesc.Samples)) {
        return SampleCount::None;
    }

    VkSampleCountFlags supported = ~0u;
    for (const SharedObjectPtr<ImageView>& colorAttachment : InDesc.ColorAttachments) {
        supported &= GetSupportedSampleCounts(InVulkanAPI, colorAttachment->GetDesc().Format,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT);
    }
    if (InDesc.DepthAttachment) {
        supported &= GetSupportedSampleCounts(InVulkanAPI, InDesc.DepthAttachment->GetDesc().Format,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT);
    }

    SampleCount samples = InDesc.Samples;
    while (IsMultisampled(samples) && (supported & (VkSampleCountFlags)samples) == 0) {
        samples = (SampleCount)((uint32_t)samples / 2);
    }
    if (samples != InDesc.Samples) {
        AE_WARN("framebuffer sample count {0} is unsupported, falling back to {1}", (uint32_t)InDesc.Samples, (uint32_t)samples);
    }
    return samples;
}

// A multisampled twin of an attachment: same format and aspect, but rendered at InSamples and only
// ever alive inside the pass, so it may live in transient memory.
static SharedObjectPtr<ImageView> CreateMultisampleAttachment(const ImageView& InAttachment, ImageUsage InUsage,
                                                              uint32_t InWidth, uint32_t InHeight, SampleCount InSamples) {
    ImageDesc imageDesc;
    imageDesc.Width = InWidth;
    imageDesc.Height = InHeight;
    imageDesc.Format = InAttachment.GetDesc().Format;
    imageDesc.Usage = InUsage | ImageUsage::Transient;
    imageDesc.Samples = InSamples;

    ImageViewDesc viewDesc = InAttachment.GetDesc();
    viewDesc.ImagePtr = Image::Create(imageDesc);
    return ImageView::Create(viewDesc);
}

VulkanFrameBuffer::VulkanFrameBuffer(const FrameBufferDesc& InFrameBufferDesc, VulkanAPI& InVulkanAPI) {
    m_Desc = InFrameBufferDesc;
    m_VulkanAPI = &InVulkanAPI;
    m_Desc.Samples = ClampSampleCount(InVulkanAPI, m_Desc);
    AE_ASSERT(!m_Desc.LoadContents || !IsMultisampled(), "a multisampled framebuffer cannot load its contents");

    if (IsMultisampled()) {
        CreateMultisampleAttachments();
    }

    // With dynamic rendering, we render directly to VkImageView attachments instead of creating a VkFramebuffer.
    for (int32_t i = 0; i < m_Desc.ColorAttachments.Size(); i++) {
        const SharedObjectPtr<ImageView>& colorAttachment = IsMultisampled() ? m_MultisampleColorAttachments[i] : m_Desc.ColorAttachments[i];
        m_ColorAttachmentViews.push_back(colorAttachment->As<VulkanImageView>()->GetVkImageView());
    }

    const SharedObjectPtr<ImageView>& depthAttachment = IsMultisampled() ? m_MultisampleDepthAttachment : m_Desc.DepthAttachment;
    if (depthAttachment) {
        m_DepthAttachmentView = depthAttachment->As<VulkanImageView>()->GetVkImageView();
    }
}

void VulkanFrameBuffer::CreateMultisampleAttachments() {
    for (const SharedObjectPtr<ImageView>& colorAttachment : m_Desc.ColorAttachments) {
        m_MultisampleColorAttachments.Add(CreateMultisampleAttachment(*colorAttachment, ImageUsage::ColorAttachment,
            m_Desc.Width, m_Desc.Height, m_Desc.Samples));
    }
    if (m_Desc.DepthAttachment) {
        m_MultisampleDepthAttachment = CreateMultisampleAttachment(*m_Desc.DepthAttachment, ImageUsage::DepthStencil,
            m_Desc.Width, m_Desc.Height, m_Desc.Samples);
    }
}

std::vector<VkRenderingAttachmentInfo> VulkanFrameBuffer::GetColorAttachmentInfo() const {
    std::vector<VkRenderingAttachmentInfo> attachmentInfos;
    for (size_t i = 0; i < m_ColorAttachmentViews.size(); i++) {
        const Vec4 clear = m_Desc.GetClearColor((int32_t)i);
        const bool isInteger = IsIntegerFormat(m_Desc.ColorAttachments[(int32_t)i]->GetDesc().Format);

        VkRenderingAttachmentInfo attachmentInfo = {};
        attachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachmentInfo.imageView = m_ColorAttachmentViews[i];
        attachmentInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachmentInfo.loadOp = m_Desc.LoadContents ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        if (isInteger) {
            attachmentInfo.clearValue.color.uint32[0] = (uint32_t)clear.r;
        } else {
            attachmentInfo.clearValue.color = { clear.r, clear.g, clear.b, clear.a };
        }

        if (IsMultisampled()) {
            attachmentInfo.resolveMode = isInteger ? VK_RESOLVE_MODE_SAMPLE_ZERO_BIT : VK_RESOLVE_MODE_AVERAGE_BIT;
            attachmentInfo.resolveImageView = m_Desc.ColorAttachments[(int32_t)i]->As<VulkanImageView>()->GetVkImageView();
            attachmentInfo.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        }

        attachmentInfos.push_back(attachmentInfo);
    }
    return attachmentInfos;
}

static void TransitionAttachment(VkCommandBuffer InCmdBuffer, const SharedObjectPtr<ImageView>& InAttachment,
                                 VkImageLayout InOldLayout, VkImageLayout InNewLayout, VkImageAspectFlags InAspect) {
    const ImageViewDesc& viewDesc = InAttachment->GetDesc();
    VulkanHelpers::TransitionImage(InCmdBuffer, viewDesc.ImagePtr->As<VulkanImage>()->GetVkImage(),
        InOldLayout, InNewLayout, InAspect, viewDesc.BaseLayer, viewDesc.LayerCount);
}

static bool IsDepthSampled(const SharedObjectPtr<ImageView>& InDepthAttachment) {
    return InDepthAttachment && (InDepthAttachment->GetDesc().ImagePtr->GetDesc().Usage & ImageUsage::Sampled) != ImageUsage::None;
}

static VkImageLayout GetShaderReadLayout(const SharedObjectPtr<ImageView>& InAttachment) {
    return InAttachment->GetDesc().ImagePtr->As<VulkanImage>()->GetShaderReadLayout();
}

void VulkanFrameBuffer::TransitionToAttachmentLayout(VkCommandBuffer InCmdBuffer) const {
    for (const SharedObjectPtr<ImageView>& colorAttachment : m_Desc.ColorAttachments) {
        TransitionAttachment(InCmdBuffer, colorAttachment,
            m_Desc.LoadContents ? GetShaderReadLayout(colorAttachment) : VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    }
    for (const SharedObjectPtr<ImageView>& colorAttachment : m_MultisampleColorAttachments) {
        TransitionAttachment(InCmdBuffer, colorAttachment,
            VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    }

    const SharedObjectPtr<ImageView>& depthAttachment = IsMultisampled() ? m_MultisampleDepthAttachment : m_Desc.DepthAttachment;
    if (depthAttachment) {
        VkImageLayout previous = VK_IMAGE_LAYOUT_UNDEFINED;
        if (m_Desc.LoadContents) {
            previous = IsDepthSampled(depthAttachment) ? GetShaderReadLayout(depthAttachment) : VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        }
        TransitionAttachment(InCmdBuffer, depthAttachment, previous, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_DEPTH_BIT);
    }
    if (IsMultisampled() && IsDepthSampled(m_Desc.DepthAttachment)) {
        TransitionAttachment(InCmdBuffer, m_Desc.DepthAttachment,
            VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_DEPTH_BIT);
    }
}

void VulkanFrameBuffer::TransitionToShaderReadLayout(VkCommandBuffer InCmdBuffer) const {
    for (const SharedObjectPtr<ImageView>& colorAttachment : m_Desc.ColorAttachments) {
        TransitionAttachment(InCmdBuffer, colorAttachment,
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, GetShaderReadLayout(colorAttachment), VK_IMAGE_ASPECT_COLOR_BIT);
    }
    if (IsDepthSampled(m_Desc.DepthAttachment)) {
        TransitionAttachment(InCmdBuffer, m_Desc.DepthAttachment,
            VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, GetShaderReadLayout(m_Desc.DepthAttachment), VK_IMAGE_ASPECT_DEPTH_BIT);
    }
}

VkRenderingAttachmentInfo VulkanFrameBuffer::GetDepthAttachmentInfo() const {
    VkRenderingAttachmentInfo attachmentInfo{};
    attachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    attachmentInfo.imageView = m_DepthAttachmentView;
    attachmentInfo.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    attachmentInfo.loadOp = m_Desc.LoadContents ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachmentInfo.storeOp = IsDepthSampled(m_Desc.DepthAttachment) ? VK_ATTACHMENT_STORE_OP_STORE
                                                                    : VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachmentInfo.clearValue.depthStencil = {1.0f, 0};

    // A sampled depth of a multisampled pass receives the first sample of each pixel.
    if (IsMultisampled() && IsDepthSampled(m_Desc.DepthAttachment)) {
        attachmentInfo.resolveMode = VK_RESOLVE_MODE_SAMPLE_ZERO_BIT;
        attachmentInfo.resolveImageView = m_Desc.DepthAttachment->As<VulkanImageView>()->GetVkImageView();
        attachmentInfo.resolveImageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        attachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    }

    return attachmentInfo;
}
