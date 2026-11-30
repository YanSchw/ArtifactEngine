#pragma once
#include "MajorTab.h"
#include "Object/Pointer.h"
#include "VectorImageEditorTab.gen.h"

class VectorImage;
class VectorImageViewTab;

class VectorImageEditorTab : public MajorTab {
public:
    ARTIFACT_CLASS();

    VectorImageEditorTab();

    void OpenImage(VectorImage* InImage);
    VectorImage* GetImage() const { return m_Image.Get(); }

    void Save();

    virtual String GetTabTitle() const override;
    virtual VectorImage* GetTabIcon() const override;
    virtual void BuildToolBar(UINode& InToolBar) override;
    virtual Asset* GetEditedAsset() const override;
    virtual void OnObjectEdited(Object* InObject) override;
    virtual void OnUIUpdate(const UIFrameContext& InContext) override;

private:
    WeakObjectPtr<VectorImage> m_Image;
    VectorImageViewTab* m_View = nullptr;
    bool m_ReimportPending = false;
};
