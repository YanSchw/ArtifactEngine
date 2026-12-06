#pragma once
#include "Object/Object.h"
#include "GizmoRenderer.h"
#include "GizmoLayer.gen.h"

class Node;
class World;

struct GizmoContext {
    World* TargetWorld = nullptr;
    CameraNode* ViewCamera = nullptr;
    Node* AssetRoot = nullptr;
    Array<Object*> Selection;

    bool IsSelected(const Object* InObject) const { return Selection.Contains(const_cast<Object*>(InObject)); }
};

class GizmoLayer : public Object {
public:
    ARTIFACT_CLASS();

    virtual void Collect(const GizmoContext& InContext, Array<GizmoDraw>& OutGizmos) { (void)InContext; (void)OutGizmos; }
};
