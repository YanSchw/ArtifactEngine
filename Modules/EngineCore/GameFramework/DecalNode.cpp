#include "DecalNode.h"
#include "StaticMeshNode.h"
#include "Assets/Material.h"
#include "Rendering/ShaderData.h"

DecalNode::DecalNode() {
    m_ShaderData = new ShaderData();
}

DecalNode::~DecalNode() {
    m_ShaderData = nullptr;
}

Material* DecalNode::GetMaterial() const {
    return m_Material.Get();
}

Mat4 DecalNode::GetProjectionMatrix() const {
    return GetTransformMatrix() * glm::scale(Mat4(1.0f), m_Extents);
}

ShaderData* DecalNode::GetShaderData() {
    MeshShaderData data;
    data.WorldTransform = GetProjectionMatrix();
    data.NodeId = GetNodeId();
    m_ShaderData->Set(data);
    return m_ShaderData;
}
