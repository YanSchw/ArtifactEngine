#pragma once
#include "RHI/Shader.h"
#include "RHI/RenderingAPI.h"
#include "VulkanAPI.h"

#include <vulkan/vulkan.h>
#include "VulkanShader.gen.h"

class VulkanShader : public Shader {
public:
    ARTIFACT_CLASS();

    VulkanShader(const CompiledShader& InCompiledShader, VulkanAPI& InVulkanAPI);
    virtual ~VulkanShader();
    virtual ShaderType GetShaderType() const override;
    virtual void Reload(const CompiledShader& InCompiledShader) override;

    VkShaderModule GetModule(ShaderStage InStage) const;

    static void DestroyAll();

private:
    void CreateModules(const CompiledShader& InCompiledShader);
    void DestroyModules();

private:
    VkShaderModule m_VertexShaderModule = VK_NULL_HANDLE;
    VkShaderModule m_FragmentShaderModule = VK_NULL_HANDLE;
    VkShaderModule m_ComputeShaderModule = VK_NULL_HANDLE;

    VulkanAPI* m_VulkanAPI = nullptr;

    friend class VulkanAPI;
};
