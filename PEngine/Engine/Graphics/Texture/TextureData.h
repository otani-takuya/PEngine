
#pragma once

#include <d3d12.h>
#include <wrl.h>
#include <DirectXTex.h>

#include <cstdint>
#include <string>
#include <limits>

#include "TextureHandle.h"

// ========================================
// テクスチャ管理データ
// ========================================
// TextureManagerがテクスチャ1枚ごとに保持する情報。
struct TextureData {

    // ========================================
    // 無効なSRVインデックス
    // ========================================
    static constexpr uint32_t kInvalidSrvIndex =
        (std::numeric_limits<uint32_t>::max)();

    // ========================================
    // テクスチャ識別情報
    // ========================================

    // テクスチャの識別ハンドル
    TextureHandle handle = kInvalidTextureHandle;

    // テクスチャファイルのパス
    std::string filePath;

    // ========================================
    // GPUリソース
    // ========================================

    // テクスチャ本体
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;

    // ========================================
    // テクスチャ情報
    // ========================================

    // 画像サイズ・フォーマット・MipMapなど
    DirectX::TexMetadata metadata{};

    // ========================================
    // SRV情報
    // ========================================

    // SRVヒープ内の割り当て番号
    uint32_t srvIndex = kInvalidSrvIndex;

    // CPU側のDescriptor Handle
    D3D12_CPU_DESCRIPTOR_HANDLE srvHandleCPU{};

    // GPU側のDescriptor Handle
    D3D12_GPU_DESCRIPTOR_HANDLE srvHandleGPU{};

    // ========================================
    // 基本情報の取得
    // ========================================

    // テクスチャの幅を取得
    [[nodiscard]]
    size_t GetWidth() const noexcept {
        return metadata.width;
    }

    // テクスチャの高さを取得
    [[nodiscard]]
    size_t GetHeight() const noexcept {
        return metadata.height;
    }

    // MipMapのレベル数を取得
    [[nodiscard]]
    size_t GetMipLevels() const noexcept {
        return metadata.mipLevels;
    }

    // テクスチャのフォーマットを取得
    [[nodiscard]]
    DXGI_FORMAT GetFormat() const noexcept {
        return metadata.format;
    }

    // ========================================
    // 有効性判定
    // ========================================

    // GPUリソースが存在するか
    [[nodiscard]]
    bool HasResource() const noexcept {
        return resource.Get() != nullptr;
    }

    // SRV情報が設定されているか
    [[nodiscard]]
    bool HasSrv() const noexcept {

        return
            srvIndex != kInvalidSrvIndex &&
            srvHandleCPU.ptr != 0 &&
            srvHandleGPU.ptr != 0;
    }

    // テクスチャ管理情報が揃っているか
    [[nodiscard]]
    bool IsValid() const noexcept {

        return
            IsValidTextureHandle(handle) &&
            HasResource() &&
            HasSrv() &&
            metadata.width > 0 &&
            metadata.height > 0 &&
            metadata.mipLevels > 0;
    }
};
