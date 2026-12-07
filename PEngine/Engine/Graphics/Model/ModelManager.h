#pragma once

#include "Model.h"
#include "ModelHandle.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// 起動時にOBJモデルを一括ロードし、CPU/GPUデータを共有する。
// 個別アンロードは行わない。GPU完了後にFinalizeすること。
class ModelManager {
public:
    ModelManager() = default;
    ~ModelManager() = default;
    ModelManager(const ModelManager&) = delete;
    ModelManager& operator=(const ModelManager&) = delete;

    // Deviceの所有権は呼び出し側が持つ。
    [[nodiscard]] bool Initialize(ID3D12Device* device) noexcept;
    void Finalize() noexcept;

    // 同一パス・同一頂点形式なら既存のハンドルを返す。
    // 同一パスを異なる頂点形式で指定した場合は失敗する。
    [[nodiscard]] ModelHandle Load(
        const std::string& filePath,
        Model::BufferLayout layout = Model::BufferLayout::kFlat
    );
    [[nodiscard]] ModelHandle Find(const std::string& filePath) const;
    [[nodiscard]] bool IsLoaded(ModelHandle handle) const noexcept;

    // 起動時のテクスチャ設定等に使用。モデル本体の所有者はManager。
    [[nodiscard]] Model* GetModel(ModelHandle handle) noexcept;
    [[nodiscard]] const Model* GetModel(ModelHandle handle) const noexcept;

    // 新規読み込みを終了する。既存キャッシュの参照・Loadは引き続き可能。
    void FinishLoading() noexcept { isLoadingEnabled_ = false; }
    [[nodiscard]] bool IsLoadingEnabled() const noexcept { return isLoadingEnabled_; }
    [[nodiscard]] bool IsInitialized() const noexcept { return device_ != nullptr; }
    [[nodiscard]] size_t GetModelCount() const noexcept { return models_.size(); }

private:
    [[nodiscard]] static std::filesystem::path NormalizeFilePath(const std::string& filePath);

    ID3D12Device* device_ = nullptr;
    // unique_ptrによりvector拡張後もModel本体のアドレスを維持する。
    std::vector<std::unique_ptr<Model>> models_;
    std::unordered_map<std::filesystem::path, ModelHandle> modelCache_;
    bool isLoadingEnabled_ = false;
};
