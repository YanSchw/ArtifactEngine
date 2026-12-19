#pragma once
#include "Rendering/DeferredLightPass.h"
#include "DeferredLights.gen.h"

class DeferredDirectionalLightPass : public DeferredLightPass {
public:
    ARTIFACT_CLASS();

protected:
    virtual const char* GetShaderKey() const override { return "/Shaders/Deferred/DirectionalLight.glsl"; }
};

class DeferredAmbientLightPass : public DeferredLightPass {
public:
    ARTIFACT_CLASS();

protected:
    virtual const char* GetShaderKey() const override { return "/Shaders/Deferred/AmbientLight.glsl"; }
    virtual void Execute(const RenderContext& InContext) override;
};

class DeferredPointLightPass : public DeferredLightPass {
public:
    ARTIFACT_CLASS();

protected:
    virtual const char* GetShaderKey() const override { return "/Shaders/Deferred/PointLights.glsl"; }
    virtual void Execute(const RenderContext& InContext) override;
};

class DeferredSpotLightPass : public DeferredLightPass {
public:
    ARTIFACT_CLASS();

protected:
    virtual const char* GetShaderKey() const override { return "/Shaders/Deferred/SpotLights.glsl"; }
    virtual void Execute(const RenderContext& InContext) override;
};
