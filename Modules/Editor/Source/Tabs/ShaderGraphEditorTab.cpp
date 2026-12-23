#include "ShaderGraphEditorTab.h"

#include "DetailsTab.h"
#include "ShaderGraphCanvasTab.h"
#include "AssetPreviewTab.h"
#include "UI/UIDockArea.h"
#include "UI/EditorIcons.h"
#include "UI/EditorStyle.h"
#include "GameFramework/UIBuilder.h"
#include "GameFramework/UILabel.h"
#include "Assets/AssetManager.h"
#include "EditorWindow.h"
#include "Assets/ShaderGraph.h"
#include "Graph/GraphNode.h"
#include "Graph/NodeGraph.h"

ShaderGraphEditorTab::ShaderGraphEditorTab() {
    UIDockArea* area = GetDockArea();
    m_Canvas = area->DockNew<ShaderGraphCanvasTab>(UIDockSlot::Center);
    m_Preview = area->DockNew<AssetPreviewTab>(UIDockSlot::Left, nullptr, 0.28f);
    m_Details = area->DockNew<DetailsTab>(UIDockSlot::Bottom, m_Preview->GetDockNode(), 0.55f);
}

void ShaderGraphEditorTab::OpenShaderGraph(ShaderGraph* InShaderGraph) {
    ClearSelection();
    m_ShaderGraph = InShaderGraph;

    if (InShaderGraph) {
        AssetManager::Get().LoadAsset(InShaderGraph);
    }

    m_Canvas->SetShaderGraph(InShaderGraph);
    m_Preview->SetMaterial(InShaderGraph);
    RequestRecompile();

    if (EditorWindow* window = GetOwnerWindow()) {
        window->MarkChromeDirty();
    }
}

void ShaderGraphEditorTab::RequestRecompile() {
    m_RecompilePending = true;
}

void ShaderGraphEditorTab::Recompile() {
    m_RecompilePending = false;

    ShaderGraph* graph = m_ShaderGraph.Get();
    if (!graph) {
        return;
    }

    m_CompileError.clear();
    if (!graph->Recompile(m_CompileError)) {
        AE_WARN("ShaderGraph '{0}' failed to compile:\n{1}", graph->GetDisplayName(), m_CompileError);
    }
    RefreshStatusLabel();

    if (m_ShownTemplatePath != graph->GetTemplatePath()) {
        m_ShownTemplatePath = graph->GetTemplatePath();
        m_Details->MarkDirty();
    }
}

void ShaderGraphEditorTab::OnUIUpdate(const UIFrameContext& InContext) {
    if (GetSelectionCount() == 0) {
        SetSelection(m_ShaderGraph.Get());
    }
    if (m_RecompilePending) {
        Recompile();
    }
    MajorTab::OnUIUpdate(InContext);
}

void ShaderGraphEditorTab::Save() {
    ShaderGraph* graph = m_ShaderGraph.Get();
    if (!graph) {
        AE_WARN("There is no shader graph open to save");
        return;
    }
    if (AssetManager::Get().SaveAsset(graph)) {
        BroadcastAssetSaved(graph, this);
    }
}

void ShaderGraphEditorTab::OnObjectEdited(Object* InObject) {
    if (Cast<GraphNode>(InObject) || Cast<NodeGraph>(InObject) || Cast<ShaderGraph>(InObject)) {
        RequestRecompile();
    }
}

Asset* ShaderGraphEditorTab::GetEditedAsset() const {
    return m_ShaderGraph.Get();
}

String ShaderGraphEditorTab::GetTabTitle() const {
    ShaderGraph* graph = m_ShaderGraph.Get();
    return graph ? graph->GetDisplayName() : String("Untitled Shader Graph");
}

VectorImage* ShaderGraphEditorTab::GetTabIcon() const {
    return EditorIcons::GraphEditor();
}

void ShaderGraphEditorTab::BuildToolBar(UINode& InToolBar) {
    EditorStyle::ToolButton(InToolBar, EditorIcons::Save(), "Save", [this] { Save(); });

    UILabel* status = InToolBar.Add<UILabel>();
    status->Size = { 1.0_rel, 1.0_rel };
    status->FontSize = EditorStyle::FontSize;
    status->HAlign = UIHAlign::Left;
    status->VAlign = UIVAlign::Middle;
    m_StatusLabel = status;
    RefreshStatusLabel();
}

void ShaderGraphEditorTab::RefreshStatusLabel() {
    UILabel* status = m_StatusLabel.Get();
    if (!status) {
        return;
    }
    if (m_CompileError.empty()) {
        status->Text = "Compiled";
        status->Color = EditorStyle::TextDim;
        return;
    }
    const size_t lineEnd = m_CompileError.find('\n');
    status->Text = lineEnd == String::npos ? m_CompileError : m_CompileError.substr(0, lineEnd);
    status->Color = HexColor(0xE06C6C);
}
