#include "TonemappingPass.h"

/** Mirrors TonemappingBlock in /Shaders/PostProcess/Tonemapping.glsl. */
struct TonemappingUniforms {
    Vec4 Params = Vec4(0.0f);
    Vec4 Grading = Vec4(0.0f);
    Vec4 WhiteBalance = Vec4(1.0f);
    Vec4 ColorFilter = Vec4(1.0f);
    Vec4 Lift = Vec4(0.0f);
    Vec4 InverseGamma = Vec4(1.0f);
    Vec4 Gain = Vec4(1.0f);
};

static float Luminance(const Vec3& InColor) {
    return glm::dot(InColor, Vec3(0.2126f, 0.7152f, 0.0722f));
}

static Vec3 Chroma(const Color& InColor) {
    const Vec3 linear = Vec3(ColorSpace::ToLinear(InColor));
    return linear - Luminance(linear);
}

static Vec3 CIExyToLMS(float InX, float InY) {
    const float X = InX / InY;
    const float Z = (1.0f - InX - InY) / InY;
    return Vec3(0.7328f * X + 0.4296f - 0.1624f * Z,
                -0.7036f * X + 1.6975f + 0.0061f * Z,
                0.0030f * X + 0.0136f + 0.9834f * Z);
}

static Vec3 WhiteBalanceCoefficients(float InTemperature, float InTint) {
    const float temperature = InTemperature / 65.0f;
    const float tint = InTint / 65.0f;
    const float x = 0.31271f - temperature * (temperature < 0.0f ? 0.1f : 0.05f);
    const float y = 2.87f * x - 3.0f * x * x - 0.27509507f + tint * 0.05f;
    return Vec3(0.949237f, 1.03542f, 1.08728f) / CIExyToLMS(x, y);
}

bool TonemappingPass::IsRunning(const RenderContext& InContext) const {
    return !InContext.BufferView && HasShader();
}

void TonemappingPass::Process(const RenderContext& InContext, ImageView& InSource, FrameBuffer& InTarget) {
    TonemappingUniforms uniforms;
    const TonemappingParams params = InContext.PostProcessEnabled ? InContext.PostProcess.Tonemapping : TonemappingParams();
    const TonemappingMode mode = InContext.PostProcessEnabled ? params.Mode : TonemappingMode::None;
    const float exposure = InContext.PostProcessEnabled ? params.Exposure : 0.0f;
    uniforms.Params = Vec4(glm::exp2(exposure), (float)mode, glm::max(params.WhitePoint, 1e-3f), 0.0f);

    const ColorGradingParams& grading = InContext.PostProcess.ColorGrading;
    if (InContext.PostProcessEnabled && grading.Enabled) {
        uniforms.Grading = Vec4(1.0f, glm::max(1.0f + grading.Contrast / 100.0f, 0.01f),
                                glm::max(1.0f + grading.Saturation / 100.0f, 0.0f), glm::radians(grading.HueShift));
        uniforms.WhiteBalance = Vec4(WhiteBalanceCoefficients(grading.Temperature, grading.Tint), 0.0f);
        uniforms.ColorFilter = Vec4(Vec3(ColorSpace::ToLinear(grading.ColorFilter)), 0.0f);
        uniforms.Lift = Vec4(Chroma(grading.Lift) * 0.1f + grading.LiftOffset * 0.1f, 0.0f);
        uniforms.InverseGamma = Vec4(1.0f / glm::max(Vec3(1.0f) + Chroma(grading.Gamma) * 0.5f + grading.GammaOffset * 0.8f, Vec3(0.05f)), 0.0f);
        uniforms.Gain = Vec4(glm::max(Vec3(1.0f) + Chroma(grading.Gain) + grading.GainOffset, Vec3(0.0f)), 0.0f);
    }
    DrawEffect(InSource, InTarget, uniforms);
}
