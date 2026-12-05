
#pragma once

#include <cstdint>

// ========================================
// テクスチャ識別ハンドル
// ========================================

// TextureManagerが管理するテクスチャの識別ID。
// DirectX12のSRV IndexやGPUアドレスとは独立して管理する。
using TextureHandle = uint32_t;

// ========================================
// 無効なテクスチャハンドル
// ========================================

// 未設定・読み込み失敗時に使用する。
inline constexpr TextureHandle kInvalidTextureHandle = 0;

// ========================================
// ハンドルの基本有効性判定
// ========================================

// 無効値ではないことを確認する。
// 実際に登録されているかどうかは
// TextureManager側で判定する。
[[nodiscard]]
inline constexpr bool IsValidTextureHandle(
    TextureHandle handle) noexcept {

    return handle != kInvalidTextureHandle;
}
