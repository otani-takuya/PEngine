#include "TextureInspector.h"

#ifdef USE_IMGUI

#include "Engine/Debug/ImGui/ImGuiManager.h"
#include "Engine/Graphics/Descriptor/SrvManager.h"
#include "Engine/Graphics/Texture/TextureManager.h"
#include "externals/imgui/imgui.h"

#include <algorithm>
#include <vector>

namespace {

    // UTF-8のパスから表示用のファイル名を取得する。
    const char* GetFileName(const std::string& path) noexcept {
        const auto pos = path.find_last_of("/\\");
        return pos == std::string::npos ? path.c_str() : path.c_str() + pos + 1;
    }

    // ImGuiが使用するヒープ内の正しいSRVであるかを確認する。
    // 実際の共有先とCPU/GPUハンドルを照合し、他の所有者との衝突も検査する。
    bool IsSharedTextureSrv(
        const TextureData& texture,
        const SrvManager& srvs,
        const ImGuiManager& imgui,
        uint32_t particleSrvIndex
    ) noexcept {
        const uint32_t index = texture.srvIndex;
        return texture.IsValid() && srvs.IsInitialized() &&
            imgui.IsUsingSrvManager(srvs) && srvs.GetDescriptorHeap() &&
            !imgui.OwnsSrv(index) && index != particleSrvIndex &&
            srvs.IsAllocated(index) &&
            srvs.GetCPUHandle(index).ptr == texture.srvHandleCPU.ptr &&
            srvs.GetGPUHandle(index).ptr == texture.srvHandleGPU.ptr;
    }

} // namespace

void TextureInspector::Draw(
    const TextureManager& textures,
    const SrvManager& srvs,
    std::span<const TextureHandle> startupTextures,
    const ImGuiManager& imgui,
    uint32_t particleSrvIndex
) {
    ImGui::SetNextWindowSize(ImVec2(420.0f, 500.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Texture Inspector")) {
        ImGui::Text("Cached textures: %zu", textures.GetTextureCount());
        ImGui::Text("SRV Heap Capacity: %u", srvs.GetCapacity());
        ImGui::Text("SRV Used / Reserved: %u", srvs.GetUsedCount());
        ImGui::Text("SRV Free: %u", srvs.GetAvailableCount());
        ImGui::TextUnformatted("ImGui SRV Allocation: Dynamic");
        ImGui::Text("ImGui Allocated SRVs: %u", imgui.GetAllocatedSrvCount());
        ImGui::Text("Particle SRV Index: %u", particleSrvIndex);
        ImGui::Text("New texture loading: %s",
            textures.IsLoadingEnabled() ? "ENABLED" : "LOCKED");

        // 起動時のハンドルから、実際に登録済みの画像だけを列挙する。
        // 複数のモデルが同じ画像を参照している場合も1件として表示する。
        std::vector<const TextureData*> entries;
        entries.reserve(startupTextures.size());
        for (const TextureHandle handle : startupTextures) {
            const TextureData* data = textures.GetTextureData(handle);
            if (data && data->IsValid() &&
                std::find(entries.begin(), entries.end(), data) == entries.end()) {
                entries.push_back(data);
            }
        }
        ImGui::SeparatorText("Texture Preview");
        ImGui::Text("Selectable textures: %zu", entries.size());

        const auto selected = std::find_if(entries.begin(), entries.end(),
            [this](const TextureData* data) { return data->handle == selected_; });
        const TextureData* current = selected != entries.end() ? *selected :
            (entries.empty() ? nullptr : entries.front());
        selected_ = current ? current->handle : kInvalidTextureHandle;

        if (!current) {
            ImGui::TextUnformatted("No registered textures.");
        }
        else {
            if (ImGui::BeginCombo("Texture", GetFileName(current->filePath))) {
                for (const TextureData* data : entries) {
                    // ファイル名が同じでも、異なるハンドルは個別に選択できる。
                    ImGui::PushID(static_cast<int>(data->handle));
                    const bool active = data->handle == selected_;
                    if (ImGui::Selectable(GetFileName(data->filePath), active)) {
                        selected_ = data->handle;
                        current = data;
                    }
                    if (active) {
                        ImGui::SetItemDefaultFocus();
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }

            ImGui::Text("TextureHandle: %u", selected_);
            ImGui::Text("SRV Index: %u", current->srvIndex);
            ImGui::Text("Size: %zu x %zu", current->GetWidth(), current->GetHeight());
            ImGui::Text("Mip levels: %zu", current->GetMipLevels());
            ImGui::Text("DXGI_FORMAT: %d", static_cast<int>(current->GetFormat()));
            ImGui::TextWrapped("Path: %s", current->filePath.c_str());

            // TextureManagerから既存のGPUハンドルを取得する。
            const auto gpuHandle = textures.GetGPUHandle(selected_);
            const bool shared = IsSharedTextureSrv(*current, srvs, imgui, particleSrvIndex) &&
                gpuHandle.ptr != 0 && gpuHandle.ptr == current->srvHandleGPU.ptr;
            ImGui::Text("GPU SRV: 0x%llX", static_cast<unsigned long long>(gpuHandle.ptr));
            ImGui::TextColored(shared ? ImVec4(0.3f, 0.9f, 0.5f, 1.0f) :
                ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                "Shared SRV Heap: %s", shared ? "YES" : "NO");

            // 不正なディスクリプタでは画像描画を行わない。
            if (shared) {
                // 元画像の縦横比を維持し、プレビューを最大320x260に収める。
                const float width = static_cast<float>(current->GetWidth());
                const float height = static_cast<float>(current->GetHeight());
                const float maxWidth = (std::max)(1.0f,
                    (std::min)(320.0f, ImGui::GetContentRegionAvail().x));
                const float scale = (std::min)(1.0f,
                    (std::min)(maxWidth / width, 260.0f / height));

                // 最新版では既存GPUハンドルをImTextureRefで参照する。
                // 新規SRVの作成・コピー・画像ロードは不要。
                const ImTextureRef textureRef(static_cast<ImTextureID>(gpuHandle.ptr));
                ImGui::Image(textureRef,
                    ImVec2(width * scale, height * scale));
            }
            else {
                ImGui::TextUnformatted("Preview unavailable: invalid or unshared SRV.");
            }
        }
    }
    // Beginがfalse（折りたたみ等）の場合にもEndが必要。
    ImGui::End();
}

#endif // USE_IMGUI
