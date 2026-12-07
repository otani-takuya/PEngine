
#pragma once

#include <d3d12.h>
#include <wrl.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../Common/GraphicsTypes.h"
#include "../Texture/TextureHandle.h"

// ==============================
// モデルのマテリアル情報
// ==============================
struct MaterialData {

    std::string name;
    std::string textureFilePath;

    TextureHandle texture = kInvalidTextureHandle;
};

// ==============================
// 1つのMeshが持つデータ
// Meshごとに独立したVertexBufferを持つ
// ==============================
struct MeshData {

    std::string name;
    std::vector<VertexData> vertices;

    // OBJのusemtlで指定されたMaterial
    std::string materialName;
    uint32_t materialIndex = 0;

    Microsoft::WRL::ComPtr<ID3D12Resource>
        vertexResource = nullptr;

    D3D12_VERTEX_BUFFER_VIEW vertexBufferView{};
};

// ==============================
// モデル全体のデータ
// ==============================
struct ModelData {

    // 従来の単一Mesh描画との互換用
    std::vector<VertexData> vertices;

    // MultiMesh用
    std::vector<MeshData> meshes;

    // 従来モデルとの互換用
    MaterialData material;

    // MultiMaterial用
    std::vector<MaterialData> materials;
};
