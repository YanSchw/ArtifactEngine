#include "ArtifactRenderPipeline.h"
#include "Rendering/DeferredLightPass.h"
#include "RHI/RenderingAPI.h"
#include "RHI/Sampler.h"
#include "RHI/Buffer.h"
#include "RHI/FrameBuffer.h"
#include "Rendering/GBuffer.h"
#include "RHI/Image.h"
#include "Rendering/SceneUniforms.h"
#include "RHI/Shader.h"
#include "Rendering/ShaderLibrary.h"
#include "GameFramework/World.h"
#include "GameFramework/CameraNode.h"
#include "GameFramework/PointLightNode.h"
#include "GameFramework/SpotLightNode.h"
#include "GameFramework/AmbientLightNode.h"
#include <algorithm>

static const Vec4 s_BackgroundColor = ColorSpace::ToLinear(Vec4(0.08f, 0.09f, 0.11f, 1.0f));

void ArtifactRenderPipeline::Initialize() {
    m_GeometryStage = SetFirstStage(RenderStageName::DeferredGeometry);
    m_LightingStage = m_GeometryStage->Then(RenderStageName::DeferredLighting);
    m_ForwardStage = m_LightingStage->Then(RenderStageName::Forward);
    m_PostProcessStage = m_ForwardStage->Then(RenderStageName::PostProcess);
    m_UIStage = m_PostProcessStage->Then(RenderStageName::UI);

    m_SceneUniforms = UniformBuffer::Create(0, sizeof(SceneUniformData));
    m_ResolveShader = ShaderLibrary::CreateShader("/Shaders/Deferred/Resolve.glsl");
    m_CompositeShader = ShaderLibrary::CreateShader("/Shaders/PostProcess/Composite.glsl");
    m_GBufferSampler = Sampler::Create({ FilterMode::Nearest, FilterMode::Nearest,
                                         AddressMode::Clamp, AddressMode::Clamp, AddressMode::Clamp });
    m_ShadowPlaceholder.Create();
    CreateTargets(100, 100);
}

void ArtifactRenderPipeline::CreateTargets(uint32_t InWidth, uint32_t InHeight) {
    if (m_GeometryStage->GetTarget()) {
        RenderingAPI::GetInstance()->WaitIdle();
    }
    m_Width = InWidth;
    m_Height = InHeight;

    FrameBufferDesc gbufferDesc;
    gbufferDesc.Width = InWidth;
    gbufferDesc.Height = InHeight;
    for (int32_t attachment = 0; attachment < GBufferLayout::AttachmentCount; attachment++) {
        gbufferDesc.ColorAttachments.Add(ImageView::CreateAttachment(InWidth, InHeight, GBufferLayout::GetFormat(attachment),
                                                          ImageUsage::ColorAttachment | ImageUsage::Sampled | ImageUsage::TransferSrc));
    }
    gbufferDesc.DepthAttachment = ImageView::CreateAttachment(InWidth, InHeight, GBufferLayout::DepthFormat,
                                                   ImageUsage::DepthStencil | ImageUsage::Sampled | ImageUsage::TransferSrc);
    gbufferDesc.ClearColor = Vec4(0.0f);
    m_GeometryStage->SetTarget(FrameBuffer::Create(gbufferDesc));

    FrameBufferDesc sceneDesc;
    sceneDesc.Width = InWidth;
    sceneDesc.Height = InHeight;
    sceneDesc.Samples = SceneSampleCount;
    sceneDesc.ColorAttachments.Add(ImageView::CreateAttachment(InWidth, InHeight, PostProcessPass::ChainFormat,
                                                    ImageUsage::ColorAttachment | ImageUsage::Sampled));
    // The id is packed into RGBA8
    sceneDesc.ColorAttachments.Add(ImageView::CreateAttachment(InWidth, InHeight, ImageFormat::RGBA8,
                                                    ImageUsage::ColorAttachment | ImageUsage::TransferSrc | ImageUsage::Sampled));
    sceneDesc.DepthAttachment = ImageView::CreateAttachment(InWidth, InHeight, ImageFormat::Depth32F,
                                                           ImageUsage::DepthStencil | ImageUsage::Sampled | ImageUsage::TransferSrc);
    sceneDesc.ClearColor = s_BackgroundColor;
    sceneDesc.ClearColors.Add(s_BackgroundColor);
    sceneDesc.ClearColors.Add(Vec4(0.0f));
    m_SceneTarget = FrameBuffer::Create(sceneDesc);
    m_LightingStage->SetTarget(m_SceneTarget);
    m_ForwardStage->SetTarget(m_SceneTarget);
    m_PostProcessStage->SetTarget(m_SceneTarget);
    m_UIStage->SetTarget(m_SceneTarget);

    FrameBufferDesc compositeDesc = sceneDesc;
    compositeDesc.ColorAttachments.Clear();
    compositeDesc.ColorAttachments.Add(ImageView::CreateAttachment(InWidth, InHeight, ImageFormat::RGBA8,
                                                                   ImageUsage::ColorAttachment | ImageUsage::Sampled));
    compositeDesc.ColorAttachments.Add(ImageView::CreateAttachment(InWidth, InHeight, ImageFormat::RGBA8,
                                                                   ImageUsage::ColorAttachment | ImageUsage::TransferSrc | ImageUsage::Sampled));
    compositeDesc.DepthAttachment = ImageView::CreateAttachment(InWidth, InHeight, ImageFormat::Depth32F, ImageUsage::DepthStencil);
    m_CompositeTarget = FrameBuffer::Create(compositeDesc);
}

