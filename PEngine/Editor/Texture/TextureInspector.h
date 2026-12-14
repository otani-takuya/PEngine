#pragma once

#ifdef USE_IMGUI

#include "Engine/Graphics/Texture/TextureHandle.h"
#include <cstdint>
#include <span>

class TextureManager;
class SrvManager;
struct ID3D12DescriptorHeap;

// ========================================
// テクスチャの確認用エディター
// ========================================
// TextureManagerが所有する画像・SRVを参照するだけで、
// GPUリソースの生成・解放・再ロードは行わない。
class TextureInspector {
public:
    // ImGui::NewFrame()からImGui::Render()の間に呼び出す。
    // startupTextures: 起動時に登録したハンドル一覧（重複可）。
    // imguiHeap: ImGui_ImplDX12_Initへ渡したものと同じヒープ。
    void Draw(
        const TextureManager& textures,
        const SrvManager& srvs,
        std::span<const TextureHandle> startupTextures,
        ID3D12DescriptorHeap* imguiHeap,
        uint32_t imguiSrvIndex,
        uint32_t particleSrvIndex
    );

private:
    // 選択状態だけを保持する。リソースの所有権は持たない。
    TextureHandle selected_ = kInvalidTextureHandle;
};

#endif // USE_IMGUI
