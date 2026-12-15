#pragma once
#include "GameFramework/UINode.h"
#include "Graph/NodeGraph.h"
#include "Serialization/Assets/SvgTessellator.h"

class VectorImage;
#include "GraphEditorView.gen.h"

/** The interactive canvas of the graph editor. */
class GraphEditorView : public UINode {
public:
    ARTIFACT_CLASS();

    GraphEditorView();

    void SetGraph(const SharedObjectPtr<NodeGraph>& InGraph, bool InFrameContent = true);
    NodeGraph* GetGraph() const { return m_Graph.Get(); }

    /** Centers the view on the selection, or on the whole graph when nothing is selected. */
    void FrameContent();
    void FocusNode(uint64_t InNodeId);

    /** Invoked on Ctrl/Cmd+S while the cursor is over the view. */
    std::function<void()> OnSaveRequested;

    /** Invoked after any edit to the document (node added/removed, wire made or broken). */
    std::function<void()> OnGraphChanged;

    /** Invoked when the set of selected nodes changes. */
    std::function<void()> OnSelectionChanged;

    WeakObjectPtr<Object> PaletteContext;

    std::function<float(GraphNode&, const GraphPin&)> GetPinEditorWidth;
    std::function<void(UINode&, GraphNode&, const GraphPin&)> BuildPinEditor;

    Array<GraphNode*> GetSelectedNodes() const;
    GraphConnection* GetSelectedConnection() const { return m_SelectedConnection.Get(); }

    Vec2 GraphToScreen(const Vec2& InGraphPos) const;
    Vec2 ScreenToGraph(const Vec2& InScreenPos) const;
    static Vec2 SnapToGrid(const Vec2& InGraphPos);
    static float DistanceToSegment(const Vec2& InPoint, const Vec2& InA, const Vec2& InB);

    virtual void Paint(UIDrawList& OutDrawList) override;
    virtual void OnUIUpdate(const UIFrameContext& InContext) override;
    virtual bool OnSecondaryClick(const Vec2& InCursorPos) override;
    virtual void OnPressed(const Vec2& InCursorPos) override;
    virtual void OnDrag(const Vec2& InCursorPos, const Vec2& InDelta) override;
    virtual void OnReleased(bool InInside) override;
    virtual bool OnScroll(const Vec2& InDelta) override;
    virtual void OnBind() override;

protected:
    enum class DragMode : uint8_t { None, MoveNodes, Connect, Marquee };

    struct PinRef {
        uint64_t NodeId = 0;
        String PinName;
        GraphPinDirection Direction = GraphPinDirection::Input;

        bool IsValid() const { return NodeId != 0; }
        void Reset() { NodeId = 0; PinName.clear(); }
        bool operator==(const PinRef& InOther) const {
            return NodeId == InOther.NodeId && PinName == InOther.PinName && Direction == InOther.Direction;
        }
    };

    struct PinSlot {
        GraphPin* Pin = nullptr;
        Vec2 Center;  // graph space, on the node's edge
    };

    /** A node's geometry in graph space, derived from its title/pins each time it is needed. */
    struct NodeLayout {
        UIRectF Bounds;
        UIRectF Header;
        Array<PinSlot> Slots;
    };

    struct PinEditor {
        uint64_t NodeId = 0;
        String PinName;
        String TypeName;
        const GraphNode* NodeObject = nullptr;
        UINode* Host = nullptr;
        UIRectF GraphRect;
    };

    virtual void LayoutChildren(const UIRectF& InContent) override;
    void SyncPinEditors();
    void ClearPinEditors();
    float GetEditorWidth(GraphNode& InNode, const GraphPin& InPin) const;
    bool ArePinEditorsShown() const;
    bool IsEditingInline() const;

    virtual NodeLayout ComputeNodeLayout(GraphNode& InNode) const;
    virtual bool FindPinAt(const Vec2& InScreenPos, PinRef& OutPin) const;
    virtual float DistanceToConnection(const GraphConnection& InConnection, const Vec2& InScreenPos) const;
    virtual void PaintConnection(UIDrawList& OutDrawList, const GraphConnection& InConnection) const;
    virtual void PaintNode(UIDrawList& OutDrawList, GraphNode& InNode) const;
    virtual void PaintPendingWire(UIDrawList& OutDrawList) const;

