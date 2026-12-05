#include "TextureLoader.h"

#include <Windows.h>
#include <limits>
#include <vector>
#include <d3dx12.h>

#include "../Resource/BufferFactory.h"

// ========================================
// テクスチャデータのGPU転送命令登録
// ========================================

Microsoft::WRL::ComPtr<ID3D12Resource>
TextureLoader::UploadTextureData(
    ID3D12Device* device,
    ID3D12Resource* texture,
    const DirectX::ScratchImage& mipImages,
    ID3D12GraphicsCommandList* commandList
) {

    // ========================================
    // 引数の有効性確認
    // ========================================

    if (device == nullptr ||
        texture == nullptr ||
        commandList == nullptr) {

        OutputDebugStringA(
            "[TextureLoader] Invalid upload arguments.\n"
        );

        return nullptr;
    }

    // 画像データの有効性確認
    if (mipImages.GetImages() == nullptr ||
        mipImages.GetImageCount() == 0) {

        OutputDebugStringA(
            "[TextureLoader] Invalid mip image data.\n"
        );

        return nullptr;
    }

    // ========================================
    // サブリソース情報の生成
    // ========================================

    std::vector<D3D12_SUBRESOURCE_DATA>
        subresources;

    const HRESULT hr = DirectX::PrepareUpload(
        device,
        mipImages.GetImages(),
        mipImages.GetImageCount(),
        mipImages.GetMetadata(),
        subresources
    );

    // サブリソース情報の生成結果を確認
    if (FAILED(hr) || subresources.empty()) {

        OutputDebugStringA(
            "[TextureLoader] Failed to prepare upload.\n"
        );

        return nullptr;
    }

    // サブリソース数の上限確認
    if (subresources.size() >
        static_cast<size_t>(
            (std::numeric_limits<UINT>::max)()
            )) {

        OutputDebugStringA(
            "[TextureLoader] Too many subresources.\n"
        );

        return nullptr;
    }

    const UINT subresourceCount =
        static_cast<UINT>(subresources.size());

    // ========================================
    // 転送用バッファのサイズ取得
    // ========================================

    const UINT64 intermediateSize =
        GetRequiredIntermediateSize(
            texture,
            0,
            subresourceCount
        );

    // 必要サイズの有効性確認
    if (intermediateSize == 0 ||
        intermediateSize >
        (std::numeric_limits<size_t>::max)()) {

        OutputDebugStringA(
            "[TextureLoader] Invalid upload buffer size.\n"
        );

        return nullptr;
    }

    // ========================================
    // UPLOADリソースの生成
    // ========================================

    Microsoft::WRL::ComPtr<ID3D12Resource>
        uploadResource =
        BufferFactory::CreateBufferResource(
            device,
            static_cast<size_t>(
                intermediateSize
                )
        );

    // リソース生成結果の確認
    if (uploadResource.Get() == nullptr) {

        OutputDebugStringA(
            "[TextureLoader] Failed to create upload resource.\n"
        );

        return nullptr;
    }

    // ========================================
    // GPU転送命令の登録
    // ========================================

    const UINT64 uploadedSize =
        UpdateSubresources(
            commandList,
            texture,
            uploadResource.Get(),
            0,
            0,
            subresourceCount,
            subresources.data()
        );

    // 転送命令登録結果の確認
    if (uploadedSize == 0) {

        OutputDebugStringA(
            "[TextureLoader] Failed to update subresources.\n"
        );

        return nullptr;
    }

    // ========================================
    // リソース状態の変更
    // ========================================

    D3D12_RESOURCE_BARRIER barrier{};

    barrier.Type =
        D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;

    barrier.Flags =
        D3D12_RESOURCE_BARRIER_FLAG_NONE;

    barrier.Transition.pResource = texture;

    barrier.Transition.Subresource =
        D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

    barrier.Transition.StateBefore =
        D3D12_RESOURCE_STATE_COPY_DEST;

    barrier.Transition.StateAfter =
        D3D12_RESOURCE_STATE_GENERIC_READ;

    // リソース状態変更命令を登録
    commandList->ResourceBarrier(
        1,
        &barrier
    );

    // ========================================
    // 転送用リソースを返す
    // ========================================
    // GPU転送が完了するまで、
    // 呼び出し側で保持する必要がある。

    return uploadResource;
}
