#include "VulkanSampler.h"
#include "VulkanImage.h"
#include <algorithm>

static Array<VulkanSampler*> s_Samplers;

VkFilter FilterModeToVkFilter(FilterMode mode) {
    switch (mode) {
        case FilterMode::Nearest: return VK_FILTER_NEAREST;
        case FilterMode::Linear: return VK_FILTER_LINEAR;
        default: return VK_FILTER_LINEAR;
    }
}

VkSamplerAddressMode AddressModeToVkAddressMode(AddressMode mode) {
    switch (mode) {
        case AddressMode::Repeat: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case AddressMode::Clamp: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case AddressMode::Mirror: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
        default: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
}

VkCompareOp CompareOpToVkCompareOp(CompareOp op) {
    switch (op) {
        case CompareOp::Less: return VK_COMPARE_OP_LESS;
        case CompareOp::LessOrEqual: return VK_COMPARE_OP_LESS_OR_EQUAL;
        case CompareOp::Greater: return VK_COMPARE_OP_GREATER;
        case CompareOp::GreaterOrEqual: return VK_COMPARE_OP_GREATER_OR_EQUAL;
        default: return VK_COMPARE_OP_ALWAYS;
    }
}

VulkanSampler::VulkanSampler(const SamplerDesc& InSamplerDesc, VulkanAPI& InVulkanAPI) {
    s_Samplers.Add(this);
    m_VulkanAPI = &InVulkanAPI;

    // Create Vulkan sampler
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = FilterModeToVkFilter(InSamplerDesc.MagFilter);
    samplerInfo.minFilter = FilterModeToVkFilter(InSamplerDesc.MinFilter);
    samplerInfo.addressModeU = AddressModeToVkAddressMode(InSamplerDesc.AddressU);
    samplerInfo.addressModeV = AddressModeToVkAddressMode(InSamplerDesc.AddressV);
    samplerInfo.addressModeW = AddressModeToVkAddressMode(InSamplerDesc.AddressW);

    VkPhysicalDeviceFeatures features;
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceFeatures(m_VulkanAPI->GetPhysicalDevice(), &features);
    vkGetPhysicalDeviceProperties(m_VulkanAPI->GetPhysicalDevice(), &properties);
    const bool anisotropic = features.samplerAnisotropy && InSamplerDesc.MaxAnisotropy > 1.0f;
    samplerInfo.anisotropyEnable = anisotropic ? VK_TRUE : VK_FALSE;
    samplerInfo.maxAnisotropy = anisotropic ? std::min(InSamplerDesc.MaxAnisotropy, properties.limits.maxSamplerAnisotropy) : 1.0f;
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable = InSamplerDesc.Compare != CompareOp::None ? VK_TRUE : VK_FALSE;
    samplerInfo.compareOp = CompareOpToVkCompareOp(InSamplerDesc.Compare);
    samplerInfo.mipmapMode = InSamplerDesc.MinFilter == FilterMode::Linear ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.mipLodBias = 0.0f;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = VK_LOD_CLAMP_NONE;

    if (vkCreateSampler(m_VulkanAPI->GetDevice(), &samplerInfo, nullptr, &m_Sampler) != VK_SUCCESS) {
        throw std::runtime_error("failed to create texture sampler!");
    }
}

VulkanSampler::~VulkanSampler() {
    s_Samplers.Remove(this);

    if (m_Sampler != VK_NULL_HANDLE) {
        vkDestroySampler(m_VulkanAPI->GetDevice(), m_Sampler, nullptr);
        m_Sampler = VK_NULL_HANDLE;
    }
}

void VulkanSampler::DestroyAll() {
    Array<VulkanSampler*> samplersToDestroy = s_Samplers;
    for (VulkanSampler* sampler : samplersToDestroy) {
        delete sampler;
    }
    s_Samplers.Clear();
}
