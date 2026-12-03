#include "SkeletalMeshPass.h"
#include "Assets/Material.h"
#include "Assets/SkeletalMesh.h"
#include "Rendering/Buffer.h"
#include "Rendering/Pipeline.h"
#include "Rendering/RenderStage.h"
#include "Rendering/RenderingAPI.h"
#include "Rendering/Shader.h"
#include "Rendering/ShaderData.h"
#include "Rendering/VertexBuffer.h"
#include "GameFramework/World.h"
#include "GameFramework/SkeletalMeshNode.h"

void SkeletalMeshPass::Execute(const RenderContext& InContext) {
    m_Pipelines.PruneReleasedInstances();
    if (!InContext.World) {
        return;
    }

    FrameBuffer& target = *GetStage()->GetTarget();
    RenderCommandQueue& renderQueue = RenderingAPI::GetInstance()->GetRenderQueue();
    for (Node* node : InContext.World->GetAllNodes()) {
        SkeletalMeshNode* skeletalMesh = node->As<SkeletalMeshNode>();
        SkeletalMesh* mesh = skeletalMesh ? skeletalMesh->GetMesh() : nullptr;
        if (!mesh || !skeletalMesh->IsEnabled()) {
            continue;
        }

        VertexBuffer* vertexBuffer = mesh->GetVertexBuffer();
        if (!vertexBuffer) {
            continue;
        }
        UniformBuffer* bones = skeletalMesh->UpdateBoneMatrices();
        if (!bones) {
            continue;
        }

        ShaderData* shaderData = skeletalMesh->GetPerMeshShaderData();
        const Array<SubMesh>& subMeshes = mesh->GetSubMeshes();
        for (int32_t slot = 0; slot < subMeshes.Size(); slot++) {
            Material* material = skeletalMesh->GetMaterial(slot);
            if (!material || !material->IsReadyToRender(ShaderGraphFlag::SkeletalSurface)) {
                if (material && material->IsReadyToRender() && !s_WarnedMaterials.Contains(material->GetId())) {
                    s_WarnedMaterials.Add(material->GetId());
                    AE_WARN("'{0}' is not compiled for Skeletal Surface, so '{1}' does not draw it", material->GetDisplayName(), skeletalMesh->GetName());
                }
                continue;
            }
            if (material->GetShader(ShaderGraphFlag::SkeletalSurface)->GetRenderState().Path != GetRenderPath()) {
                continue;
            }
            Pipeline* pipeline = m_Pipelines.Resolve(*material, target, InContext, ShaderGraphFlag::SkeletalSurface, skeletalMesh, { bones });
            if (!pipeline) {
                continue;
            }
            pipeline->Bind();
            renderQueue.Push(RenderCommandType::SetShaderData, CmdSetShaderData{ shaderData });
            vertexBuffer->Draw(subMeshes[slot].IndexCount, subMeshes[slot].FirstIndex);
        }
    }
}
