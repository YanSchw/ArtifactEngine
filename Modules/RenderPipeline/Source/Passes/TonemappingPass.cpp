#include "TonemappingPass.h"

struct TonemappingUniforms {
    Vec4 Params = Vec4(0.0f);
};

bool TonemappingPass::IsRunning(const RenderContext& InContext) const {
    return !InContext.BufferView && HasShader();
}

void TonemappingPass::Process(const RenderContext& InContext, ImageView& InSource, FrameBuffer& InTarget) {
    TonemappingUniforms uniforms;
    const TonemappingParams params = InContext.PostProcessEnabled ? InContext.PostProcess.Tonemapping : TonemappingParams();
    const TonemappingMode mode = InContext.PostProcessEnabled ? params.Mode : TonemappingMode::None;
    const float exposure = InContext.PostProcessEnabled ? params.Exposure : 0.0f;
    uniforms.Params = Vec4(glm::exp2(exposure), (float)mode, glm::max(params.WhitePoint, 1e-3f), 0.0f);
    DrawEffect(InSource, InTarget, uniforms);
}
