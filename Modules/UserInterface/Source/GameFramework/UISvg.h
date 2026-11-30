#pragma once
#include "UINode.h"
#include "Object/Pointer.h"
#include "Assets/VectorImage.h"
#include "UISvg.gen.h"

/** Draws a VectorImage (SVG) asset into the node's rect. */
class UISvg : public UINode {
public:
    ARTIFACT_CLASS();

    PROPERTY()
    WeakObjectPtr<VectorImage> Image;
    PROPERTY()
    Color Tint = Color(1.0f);
    PROPERTY()
    bool PreserveAspect = true;

    virtual void Paint(UIDrawList& OutDrawList) override;

private:
    SvgMesh m_Mesh;
    VectorImage* m_CachedImage = nullptr;
    float m_CachedScale = 0.0f;
    uint32_t m_CachedRevision = 0;
};
