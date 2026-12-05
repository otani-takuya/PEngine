#include "Sprite.h"
#include "SpriteCommon.h"
#include "../../Graphics/Texture/TextureManager.h"

#include <cassert>

// ========================================
// Spriteの初期化
// ========================================
bool Sprite::Initialize(
    ID3D12Device* device,
    SpriteCommon* spriteCommon,
    D3D12_GPU_DESCRIPTOR_HANDLE textureHandle
) {
    // ========================================
    // 二重初期化の防止
    // ========================================
    if (isInitialized_) {
        return false;
    }

    // ========================================
    // 引数チェック
    // ========================================
    assert(device != nullptr);
    assert(spriteCommon != nullptr);
    assert(textureHandle.ptr != 0);

    if (!device ||
        !spriteCommon ||
        textureHandle.ptr == 0) {
        return false;
    }

    // ========================================
    // 共通描画情報の保存
    // ========================================
    spriteCommon_ = spriteCommon;
    textureHandle_ = textureHandle;

    // ========================================
    // VertexResourceの生成
    // ========================================
    if (!CreateVertexResource(device)) {
        return false;
    }

    // ========================================
    // IndexResourceの生成
    // ========================================
    if (!CreateIndexResource(device)) {
        return false;
    }

    // ========================================
    // MaterialResourceの生成
    // ========================================
    if (!CreateMaterialResource(device)) {
        return false;
    }

    // ========================================
    // TransformationResourceの生成
    // ========================================
    if (!CreateTransformationResource(device)) {
        return false;
    }

    // ========================================
    // 初期化完了
    // ========================================
    isInitialized_ = true;

    return true;
}

bool Sprite::Initialize(
    ID3D12Device* device,
    SpriteCommon* spriteCommon,
    const TextureManager& textureManager,
    TextureHandle texture
) {
    const TextureData* data = textureManager.GetTextureData(texture);
    if (!data || !Initialize(device, spriteCommon, data->srvHandleGPU)) {
        return false;
    }

    SetTextureSize({
        static_cast<float>(data->GetWidth()),
        static_cast<float>(data->GetHeight())
        });
    return true;
}

// ========================================
// Spriteの更新
// ========================================
void Sprite::Update(
    float screenWidth,
    float screenHeight
) {
    // 初期化されていない場合は更新しない
    if (!isInitialized_) {
        return;
    }

    // 画面サイズの確認
    if (screenWidth <= 0.0f ||
        screenHeight <= 0.0f) {
        return;
    }

    // 頂点座標・UV座標の更新
    UpdateVertices();

    // Materialの更新
    UpdateMaterial();

    // Transformationの更新
    UpdateTransformation(
        screenWidth,
        screenHeight
    );
}

// ========================================
// Spriteの描画
// ========================================
void Sprite::Draw(
    ID3D12GraphicsCommandList* commandList,
    D3D12_GPU_VIRTUAL_ADDRESS lightAddress
) const {
    // 初期化・表示状態の確認
    if (!isInitialized_ || !isVisible_) {
        return;
    }

    // 引数・共通描画情報の確認
    assert(commandList != nullptr);
    assert(spriteCommon_ != nullptr);
    assert(textureHandle_.ptr != 0);
    assert(lightAddress != 0);

    if (!commandList ||
        !spriteCommon_ ||
        textureHandle_.ptr == 0 ||
        lightAddress == 0) {
        return;
    }

    // 共通描画設定
    spriteCommon_->PreDraw(commandList);

    // VertexBufferの設定
    commandList->IASetVertexBuffers(
        0,
        1,
        &vertexBufferView_
    );

    // IndexBufferの設定
    commandList->IASetIndexBuffer(
        &indexBufferView_
    );

    // Materialの設定
    commandList->SetGraphicsRootConstantBufferView(
        0,
        materialResource_->GetGPUVirtualAddress()
    );

    // Transformationの設定
    commandList->SetGraphicsRootConstantBufferView(
        1,
        transformationResource_->GetGPUVirtualAddress()
    );

    // Textureの設定
    commandList->SetGraphicsRootDescriptorTable(
        2,
        textureHandle_
    );

    // DirectionalLightの設定
    commandList->SetGraphicsRootConstantBufferView(
        3,
        lightAddress
    );

    // Spriteの描画
    commandList->DrawIndexedInstanced(
        kIndexCount,
        1,
        0,
        0,
        0
    );
}
