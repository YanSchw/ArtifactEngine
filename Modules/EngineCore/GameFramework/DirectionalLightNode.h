#pragma once
#include "Node3D.h"
#include "Object/Pointer.h"
#include "Rendering/SceneUniforms.h"
#include "DirectionalLightNode.gen.h"

class CameraNode;
class FrameBuffer;
class Image;
class ImageView;
class Pipeline;
class Sampler;
class Shader;
class UniformBuffer;
class World;

/** A 1x1 stand-in a renderer binds while no light has rendered a shadow map */
struct ShadowMapPlaceholder {
    void Create();
    void Clear() const;

    ImageView* GetView() const;
    Sampler* GetSampler() const;

private:
    SharedObjectPtr<Image> m_Image;
    SharedObjectPtr<ImageView> m_View;
    SharedObjectPtr<FrameBuffer> m_Target;
    SharedObjectPtr<Sampler> m_Sampler;
};

/** A sun: an infinitely distant light travelling along this node's forward vector. */
class DirectionalLightNode : public Node3D {
public:
    ARTIFACT_CLASS();

    static constexpr int32_t CascadeCount = SceneUniformData::ShadowCascadeCount;
    static constexpr const char* ShadowShaderKey = "/Shaders/ShadowDepth.glsl";
    static constexpr const char* SkinnedShadowShaderKey = "/Shaders/ShadowDepthSkinned.glsl";

    DirectionalLightNode();
    ~DirectionalLightNode();

    static DirectionalLightNode* FindSun(World* InWorld);

    FUNCTION(Pure)
    Vec3 GetDirection() const { return GetForwardVector(); }

    FUNCTION(Pure)
    Color GetColor() const { return m_Color; }
    FUNCTION()
    void SetColor(const Color& InColor) { m_Color = InColor; }

    FUNCTION(Pure)
    float GetIntensity() const { return m_Intensity; }
    FUNCTION()
    void SetIntensity(float InIntensity) { m_Intensity = InIntensity; }

    FUNCTION(Pure)
    bool GetCastShadows() const { return m_CastShadows; }
    FUNCTION()
    void SetCastShadows(bool InCastShadows);

    /** Fits the cascades to InCamera's view and records one depth-only pass per cascade, drawing
     *  every shadow-casting StaticMeshNode and SkeletalMeshNode of InWorld. Returns false while
     *  shadows are off or the targets could not be built, in which case nothing was recorded. */
    bool RenderShadowMaps(World& InWorld, const CameraNode& InCamera);

    ImageView* GetShadowMapView() const;
    Sampler* GetShadowSampler() const;

    const Mat4& GetCascadeMatrix(int32_t InCascade) const;
    /** World-space size of one shadow texel, per cascade. */
    Vec4 GetCascadeTexelSizes() const { return m_CascadeTexelSizes; }
    /** Matches SceneUniformData::ShadowParams: x depth bias, y normal bias in texels, z cascade
     *  count, w the uv distance between neighbouring filter taps. */
    Vec4 GetShadowParams() const;

private:
    uint32_t GetClampedResolution() const;
    bool EnsureShadowMaps();
    void ReleaseShadowMaps();
    void UpdateCascades(const CameraNode& InCamera);
    void RecordCascadePass(World& InWorld, int32_t InCascade);
    Pipeline* ResolveSkinnedPipeline(class SkeletalMeshNode& InNode, UniformBuffer& InBones, int32_t InCascade);
    void RetireReleasedSkinnedCasters();

    struct SkinnedCaster {
        WeakObjectPtr<Object> Node;
        WeakObjectPtr<Object> Bones;
        Array<SharedObjectPtr<Pipeline>> Pipelines;
    };

    struct RetiredPipelines {
        Array<SharedObjectPtr<Pipeline>> Pipelines;
        uint64_t Frame = 0;
    };

    PROPERTY()
    Color m_Color = Color(1.0f, 0.97f, 0.91f, 1.0f);

    PROPERTY()
    float m_Intensity = 1.2f;

    PROPERTY()
    bool m_CastShadows = true;

    PROPERTY(Range = (128, 8192))
    uint32_t m_ShadowMapResolution = 2048;

    /** How far from the camera the last cascade reaches. */
    PROPERTY()
    float m_ShadowDistance = 100.0f;

    /** 0 spaces the cascades evenly, 1 spaces them logarithmically. */
    PROPERTY(Range = (0, 1))
    float m_CascadeDistribution = 0.9f;

    /** Spacing between the filter taps, in shadow texels. Raise it for softer edges. */
    PROPERTY(Range = (0, 8))
    float m_Softness = 1.5f;

    PROPERTY(Range = (0, 0.1))
    float m_DepthBias = 0.0016f;

    /** Offset along the surface normal before the lookup, in shadow texels. */
    PROPERTY(Range = (0, 10))
    float m_NormalBias = 2.0f;

    /** How far behind a cascade its light frustum starts, so casters outside the view still
     *  reach into it. */
    PROPERTY()
    float m_CasterDistance = 100.0f;

    SharedObjectPtr<Image> m_ShadowImage;
    SharedObjectPtr<ImageView> m_ShadowArrayView;
    SharedObjectPtr<Sampler> m_ShadowSampler;
    SharedObjectPtr<Shader> m_ShadowShader;
    SharedObjectPtr<Shader> m_SkinnedShadowShader;
    Array<SkinnedCaster> m_SkinnedCasters;
    Array<RetiredPipelines> m_RetiredSkinnedPipelines;
    Array<SharedObjectPtr<ImageView>> m_CascadeViews;
    Array<SharedObjectPtr<FrameBuffer>> m_CascadeTargets;
    Array<SharedObjectPtr<UniformBuffer>> m_CascadeBuffers;
    Array<SharedObjectPtr<Pipeline>> m_CascadePipelines;
    Array<Mat4> m_CascadeMatrices;
    Vec4 m_CascadeTexelSizes = Vec4(0.0f);
    uint32_t m_ShadowMapsResolution = 0;
};
