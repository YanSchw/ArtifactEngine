#pragma once
#include "RenderPass.h"
#include "FullscreenQuad.h"
#include "DeferredLightPass.gen.h"

class FrameBuffer;
class RenderStage;
class Sampler;
class Shader;

/** Lights the DeferredGeometry stage's GBuffer with one fullscreen draw, added onto the stage's target. */
class DeferredLightPass : public RenderPass {
public:
    ARTIFACT_CLASS();

    /** The bindings /Shaders/Deferred/Common.glsl reads, drawing into InTarget. */
    static PipelineDesc DescribeGBufferRead(FrameBuffer& InTarget, FrameBuffer& InGBuffer, Shader& InShader,
                                            Sampler& InSampler, const RenderContext& InContext);

    virtual RenderStageName GetStageName() const override { return RenderStageName::DeferredLighting; }

protected:
    virtual const char* GetShaderKey() const = 0;
    virtual void Initialize() override;
    virtual void Execute(const RenderContext& InContext) override;

private:
    SharedObjectPtr<Shader> m_Shader;
    SharedObjectPtr<Sampler> m_Sampler;
    FullscreenQuad m_Quad;
};

class DeferredShadingModelPass : public DeferredLightPass {
public:
    ARTIFACT_CLASS();

    virtual uint32_t GetShadingModelMask() const = 0;

    static uint32_t CollectShadingModelMask(const RenderStage& InStage);
};
