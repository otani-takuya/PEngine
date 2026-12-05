#include "TextureManager.h"
#include "TextureLoader.h"
#include "../Descriptor/SrvManager.h"

#include <filesystem>
#include <utility>

bool TextureManager::Initialize(
    ID3D12Device* device,
    ID3D12GraphicsCommandList* commandList,
    SrvManager* srvManager
) {
    if (isInitialized_ || !device || !commandList ||
        commandList->GetType() != D3D12_COMMAND_LIST_TYPE_DIRECT ||
        !srvManager || !srvManager->IsInitialized()) {
        return false;
    }

    device_ = device;
    commandList_ = commandList;
    srvManager_ = srvManager;
    isInitialized_ = true;
    isLoadingEnabled_ = true;
    return true;
}

void TextureManager::Finalize() {
    ReleaseUploadResources();
    for (const auto& entry : textures_) {
        srvManager_->Free(entry.second.srvIndex);
    }
    textures_.clear();
    textureCache_.clear();
    commandList_.Reset();
    device_.Reset();
    srvManager_ = nullptr;
    isInitialized_ = false;
}

TextureHandle TextureManager::Load(const std::string& filePath) {
    if (!isInitialized_) {
        return kInvalidTextureHandle;
    }
    const std::string key = NormalizeFilePath(filePath);
    if (key.empty()) {
        return kInvalidTextureHandle;
    }

    const auto cached = textureCache_.find(key);
    if (cached != textureCache_.end()) {
        return cached->second;
    }
    if (!isLoadingEnabled_ || !srvManager_->CanAllocate() ||
        !IsValidTextureHandle(nextHandle_)) {
        return kInvalidTextureHandle;
    }

    // 失敗時もコマンドを積んだGPUリソースはFence完了まで保持する。
    auto& pending = uploadResources_.emplace_back();
    TextureLoadResult loaded = TextureLoader::Load(device_.Get(), commandList_.Get(), key);
    if (!loaded.IsValid()) {
        uploadResources_.pop_back();
        return kInvalidTextureHandle;
    }
    pending.texture = loaded.resource;
    pending.upload = std::move(loaded.uploadResource);

    const uint32_t srvIndex = srvManager_->Allocate();
    if (srvIndex == SrvManager::kInvalidSrvIndex) {
        return kInvalidTextureHandle;
    }

    TextureData data{};
    data.handle = nextHandle_;
    data.srvIndex = srvIndex;
    data.srvHandleCPU = srvManager_->GetCPUHandle(srvIndex);
    data.srvHandleGPU = srvManager_->GetGPUHandle(srvIndex);
    data.metadata = loaded.metadata;
    data.resource = std::move(loaded.resource);
    if (!data.IsValid() ||
        !srvManager_->CreateSRVForTexture2D(
            srvIndex, data.resource.Get(), data.GetFormat(),
            static_cast<uint32_t>(data.GetMipLevels()))) {
        srvManager_->Free(srvIndex);
        return kInvalidTextureHandle;
    }

    const TextureHandle handle = nextHandle_;
    try {
        data.filePath = key;
        textures_.emplace(handle, std::move(data));
        textureCache_.emplace(key, handle);
    }
    catch (...) {
        textures_.erase(handle);
        srvManager_->Free(srvIndex);
        throw;
    }
    return GenerateHandle();
}

TextureHandle TextureManager::Find(const std::string& filePath) const {
    if (!isInitialized_) {
        return kInvalidTextureHandle;
    }

    const auto found = textureCache_.find(NormalizeFilePath(filePath));
    return found == textureCache_.end() ? kInvalidTextureHandle : found->second;
}

bool TextureManager::IsLoaded(TextureHandle handle) const noexcept {
    return GetTextureData(handle) != nullptr;
}

const TextureData* TextureManager::GetTextureData(TextureHandle handle) const noexcept {
    const auto found = textures_.find(handle);
    return found == textures_.end() ? nullptr : &found->second;
}

ID3D12Resource* TextureManager::GetResource(TextureHandle handle) const noexcept {
    const TextureData* data = GetTextureData(handle);
    return data ? data->resource.Get() : nullptr;
}

const DirectX::TexMetadata* TextureManager::GetMetadata(TextureHandle handle) const noexcept {
    const TextureData* data = GetTextureData(handle);
    return data ? &data->metadata : nullptr;
}

size_t TextureManager::GetWidth(TextureHandle handle) const noexcept {
    const TextureData* data = GetTextureData(handle);
    return data ? data->GetWidth() : 0;
}

size_t TextureManager::GetHeight(TextureHandle handle) const noexcept {
    const TextureData* data = GetTextureData(handle);
    return data ? data->GetHeight() : 0;
}

size_t TextureManager::GetMipLevels(TextureHandle handle) const noexcept {
    const TextureData* data = GetTextureData(handle);
    return data ? data->GetMipLevels() : 0;
}

DXGI_FORMAT TextureManager::GetFormat(TextureHandle handle) const noexcept {
    const TextureData* data = GetTextureData(handle);
    return data ? data->GetFormat() : DXGI_FORMAT_UNKNOWN;
}

uint32_t TextureManager::GetSrvIndex(TextureHandle handle) const noexcept {
    const TextureData* data = GetTextureData(handle);
    return data ? data->srvIndex : TextureData::kInvalidSrvIndex;
}

D3D12_CPU_DESCRIPTOR_HANDLE TextureManager::GetCPUHandle(TextureHandle handle) const noexcept {
    const TextureData* data = GetTextureData(handle);
    return data ? data->srvHandleCPU : D3D12_CPU_DESCRIPTOR_HANDLE{};
}

D3D12_GPU_DESCRIPTOR_HANDLE TextureManager::GetGPUHandle(TextureHandle handle) const noexcept {
    const TextureData* data = GetTextureData(handle);
    return data ? data->srvHandleGPU : D3D12_GPU_DESCRIPTOR_HANDLE{};
}

void TextureManager::ReleaseUploadResources() {
    uploadResources_.clear();
    isLoadingEnabled_ = false;
}

std::string TextureManager::NormalizeFilePath(const std::string& filePath) {
    if (filePath.empty() || filePath.find('\0') != std::string::npos) {
        return {};
    }

    try {
        // WindowsでもUTF-8のパスを維持し、相対表記や ./ を同じキーにする。
        const std::u8string utf8(
            reinterpret_cast<const char8_t*>(filePath.data()), filePath.size());
        const std::filesystem::path path(utf8);
        std::error_code error;
        const auto absolute = std::filesystem::absolute(path, error);
        if (error) {
            return {};
        }
        const auto canonical = std::filesystem::weakly_canonical(absolute, error);
        const auto normalized = (error ? absolute.lexically_normal() : canonical).generic_u8string();
        return std::string(reinterpret_cast<const char*>(normalized.data()), normalized.size());
    }
    catch (const std::filesystem::filesystem_error&) {
        return {};
    }
}

TextureHandle TextureManager::GenerateHandle() noexcept {
    return nextHandle_++;
}
