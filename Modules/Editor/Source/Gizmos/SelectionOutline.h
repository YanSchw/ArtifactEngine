#pragma once
#include "Object/Object.h"
#include "Object/Pointer.h"
#include "Common/Array.h"
#include "GameFramework/ShadowDepthRenderer.h"
#include "Rendering/FullscreenQuad.h"
#include "SelectionOutline.gen.h"

class CameraNode;
class Node;
class RenderPipeline;
class Sampler;
class Shader;
class UniformBuffer;

class SelectionOutline : public Object {
public:
    ARTIFACT_CLASS();

    SelectionOutline();

    void RenderDepth(const Array<Node*>& InNodes, const CameraNode& InCamera, uint32_t InWidth, uint32_t InHeight);
    void Draw(const RenderPipeline& InPipeline);

private:
    void EnsureTarget(uint32_t InWidth, uint32_t InHeight);

    ShadowDepthRenderer m_DepthRenderer;
    SharedObjectPtr<Shader> m_Shader;
    SharedObjectPtr<UniformBuffer> m_UniformBuffer;
    SharedObjectPtr<Sampler> m_Sampler;
    FullscreenQuad m_Quad;
};
