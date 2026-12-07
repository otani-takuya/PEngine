#pragma once

#include "Object3dCommon.h"
#include "../../Graphics/Model/ModelHandle.h"
#include "../../Graphics/Common/GraphicsTypes.h"
#include "../../Math/Transform.h"
#include <wrl.h>

class ModelManager;
class TextureManager;

// 個別のTransform・Material・行列を持つ描画オブジェクト。
// モデル・テクスチャはManagerから借り、重複ロードしない。
// ManagerとCommonはObject3dより長く生存させること。
// CBVの更新・解放前に、前回のGPU描画を完了させること。
class Object3d {
public:
    Object3d() = default;
    ~Object3d() = default;
    Object3d(const Object3d&) = delete;
    Object3d& operator=(const Object3d&) = delete;

    [[nodiscard]] bool Initialize(
        ID3D12Device* device,
        const Object3dCommon& common,
        const ModelManager& modelManager,
        const TextureManager& textureManager,
        ModelHandle modelHandle
    );

    void Update(const Matrix4x4& viewProjectionMatrix) noexcept;
    // DescriptorHeap・Viewport・Scissor・RenderTargetは呼び出し側で設定。
    void Draw(ID3D12GraphicsCommandList* commandList,
        D3D12_GPU_VIRTUAL_ADDRESS lightAddress) const noexcept;

    // 読み込み済みモデルのみ参照先を変更する。失敗時は旧モデルを維持。
    // Transform・Material・CBVは変更しない。ファイルI/Oも行わない。
    [[nodiscard]] bool SetModel(ModelHandle modelHandle) noexcept;

    void SetTransform(const Transform& transform) noexcept { transform_ = transform; }
    void SetTranslate(const Vector3& value) noexcept { transform_.translate = value; }
    void SetRotate(const Vector3& value) noexcept { transform_.rotate = value; }
    void SetScale(const Vector3& value) noexcept { transform_.scale = value; }
    void SetMaterial(const Material& material) noexcept { material_ = material; }
    void SetVisible(bool visible) noexcept { visible_ = visible; }

    [[nodiscard]] Transform& GetTransform() noexcept { return transform_; }
    [[nodiscard]] const Transform& GetTransform() const noexcept { return transform_; }
    [[nodiscard]] const Matrix4x4& GetWorldMatrix() const noexcept { return matrices_.World; }
    [[nodiscard]] const Matrix4x4& GetWVPMatrix() const noexcept { return matrices_.WVP; }
    [[nodiscard]] ModelHandle GetModelHandle() const noexcept { return modelHandle_; }
    [[nodiscard]] bool IsInitialized() const noexcept { return initialized_; }
    [[nodiscard]] bool IsVisible() const noexcept { return visible_; }

private:
    [[nodiscard]] bool CreateResources(ID3D12Device* device);

    const Object3dCommon* common_ = nullptr;
    const ModelManager* modelManager_ = nullptr;
    const TextureManager* textureManager_ = nullptr;
    ModelHandle modelHandle_ = kInvalidModelHandle;

    Transform transform_{ {1.0f, 1.0f, 1.0f}, {}, {} };
    Material material_{};
    TransformationMatrix matrices_{};
    Microsoft::WRL::ComPtr<ID3D12Resource> materialResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> matrixResource_;
    Material* mappedMaterial_ = nullptr;
    TransformationMatrix* mappedMatrices_ = nullptr;
    bool initialized_ = false;
    bool visible_ = true;
};
