#include "VectorImageViewTab.h"
#include "VectorImageEditorTab.h"
#include "UI/EditorIcons.h"
#include "UI/EditorStyle.h"
#include "Assets/VectorImage.h"
#include "GameFramework/UILabel.h"
#include "Rendering/UIDrawList.h"
#include "InputSystem/KeyboardDevice.h"
#include <algorithm>
#include <cmath>
#include <format>

static constexpr float s_FitMargin = 0.9f;
static constexpr float s_CanvasZoomStep = 1.1f;
static constexpr float s_CanvasMinZoom = 0.01f;
static constexpr float s_CanvasMaxZoom = 256.0f;
static constexpr float s_CheckerCell = 8.0f;
static const Vec4 s_CanvasCheckerDark = HexColor(0x353535);
static const Vec4 s_CanvasCheckerLight = HexColor(0x454545);

VectorImageViewTab::VectorImageViewTab() {
    Interactable = true;
    ClipChildren = true;

    UILabel* info = Add<UILabel>();
    info->Anchor = info->Pivot = Vec2(0.0f);
    info->Position = Vec2(10.0f, 6.0f);
    info->Size = { 1.0_rel - 20.0_px, 22.0_px };
    info->FontSize = EditorStyle::FontSize - 1.0f;
    info->Color = EditorStyle::TextDim;
    info->VAlign = UIVAlign::Middle;
    info->Bind = [this, info] {
        VectorImage* image = GetImage();
        if (!image || !image->IsLoaded()) {
            info->Text = "No image data";
            return;
        }
        const Vec2 size = image->GetSize();
        info->Text = std::format("{:g} x {:g}   {} shapes", size.x, size.y, image->GetDocument().Shapes.Size());
    };

    UILabel* zoom = Add<UILabel>();
    zoom->Anchor = zoom->Pivot = Vec2(0.0f);
    zoom->Position = Vec2(10.0f, 6.0f);
    zoom->Size = { 1.0_rel - 20.0_px, 22.0_px };
    zoom->FontSize = EditorStyle::FontSize - 1.0f;
    zoom->Color = EditorStyle::Text;
    zoom->HAlign = UIHAlign::Right;
    zoom->VAlign = UIVAlign::Middle;
    zoom->Bind = [this, zoom] { zoom->Text = std::format("{:.0f}%", m_Zoom * 100.0f); };
}

VectorImage* VectorImageViewTab::GetTabIcon() const {
    return EditorIcons::Viewport();
}

VectorImage* VectorImageViewTab::GetImage() const {
    return Owner ? Owner->GetImage() : nullptr;
}

void VectorImageViewTab::FitToView() {
    m_Framing = Framing::Fit;
}

void VectorImageViewTab::ShowActualSize() {
    m_Framing = Framing::ActualSize;
}

void VectorImageViewTab::ZoomAbout(const Vec2& InScreenPos, float InZoom) {
    const Vec2 local = InScreenPos - GetContentRect().Min();
    const Vec2 documentPoint = (local - m_Offset) / m_Zoom;
    m_Zoom = std::clamp(InZoom, s_CanvasMinZoom, s_CanvasMaxZoom);
    m_Offset = local - documentPoint * m_Zoom;
    m_Framing = Framing::Free;
}

void VectorImageViewTab::OnUIUpdate(const UIFrameContext& InContext) {
    MinorTab::OnUIUpdate(InContext);
    m_Cursor = InContext.CursorPosition;

    KeyboardDevice* keyboard = KeyboardDevice::Instance();
    if (keyboard && AcceptsShortcuts() && IsHovered() && keyboard->IsDown(KeyCode::F)) {
        FitToView();
    }
}

void VectorImageViewTab::OnDrag(const Vec2& InCursorPos, const Vec2& InDelta) {
    (void)InCursorPos;
    m_Offset += InDelta;
    m_Framing = Framing::Free;
}

