#pragma once
#include "Node3D.h"
#include "Object/Pointer.h"
#include "Rendering/SceneUniforms.h"
#include "ShadowDepthRenderer.h"
#include "SpotLightNode.gen.h"

class FrameBuffer;
class Image;
class ImageView;
class Sampler;
class World;

/** The layered shadow map every shadow-casting SpotLightNode of a frame renders one layer of. */
struct SpotShadowMaps {
    static constexpr int32_t MaxLayers = SceneUniformData::MaxShadowedSpotLights;

    void Resize(uint32_t InResolution, int32_t InLayerCount);
    void ClearLayer(int32_t InLayer) const;

    const SharedObjectPtr<FrameBuffer>& GetLayerTarget(int32_t InLayer) const { return m_LayerTargets[InLayer]; }
    uint32_t GetResolution() const { return m_Resolution; }
    int32_t GetLayerCount() const { return m_LayerTargets.Size(); }
    ImageView* GetView() const;
    Sampler* GetSampler() const;

private:
    SharedObjectPtr<Image> m_Image;
    SharedObjectPtr<ImageView> m_View;
    SharedObjectPtr<Sampler> m_Sampler;
    Array<SharedObjectPtr<ImageView>> m_LayerViews;
    Array<SharedObjectPtr<FrameBuffer>> m_LayerTargets;
    uint32_t m_Resolution = 0;
};

/** A cone of light shining along this node's forward vector, fading out across the inner to outer
 *  angle and with distance up to its radius. */
class SpotLightNode : public Node3D {
public:
    ARTIFACT_CLASS();

    SpotLightNode();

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
    float GetRadius() const { return m_Radius; }
    FUNCTION()
    void SetRadius(float InRadius) { m_Radius = InRadius; }

    FUNCTION(Pure)
    float GetInnerConeAngle() const;
    FUNCTION()
    void SetInnerConeAngle(float InDegrees) { m_InnerConeAngle = InDegrees; }

    FUNCTION(Pure)
    float GetOuterConeAngle() const;
    FUNCTION()
    void SetOuterConeAngle(float InDegrees) { m_OuterConeAngle = InDegrees; }

    FUNCTION(Pure)
    bool GetCastShadows() const { return m_CastShadows; }
    FUNCTION()
    void SetCastShadows(bool InCastShadows) { m_CastShadows = InCastShadows; }

    uint32_t GetShadowMapResolution() const;

    /** Records one perspective depth pass from the light into InTarget. */
    bool RenderShadowMap(World& InWorld, const SharedObjectPtr<FrameBuffer>& InTarget);

    Mat4 GetShadowMatrix() const;
    /** Matches SceneUniformData::SpotShadowParams. */
    Vec4 GetShadowParams(int32_t InLayer, uint32_t InResolution) const;

private:
    PROPERTY()
    Color m_Color = Color(1.0f, 0.9f, 0.75f, 1.0f);

    PROPERTY()
    float m_Intensity = 8.0f;

    /** Distance at which the light has fully faded out. */
    PROPERTY()
    float m_Radius = 15.0f;

    /** Half angle in degrees inside which the light is at full strength. */
    PROPERTY(Range = (0, 89))
    float m_InnerConeAngle = 20.0f;

    /** Half angle in degrees at which the light has fully faded out. */
    PROPERTY(Range = (1, 89))
    float m_OuterConeAngle = 30.0f;

    PROPERTY()
    bool m_CastShadows = true;

    PROPERTY(Range = (128, 4096))
    uint32_t m_ShadowMapResolution = 1024;

    /** Spacing between the filter taps, in shadow texels. Raise it for softer edges. */
    PROPERTY(Range = (0, 8))
    float m_Softness = 1.5f;

    PROPERTY(Range = (0, 0.01))
    float m_DepthBias = 0.00005f;

    /** Offset along the surface normal before the lookup, in shadow texels. */
    PROPERTY(Range = (0, 10))
    float m_NormalBias = 2.0f;

    PROPERTY(Range = (0.01, 10))
    float m_ShadowNearClip = 0.1f;

    ShadowDepthRenderer m_ShadowRenderer;
};