void ArtifactRenderPipeline::PrepareFrame(RenderContext& InOutContext) {
    if (m_Width != InOutContext.Width || m_Height != InOutContext.Height) {
        CreateTargets(InOutContext.Width, InOutContext.Height);
    }

    CameraNode* camera = InOutContext.Camera;
    if (camera) {
        camera->SetAspectRatio(InOutContext.Width / (float)InOutContext.Height);
    }

    DirectionalLightNode* sun = DirectionalLightNode::FindSun(InOutContext.World);
    const bool shadowsRendered = sun && camera && sun->RenderShadowMaps(*InOutContext.World, *camera);
    if (!shadowsRendered) {
        m_ShadowPlaceholder.Clear();
    }
    m_ShadowSource = shadowsRendered ? sun : nullptr;

    InOutContext.SceneUniforms = m_SceneUniforms.Get();
    InOutContext.PostChain = &m_PostChain;
    InOutContext.ShadowMap = shadowsRendered ? sun->GetShadowMapView() : m_ShadowPlaceholder.GetView();
    InOutContext.ShadowSampler = shadowsRendered ? sun->GetShadowSampler() : m_ShadowPlaceholder.GetSampler();

    CollectLights(InOutContext);
    RenderSpotShadowMaps(InOutContext);
    InOutContext.SpotShadowMap = m_SpotShadows.GetView();
    InOutContext.SpotShadowSampler = m_SpotShadows.GetSampler();
    UploadSceneUniforms(InOutContext, sun);
}

struct LightCullFrustum {
    Vec4 Planes[6];
    int32_t PlaneCount = 0;

    explicit LightCullFrustum(const Mat4& InViewProjection) {
        const Mat4 m = glm::transpose(InViewProjection);
        const Vec4 candidates[6] = { m[3] + m[0], m[3] - m[0], m[3] + m[1], m[3] - m[1], m[2], m[3] - m[2] };
        for (const Vec4& plane : candidates) {
            const float length = glm::length(Vec3(plane));
            if (length > 1e-6f) {
                Planes[PlaneCount++] = plane / length;
            }
        }
    }

    bool Overlaps(const Vec3& InCenter, float InRadius) const {
        for (int32_t i = 0; i < PlaneCount; i++) {
            if (glm::dot(Vec3(Planes[i]), InCenter) + Planes[i].w < -InRadius) {
                return false;
            }
        }
        return true;
    }
};

