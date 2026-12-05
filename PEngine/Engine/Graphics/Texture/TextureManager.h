
#pragma once

#include <d3d12.h>
#include <wrl.h>

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <unordered_map>

#include "TextureHandle.h"
#include "TextureData.h"

// 前方宣言
class SrvManager;

// ========================================
// テクスチャ管理クラス
// ========================================
// テクスチャの読み込み、キャッシュ、
// 識別ハンドル、GPUリソースの管理を担当する。
//
// 起動時の一括ロードを前提とする。
class TextureManager {
public:

    // ========================================
    // コンストラクタ・デストラクタ
    // ========================================

    TextureManager() = default;
    ~TextureManager() = default;

    // コピー禁止
    TextureManager(const TextureManager&) = delete;
    TextureManager& operator=(const TextureManager&) = delete;

    // ========================================
    // 初期化・終了処理
    // ========================================

    // Device・CommandList・SrvManagerを設定する。
    [[nodiscard]]
    bool Initialize(
        ID3D12Device* device,
        ID3D12GraphicsCommandList* commandList,
        SrvManager* srvManager
    );

    // GPU処理の完了後に呼び出す。
    void Finalize();

    // ========================================
    // テクスチャ読み込み
    // ========================================

    // テクスチャを読み込む。
    // 読み込み済みの場合は既存ハンドルを返す。
    // 失敗時は無効ハンドルを返す。
    [[nodiscard]]
    TextureHandle Load(
        const std::string& filePath
    );

    // ========================================
    // テクスチャ検索
    // ========================================

    // ファイルパスから読み込み済みテクスチャを検索する。
    // 見つからない場合は無効ハンドルを返す。
    [[nodiscard]]
    TextureHandle Find(
        const std::string& filePath
    ) const;

    // ハンドルに対応するテクスチャが存在するか確認する。
    [[nodiscard]]
    bool IsLoaded(
        TextureHandle handle
    ) const noexcept;

    // ========================================
    // テクスチャ情報の取得
    // ========================================

    // テクスチャ管理データを取得する。
    // 存在しない場合はnullptrを返す。
    [[nodiscard]]
    const TextureData* GetTextureData(
        TextureHandle handle
    ) const noexcept;

    // GPUテクスチャリソースを取得する。
    [[nodiscard]]
    ID3D12Resource* GetResource(
        TextureHandle handle
    ) const noexcept;

    // メタデータを取得する。
    [[nodiscard]]
    const DirectX::TexMetadata* GetMetadata(
        TextureHandle handle
    ) const noexcept;

    // ========================================
    // テクスチャサイズの取得
    // ========================================

    // テクスチャの横幅を取得する。
    [[nodiscard]]
    size_t GetWidth(
        TextureHandle handle
    ) const noexcept;

    // テクスチャの縦幅を取得する。
    [[nodiscard]]
    size_t GetHeight(
        TextureHandle handle
    ) const noexcept;

    // MipMapのレベル数を取得する。
    [[nodiscard]]
    size_t GetMipLevels(
        TextureHandle handle
    ) const noexcept;

    // テクスチャのフォーマットを取得する。
    [[nodiscard]]
    DXGI_FORMAT GetFormat(
        TextureHandle handle
    ) const noexcept;

    // ========================================
    // SRV情報の取得
    // ========================================

    // SRVインデックスを取得する。
    [[nodiscard]]
    uint32_t GetSrvIndex(
        TextureHandle handle
    ) const noexcept;

    // CPU側のDescriptor Handleを取得する。
    [[nodiscard]]
    D3D12_CPU_DESCRIPTOR_HANDLE GetCPUHandle(
        TextureHandle handle
    ) const noexcept;

    // GPU側のDescriptor Handleを取得する。
    [[nodiscard]]
    D3D12_GPU_DESCRIPTOR_HANDLE GetGPUHandle(
        TextureHandle handle
    ) const noexcept;

    // ========================================
    // Uploadリソース管理
    // ========================================

    // GPUへの転送完了後に呼び出す。
    // この関数自体はGPU完了待機を行わない。
    // 呼び出し後は新規テクスチャのロードを終了する。
    void ReleaseUploadResources();

    // ========================================
    // 管理情報の取得
    // ========================================

    // 登録済みテクスチャ数を取得する。
    [[nodiscard]]
    size_t GetTextureCount() const noexcept {
        return textures_.size();
    }

    // 保持中のUploadリソース数を取得する。
    [[nodiscard]]
    size_t GetUploadResourceCount() const noexcept {
        return uploadResources_.size();
    }

    // 初期化済みか確認する。
    [[nodiscard]]
    bool IsInitialized() const noexcept {
        return isInitialized_;
    }

    // 新規テクスチャを読み込み可能か確認する。
    [[nodiscard]]
    bool IsLoadingEnabled() const noexcept {
        return isInitialized_ && isLoadingEnabled_;
    }

private:

    // ========================================
    // 内部処理
    // ========================================

    // ファイルパスを正規化する。
    [[nodiscard]]
    static std::string NormalizeFilePath(
        const std::string& filePath
    );

    // 新しいテクスチャハンドルを発行する。
    [[nodiscard]]
    TextureHandle GenerateHandle() noexcept;

    // ========================================
    // DirectX12関連
    // ========================================

    // DirectX12デバイス
    Microsoft::WRL::ComPtr<ID3D12Device> device_;

    // テクスチャ転送命令の登録先
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList>
        commandList_;

    // SRV管理クラス
    // 非所有参照。TextureManagerより長く生存させる。
    SrvManager* srvManager_ = nullptr;

    // ========================================
    // テクスチャ管理
    // ========================================

    // TextureHandleからTextureDataを取得する。
    std::unordered_map<TextureHandle, TextureData>
        textures_;

    // ファイルパスからTextureHandleを取得する。
    std::unordered_map<std::string, TextureHandle>
        textureCache_;

    // 次に発行するTextureHandle
    TextureHandle nextHandle_ = 1;

    // ========================================
    // Uploadリソース管理
    // ========================================

    // GPU転送完了まで一時リソースを保持する。
    struct PendingUpload {
        Microsoft::WRL::ComPtr<ID3D12Resource> texture;
        Microsoft::WRL::ComPtr<ID3D12Resource> upload;
    };
    std::vector<PendingUpload> uploadResources_;

    // ========================================
    // 管理状態
    // ========================================

    bool isInitialized_ = false;

    bool isLoadingEnabled_ = false;
};
