#pragma once
#include "MinorTab.h"
#include "Object/Pointer.h"
#include "Common/Array.h"
#include "OutlinerTab.gen.h"

class Node;
class NodeRecord;
class VectorImage;
class UITextArea;
class UILabel;

enum class OutlinerMode : uint8_t { Scene = 0, Animation };

/** Lists the nodes of the edited scene. */
class OutlinerTab : public MinorTab {
public:
    ARTIFACT_CLASS();

    OutlinerTab();

    virtual String GetTabTitle() const override { return "Outliner"; }
    virtual VectorImage* GetTabIcon() const override;

    OutlinerMode GetMode() const { return m_Mode; }
    void SetMode(OutlinerMode InMode) { m_Mode = InMode; }

    /** Animation mode only: which node the open Animation's keys are rooted at. */
    bool IsAnimationRoot(Node* InNode) const;
    void SetAnimationRoot(Node* InNode);

    /** Where a dragged row lands: onto a node (become its child) or between rows (become a sibling
     *  just above/below the reference node). */
    enum class DropMode : uint8_t { None, Onto, Before, After };

    /** One entry of the flattened, currently-visible tree; the row widget at the same index binds
     *  to it each frame. */
    struct VisibleRow {
        Node* NodePtr = nullptr;
        int Depth = 0;
        bool HasChildren = false;
        /* False for a row only kept to show a search hit's path from the root. */
        bool Matches = true;
    };

    const VisibleRow* GetVisibleRow(int InIndex) const;
    int GetVisibleCount() const { return m_Visible.Size(); }

    bool IsSelected(Node* InNode) const;
    bool IsSoleSelected(Node* InNode) const;
    void HandleRowClick(Node* InNode, bool InToggle, bool InRange);

    bool IsExpanded(Node* InNode) const;
    void ToggleExpanded(Node* InNode);
    void SetExpanded(Node* InNode, bool InExpanded, bool InRecursive = false);

    /** A search filter is active; the tree shows matches (and their ancestors) fully expanded. */
    bool HasFilter() const { return !m_Filter.empty(); }

    /** Copy / paste / duplicate of whole node subtrees. Copies travel through the system clipboard as JSON. */
    void CopySelection();
    void PasteInto(Node* InParent);
    void DuplicateSelection();
    bool HasCopyableSelection() const { return !GetCopyableSelection().IsEmpty(); }
    static bool ClipboardHasNodes();

    void DeleteSelection();
    static bool ClaimsDeleteKey(const MajorTab* InDocument);
    bool HasDeletableSelection() const { return !GetDeletableSelection().IsEmpty(); }

    Node* GetRenamingNode() const { return m_Renaming.Get(); }
    void BeginRename(Node* InNode);
    void CommitRename(const String& InName);
    void CancelRename();

    void BeginDrag(Node* InNode) { m_DragSource = InNode; m_DropRef = nullptr; m_DropMode = DropMode::None; }
    void DragOver(const Vec2& InScreenCursor);
    void EndDrag();
    Node* GetDragSource() const { return m_DragSource.Get(); }
    Node* GetDropRef() const { return m_DropRef.Get(); }
    DropMode GetDropMode() const { return m_DropMode; }

    VectorImage* GetArrowIcon(bool InExpanded) const { return InExpanded ? m_ArrowExpanded : m_ArrowCollapsed; }
    VectorImage* GetEyeIcon(bool InOpen) const { return InOpen ? m_EyeIcon : m_EyeClosedIcon; }

    virtual void OnUIUpdate(const UIFrameContext& InContext) override;

private:
    Array<Node*> GetCopyableSelection() const;
    Array<Node*> GetDeletableSelection() const;
    Node* GetPasteParent() const;
    Node* PasteRecord(const NodeRecord& InRecord, Node& InParent);
    void SpawnDroppedAsset(class Asset* InAsset, const Vec2& InCursorPos);
    void RebuildVisible();
    void RevealSelection();
    void AppendSubtree(Node* InNode, int InDepth);
    bool MatchesFilter(Node* InNode) const;
    bool SubtreeMatches(Node* InNode) const;
    void AppendFilteredSubtree(Node* InNode, int InDepth);
    void RefreshFooter();
    void UpdateDeleteFocus();

    OutlinerMode m_Mode = OutlinerMode::Scene;

    UINode* m_List = nullptr;
    UITextArea* m_SearchField = nullptr;
    UILabel* m_FooterLabel = nullptr;

    Array<VisibleRow> m_Visible;
    Array<WeakObjectPtr<Node>> m_Toggled;
    WeakObjectPtr<Node> m_RevealedSelection;
    String m_Filter;  // lowercased search text, rebuilt each frame
    int m_MatchCount = 0;

    WeakObjectPtr<Node> m_SelectAnchor;
    WeakObjectPtr<Node> m_Renaming;
    WeakObjectPtr<Node> m_DragSource;
    WeakObjectPtr<Node> m_DropRef;
    DropMode m_DropMode = DropMode::None;
    bool m_HasDeleteFocus = false;

    VectorImage* m_ArrowExpanded = nullptr;
    VectorImage* m_ArrowCollapsed = nullptr;
    VectorImage* m_EyeIcon = nullptr;
    VectorImage* m_EyeClosedIcon = nullptr;
};
