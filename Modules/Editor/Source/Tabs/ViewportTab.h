#pragma once
#include "MinorTab.h"
#include "Object/Pointer.h"
#include "Gizmos/GizmoLayer.h"
#include "Rendering/RenderPass.h"
#include "ViewportTab.gen.h"

class EditorCamera;
class CameraNode;
class RenderPipeline;
class RenderTargetTexture;
class UIViewportSurface;
class GizmoRenderer;
class SelectionOutline;
class TransformGizmo;
class UILayoutGizmo;
class UICanvas;
class UIRenderer;
class FrameBuffer;
class VectorImage;

class ViewportTab : public MinorTab {
public:
    ARTIFACT_CLASS();

    ViewportTab();
    virtual ~ViewportTab();

    virtual String GetTabTitle() const override { return "Viewport"; }
    virtual VectorImage* GetTabIcon() const override;

    virtual void OnUIUpdate(const UIFrameContext& InContext) override;
    virtual bool OnScroll(const Vec2& InDelta) override;
    virtual bool OnSecondaryClick(const Vec2& InCursorPos) override;

    EditorCamera* GetCamera() const { return m_Camera.Get(); }

    void SetDesignMode(bool InDesignMode) { m_DesignMode = InDesignMode; }
    bool IsDesignMode() const { return m_DesignMode; }
    bool IsPreviewingInput() const { return m_DesignMode && m_PreviewInput; }

private:
    void RecordSelectionEdit(const String& InTitle);
    bool IsPossessedByPlay() const;
    CameraNode* GetViewCamera() const;

    void BuildToolBar(UINode& InToolBar);
    void BuildSceneViewOptions(UINode& InParent);
    void BuildGizmoOptions(UINode& InParent);
    void BuildRenderStats(UINode& InParent);
    void BuildDragReadout(UINode& InParent);
    void BuildSceneTools(UINode& InParent);
    void BuildDesignTools(UINode& InParent);
    void UpdateToolShortcuts();

    void RenderScene(const UIFrameContext& InContext, const UIRectF& InRect);
    void CollectGizmos(Array<GizmoDraw>& OutGizmos) const;
    Array<Node*> GetSelectedNodes() const;
    void RenderDesign(const UIFrameContext& InContext, const UIRectF& InRect);
    void RouteGameUI(const UIFrameContext& InContext, const Vec2& InViewportSize);
    UICanvas* FindWorldCanvas() const;
    void CollectDesignRoots(Array<UINode*>& OutRoots) const;
    void EnsureDesignTarget(uint32_t InWidth, uint32_t InHeight);
    Vec2 DesignCanvasSize() const;
    Vec2 CanvasFromViewport(const Vec2& InViewportPixel) const;
    float CanvasPixelScale() const;

    void OnViewportPressed(const Vec2& InRenderPixel);
    void OnViewportDragged(const Vec2& InRenderPixel);
    void OnViewportReleased();
    bool IsGizmoDragging() const;
    void UpdateGizmoDrag(const UIFrameContext& InContext);
    void DuplicateDragTargets();
    void DiscardDragDuplicates();
    void PickAt(const Vec2& InRenderPixel);
    void PickUIAt(const Vec2& InCanvasPoint);
    Node* FindNodeAt(const Vec2& InRenderPixel) const;
    Vec3 GetWorldPositionAt(const Vec2& InRenderPixel) const;
    bool AcceptsDroppedAsset(class Asset* InAsset) const;
    void SpawnDroppedAsset(class Asset* InAsset, const Vec2& InCursorPos);

    SharedObjectPtr<EditorCamera> m_Camera;
    SharedObjectPtr<RenderPipeline> m_Pipeline;
    SharedObjectPtr<RenderTargetTexture> m_SceneTexture;
    Array<SharedObjectPtr<GizmoLayer>> m_GizmoLayers;
    SharedObjectPtr<GizmoRenderer> m_GizmoRenderer;
    SharedObjectPtr<SelectionOutline> m_SelectionOutline;
    SharedObjectPtr<TransformGizmo> m_TransformGizmo;
    UIViewportSurface* m_ViewportArea = nullptr;

    bool m_DuplicateOnDrag = false;
    Array<WeakObjectPtr<Node>> m_DragDuplicates;
    Array<WeakObjectPtr<Object>> m_SelectionBeforeDrag;

    SharedObjectPtr<UILayoutGizmo> m_LayoutGizmo;
    SharedObjectPtr<UICanvas> m_DesignCanvas;
    SharedObjectPtr<FrameBuffer> m_DesignTarget;
    UIRenderer* m_DesignRenderer = nullptr;
    Mat4 m_DesignProjection = Mat4(1.0f);
    Vec2 m_DesignViewport = Vec2(1.0f);
    bool m_DesignMode = false;
    bool m_ShowRenderStats = false;
    Array<RenderBufferView> m_BufferViews;
    int32_t m_BufferViewIndex = -1;
    bool m_PreviewInput = false;
};
