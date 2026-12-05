#include "TextureLoader.h"

#include <Windows.h>
#include <limits>

// ========================================
// GPUテクスチャリソース生成
// ========================================

Microsoft::WRL::ComPtr<ID3D12Resource>
TextureLoader::CreateTextureResource(
    ID3D12Device* device,
    const DirectX::TexMetadata& metadata
) {

    // ========================================
    // Deviceの有効性確認
    // ========================================

    if (device == nullptr) {

        OutputDebugStringA(
            "[TextureLoader] Invalid device.\n"
        );

        return nullptr;
    }

    // ========================================
    // メタデータの有効性確認
    // ========================================

    if (metadata.width == 0 ||
        metadata.height == 0 ||
        metadata.arraySize == 0 ||
        metadata.mipLevels == 0 ||
        metadata.format == DXGI_FORMAT_UNKNOWN) {

        OutputDebugStringA(
            "[TextureLoader] Invalid texture metadata.\n"
        );

        return nullptr;
    }

    // ========================================
    // 対応するテクスチャ形式の確認
    // ========================================

    // 現段階では通常の2Dテクスチャのみ対応する
    if (metadata.dimension !=
        DirectX::TEX_DIMENSION_TEXTURE2D ||
        metadata.arraySize != 1 ||
        metadata.depth != 1) {

        OutputDebugStringA(
            "[TextureLoader] Unsupported texture type.\n"
        );

        return nullptr;
    }

    // ========================================
    // テクスチャサイズの上限確認
    // ========================================

    if (metadata.width >
        D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
        metadata.height >
        D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
        metadata.mipLevels >
        D3D12_REQ_MIP_LEVELS) {

        OutputDebugStringA(
            "[TextureLoader] Texture size exceeds limit.\n"
        );

        return nullptr;
    }

    // ========================================
    // リソースの設定
    // ========================================

    D3D12_RESOURCE_DESC resourceDesc{};

    resourceDesc.Dimension =
        D3D12_RESOURCE_DIMENSION_TEXTURE2D;

    resourceDesc.Alignment = 0;

    resourceDesc.Width =
        static_cast<UINT64>(metadata.width);

    resourceDesc.Height =
        static_cast<UINT>(metadata.height);

    resourceDesc.DepthOrArraySize =
        static_cast<UINT16>(metadata.arraySize);

    resourceDesc.MipLevels =
        static_cast<UINT16>(metadata.mipLevels);

    resourceDesc.Format = metadata.format;

    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.SampleDesc.Quality = 0;

    resourceDesc.Layout =
        D3D12_TEXTURE_LAYOUT_UNKNOWN;

    resourceDesc.Flags =
        D3D12_RESOURCE_FLAG_NONE;

    // ========================================
    // ヒープの設定
    // ========================================

    D3D12_HEAP_PROPERTIES heapProperties{};

    heapProperties.Type =
        D3D12_HEAP_TYPE_DEFAULT;

    heapProperties.CPUPageProperty =
        D3D12_CPU_PAGE_PROPERTY_UNKNOWN;

    heapProperties.MemoryPoolPreference =
        D3D12_MEMORY_POOL_UNKNOWN;

    heapProperties.CreationNodeMask = 1;
    heapProperties.VisibleNodeMask = 1;

    // ========================================
    // GPUリソースの生成
    // ========================================

    Microsoft::WRL::ComPtr<ID3D12Resource>
        resource = nullptr;

    const HRESULT hr =
        device->CreateCommittedResource(
            &heapProperties,
            D3D12_HEAP_FLAG_NONE,
            &resourceDesc,
            D3D12_RESOURCE_STATE_COPY_DEST,
            nullptr,
            IID_PPV_ARGS(
                resource.GetAddressOf()
            )
        );

    // ========================================
    // リソース生成結果の確認
    // ========================================

    if (FAILED(hr)) {

        OutputDebugStringA(
            "[TextureLoader] Failed to create texture resource.\n"
        );

        return nullptr;
    }

    // ========================================
    // 生成したリソースを返す
    // ========================================

    return resource;
}
