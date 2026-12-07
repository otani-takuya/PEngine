#pragma once

#include <cstdint>

// ModelManager内のモデル識別ID。0は無効値。
// ハンドルは発行元のModelManagerの管理期間内でのみ有効。
using ModelHandle = uint32_t;
inline constexpr ModelHandle kInvalidModelHandle = 0;

[[nodiscard]] inline constexpr bool IsValidModelHandle(ModelHandle handle) noexcept {
    return handle != kInvalidModelHandle;
}