bool VectorImageViewTab::OnScroll(const Vec2& InDelta) {
    if (!IsHovered()) {
        return false;
    }
    ZoomAbout(m_Cursor, m_Zoom * std::pow(s_CanvasZoomStep, InDelta.y));
    return true;
}

void VectorImageViewTab::PaintChecker(UIDrawList& OutDrawList, const UIRectF& InImageRect) const {
    const UIRectF content = GetContentRect();
    const Vec2 visibleMin = glm::max(InImageRect.Min(), content.Min());
    const Vec2 visibleMax = glm::min(InImageRect.Max(), content.Max());
    if (visibleMax.x <= visibleMin.x || visibleMax.y <= visibleMin.y) {
        return;
    }
    const UIRectF visible(visibleMin, visibleMax - visibleMin);
    OutDrawList.AddRect(visible, s_CanvasCheckerDark, m_WorldMatrix);

    OutDrawList.PushClipRect(visible);
    const int32_t firstColumn = (int32_t)std::floor((visibleMin.x - InImageRect.Position.x) / s_CheckerCell);
    const int32_t firstRow = (int32_t)std::floor((visibleMin.y - InImageRect.Position.y) / s_CheckerCell);
    const int32_t lastColumn = (int32_t)std::ceil((visibleMax.x - InImageRect.Position.x) / s_CheckerCell);
    const int32_t lastRow = (int32_t)std::ceil((visibleMax.y - InImageRect.Position.y) / s_CheckerCell);
    for (int32_t row = firstRow; row < lastRow; row++) {
        for (int32_t column = firstColumn + ((firstColumn + row) & 1); column < lastColumn; column += 2) {
            const Vec2 cell = InImageRect.Position + Vec2((float)column, (float)row) * s_CheckerCell;
            OutDrawList.AddRect(UIRectF(cell, Vec2(s_CheckerCell)), s_CanvasCheckerLight, m_WorldMatrix);
        }
    }
    OutDrawList.PopClipRect();
}

void VectorImageViewTab::Paint(UIDrawList& OutDrawList) {
    MinorTab::Paint(OutDrawList);

    VectorImage* image = GetImage();
    if (!image || !image->IsLoaded()) {
        return;
    }
    const Vec2 documentSize = image->GetSize();
    const UIRectF content = GetContentRect();
    if (documentSize.x <= 0.0f || documentSize.y <= 0.0f || content.Size.x <= 0.0f || content.Size.y <= 0.0f) {
        return;
    }

    if (m_Framing != Framing::Free) {
        const Vec2 fit = content.Size / documentSize;
        m_Zoom = m_Framing == Framing::Fit ? std::min(fit.x, fit.y) * s_FitMargin : 1.0f;
        m_Offset = (content.Size - documentSize * m_Zoom) * 0.5f;
    }

    const UIRectF imageRect(content.Min() + m_Offset, documentSize * m_Zoom);
    PaintChecker(OutDrawList, imageRect);

    const bool scaleDrifted = m_MeshScale <= 0.0f || m_Zoom > m_MeshScale * 1.25f || m_Zoom < m_MeshScale * 0.8f;
    if (image != m_MeshImage || image->GetRevision() != m_MeshRevision || scaleDrifted) {
        image->Tessellate(m_Zoom, m_Mesh);
        m_MeshImage = image;
        m_MeshRevision = image->GetRevision();
        m_MeshScale = m_Zoom;
    }
    if (m_Mesh.Indices.IsEmpty()) {
        return;
    }

    OutDrawList.PushClipRect(content);
    OutDrawList.AddTriangles(&m_Mesh.Positions[0], &m_Mesh.Colors[0], m_Mesh.Positions.Size(),
                             &m_Mesh.Indices[0], m_Mesh.Indices.Size(), Vec4(1.0f), imageRect.Position, Vec2(m_Zoom), m_WorldMatrix);
    OutDrawList.PopClipRect();
}
