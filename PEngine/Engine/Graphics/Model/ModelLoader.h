#pragma once

#include "ModelData.h"

// OBJ・MTLファイルの読み込みを担当する。
// GPUリソース生成・キャッシュ・描画は担当しない。
class ModelLoader {
public:
    ModelLoader() = delete;

    // UV付きモデル（MultiMesh・MultiMaterial対応）
    [[nodiscard]] static ModelData LoadObjectFile(
        const std::string& directoryPath,
        const std::string& filename
    );

    // 既存のUVなし描画パイプライン用
    [[nodiscard]] static std::vector<VertexDataNoUV> LoadObjectFileNoUV(
        const std::string& directoryPath,
        const std::string& filename
    );

private:
    // MTLファイルからマテリアル情報を取得する
    [[nodiscard]] static std::vector<MaterialData> LoadMaterialTemplateFile(
        const std::string& directoryPath,
        const std::string& filename
    );

    // マテリアル名に対応する配列番号を取得する
    [[nodiscard]] static uint32_t FindMaterialIndex(
        const ModelData& modelData,
        const std::string& materialName
    );
};
