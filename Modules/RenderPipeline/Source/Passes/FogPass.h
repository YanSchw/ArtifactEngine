#pragma once
#include "Rendering/PostProcessPass.h"
#include "Rendering/FullscreenQuad.h"
#include "FogPass.gen.h"

class Sampler;
class Shader;
class UniformBuffer;

class FogPass : public PostProcessPass {
public:
    ARTIFACT_CLASS();

    virtual int32_t GetOrderPreferenceIndex() const override { return -150; }

protected:
    virtual void Initialize() override;
    virtual bool IsActive(const RenderContext& InContext) const override;
    virtual void Process(const RenderContext& InContext, ImageView& InSource, FrameBuffer& InTarget) override;

private:
    SharedObjectPtr<Shader> m_Shader;
    SharedObjectPtr<Sampler> m_PointSampler;
    SharedObjectPtr<UniformBuffer> m_Uniforms;
    FullscreenQuad m_Quad;
};
