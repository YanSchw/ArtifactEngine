#pragma once
#include "MinorTab.h"
#include "Serialization/Assets/SvgTessellator.h"
#include "VectorImageViewTab.gen.h"

class VectorImageEditorTab;
class VectorImage;

class VectorImageViewTab : public MinorTab {
public:
    ARTIFACT_CLASS();

    VectorImageViewTab();

    VectorImageEditorTab* Owner = nullptr;

    void FitToView();
    void ShowActualSize();
    float GetZoom() const { return m_Zoom; }

    virtual String GetTabTitle() const override { return "Preview"; }
    virtual VectorImage* GetTabIcon() const override;
    virtual void Paint(UIDrawList& OutDrawList) override;
    virtual void OnUIUpdate(const UIFrameContext& InContext) override;
    virtual void OnDrag(const Vec2& InCursorPos, const Vec2& InDelta) override;
    virtual bool OnScroll(const Vec2& InDelta) override;

private:
    VectorImage* GetImage() const;
    void ZoomAbout(const Vec2& InScreenPos, float InZoom);
    void PaintChecker(UIDrawList& OutDrawList, const UIRectF& InImageRect) const;

    enum class Framing : uint8_t { Fit, ActualSize, Free };

    Framing m_Framing = Framing::Fit;
    float m_Zoom = 1.0f;
    Vec2 m_Offset = Vec2(0.0f);
    Vec2 m_Cursor = Vec2(0.0f);

    SvgMesh m_Mesh;
    VectorImage* m_MeshImage = nullptr;
    uint32_t m_MeshRevision = 0;
    float m_MeshScale = 0.0f;
};
