#pragma once
#include "GameFramework/UINode.h"
#include "GameFramework/World.h"
#include "Object/Pointer.h"
#include "MajorTab.gen.h"

class UIDockArea;
class MinorTab;
class MinorTabStandaloneWindow;
class EditorWindow;
class EditorTransaction;
class VectorImage;
class Asset;

enum class PlayState : uint8_t { Editor = 0, Playing, Simulating };

/** A top-level editor document — the heart of the editor. A MajorTab edits one thing (a scene,
 *  a mesh, a texture, ...), hosts a dock area of MinorTabs as its workspace, fills the editor
 *  tool bar while active, and is listed in the bottom tab bar of its EditorWindow. */
class MajorTab : public UINode {
public:
    ARTIFACT_CLASS();

    MajorTab();
    virtual ~MajorTab();

    virtual String GetTabTitle() const { return "Tab"; }
    virtual VectorImage* GetTabIcon() const;
    virtual void BuildToolBar(UINode& InToolBar) { (void)InToolBar; }

    virtual void OnBind() override;
    virtual void OnUIUpdate(const UIFrameContext& InContext) override;

    static MajorTab* FindFor(const UINode& InNode);

    void BeginTransaction(const String& InTitle, Object* InObject, std::function<Object*()> InLocator = nullptr);
    void EndTransaction();
    void CancelTransaction();

    bool CanUndo() const { return m_OpenTransaction || !m_UndoStack.IsEmpty(); }
    bool CanRedo() const { return !m_RedoStack.IsEmpty(); }
    String GetUndoTitle() const;
    String GetRedoTitle() const;
    void Undo();
    void Redo();

    virtual Asset* GetEditedAsset() const { return nullptr; }
    virtual Node* GetAssetRootNode() const { return nullptr; }
    bool IsAssetRootNode(Object* InObject) const { return InObject && InObject == (Object*)GetAssetRootNode(); }
    virtual void OnAssetSaved(Asset* InAsset) { (void)InAsset; }
    virtual void OnObjectEdited(Object* InObject) { (void)InObject; }
    virtual void OnPropertyEdited(Object* InObject, const String& InPropertyName) { (void)InObject; (void)InPropertyName; }
    static void BroadcastAssetSaved(Asset* InAsset, MajorTab* InSource);

    static bool IsSpawnableAsset(Asset* InAsset);
    static Node* SpawnFromAsset(Asset* InAsset, Node& InParent);
    Array<Node*> DuplicateNodes(const Array<Node*>& InNodes);

    virtual World* GetEditedWorld() const { return m_World.Get(); }
    World* GetAuthoringWorld() const { return m_World.Get(); }

    virtual PlayState GetPlayState() const { return PlayState::Editor; }

    /** The document-wide selection shared by every MinorTab; any Object can be selected. */
    Array<Object*> GetSelection() const;
    int32_t GetSelectionCount() const;
    Object* GetSoleSelection() const;
    bool IsSelected(Object* InObject) const;
    void SetSelection(Object* InObject);
    void SetSelection(const Array<Object*>& InObjects);
    void AddToSelection(Object* InObject);
    void RemoveFromSelection(Object* InObject);
    void ToggleSelection(Object* InObject);
    void ClearSelection();

    UIDockArea* GetDockArea() const { return m_DockArea; }
    Array<MinorTab*> GetMinorTabs() const;
    MinorTab* FindMinorTab(const Class& InClass) const;

    void SetOwnerWindow(EditorWindow* InWindow) { m_OwnerWindow = InWindow; }
    EditorWindow* GetOwnerWindow() const { return m_OwnerWindow; }

    void FloatTab(MinorTab* InTab, const Vec2& InScreenPos);
    void ReDockFloatingTab(MinorTabStandaloneWindow* InWindow);
    void SetFloatingWindowsVisible(bool InVisible);

protected:
    void SetEditedWorld(World* InWorld);
    virtual void OnTransactionOpened(EditorTransaction& OutTransaction) { (void)OutTransaction; }
    virtual bool RestoreTransaction(EditorTransaction& InTransaction);

private:
    UIDockArea* m_DockArea = nullptr;
    EditorWindow* m_OwnerWindow = nullptr;
    Array<WeakObjectPtr<MinorTabStandaloneWindow>> m_FloatingWindows;
    SharedObjectPtr<World> m_World;
    Array<WeakObjectPtr<Object>> m_Selection;

    SharedObjectPtr<EditorTransaction> m_OpenTransaction;
    float m_TransactionIdle = 0.0f;
    Array<SharedObjectPtr<EditorTransaction>> m_UndoStack;
    Array<SharedObjectPtr<EditorTransaction>> m_RedoStack;
};
