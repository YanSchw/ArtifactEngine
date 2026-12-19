#include "DeferredLights.h"
#include "GameFramework/World.h"
#include "GameFramework/PointLightNode.h"
#include "GameFramework/SpotLightNode.h"
#include "GameFramework/AmbientLightNode.h"

template<typename T>
static bool HasEnabledNode(World* InWorld) {
    if (!InWorld) {
        return false;
    }
    for (Node* node : InWorld->GetAllNodes()) {
        T* typed = node->As<T>();
        if (typed && typed->IsEnabled()) {
            return true;
        }
    }
    return false;
}

void DeferredAmbientLightPass::Execute(const RenderContext& InContext) {
    if (HasEnabledNode<AmbientLightNode>(InContext.World)) {
        DeferredLightPass::Execute(InContext);
    }
}

void DeferredPointLightPass::Execute(const RenderContext& InContext) {
    if (HasEnabledNode<PointLightNode>(InContext.World)) {
        DeferredLightPass::Execute(InContext);
    }
}

void DeferredSpotLightPass::Execute(const RenderContext& InContext) {
    if (HasEnabledNode<SpotLightNode>(InContext.World)) {
        DeferredLightPass::Execute(InContext);
    }
}
