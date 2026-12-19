#include "RenderingAPI.h"
#include "ShaderData.h"

RenderingAPI::RenderingAPI() {
    s_Instance = this;
}

void RenderingAPI::DrawIndexed(uint32_t InIndexCount, uint32_t InFirstIndex, int32_t InVertexOffset) {
    GetRenderQueue().Push(RenderCommandType::DrawIndexed, CmdDrawIndexed{ InIndexCount, InFirstIndex, InVertexOffset });
}

void RenderingAPI::SetShaderData(ShaderData* InShaderData) {
    GetRenderQueue().Push(RenderCommandType::SetShaderData, CmdSetShaderData{ InShaderData });
}

void RenderingAPI::WriteTimestamp(uint32_t InQuery) {
    if (InQuery != InvalidTimestampQuery) {
        GetRenderQueue().Push(RenderCommandType::WriteTimestamp, CmdWriteTimestamp{ InQuery });
    }
}

void RenderingAPI::WhenFrameCompleted(std::function<void()> InCallback) {
    m_FrameCallbacks.Add({ m_SubmittedFrames + 1, std::move(InCallback) });
}

void RenderingAPI::RunCompletedFrameCallbacks() {
    Array<FrameCallback> pending;
    Array<std::function<void()>> due;
    for (FrameCallback& callback : m_FrameCallbacks) {
        if (m_CompletedFrames >= callback.Frame) {
            due.Add(std::move(callback.Callback));
        } else {
            pending.Add(std::move(callback));
        }
    }
    m_FrameCallbacks = std::move(pending);
    for (const std::function<void()>& callback : due) {
        callback();
    }
}

bool RenderingCapabilities::Supports(RenderCapability InCapabilities) const {
    auto needs = [InCapabilities](RenderCapability InCapability) {
        return (InCapabilities & InCapability) != RenderCapability::None;
    };
    return (!needs(RenderCapability::Compute) || ComputeShaders)
        && (!needs(RenderCapability::StorageBuffers) || StorageBuffers)
        && (!needs(RenderCapability::StorageImages) || StorageImages)
        && (!needs(RenderCapability::Timestamps) || Timestamps);
}
