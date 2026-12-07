#pragma once

#include "ModelData.h"

// 1つの読み込み済みモデルのCPU/GPUデータを所有する。
// Transform・World行列・描画設定はObject3d側で管理する。
// 描画に使用したGPU処理が完了するまで、このインスタンスを保持すること。
class Model {
public:
    enum class BufferLayout {
        kFlat,      // 従来の単一頂点バッファ描画
        kPerMesh,   // MultiMesh・MultiMaterial描画
        kNoUV       // Suzanne用の既存パイプライン
    };

    Model() = default;
    ~Model() = default;
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    // ModelLoaderの読み込み結果から頂点バッファを生成する。
    // 既に初期化済みの場合は失敗を返す。
    [[nodiscard]] bool Initialize(
        ID3D12Device* device,
        ModelData data,
        BufferLayout layout = BufferLayout::kFlat
    );

    // UVなしの頂点形式を維持するための互換用初期化。
    [[nodiscard]] bool InitializeNoUV(
        ID3D12Device* device,
        const std::vector<VertexDataNoUV>& vertices
    );

    // TextureManagerで読み込み済みのハンドルを登録する。
    // テクスチャ本体の所有権はTextureManagerが持つ。
    [[nodiscard]] bool SetDefaultTexture(TextureHandle texture) noexcept;
    [[nodiscard]] bool SetMaterialTexture(
        size_t materialIndex, TextureHandle texture
    ) noexcept;

    [[nodiscard]] bool IsInitialized() const noexcept { return isInitialized_; }
    [[nodiscard]] BufferLayout GetBufferLayout() const noexcept { return layout_; }

    // UV付きモデルの情報。kNoUVでは空のModelDataを返す。
    [[nodiscard]] const ModelData& GetData() const noexcept { return data_; }

    // kFlat / kNoUV用。kPerMeshではGetData().meshesのViewを参照する。
    [[nodiscard]] const D3D12_VERTEX_BUFFER_VIEW& GetVertexBufferView() const noexcept {
        return vertexBufferView_;
    }
    [[nodiscard]] UINT GetVertexCount() const noexcept { return vertexCount_; }

private:
    ModelData data_{};
    Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_;
    D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};
    UINT vertexCount_ = 0;
    BufferLayout layout_ = BufferLayout::kFlat;
    bool isInitialized_ = false;
};
