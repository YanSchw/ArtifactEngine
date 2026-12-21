#include "FogPass.h"
#include "RHI/Buffer.h"
#include "RHI/FrameBuffer.h"
#include "RHI/Sampler.h"
#include "RHI/Shader.h"
#include "Rendering/ShaderLibrary.h"

static constexpr int32_t s_LutSize = 64;

struct FogUniforms {
    float Intensity = 0.0f;
    float StartDistance = 0.0f;
    float InverseDistanceRange = 0.0f;
    float EndDistance = 0.0f;
    float HeightEnabled = 0.0f;
    float BaseHeight = 0.0f;
    float InverseHeightRange = 0.0f;
    float SkyIntensity = 0.0f;
    float SunScattering = 0.0f;
    float SunScatteringExponent = 0.0f;
    float Brightness = 0.0f;
    float Padding = 0.0f;
    Vec4 DistanceLut[s_LutSize];
    Vec4 HeightLut[s_LutSize / 4];
};

void FogPass::Initialize() {
    m_Shader = ShaderLibrary::CreateShader("/Shaders/PostProcess/Fog.glsl");
    m_PointSampler = Sampler::Create({ FilterMode::Nearest, FilterMode::Nearest,
                                       AddressMode::Clamp, AddressMode::Clamp, AddressMode::Clamp });
    m_Uniforms = UniformBuffer::Create(1, sizeof(FogUniforms));
}

bool FogPass::IsActive(const RenderContext& InContext) const {
    return InContext.PostProcess.Fog.Intensity > 0.0f && InContext.Camera && InContext.SceneUniforms && m_Shader;
}

void FogPass::Process(const RenderContext& InContext, ImageView& InSource, FrameBuffer& InTarget) {
    const FogParams& params = InContext.PostProcess.Fog;
    const float start = glm::max(params.StartDistance, 0.0f);
    const float end = glm::max(params.EndDistance, start + 1e-3f);
    const float heightRange = glm::max(params.HeightRange, 1e-3f);

    FogUniforms uniforms;
    uniforms.Intensity = glm::clamp(params.Intensity, 0.0f, 1.0f);
    uniforms.StartDistance = start;
    uniforms.InverseDistanceRange = 1.0f / (end - start);
    uniforms.EndDistance = end;
    uniforms.HeightEnabled = params.HeightFog ? 1.0f : 0.0f;
    uniforms.BaseHeight = params.BaseHeight;
    uniforms.InverseHeightRange = 1.0f / heightRange;
    uniforms.SkyIntensity = glm::clamp(params.SkyIntensity, 0.0f, 1.0f);
    uniforms.SunScattering = glm::max(params.SunScattering, 0.0f);
    uniforms.SunScatteringExponent = glm::max(params.SunScatteringExponent, 1.0f);
    uniforms.Brightness = glm::max(params.Brightness, 0.0f);
    for (int32_t i = 0; i < s_LutSize; i++) {
        const float time = (float)i / (float)(s_LutSize - 1);
        const Color color = params.ColorOverDistance.Evaluate(time);
        const float density = glm::clamp(params.DensityOverDistance.Evaluate(time) * color.a, 0.0f, 1.0f);
        uniforms.DistanceLut[i] = Vec4(Vec3(ColorSpace::ToLinear(color)), density);
        uniforms.HeightLut[i / 4][i % 4] = glm::max(params.DensityOverHeight.Evaluate(time), 0.0f);
    }
    Upload(*m_Uniforms, uniforms);

    PipelineDesc desc;
    desc.Target = &InTarget;
    desc.Shader = m_Shader;
    desc.Buffers.Add(InContext.SceneUniforms);
    desc.Buffers.Add(m_Uniforms);
    desc.ImageBindings.Add({ 16, &InSource, m_PointSampler });
    desc.ImageBindings.Add({ 17, InContext.PostChain->GetScene().GetDesc().DepthAttachment, m_PointSampler });
    m_Quad.Draw(desc);
}
