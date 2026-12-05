
#include "BufferFactory.h"

#include <cassert>

// ========================================
// GPUバッファの生成
// ========================================
Microsoft::WRL::ComPtr<ID3D12Resource>
BufferFactory::CreateBufferResource(
    ID3D12Device* device,
    size_t sizeInBytes
) {
    // 引数チェック
    assert(device != nullptr);
    assert(sizeInBytes > 0);

    if (!device || sizeInBytes == 0) {
        return nullptr;
    }

    // ========================================
    // Heapの設定
    // ========================================
    D3D12_HEAP_PROPERTIES heapProperties{};

    heapProperties.Type =
        D3D12_HEAP_TYPE_UPLOAD;

    // ========================================
    // Resourceの設定
    // ========================================
    D3D12_RESOURCE_DESC resourceDesc{};

    resourceDesc.Dimension =
        D3D12_RESOURCE_DIMENSION_BUFFER;

    resourceDesc.Width = sizeInBytes;
    resourceDesc.Height = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.SampleDesc.Count = 1;

    resourceDesc.Layout =
        D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    // ========================================
    // Resourceの生成
    // ========================================
    Microsoft::WRL::ComPtr<ID3D12Resource>
        resource = nullptr;

    HRESULT hr = device->CreateCommittedResource(
        &heapProperties,
        D3D12_HEAP_FLAG_NONE,
        &resourceDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ,
        nullptr,
        IID_PPV_ARGS(&resource)
    );

    assert(SUCCEEDED(hr));

    if (FAILED(hr)) {
        return nullptr;
    }

    return resource;
}
