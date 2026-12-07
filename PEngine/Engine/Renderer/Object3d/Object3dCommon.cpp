#include "Object3dCommon.h"

#include <cassert>

bool Object3dCommon::Initialize(
    ID3D12RootSignature* texturedRootSignature,
    ID3D12PipelineState* texturedPipelineState,
    ID3D12RootSignature* noUVRootSignature,
    ID3D12PipelineState* noUVPipelineState
) noexcept {
    if (IsInitialized() || !texturedRootSignature ||
        !texturedPipelineState || !noUVRootSignature ||
        !noUVPipelineState) {
        return false;
    }

    textured_ = { texturedRootSignature, texturedPipelineState };
    noUV_ = { noUVRootSignature, noUVPipelineState };
    return true;
}

bool Object3dCommon::IsInitialized() const noexcept {
    return textured_.rootSignature != nullptr &&
        textured_.pipelineState != nullptr &&
        noUV_.rootSignature != nullptr &&
        noUV_.pipelineState != nullptr;
}

ID3D12RootSignature* Object3dCommon::GetRootSignature(
    PipelineType type
) const noexcept {
    switch (type) {
    case PipelineType::kTextured: return textured_.rootSignature;
    case PipelineType::kNoUV: return noUV_.rootSignature;
    default: return nullptr;
    }
}

ID3D12PipelineState* Object3dCommon::GetPipelineState(
    PipelineType type
) const noexcept {
    switch (type) {
    case PipelineType::kTextured: return textured_.pipelineState;
    case PipelineType::kNoUV: return noUV_.pipelineState;
    default: return nullptr;
    }
}

void Object3dCommon::PreDraw(
    ID3D12GraphicsCommandList* commandList,
    PipelineType type
) const noexcept {
    ID3D12RootSignature* rootSignature = GetRootSignature(type);
    ID3D12PipelineState* pipelineState = GetPipelineState(type);
    assert(commandList && IsInitialized() && rootSignature && pipelineState);
    if (!commandList || !IsInitialized() || !rootSignature || !pipelineState) {
        return;
    }

    commandList->SetGraphicsRootSignature(rootSignature);
    commandList->SetPipelineState(pipelineState);
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}