    String GetInputValueText(GraphNode& InNode, const GraphPin& InPin) const;
    GraphNode* FindNodeAt(const Vec2& InGraphPos) const;
    GraphConnection* FindConnectionAt(const Vec2& InScreenPos) const;
    bool ResolvePin(const PinRef& InRef, GraphNode*& OutNode, GraphPin*& OutPin) const;
    bool GetPinCenter(GraphNode& InNode, const GraphPin& InPin, Vec2& OutGraphCenter) const;
    Array<PinRef> CollectConnectedEnds(const GraphNode& InNode, const GraphPin& InPin) const;
    void BreakConnectionsAt(const Vec2& InScreenPos);

    bool IsSelected(uint64_t InNodeId) const;
    bool IsConnecting() const { return m_DragMode == DragMode::Connect; }
    void BeginConnect(const PinRef& InSource);
    void CancelConnect();
    void RecordEdit(const String& InTitle);
    void NotifyGraphChanged();
    void NotifySelectionChanged();
    void SelectOnly(uint64_t InNodeId);
    void SelectConnection(GraphConnection* InConnection);
    void ToggleSelection(uint64_t InNodeId);
    void DeleteSelection();
    String SerializeSelection() const;
    void InsertNodes(const String& InSerialized, const Vec2& InGraphAnchor);
    void CopySelection(bool InCut);
    void DuplicateSelection();
    void OpenPalette(const Vec2& InCursorPos, const Array<PinRef>& InSources);
    void ConnectNewNode(GraphNode& InNode, const Array<PinRef>& InSources);
    bool CanAcceptWireFrom(GraphNode& InNode, const Array<PinRef>& InSources) const;
    void BeginMoveDrag();
    void FinishConnectDrag();
    void FinishMarquee();

    void UpdateHoverPin();
    void UpdatePanning();
    void UpdateShortcuts();

    void PaintGrid(UIDrawList& OutDrawList) const;
    void PaintMarquee(UIDrawList& OutDrawList) const;
    void PaintIcon(UIDrawList& OutDrawList, VectorImage* InImage, const Vec2& InCenter, float InSize, const Vec4& InTint) const;
    void PaintWire(UIDrawList& OutDrawList, const Vec2& InFromScreen, const Vec2& InToScreen, Vec4 InColorA, Vec4 InColorB) const;
    void GetWireControls(const Vec2& InFromScreen, const Vec2& InToScreen, Vec2& OutControlA, Vec2& OutControlB) const;

    SharedObjectPtr<NodeGraph> m_Graph;
    Vec2 m_ViewOrigin = Vec2(0.0f);  // graph coords under the widget's top-left corner
    float m_Zoom = 1.0f;

    Array<uint64_t> m_Selection;
    WeakObjectPtr<GraphConnection> m_SelectedConnection;
    bool m_ConnectOnClick = false;

    DragMode m_DragMode = DragMode::None;
    Vec2 m_PressScreen = Vec2(0.0f);
    Vec2 m_CursorScreen = Vec2(0.0f);
    bool m_PressMoved = false;
    uint64_t m_PressedNodeId = 0;
    bool m_PressedNodeWasSelected = false;
    Map<uint64_t, Vec2> m_MoveStartPositions;
    Array<PinRef> m_ConnectSources;
    PinRef m_HoverPin;
    bool m_HoverPinCompatible = true;

    // Right/middle mouse dragging is not routed through UICanvas, so panning is tracked here from
    // polled buttons.
    bool m_WasPanButtonDown = false;
    bool m_PanIsMiddle = false;
    bool m_PanCandidate = false;
    bool m_Panning = false;
    Vec2 m_PanPressScreen = Vec2(0.0f);
    Vec2 m_LastPanCursor = Vec2(0.0f);

    bool m_PendingFrameContent = true;

    struct CachedIcon {
        VectorImage* Image = nullptr;
        SvgMesh Mesh;
    };
    mutable Array<CachedIcon> m_IconCache;
    Array<PinEditor> m_PinEditors;
};