template<typename TLight>
static void KeepMostRelevant(Array<std::pair<float, TLight*>>& InOutRanked, int32_t InMax, Array<TLight*>& OutLights) {
    std::stable_sort(InOutRanked.Data(), InOutRanked.Data() + InOutRanked.Size(),
              [](const auto& InA, const auto& InB) { return InA.first < InB.first; });
    for (int32_t i = 0; i < InOutRanked.Size() && i < InMax; i++) {
        OutLights.Add(InOutRanked[i].second);
    }
}

void ArtifactRenderPipeline::CollectLights(const RenderContext& InContext) {
    m_PointLights.Clear();
    m_SpotLights.Clear();
    if (!InContext.World) {
        return;
    }

    CameraNode* camera = InContext.Camera;
    const Vec3 eye = camera ? camera->GetPosition() : Vec3(0.0f);
    const LightCullFrustum frustum(camera ? camera->GetViewProjectionMatrix() : Mat4(1.0f));
    const auto rank = [&](Node3D& InLight, float InRadius, float& OutScore) {
        OutScore = glm::max(glm::length(InLight.GetPosition() - eye) - InRadius, 0.0f);
        return !camera || frustum.Overlaps(InLight.GetPosition(), InRadius);
    };

    Array<std::pair<float, PointLightNode*>> points;
    Array<std::pair<float, SpotLightNode*>> spots;
    uint32_t shadowResolution = 1;
    int32_t casters = 0;
    for (Node* node : InContext.World->GetAllNodes()) {
        float score = 0.0f;
        if (PointLightNode* point = node->As<PointLightNode>()) {
            if (point->IsEnabled() && rank(*point, point->GetRadius(), score)) {
                points.Add({ score, point });
            }
        } else if (SpotLightNode* spot = node->As<SpotLightNode>()) {
            if (!spot->IsEnabled()) {
                continue;
            }
            if (spot->GetCastShadows()) {
                shadowResolution = glm::max(shadowResolution, spot->GetShadowMapResolution());
                casters++;
            }
            if (rank(*spot, spot->GetRadius(), score)) {
                spots.Add({ score, spot });
            }
        }
    }
    KeepMostRelevant(points, SceneUniformData::MaxPointLights, m_PointLights);
    KeepMostRelevant(spots, SceneUniformData::MaxSpotLights, m_SpotLights);
    m_SpotShadows.Resize(shadowResolution, glm::clamp(casters, 1, SpotShadowMaps::MaxLayers));
}

void ArtifactRenderPipeline::RenderSpotShadowMaps(const RenderContext& InContext) {
    const int32_t layerCount = m_SpotShadows.GetLayerCount();
    Array<SpotLightNode*> casters;
    for (SpotLightNode* light : m_SpotLights) {
        if (light->GetCastShadows() && casters.Size() < layerCount) {
            casters.Add(light);
        }
    }

    Array<SpotLightNode*> owners;
    owners.Resize(layerCount);
    for (int32_t layer = 0; layer < layerCount && layer < m_SpotLayerOwners.Size(); layer++) {
        if (casters.Contains(m_SpotLayerOwners[layer])) {
            owners[layer] = m_SpotLayerOwners[layer];
        }
    }
    for (SpotLightNode* light : casters) {
        if (!owners.Contains(light)) {
            owners[owners.IndexOf(nullptr)] = light;
        }
    }
    m_SpotLayerOwners = owners;

    for (int32_t layer = 0; layer < layerCount; layer++) {
        SpotLightNode* owner = owners[layer];
        if (!owner || !owner->RenderShadowMap(*InContext.World, m_SpotShadows.GetLayerTarget(layer))) {
            owners[layer] = nullptr;
            m_SpotShadows.ClearLayer(layer);
        }
    }

    m_SpotShadowLayers.Clear();
    for (SpotLightNode* light : m_SpotLights) {
        m_SpotShadowLayers.Add(light->GetCastShadows() ? owners.IndexOf(light) : -1);
    }
}

