
#pragma once

#include <d3d12.h>
#include <wrl.h>
#include <cstddef>

// ========================================
// GPUバッファ生成クラス
// ========================================
class BufferFactory {
public:

    // インスタンス化を禁止
    BufferFactory() = delete;

    // ========================================
    // UploadHeap上にバッファを生成する
    // ========================================
    static Microsoft::WRL::ComPtr<ID3D12Resource>
        CreateBufferResource(
            ID3D12Device* device,
            size_t sizeInBytes
        );
};
