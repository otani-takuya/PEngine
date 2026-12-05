// ========================================
// TextureLoader.cpp
// ========================================

#include "TextureLoader.h"

#include <Windows.h>
#include <limits>

// ========================================
// ファイル内部で使用する補助関数
// ========================================

namespace {

    // UTF-8からUTF-16へ変換する
    std::wstring ConvertToWideString(
        const std::string& text
    ) {

        // 空文字列・不正な長さの確認
        if (text.empty() ||
            text.size() >
            static_cast<size_t>(
                (std::numeric_limits<int>::max)()
                ) ||
            text.find('\0') != std::string::npos) {

            return {};
        }

        // 変換後に必要な文字数を取得する
        const int requiredSize = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text.data(),
            static_cast<int>(text.size()),
            nullptr,
            0
        );

        // 文字数の取得に失敗した場合
        if (requiredSize <= 0) {
            return {};
        }

        // 変換結果を格納する文字列
        std::wstring result(requiredSize, L'\0');

        // UTF-16へ変換する
        const int convertedSize = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text.data(),
            static_cast<int>(text.size()),
            result.data(),
            requiredSize
        );

        // 文字列の変換に失敗した場合
        if (convertedSize != requiredSize) {
            return {};
        }

        return result;
    }
}

// ========================================
// 画像読み込み・MipMap生成
// ========================================

DirectX::ScratchImage TextureLoader::LoadTexture(
    const std::string& filePath
) {

    // ========================================
    // ファイルパスの確認
    // ========================================

    if (filePath.empty()) {

        OutputDebugStringA(
            "[TextureLoader] Empty file path.\n"
        );

        return {};
    }

    // ========================================
    // UTF-8からUTF-16へ変換
    // ========================================

    const std::wstring filePathW =
        ConvertToWideString(filePath);

    if (filePathW.empty()) {

        OutputDebugStringA(
            "[TextureLoader] Invalid file path.\n"
        );

        return {};
    }

    // ========================================
    // 画像ファイルの読み込み
    // ========================================

    DirectX::ScratchImage image{};

    HRESULT hr = DirectX::LoadFromWICFile(
        filePathW.c_str(),
        DirectX::WIC_FLAGS_FORCE_SRGB,
        nullptr,
        image
    );

    // 読み込みに失敗した場合
    if (FAILED(hr)) {

        OutputDebugStringW(
            L"[TextureLoader] Failed to load texture: "
        );

        OutputDebugStringW(filePathW.c_str());
        OutputDebugStringW(L"\n");

        return {};
    }

    // 画像データの有効性を確認する
    if (image.GetImages() == nullptr ||
        image.GetImageCount() == 0) {

        OutputDebugStringA(
            "[TextureLoader] Invalid image data.\n"
        );

        return {};
    }

    // ========================================
    // MipMapの生成
    // ========================================

    DirectX::ScratchImage mipImages{};

    hr = DirectX::GenerateMipMaps(
        image.GetImages(),
        image.GetImageCount(),
        image.GetMetadata(),
        DirectX::TEX_FILTER_SRGB,
        0,
        mipImages
    );

    // MipMapの生成に失敗した場合
    if (FAILED(hr)) {

        OutputDebugStringW(
            L"[TextureLoader] Failed to generate mipmaps: "
        );

        OutputDebugStringW(filePathW.c_str());
        OutputDebugStringW(L"\n");

        return {};
    }

    // ========================================
    // 読み込み結果を返す
    // ========================================

    return mipImages;
}

// ========================================
// テクスチャの一括読み込み
// ========================================

TextureLoadResult TextureLoader::Load(
    ID3D12Device* device,
    ID3D12GraphicsCommandList* commandList,
    const std::string& filePath
) {

    // ========================================
    // 引数の有効性確認
    // ========================================

    if (device == nullptr ||
        commandList == nullptr ||
        filePath.empty()) {

        OutputDebugStringA(
            "[TextureLoader] Invalid load arguments.\n"
        );

        return {};
    }

    // Direct CommandListのみ対応する
    if (commandList->GetType() !=
        D3D12_COMMAND_LIST_TYPE_DIRECT) {

        OutputDebugStringA(
            "[TextureLoader] Unsupported command list type.\n"
        );

        return {};
    }

    // ========================================
    // 読み込み結果
    // ========================================

    TextureLoadResult result{};

    // ========================================
    // 画像読み込み・MipMap生成
    // ========================================

    DirectX::ScratchImage mipImages =
        LoadTexture(filePath);

    // 画像の読み込み結果を確認する
    if (mipImages.GetImages() == nullptr ||
        mipImages.GetImageCount() == 0) {

        OutputDebugStringA(
            "[TextureLoader] Texture loading failed.\n"
        );

        return {};
    }

    // ========================================
    // メタデータの取得
    // ========================================

    result.metadata = mipImages.GetMetadata();

    // ========================================
    // GPUテクスチャリソースの生成
    // ========================================

    result.resource = CreateTextureResource(
        device,
        result.metadata
    );

    // リソース生成結果を確認する
    if (result.resource.Get() == nullptr) {

        OutputDebugStringA(
            "[TextureLoader] Texture resource creation failed.\n"
        );

        return {};
    }

    // ========================================
    // GPU転送命令の登録
    // ========================================

    result.uploadResource = UploadTextureData(
        device,
        result.resource.Get(),
        mipImages,
        commandList
    );

    // 転送用リソースの生成結果を確認する
    if (result.uploadResource.Get() == nullptr) {

        OutputDebugStringA(
            "[TextureLoader] Texture upload failed.\n"
        );

        return {};
    }

    // ========================================
    // 読み込み結果を返す
    // ========================================
    // GPU転送完了までresourceとuploadResourceを
    // 呼び出し側で保持する必要がある。

    return result;
}
