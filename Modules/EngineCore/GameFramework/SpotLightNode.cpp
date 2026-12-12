#include "SpotLightNode.h"
#include "DirectionalLightNode.h"
#include "Rendering/FrameBuffer.h"
#include "Rendering/Image.h"
#include "Rendering/RenderingAPI.h"
#include "Rendering/RenderingCommand.h"
#include "Rendering/Sampler.h"

void SpotShadowMaps::Resize(uint32_t InResolution, int32_t InLayerCount) {
    if (m_Image.Get() && m_Resolution == InResolution && GetLayerCount() == InLayerCount) {
        return;
    }
    if (m_Image.Get()) {
        RenderingAPI::GetInstance()->WaitIdle();
    }

    m_LayerTargets.Clear();
    m_LayerViews.Clear();
    m_Image = ShadowMaps::CreateImage(InResolution, (uint32_t)InLayerCount);
    m_View = ShadowMaps::CreateView(m_Image, 0, (uint32_t)InLayerCount, true);
    if (!m_Sampler.Get()) {
        m_Sampler = ShadowMaps::CreateSampler();
    }

    for (int32_t layer = 0; layer < InLayerCount; layer++) {
        m_LayerViews.Add(ShadowMaps::CreateView(m_Image, (uint32_t)layer, 1, false));

        FrameBufferDesc targetDesc;
        targetDesc.Width = InResolution;
        targetDesc.Height = InResolution;
        targetDesc.DepthAttachment = m_LayerViews[layer];
        m_LayerTargets.Add(FrameBuffer::Create(targetDesc));
    }
    m_Resolution = InResolution;
}

void SpotShadowMaps::ClearLayer(int32_t InLayer) const {
    RenderingAPI::GetInstance()->GetRenderQueue().Push(RenderCommandType::BeginRenderPass, CmdBeginRenderPass{ m_LayerTargets[InLayer] });
}

ImageView* SpotShadowMaps::GetView() const {
    return m_View.Get();
}

Sampler* SpotShadowMaps::GetSampler() const {
    return m_Sampler.Get();
}

SpotLightNode::SpotLightNode() {
    SetLocalEulerRotation(Vec3(90.0f, 0.0f, 0.0f));
}

float SpotLightNode::GetOuterConeAngle() const {
    return glm::clamp(m_OuterConeAngle, 1.0f, 89.0f);
}

float SpotLightNode::GetInnerConeAngle() const {
    return glm::clamp(m_InnerConeAngle, 0.0f, GetOuterConeAngle());
}

uint32_t SpotLightNode::GetShadowMapResolution() const {
    return glm::clamp(m_ShadowMapResolution, 128u, 4096u);
}

Mat4 SpotLightNode::GetShadowMatrix() const {
    const Vec3 position = GetPosition();
    const Vec3 direction = GetDirection();
    const Vec3 up = glm::abs(direction.y) > 0.99f ? VecUtils::Forward : VecUtils::Up;
    const float nearClip = glm::max(m_ShadowNearClip, 0.01f);
    const float farClip = glm::max(m_Radius, nearClip + 0.01f);
    const Mat4 projection = glm::perspectiveLH(glm::radians(GetOuterConeAngle() * 2.0f), 1.0f, nearClip, farClip);
    return projection * glm::lookAtLH(position, position + direction, up);
}

Vec4 SpotLightNode::GetShadowParams(int32_t InLayer, uint32_t InResolution) const {
    const float resolution = (float)glm::max(InResolution, 1u);
    const float texelPerDistance = 2.0f * glm::tan(glm::radians(GetOuterConeAngle())) / resolution;
    return Vec4((float)InLayer, m_DepthBias, m_NormalBias * texelPerDistance, glm::max(m_Softness, 0.0f) / resolution);
}

bool SpotLightNode::RenderShadowMap(World& InWorld, const SharedObjectPtr<FrameBuffer>& InTarget) {
    if (!m_CastShadows || !IsEnabled() || !RenderingAPI::GetInstance()) {
        return false;
    }
    if (m_ShadowRenderer.GetTarget() != InTarget.Get() && !m_ShadowRenderer.Initialize(InTarget)) {
        return false;
    }
    m_ShadowRenderer.Record(InWorld, GetShadowMatrix());
    return true;
}
