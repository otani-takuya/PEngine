#include "Object3d.h"
#include "../../Graphics/Model/ModelManager.h"
#include "../../Graphics/Texture/TextureManager.h"

bool Object3d::Initialize(
    ID3D12Device* device,
    const Object3dCommon& common,
    const ModelManager& modelManager,
    const TextureManager& textureManager,
    ModelHandle modelHandle
) {
    if (initialized_ || !device || !common.IsInitialized() ||
        !modelManager.IsInitialized() || !textureManager.IsInitialized() ||
        !modelManager.IsLoaded(modelHandle)) {
        return false;
    }
    if (!CreateResources(device)) { return false; }

    common_ = &common;
    modelManager_ = &modelManager;
    textureManager_ = &textureManager;
    modelHandle_ = modelHandle;
    material_.color = { 1.0f, 1.0f, 1.0f, 1.0f };
    material_.lightingType = static_cast<int32_t>(LightingType::kNone);
    material_.uvTransform = Matrix::MakeIdentity4x4();
    initialized_ = true;
    Update(Matrix::MakeIdentity4x4());
    return true;
}

bool Object3d::SetModel(ModelHandle modelHandle) noexcept {
    if (!initialized_ || !modelManager_) {
        return false;
    }
    const Model* model = modelManager_->GetModel(modelHandle);
    if (!model || !model->IsInitialized()) {
        return false;
    }

    // 参照先だけを変更する。頂点・テクスチャ・定数バッファは再生成しない。
    modelHandle_ = modelHandle;
    return true;
}

void Object3d::Draw(ID3D12GraphicsCommandList* commandList,
    D3D12_GPU_VIRTUAL_ADDRESS lightAddress) const noexcept {
    if (!initialized_ || !visible_ || !commandList || !lightAddress ||
        !common_->IsInitialized()) {
        return;
    }
    const Model* model = modelManager_->GetModel(modelHandle_);
    if (!model || !model->IsInitialized()) { return; }

    const auto layout = model->GetBufferLayout();
    const bool noUV = layout == Model::BufferLayout::kNoUV;
    common_->PreDraw(commandList, noUV ? Object3dCommon::PipelineType::kNoUV
        : Object3dCommon::PipelineType::kTextured);
    commandList->IASetIndexBuffer(nullptr);
    commandList->SetGraphicsRootConstantBufferView(0, materialResource_->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(1, matrixResource_->GetGPUVirtualAddress());
    // Suzanne専用RootSignatureではLightが2、通常描画では3。
    commandList->SetGraphicsRootConstantBufferView(noUV ? 2u : 3u, lightAddress);

    const auto& data = model->GetData();
    if (layout == Model::BufferLayout::kPerMesh) {
        for (const MeshData& mesh : data.meshes) {
            TextureHandle texture = data.material.texture;
            if (mesh.materialIndex < data.materials.size() &&
                IsValidTextureHandle(data.materials[mesh.materialIndex].texture)) {
                texture = data.materials[mesh.materialIndex].texture;
            }
            const auto srv = textureManager_->GetGPUHandle(texture);
            if (!srv.ptr || !mesh.vertexBufferView.BufferLocation || mesh.vertices.empty()) {
                continue;
            }
            commandList->SetGraphicsRootDescriptorTable(2, srv);
            commandList->IASetVertexBuffers(0, 1, &mesh.vertexBufferView);
            commandList->DrawInstanced(static_cast<UINT>(mesh.vertices.size()), 1, 0, 0);
        }
        return;
    }

    if (!noUV) {
        const auto srv = textureManager_->GetGPUHandle(data.material.texture);
        if (!srv.ptr) { return; }
        commandList->SetGraphicsRootDescriptorTable(2, srv);
    }
    const auto& view = model->GetVertexBufferView();
    if (!view.BufferLocation || !model->GetVertexCount()) { return; }
    commandList->IASetVertexBuffers(0, 1, &view);
    commandList->DrawInstanced(model->GetVertexCount(), 1, 0, 0);
}
