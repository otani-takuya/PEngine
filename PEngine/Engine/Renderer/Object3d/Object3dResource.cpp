#include "Object3d.h"
#include "../../Graphics/Resource/BufferFactory.h"

#include <utility>

bool Object3d::CreateResources(ID3D12Device* device) {
    if (!device) { return false; }

    // ルートCBV用のリソースはオブジェクトごとに確保する。
    auto material = BufferFactory::CreateBufferResource(device, sizeof(Material));
    auto matrices = BufferFactory::CreateBufferResource(device, sizeof(TransformationMatrix));
    if (!material || !matrices) { return false; }

    const D3D12_RANGE readRange{ 0, 0 };
    void* materialPointer = nullptr;
    void* matrixPointer = nullptr;
    if (FAILED(material->Map(0, &readRange, &materialPointer)) || !materialPointer) {
        return false;
    }
    if (FAILED(matrices->Map(0, &readRange, &matrixPointer)) || !matrixPointer) {
        material->Unmap(0, &readRange);
        return false;
    }

    // 成功時のみメンバへ移す。描画期間中は永続Mapする。
    materialResource_ = std::move(material);
    matrixResource_ = std::move(matrices);
    mappedMaterial_ = static_cast<Material*>(materialPointer);
    mappedMatrices_ = static_cast<TransformationMatrix*>(matrixPointer);
    return true;
}
