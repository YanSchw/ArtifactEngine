#pragma once
#include "Rendering/RenderPass.h"
#include "Rendering/ShaderSource.h"
#include "Common/UUID.h"
#include "MaterialPipelineCache.h"
#include "SkeletalMeshPass.gen.h"

class SkeletalMeshPass : public RenderPass {
public:
    ARTIFACT_CLASS();

protected:
    virtual RenderPath GetRenderPath() const = 0;
    virtual void Execute(const RenderContext& InContext) override;

private:
    MaterialPipelineCache m_Pipelines;
    inline static Array<UUID> s_WarnedMaterials;
};

class SkeletalMeshDeferredPass : public SkeletalMeshPass {
public:
    ARTIFACT_CLASS();

    virtual RenderStageName GetStageName() const override { return RenderStageName::DeferredGeometry; }

protected:
    virtual RenderPath GetRenderPath() const override { return RenderPath::Deferred; }
};

class SkeletalMeshForwardPass : public SkeletalMeshPass {
public:
    ARTIFACT_CLASS();

    virtual RenderStageName GetStageName() const override { return RenderStageName::Forward; }

protected:
    virtual RenderPath GetRenderPath() const override { return RenderPath::Forward; }
};