void ArtifactRenderPipeline::TransitionRenderStage(RenderStage* InFrom, RenderStage& InTo, const RenderContext& InContext) {
    if (&InTo == m_PostProcessStage) {
        m_PostChain.Begin(*m_SceneTarget);
        return;
    }
    if (&InTo == m_UIStage) {
        Composite(InTo, InContext);
        return;
    }
    if (InFrom && InFrom->GetTarget() == InTo.GetTarget()) {
        return;
    }
    InTo.BeginTarget();
    if (InFrom == m_GeometryStage && &InTo == m_LightingStage) {
        ResolveGBuffer(*InFrom, InTo, InContext);
    }
}

/** Carries depth, node ids and emissive over, so lighting only adds onto it and forward geometry
 *  is occluded by deferred geometry. */
void ArtifactRenderPipeline::ResolveGBuffer(RenderStage& InGeometry, RenderStage& InLighting, const RenderContext& InContext) {
    if (!m_ResolveShader) {
        return;
    }
    m_ResolveQuad.Draw(DeferredLightPass::DescribeGBufferRead(*InLighting.GetTarget(), *InGeometry.GetTarget(),
                                                              *m_ResolveShader, *m_GBufferSampler, InContext));
}

void ArtifactRenderPipeline::Composite(RenderStage& InUI, const RenderContext& InContext) {
    if (InContext.BufferView) {
        InUI.SetTarget(m_CompositeTarget);
        InUI.BeginTarget();
        DrawBufferView(*InContext.BufferView, *m_CompositeTarget, InContext);
        return;
    }
    // Nothing post processed: the scene's render pass is still open, so overlays go straight into it.
    if (!m_PostChain.HasProcessed() || !m_CompositeShader) {
        InUI.SetTarget(m_SceneTarget);
        return;
    }
    InUI.SetTarget(m_CompositeTarget);
    InUI.BeginTarget();

    const FrameBufferDesc& scene = m_SceneTarget->GetDesc();
    PipelineDesc desc;
    desc.Target = m_CompositeTarget;
    desc.Shader = m_CompositeShader;
    desc.ImageBindings.Add({ 16, m_PostChain.GetSource(), m_GBufferSampler });
    desc.ImageBindings.Add({ 17, scene.ColorAttachments[NodeIdAttachment], m_GBufferSampler });
    desc.ImageBindings.Add({ 18, scene.DepthAttachment, m_GBufferSampler });
    m_CompositeQuad.Draw(desc);
}

void ArtifactRenderPipeline::UploadSceneUniforms(const RenderContext& InContext, DirectionalLightNode* InSun) {
    m_Time += (float)InContext.DeltaTime;

    SceneUniformData data;
    data.Time = m_Time;
    if (InContext.Camera) {
        data.ViewProjection = glm::translate(Mat4(1.0f), Vec3(InContext.ProjectionJitter, 0.0f))
                            * InContext.Camera->GetViewProjectionMatrix();
        data.InverseViewProjection = glm::inverse(data.ViewProjection);
        data.CameraPosition = Vec4(InContext.Camera->GetPosition(), 1.0f);
    }

    if (InSun) {
        data.SunDirection = Vec4(InSun->GetDirection(), 0.0f);
        data.SunColor = ColorSpace::ToLinear(InSun->GetColor()) * InSun->GetIntensity();
        data.CascadeTexelSizes = InSun->GetCascadeTexelSizes();
        data.ShadowParams = m_ShadowSource.Get() == InSun ? InSun->GetShadowParams() : Vec4(0.0f);
        for (int32_t cascade = 0; cascade < SceneUniformData::ShadowCascadeCount; cascade++) {
            data.ShadowMatrices[cascade] = InSun->GetCascadeMatrix(cascade);
        }
    }

    if (InContext.World) {
        for (Node* node : InContext.World->GetAllNodes()) {
            AmbientLightNode* ambient = node->As<AmbientLightNode>();
            if (ambient && ambient->IsEnabled()) {
                ambient->AccumulateCube(data.AmbientCube);
            }
        }
    }

    for (int32_t i = 0; i < m_PointLights.Size(); i++) {
        data.PointLightPositions[i] = Vec4(m_PointLights[i]->GetPosition(), m_PointLights[i]->GetRadius());
        data.PointLightColors[i] = ColorSpace::ToLinear(m_PointLights[i]->GetColor()) * m_PointLights[i]->GetIntensity();
    }
    data.PointLightCount = (float)m_PointLights.Size();

    for (int32_t i = 0; i < m_SpotLights.Size(); i++) {
        SpotLightNode* light = m_SpotLights[i];
        const int32_t layer = m_SpotShadowLayers[i];
        data.SpotLightPositions[i] = Vec4(light->GetPosition(), light->GetRadius());
        const float cosOuter = glm::cos(glm::radians(light->GetOuterConeAngle()));
        const float cosInner = glm::max(glm::cos(glm::radians(light->GetInnerConeAngle())), cosOuter + 1e-4f);
        data.SpotLightDirections[i] = Vec4(light->GetDirection(), cosOuter);
        data.SpotLightColors[i] = Vec4(Vec3(ColorSpace::ToLinear(light->GetColor())) * light->GetIntensity(), cosInner);
        data.SpotShadowParams[i] = layer >= 0 ? light->GetShadowParams(layer, m_SpotShadows.GetResolution()) : Vec4(-1.0f, 0.0f, 0.0f, 0.0f);
        if (layer >= 0) {
            data.SpotShadowMatrices[layer] = light->GetShadowMatrix();
        }
    }
    data.SpotLightCount = (float)m_SpotLights.Size();
    data.ShadingModelMask = DeferredShadingModelPass::CollectShadingModelMask(*m_LightingStage);

    void* mapped = m_SceneUniforms->MapData(sizeof(data), 0);
    memcpy(mapped, &data, sizeof(data));
    m_SceneUniforms->UnmapData();
}

