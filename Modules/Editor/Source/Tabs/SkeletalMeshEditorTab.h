#pragma once
#include "MajorTab.h"
#include "Object/Pointer.h"
#include "SkeletalMeshEditorTab.gen.h"

class PreviewEnvironment;
class SkeletalMesh;
class SkeletonNode;
class ViewportTab;
class VectorImage;

class SkeletalMeshEditorTab : public MajorTab {
public:
    ARTIFACT_CLASS();

    SkeletalMeshEditorTab();

    void OpenMesh(SkeletalMesh* InMesh);
    SkeletalMesh* GetMesh() const { return m_Mesh.Get(); }
    void Save();

    virtual String GetTabTitle() const override;
    virtual VectorImage* GetTabIcon() const override;
    virtual void BuildToolBar(UINode& InToolBar) override;
    virtual Asset* GetEditedAsset() const override;
    virtual Node* GetAssetRootNode() const override;
    virtual void OnObjectEdited(Object* InObject) override;
    virtual void OnUIUpdate(const UIFrameContext& InContext) override;

private:
    void BuildInstance();
    void Reimport();

    WeakObjectPtr<SkeletalMesh> m_Mesh;
    WeakObjectPtr<Node> m_Instance;
    ViewportTab* m_Viewport = nullptr;
    PreviewEnvironment* m_Environment = nullptr;
    bool m_ReimportPending = false;
};
