#pragma once

#include <d3d12.h>

// 3D描画の共通設定をまとめる。
// RootSignature・PSOは既存の生成処理から借りる（非所有参照）。
// GPU処理完了まで、呼び出し側で各リソースを保持すること。
class Object3dCommon {
public:
    enum class PipelineType {
        kTextured, // POSITION / TEXCOORD / NORMAL
        kNoUV      // POSITION / NORMAL (Suzanne用)
    };

    Object3dCommon() = default;
    ~Object3dCommon() = default;
    Object3dCommon(const Object3dCommon&) = delete;
    Object3dCommon& operator=(const Object3dCommon&) = delete;

    // 既存のRootSignatureとPSOを組にして登録する。
    [[nodiscard]] bool Initialize(
        ID3D12RootSignature* texturedRootSignature,
        ID3D12PipelineState* texturedPipelineState,
        ID3D12RootSignature* noUVRootSignature,
        ID3D12PipelineState* noUVPipelineState
    ) noexcept;

    // 描画開始前に呼び出す。各Object3dのCBV/SRVはこの後に設定する。
    // DescriptorHeap・Viewport・Scissorは呼び出し側で設定する。
    void PreDraw(
        ID3D12GraphicsCommandList* commandList,
        PipelineType type = PipelineType::kTextured
    ) const noexcept;

    [[nodiscard]] bool IsInitialized() const noexcept;
    [[nodiscard]] ID3D12RootSignature* GetRootSignature(
        PipelineType type = PipelineType::kTextured
    ) const noexcept;
    [[nodiscard]] ID3D12PipelineState* GetPipelineState(
        PipelineType type = PipelineType::kTextured
    ) const noexcept;

private:
    struct Pipeline {
        ID3D12RootSignature* rootSignature = nullptr;
        ID3D12PipelineState* pipelineState = nullptr;
    };

    Pipeline textured_{};
    Pipeline noUV_{};
};
