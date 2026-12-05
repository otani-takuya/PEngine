
#pragma once

#include <d3d12.h>

// ========================================
// Sprite描画の共通設定を管理するクラス
// ========================================
class SpriteCommon {
public:
    // ========================================
    // 初期化
    // ========================================
    bool Initialize(
        ID3D12RootSignature* rootSignature,
        ID3D12PipelineState* pipelineState
    );

    // ========================================
    // 描画前の共通設定
    // ========================================
    void PreDraw(
        ID3D12GraphicsCommandList* commandList
    ) const;

private:
    // 既存のRootSignatureとPSOを参照する
    // 所有権は持たない
    ID3D12RootSignature* rootSignature_ = nullptr;
    ID3D12PipelineState* pipelineState_ = nullptr;
};
