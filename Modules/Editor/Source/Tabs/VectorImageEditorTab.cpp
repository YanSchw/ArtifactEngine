#include "VectorImageEditorTab.h"
#include "VectorImageViewTab.h"
#include "DetailsTab.h"
#include "EditorWindow.h"
#include "UI/UIDockArea.h"
#include "UI/EditorIcons.h"
#include "UI/EditorStyle.h"
#include "GameFramework/UIBuilder.h"
#include "GameFramework/UIQuad.h"
#include "Assets/AssetManager.h"
#include "Assets/VectorImage.h"

VectorImageEditorTab::VectorImageEditorTab() {
    UIDockArea* area = GetDockArea();
    m_View = area->DockNew<VectorImageViewTab>(UIDockSlot::Center);
    m_View->Owner = this;
    area->DockNew<DetailsTab>(UIDockSlot::Right, nullptr, 0.3f);
}

void VectorImageEditorTab::OpenImage(VectorImage* InImage) {
    m_Image = InImage;

    AssetManager::Get().LoadAsset(InImage);
    SetSelection(InImage);
    m_View->FitToView();

    if (EditorWindow* window = GetOwnerWindow()) {
        window->MarkChromeDirty();
    }
}

void VectorImageEditorTab::Save() {
    VectorImage* image = m_Image.Get();
    if (!image) {
        AE_WARN("There is no vector image open to save");
        return;
    }
    if (AssetManager::Get().SaveAsset(image)) {
        BroadcastAssetSaved(image, this);
    }
}

void VectorImageEditorTab::OnObjectEdited(Object* InObject) {
    if (InObject == (Object*)m_Image.Get()) {
        m_ReimportPending = true;
    }
}

void VectorImageEditorTab::OnUIUpdate(const UIFrameContext& InContext) {
    if (m_ReimportPending) {
        m_ReimportPending = false;
        if (VectorImage* image = m_Image.Get()) {
            image->Reimport();
        }
    }
    MajorTab::OnUIUpdate(InContext);
}

Asset* VectorImageEditorTab::GetEditedAsset() const {
    return m_Image.Get();
}

String VectorImageEditorTab::GetTabTitle() const {
    VectorImage* image = m_Image.Get();
    return image ? image->GetDisplayName() : String("Untitled Vector Image");
}

VectorImage* VectorImageEditorTab::GetTabIcon() const {
    return EditorIcons::GetAssetIcon(VectorImage::StaticClass());
}

void VectorImageEditorTab::BuildToolBar(UINode& InToolBar) {
    EditorStyle::ToolButton(InToolBar, EditorIcons::Save(), "Save", [this] { Save(); });

    UIButton& reimport = UI::Button(InToolBar, "Reimport", [this] { m_ReimportPending = true; });
    reimport.Size = { 90.0_px, 1.0_rel };
    EditorStyle::ApplyButtonStyle(reimport);

    UIQuad* divider = InToolBar.Add<UIQuad>();
    divider->Size = { 1.0_px, 1.0_rel };
    divider->Color = EditorStyle::Border;

    UIButton& fit = UI::Button(InToolBar, "Fit", [this] { m_View->FitToView(); });
    fit.Size = { 50.0_px, 1.0_rel };
    EditorStyle::ApplyButtonStyle(fit);

    UIButton& actualSize = UI::Button(InToolBar, "1:1", [this] { m_View->ShowActualSize(); });
    actualSize.Size = { 50.0_px, 1.0_rel };
    EditorStyle::ApplyButtonStyle(actualSize);
}
