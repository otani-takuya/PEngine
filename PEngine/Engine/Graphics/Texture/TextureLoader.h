
#pragma once

#include <d3d12.h>
#include <wrl.h>
#include <DirectXTex.h>

#include <string>

// ========================================
// テクスチャ読み込み結果
// ========================================
struct TextureLoadResult {

    // テクスチャ本体のGPUリソース
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;

    // GPU転送用の一時リソース
    Microsoft::WRL::ComPtr<ID3D12Resource> uploadResource;

    // テクスチャのメタデータ
    DirectX::TexMetadata metadata{};

    // ========================================
    // 読み込み結果の基本有効性判定
    // ========================================
    [[nodiscard]]
    bool IsValid() const noexcept {

        return
            resource.Get() != nullptr &&
            uploadResource.Get() != nullptr &&
            metadata.width > 0 &&
            metadata.height > 0 &&
            metadata.mipLevels > 0;
    }
};

// ========================================
// テクスチャ読み込みクラス
// ========================================
// 画像読み込み・MipMap生成・GPUリソース生成・
// GPUへの転送命令の登録を担当する。
//
// テクスチャのキャッシュやSRV管理は担当しない。
class TextureLoader {
public:

    // インスタンスの生成を禁止する
    TextureLoader() = delete;

    // ========================================
    // テクスチャの一括読み込み
    // ========================================
    // コマンドリストへの転送命令の登録まで行う。
    // GPUへの転送完了待機は呼び出し側が担当する。
    [[nodiscard]]
    static TextureLoadResult Load(
        ID3D12Device* device,
        ID3D12GraphicsCommandList* commandList,
        const std::string& filePath
    );

private:

    // ========================================
    // 画像読み込み・MipMap生成
    // ========================================
    [[nodiscard]]
    static DirectX::ScratchImage LoadTexture(
        const std::string& filePath
    );

    // ========================================
    // GPUテクスチャリソース生成
    // ========================================
    [[nodiscard]]
    static Microsoft::WRL::ComPtr<ID3D12Resource>
        CreateTextureResource(
            ID3D12Device* device,
            const DirectX::TexMetadata& metadata
        );

    // ========================================
    // テクスチャデータのGPU転送命令登録
    // ========================================
    [[nodiscard]]
    static Microsoft::WRL::ComPtr<ID3D12Resource>
        UploadTextureData(
            ID3D12Device* device,
            ID3D12Resource* texture,
            const DirectX::ScratchImage& mipImages,
            ID3D12GraphicsCommandList* commandList
        );
};
