#pragma once
#include "Rendering/RenderPass.h"
#include "MaterialPipelineCache.h"
#include "DeferredDecalPass.gen.h"

class FrameBuffer;
class Sampler;
class VertexBuffer;

/** Projects every DecalNode onto the GBuffer once all deferred geometry is drawn. */
class DeferredDecalPass : public RenderPass {
public:
    ARTIFACT_CLASS();

    virtual RenderStageName GetStageName() const override { return RenderStageName::DeferredGeometry; }
    virtual int32_t GetOrderPreferenceIndex() const override { return 1000; }

protected:
    virtual void Initialize() override;
    virtual void Execute(const RenderContext& InContext) override;

private:
    FrameBuffer* EnsureTarget(FrameBuffer& InGBuffer);

    MaterialPipelineCache m_Pipelines;
    SharedObjectPtr<VertexBuffer> m_Cube;
    SharedObjectPtr<Sampler> m_Sampler;
    SharedObjectPtr<FrameBuffer> m_Target;
};
