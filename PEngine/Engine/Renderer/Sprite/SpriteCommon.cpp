
#include "SpriteCommon.h"

#include <cassert>

// ========================================
// 初期化
// ========================================
bool SpriteCommon::Initialize(
    ID3D12RootSignature* rootSignature,
    ID3D12PipelineState* pipelineState
) {
    // 引数チェック
    if (!rootSignature || !pipelineState) {
        return false;
    }

    rootSignature_ = rootSignature;
    pipelineState_ = pipelineState;

    return true;
}

// ========================================
// 描画前の共通設定
// ========================================
void SpriteCommon::PreDraw(
    ID3D12GraphicsCommandList* commandList
) const {
    assert(commandList);
    assert(rootSignature_);
    assert(pipelineState_);

    if (!commandList ||
        !rootSignature_ ||
        !pipelineState_) {
        return;
    }

    // RootSignatureを設定
    commandList->SetGraphicsRootSignature(
        rootSignature_
    );

    // PipelineStateを設定
    commandList->SetPipelineState(
        pipelineState_
    );

    // 三角形リストとして描画
    commandList->IASetPrimitiveTopology(
        D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST
    );
}
