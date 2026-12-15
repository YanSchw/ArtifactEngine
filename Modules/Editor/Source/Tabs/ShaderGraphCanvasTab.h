#pragma once
#include "MinorTab.h"
#include "Object/Pointer.h"
#include "ShaderGraphCanvasTab.gen.h"

class GraphEditorView;
class ShaderGraph;
class VectorImage;

class ShaderGraphCanvasTab : public MinorTab {
public:
    ARTIFACT_CLASS();

    ShaderGraphCanvasTab();

    virtual String GetTabTitle() const override { return "Shader Graph"; }
    virtual VectorImage* GetTabIcon() const override;

    void SetShaderGraph(ShaderGraph* InShaderGraph);
    GraphEditorView* GetView() const { return m_View; }

private:
    void SetUpPinEditors();
    void RecordPinEdit(const String& InTitle, Object* InObject);

    GraphEditorView* m_View = nullptr;
    WeakObjectPtr<ShaderGraph> m_ShaderGraph;
};
