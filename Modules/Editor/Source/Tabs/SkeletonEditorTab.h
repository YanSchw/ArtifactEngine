#pragma once
#include "MajorTab.h"
#include "Object/Pointer.h"
#include "SkeletonEditorTab.gen.h"

class PreviewEnvironment;
class SkeletalMesh;
class Skeleton;
class SkeletonBoneNode;
class SkeletonNode;
class ViewportTab;
class VectorImage;

class SkeletonEditorTab : public MajorTab {
public:
    ARTIFACT_CLASS();

    SkeletonEditorTab();

    void OpenSkeleton(Skeleton* InSkeleton);
    Skeleton* GetSkeleton() const { return m_Skeleton.Get(); }
    void Save();

    void AddBone();
    void RemoveSelectedBone();

    virtual String GetTabTitle() const override;
    virtual VectorImage* GetTabIcon() const override;
    virtual void BuildToolBar(UINode& InToolBar) override;
    virtual Asset* GetEditedAsset() const override;
    virtual Node* GetAssetRootNode() const override;
    virtual void OnAssetSaved(Asset* InAsset) override;
    virtual void OnPropertyEdited(Object* InObject, const String& InPropertyName) override;

private:
    void BuildInstance();
    void ApplyBoneEdits();
    SkeletonBoneNode* GetSelectedBone() const;
    SkeletalMesh* FindPreviewMesh() const;

    WeakObjectPtr<Skeleton> m_Skeleton;
    WeakObjectPtr<SkeletonNode> m_Instance;
    ViewportTab* m_Viewport = nullptr;
    PreviewEnvironment* m_Environment = nullptr;
};
