#include "Model.h"
#include "../Resource/BufferFactory.h"

#include <cstring>
#include <limits>
#include <utility>

namespace {

    // 頂点形式に依存せず、頂点バッファを生成してデータをコピーする。
    // UPLOAD Heapを使用するため、転送コマンドの登録は不要。
    template<class Vertex>
    bool CreateVertexBuffer(
        ID3D12Device* device,
        const std::vector<Vertex>& vertices,
        Microsoft::WRL::ComPtr<ID3D12Resource>& resource,
        D3D12_VERTEX_BUFFER_VIEW& view
    ) {
        if (!device || vertices.empty() ||
            vertices.size() > (std::numeric_limits<UINT>::max)() / sizeof(Vertex)) {
            return false;
        }

        const size_t sizeInBytes = vertices.size() * sizeof(Vertex);
        auto buffer = BufferFactory::CreateBufferResource(device, sizeInBytes);
        if (!buffer) {
            return false;
        }

        void* mapped = nullptr;
        // CPUからの読み取りは行わない。
        const D3D12_RANGE readRange{ 0, 0 };
        const HRESULT hr = buffer->Map(0, &readRange, &mapped);
        if (FAILED(hr) || !mapped) {
            return false;
        }
        std::memcpy(mapped, vertices.data(), sizeInBytes);
        const D3D12_RANGE writtenRange{ 0, sizeInBytes };
        buffer->Unmap(0, &writtenRange);

        view.BufferLocation = buffer->GetGPUVirtualAddress();
        view.SizeInBytes = static_cast<UINT>(sizeInBytes);
        view.StrideInBytes = static_cast<UINT>(sizeof(Vertex));
        resource = std::move(buffer);
        return true;
    }

} // namespace

bool Model::Initialize(
    ID3D12Device* device,
    ModelData data,
    BufferLayout layout
) {
    if (isInitialized_ || !device || data.vertices.empty() ||
        data.vertices.size() > (std::numeric_limits<UINT>::max)()) {
        return false;
    }

    // 失敗時に半端な状態を残さないよう、ローカルで生成する。
    Microsoft::WRL::ComPtr<ID3D12Resource> flatResource;
    D3D12_VERTEX_BUFFER_VIEW flatView{};

    if (layout == BufferLayout::kFlat) {
        if (!CreateVertexBuffer(device, data.vertices, flatResource, flatView)) {
            return false;
        }
        // Flat描画ではメッシュ別GPUバッファを持たない。
        for (auto& mesh : data.meshes) {
            mesh.vertexResource.Reset();
            mesh.vertexBufferView = {};
        }
    }
    else if (layout == BufferLayout::kPerMesh) {
        if (data.meshes.empty()) {
            return false;
        }
        // MultiMesh / MultiMaterialは従来通りメッシュごとに生成する。
        for (auto& mesh : data.meshes) {
            if ((!data.materials.empty() && mesh.materialIndex >= data.materials.size()) ||
                !CreateVertexBuffer(device, mesh.vertices,
                    mesh.vertexResource, mesh.vertexBufferView)) {
                return false;
            }
        }
    }
    else {
        // kNoUVはInitializeNoUVを使用する。
        return false;
    }

    vertexCount_ = static_cast<UINT>(data.vertices.size());
    data_ = std::move(data);
    vertexResource_ = std::move(flatResource);
    vertexBufferView_ = flatView;
    layout_ = layout;
    isInitialized_ = true;
    return true;
}

bool Model::InitializeNoUV(
    ID3D12Device* device,
    const std::vector<VertexDataNoUV>& vertices
) {
    if (isInitialized_) {
        return false;
    }
    if (!CreateVertexBuffer(device, vertices, vertexResource_, vertexBufferView_)) {
        return false;
    }
    vertexCount_ = static_cast<UINT>(vertices.size());
    layout_ = BufferLayout::kNoUV;
    isInitialized_ = true;
    return true;
}

bool Model::SetDefaultTexture(TextureHandle texture) noexcept {
    if (!isInitialized_ || layout_ == BufferLayout::kNoUV ||
        !IsValidTextureHandle(texture)) {
        return false;
    }
    data_.material.texture = texture;
    if (!data_.materials.empty()) {
        data_.materials.front().texture = texture;
    }
    return true;
}

bool Model::SetMaterialTexture(size_t materialIndex, TextureHandle texture) noexcept {
    if (!isInitialized_ || materialIndex >= data_.materials.size() ||
        !IsValidTextureHandle(texture)) {
        return false;
    }
    data_.materials[materialIndex].texture = texture;
    if (materialIndex == 0) {
        data_.material.texture = texture;
    }
    return true;
}
