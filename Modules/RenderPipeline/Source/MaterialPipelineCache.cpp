#include "MaterialPipelineCache.h"
#include "Assets/Material.h"
#include "Assets/Texture2D.h"
#include "Rendering/Buffer.h"
#include "Rendering/FrameBuffer.h"
#include "Rendering/Pipeline.h"
#include "Rendering/RenderPass.h"
#include "Rendering/RenderingAPI.h"
#include "Rendering/Sampler.h"
#include "Rendering/Shader.h"
#include "Rendering/ShaderTemplate.h"
#include "Rendering/Texture.h"

MaterialPipelineCache::MaterialPipelineCache(const Array<ShaderDataType>& InVertexLayout) : m_VertexLayout(InVertexLayout) {
    SamplerDesc samplerDesc;
    samplerDesc.MagFilter = FilterMode::Linear;
    samplerDesc.MinFilter = FilterMode::Linear;
    m_Sampler = Sampler::Create(samplerDesc);
}

MaterialPipelineCache::~MaterialPipelineCache() = default;

static bool Matches(const Array<WeakObjectPtr<Object>>& InCached, const Array<Object*>& InResources) {
    if (InCached.Size() != InResources.Size()) {
        return false;
    }
    for (int32_t i = 0; i < InCached.Size(); i++) {
        if (InCached[i].Get() != InResources[i]) {
            return false;
        }
    }
    return true;
}

size_t MaterialPipelineCache::KeyHasher::operator()(const Key& InKey) const {
    return std::hash<UUID>()(InKey.Material) ^ (std::hash<uint8_t>()((uint8_t)InKey.Flag) << 1)
         ^ (std::hash<const void*>()(InKey.Instance) << 2);
}

void MaterialPipelineCache::PruneReleasedInstances() {
    RenderingAPI* api = RenderingAPI::GetInstance();
    const uint64_t completed = api ? api->GetCompletedFrames() : ~0ull;
    m_Retired.Filter([completed](const RetiredPipeline& InRetired) { return InRetired.Frame > completed; });

    for (auto it = m_Entries.begin(); it != m_Entries.end();) {
        if (!it->first.Instance || it->second.Instance.Get()) {
            ++it;
            continue;
        }
        m_Retired.Add({ it->second.Cached, api ? api->GetSubmittedFrames() + 1 : 0 });
        it = m_Entries.erase(it);
    }
}

Pipeline* MaterialPipelineCache::Resolve(Material& InMaterial, FrameBuffer& InTarget, const RenderContext& InContext,
                                         ShaderGraphFlag InFlag, Object* InInstance, const Array<ShaderBuffer*>& InInstanceBuffers,
                                         const Array<SampledImageBinding>& InExtraImages) {
    Shader* shader = InMaterial.GetShader(InFlag);
    Array<Object*> resources = { &InTarget, shader, InMaterial.GetPropertyBuffer(), InContext.SceneUniforms, InContext.ShadowMap, InContext.SpotShadowMap };
    for (ShaderBuffer* buffer : InInstanceBuffers) {
        resources.Add(buffer);
    }
    Array<SampledImageBinding> imageBindings;
    imageBindings.Add({ ShaderTemplate::ShadowMapBinding, InContext.ShadowMap, InContext.ShadowSampler });
    imageBindings.Add({ ShaderTemplate::SpotShadowMapBinding, InContext.SpotShadowMap, InContext.SpotShadowSampler });
    for (const SampledImageBinding& image : InExtraImages) {
        resources.Add(std::get<1>(image).Get());
        imageBindings.Add(image);
    }
    for (const MaterialTextureBinding& binding : InMaterial.GetTextureBindings()) {
        Texture* texture = binding.Texture ? binding.Texture->GetTexture() : nullptr;
        if (!texture) {
            return nullptr;
        }
        resources.Add(texture);
        imageBindings.Add({ binding.Binding, texture->GetDefaultView(), m_Sampler });
    }

    Entry& cached = m_Entries[Key{ InMaterial.GetId(), InFlag, InInstance }];
    if (cached.Cached && Matches(cached.Resources, resources)) {
        return cached.Cached.Get();
    }

    PipelineDesc desc;
    desc.Target = &InTarget;
    desc.Shader = shader;
    desc.VertexLayout = InFlag == ShaderGraphFlag::StaticSurface ? m_VertexLayout : ShaderGraphFlags::GetVertexLayout(InFlag);
    desc.Buffers.Add(InContext.SceneUniforms);
    if (UniformBuffer* properties = InMaterial.GetPropertyBuffer()) {
        desc.Buffers.Add(properties);
    }
    for (ShaderBuffer* buffer : InInstanceBuffers) {
        desc.Buffers.Add(buffer);
    }
    desc.ImageBindings = imageBindings;

    cached.Cached = Pipeline::Create(desc);
    cached.Instance = InInstance;
    cached.Resources.Clear();
    for (Object* resource : resources) {
        cached.Resources.Add(WeakObjectPtr<Object>(resource));
    }
    return cached.Cached.Get();
}
