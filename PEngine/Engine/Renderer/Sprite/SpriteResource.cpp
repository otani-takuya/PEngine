#include "Sprite.h"
#include "../../Graphics/Resource/BufferFactory.h"
#include "../../Math/Matrix.h"

#include <cassert>

// ========================================
// VertexResourceの生成
// ========================================
bool Sprite::CreateVertexResource(
    ID3D12Device* device
) {
    // 頂点リソースの生成
    vertexResource_ =
        BufferFactory::CreateBufferResource(
            device,
            sizeof(VertexData) * kVertexCount
        );

    if (!vertexResource_) {
        return false;
    }

    // VertexBufferViewの設定
    vertexBufferView_.BufferLocation =
        vertexResource_->GetGPUVirtualAddress();

    vertexBufferView_.SizeInBytes =
        sizeof(VertexData) * kVertexCount;

    vertexBufferView_.StrideInBytes =
        sizeof(VertexData);

    // マッピング
    D3D12_RANGE readRange = { 0, 0 };

    HRESULT hr = vertexResource_->Map(
        0,
        &readRange,
        reinterpret_cast<void**>(&vertexData_)
    );

    assert(SUCCEEDED(hr));

    if (FAILED(hr)) {
        vertexData_ = nullptr;
        return false;
    }

    // 頂点データと法線の初期化
    for (uint32_t i = 0; i < kVertexCount; ++i) {
        vertexData_[i] = {};

        vertexData_[i].normal = {
            0.0f, 0.0f, -1.0f
        };
    }

    // 頂点座標の初期化
    UpdateVertices();

    return true;
}



// ========================================
// IndexResourceの生成
// ========================================
bool Sprite::CreateIndexResource(
    ID3D12Device* device
) {
    // ========================================
    // インデックスリソースの生成
    // ========================================
    indexResource_ =
        BufferFactory::CreateBufferResource(
            device,
            sizeof(uint32_t) * kIndexCount
        );

    if (!indexResource_) {
        return false;
    }

    // ========================================
    // IndexBufferViewの設定
    // ========================================
    indexBufferView_.BufferLocation =
        indexResource_->GetGPUVirtualAddress();

    indexBufferView_.SizeInBytes =
        sizeof(uint32_t) * kIndexCount;

    indexBufferView_.Format =
        DXGI_FORMAT_R32_UINT;

    // ========================================
    // インデックスリソースのマッピング
    // ========================================
    D3D12_RANGE readRange = { 0, 0 };

    HRESULT hr = indexResource_->Map(
        0,
        &readRange,
        reinterpret_cast<void**>(&indexData_)
    );

    assert(SUCCEEDED(hr));

    if (FAILED(hr)) {
        indexData_ = nullptr;
        return false;
    }

    // ========================================
    // インデックスデータの初期化
    // ========================================

    // 三角形1
    indexData_[0] = 0;
    indexData_[1] = 1;
    indexData_[2] = 2;

    // 三角形2
    indexData_[3] = 1;
    indexData_[4] = 3;
    indexData_[5] = 2;

    return true;
}



// ========================================
// MaterialResourceの生成
// ========================================
bool Sprite::CreateMaterialResource(
    ID3D12Device* device
) {
    // ========================================
    // ConstantBufferのサイズ調整
    // ========================================
    constexpr size_t alignment =
        D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;

    constexpr size_t bufferSize =
        (sizeof(Material) + alignment - 1)
        & ~(alignment - 1);

    // ========================================
    // MaterialResourceの生成
    // ========================================
    materialResource_ =
        BufferFactory::CreateBufferResource(
            device,
            bufferSize
        );

    if (!materialResource_) {
        return false;
    }

    // ========================================
    // MaterialResourceのマッピング
    // ========================================
    D3D12_RANGE readRange = { 0, 0 };

    HRESULT hr = materialResource_->Map(
        0,
        &readRange,
        reinterpret_cast<void**>(&materialData_)
    );

    assert(SUCCEEDED(hr));

    if (FAILED(hr)) {
        materialData_ = nullptr;
        return false;
    }

    // ========================================
    // Materialデータの初期化
    // ========================================
    *materialData_ = {};

    // 色・透明度
    materialData_->color = color_;

    // ライティングを無効化
    materialData_->lightingType =
        static_cast<int32_t>(
            LightingType::kNone
            );

    // UV Transformの初期化
    materialData_->uvTransform =
        Matrix::MakeIdentity4x4();

    return true;
}



// ========================================
// TransformationResourceの生成
// ========================================
bool Sprite::CreateTransformationResource(
    ID3D12Device* device
) {
    // ConstantBufferのサイズ調整
    constexpr size_t alignment =
        D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;

    constexpr size_t bufferSize =
        (sizeof(TransformationMatrix) + alignment - 1)
        & ~(alignment - 1);

    // TransformationResourceの生成
    transformationResource_ =
        BufferFactory::CreateBufferResource(
            device,
            bufferSize
        );

    if (!transformationResource_) {
        return false;
    }

    // TransformationResourceのマッピング
    D3D12_RANGE readRange = { 0, 0 };

    HRESULT hr = transformationResource_->Map(
        0,
        &readRange,
        reinterpret_cast<void**>(&transformationData_)
    );

    assert(SUCCEEDED(hr));

    if (FAILED(hr)) {
        transformationData_ = nullptr;
        return false;
    }

    // TransformationMatrixの初期化
    *transformationData_ = {};

    // WVP行列の初期化
    transformationData_->WVP =
        Matrix::MakeIdentity4x4();

    // World行列の初期化
    transformationData_->World =
        Matrix::MakeIdentity4x4();

    return true;
}