Array<RenderBufferView> ArtifactRenderPipeline::GetBufferViews() const {
    const RenderStageName gbuffer = RenderStageName::DeferredGeometry;
    return {
        { "GBuffer Base Color", gbuffer, GBufferLayout::Albedo, RenderBufferKind::Color },
        { "GBuffer World Normal", gbuffer, GBufferLayout::Normal, RenderBufferKind::Data },
        { "GBuffer Metallic", gbuffer, GBufferLayout::Material, RenderBufferKind::Data, 0 },
        { "GBuffer Roughness", gbuffer, GBufferLayout::Material, RenderBufferKind::Data, 1 },
        { "GBuffer Specular", gbuffer, GBufferLayout::Material, RenderBufferKind::Data, 2 },
        { "GBuffer Ambient Occlusion", gbuffer, GBufferLayout::Material, RenderBufferKind::Data, 3 },
        { "GBuffer Custom Data", gbuffer, GBufferLayout::CustomData, RenderBufferKind::Color },
        { "GBuffer Emissive", gbuffer, GBufferLayout::Emissive, RenderBufferKind::Color },
        { "GBuffer Node ID", gbuffer, GBufferLayout::NodeId, RenderBufferKind::NodeId },
        { "GBuffer Shading Mask", gbuffer, GBufferLayout::ShadingMask, RenderBufferKind::ShadingMask },
        { "GBuffer Depth", gbuffer, RenderBufferView::DepthAttachment, RenderBufferKind::Depth },
        { "After Deferred Lighting", RenderStageName::DeferredLighting, 0, RenderBufferKind::Color },
        { "After Forward", RenderStageName::Forward, 0, RenderBufferKind::Color },
        { "Scene Depth", RenderStageName::Forward, RenderBufferView::DepthAttachment, RenderBufferKind::Depth },
        { "Scene Node ID", RenderStageName::Forward, NodeIdAttachment, RenderBufferKind::NodeId },
    };
}

uint32_t ArtifactRenderPipeline::PickNodeId(uint32_t InX, uint32_t InY) const {
    FrameBuffer* scene = GetFrameBuffer().Get();
    return scene ? scene->ReadPixelUint(NodeIdAttachment, InX, InY) : 0;
}

float ArtifactRenderPipeline::PickDepth(uint32_t InX, uint32_t InY) const {
    return m_SceneTarget->ReadDepth(InX, InY);
}
