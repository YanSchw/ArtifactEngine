#pragma once
#include "CoreMinimal.h"
#include "Common/UUID.h"
#include "Rendering/ShaderGraphTypes.h"
#include "Rendering/Vertex.h"
#include "Rendering/PipelineResources.h"

#include <unordered_map>

class FrameBuffer;
class Material;
class Pipeline;
class Sampler;
class ShaderBuffer;
struct RenderContext;

/** One pipeline per material and flag, rebuilt whenever the target or a resource it was created from is replaced. */
class MaterialPipelineCache {
public:
    MaterialPipelineCache(const Array<ShaderDataType>& InVertexLayout = Vertex::GetLayout());
    ~MaterialPipelineCache();

    Pipeline* Resolve(Material& InMaterial, FrameBuffer& InTarget, const RenderContext& InContext,
                      ShaderGraphFlag InFlag = ShaderGraphFlag::StaticSurface,
                      Object* InInstance = nullptr, const Array<ShaderBuffer*>& InInstanceBuffers = {},
                      const Array<SampledImageBinding>& InExtraImages = {});

    void PruneReleasedInstances();

private:
    struct Key {
        UUID Material;
        ShaderGraphFlag Flag = ShaderGraphFlag::StaticSurface;
        const Object* Instance = nullptr;

        bool operator==(const Key& InOther) const = default;
    };

    struct KeyHasher {
        size_t operator()(const Key& InKey) const;
    };

    struct Entry {
        SharedObjectPtr<Pipeline> Cached;
        Array<WeakObjectPtr<Object>> Resources;
        WeakObjectPtr<Object> Instance;
    };

    struct RetiredPipeline {
        SharedObjectPtr<Pipeline> Instance;
        uint64_t Frame = 0;
    };

    std::unordered_map<Key, Entry, KeyHasher> m_Entries;
    Array<RetiredPipeline> m_Retired;
    SharedObjectPtr<Sampler> m_Sampler;
    Array<ShaderDataType> m_VertexLayout;
};
