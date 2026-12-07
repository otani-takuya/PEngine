#include "ModelManager.h"
#include "ModelLoader.h"

#include <exception>
#include <limits>
#include <system_error>
#include <utility>

bool ModelManager::Initialize(ID3D12Device* device) noexcept {
    if (!device || IsInitialized()) {
        return false;
    }
    device_ = device;
    isLoadingEnabled_ = true;
    return true;
}

void ModelManager::Finalize() noexcept {
    // GPUがモデルを使用していないことは呼び出し側が保証する。
    modelCache_.clear();
    models_.clear();
    device_ = nullptr;
    isLoadingEnabled_ = false;
}

std::filesystem::path ModelManager::NormalizeFilePath(const std::string& filePath) {
    if (filePath.empty() || filePath.find('\0') != std::string::npos) {
        return {};
    }
    // 相対パス・絶対パス・./・../の表記差を吸収する。
    std::error_code ec;
    auto path = std::filesystem::absolute(std::filesystem::path(filePath), ec);
    if (ec) {
        return {};
    }
    return path.lexically_normal();
}

ModelHandle ModelManager::Load(const std::string& filePath, Model::BufferLayout layout) {
    if (!IsInitialized()) {
        return kInvalidModelHandle;
    }
    try {
        const auto key = NormalizeFilePath(filePath);
        if (key.empty()) {
            return kInvalidModelHandle;
        }

        // ファイルI/O・頂点バッファ生成より先にキャッシュを検索する。
        const auto cached = modelCache_.find(key);
        if (cached != modelCache_.end()) {
            const Model* model = GetModel(cached->second);
            return model && model->GetBufferLayout() == layout
                ? cached->second : kInvalidModelHandle;
        }

        if (!isLoadingEnabled_ ||
            models_.size() >= (std::numeric_limits<ModelHandle>::max)()) {
            return kInvalidModelHandle;
        }

        // 存在しないOBJは既存Loaderのassertに到達する前に拒否する。
        std::error_code ec;
        if (!std::filesystem::is_regular_file(key, ec) || ec) {
            return kInvalidModelHandle;
        }

        // Loaderへは既存のパス形式を渡し、MTL/画像の相対パスを維持する。
        const auto path = std::filesystem::path(filePath).lexically_normal();
        const std::string directory = path.has_parent_path()
            ? path.parent_path().generic_string() : ".";
        const std::string filename = path.filename().generic_string();
        auto model = std::make_unique<Model>();
        bool initialized = false;
        if (layout == Model::BufferLayout::kNoUV) {
            initialized = model->InitializeNoUV(device_,
                ModelLoader::LoadObjectFileNoUV(directory, filename));
        }
        else if (layout == Model::BufferLayout::kFlat ||
            layout == Model::BufferLayout::kPerMesh) {
            initialized = model->Initialize(device_,
                ModelLoader::LoadObjectFile(directory, filename), layout);
        }
        if (!initialized) {
            return kInvalidModelHandle;
        }

        // 0を無効値とし、登録順に1から発行する。
        const auto handle = static_cast<ModelHandle>(models_.size() + 1);
        models_.push_back(std::move(model));
        try {
            const auto result = modelCache_.emplace(key, handle);
            if (!result.second) {
                models_.pop_back();
                return kInvalidModelHandle;
            }
        }
        catch (...) {
            models_.pop_back();
            throw;
        }
        return handle;
    }
    catch (const std::exception&) {
        // ファイルパス変換・メモリ確保等の例外時も未登録として扱う。
        return kInvalidModelHandle;
    }
}

ModelHandle ModelManager::Find(const std::string& filePath) const {
    if (!IsInitialized()) {
        return kInvalidModelHandle;
    }
    try {
        const auto key = NormalizeFilePath(filePath);
        const auto found = modelCache_.find(key);
        return found == modelCache_.end() ? kInvalidModelHandle : found->second;
    }
    catch (const std::exception&) {
        return kInvalidModelHandle;
    }
}

bool ModelManager::IsLoaded(ModelHandle handle) const noexcept {
    return GetModel(handle) != nullptr;
}

Model* ModelManager::GetModel(ModelHandle handle) noexcept {
    if (!IsValidModelHandle(handle) || handle > models_.size()) {
        return nullptr;
    }
    return models_[static_cast<size_t>(handle) - 1].get();
}

const Model* ModelManager::GetModel(ModelHandle handle) const noexcept {
    if (!IsValidModelHandle(handle) || handle > models_.size()) {
        return nullptr;
    }
    return models_[static_cast<size_t>(handle) - 1].get();
}
