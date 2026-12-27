#pragma once
#include "Rendering/RenderPipeline.h"
#include "Rendering/FullscreenQuad.h"
#include "RHI/Image.h"
#include "Rendering/PostProcessPass.h"
#include "Object/Pointer.h"
#include "GameFramework/DirectionalLightNode.h"
#include "GameFramework/SpotLightNode.h"
#include "ArtifactRenderPipeline.gen.h"

class FrameBuffer;
class PointLightNode;
class Sampler;
class Shader;
class UniformBuffer;

class ArtifactRenderPipeline : public RenderPipeline {
public:
    ARTIFACT_CLASS();

    static constexpr int32_t NodeIdAttachment = 1;
    static constexpr SampleCount SceneSampleCount = SampleCount::X8;

    virtual uint32_t PickNodeId(uint32_t InX, uint32_t InY) const override;
    virtual float PickDepth(uint32_t InX, uint32_t InY) const override;
    virtual Array<RenderBufferView> GetBufferViews() const override;

protected:
    virtual void Initialize() override;
    virtual void PrepareFrame(RenderContext& InOutContext) override;
    virtual void TransitionRenderStage(RenderStage* InFrom, RenderStage& InTo, const RenderContext& InContext) override;

private:
    void CreateTargets(uint32_t InWidth, uint32_t InHeight);
    void CollectLights(const RenderContext& InContext);
    void RenderSpotShadowMaps(const RenderContext& InContext);
    void UploadSceneUniforms(const RenderContext& InContext, DirectionalLightNode* InSun);
    void ResolveGBuffer(RenderStage& InGeometry, RenderStage& InLighting, const RenderContext& InContext);
    /** Carries the post processed image, the scene's depth and node ids into the UI stage's target. */
    void Composite(RenderStage& InUI, const RenderContext& InContext);

    RenderStage* m_GeometryStage = nullptr;
    RenderStage* m_LightingStage = nullptr;
    RenderStage* m_ForwardStage = nullptr;
    RenderStage* m_PostProcessStage = nullptr;
    RenderStage* m_UIStage = nullptr;

    SharedObjectPtr<UniformBuffer> m_SceneUniforms;
    SharedObjectPtr<Shader> m_ResolveShader;
    SharedObjectPtr<Sampler> m_GBufferSampler;
    FullscreenQuad m_ResolveQuad;
    SharedObjectPtr<Shader> m_CompositeShader;
    SharedObjectPtr<FrameBuffer> m_SceneTarget;
    SharedObjectPtr<FrameBuffer> m_CompositeTarget;
    FullscreenQuad m_CompositeQuad;
    PostProcessChain m_PostChain;
    ShadowMapPlaceholder m_ShadowPlaceholder;
    WeakObjectPtr<DirectionalLightNode> m_ShadowSource;
    SpotShadowMaps m_SpotShadows;
    Array<PointLightNode*> m_PointLights;
    Array<SpotLightNode*> m_SpotLights;
    Array<int32_t> m_SpotShadowLayers;
    Array<SpotLightNode*> m_SpotLayerOwners;
    uint32_t m_Width = 0;
    uint32_t m_Height = 0;
    float m_Time = 0.0f;
};
