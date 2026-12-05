#pragma once

#include <d3d12.h>
#include <wrl.h>
#include <cstdint>

#include "../../Graphics/Common/GraphicsTypes.h"
#include "../../Graphics/Texture/TextureHandle.h"

// 前方宣言
class SpriteCommon;
class TextureManager;

// ========================================
// Spriteクラス
// ========================================
class Sprite {
public:

    Sprite() = default;
    ~Sprite() = default;

    // GPUリソースの意図しない共有を防止
    Sprite(const Sprite&) = delete;
    Sprite& operator=(const Sprite&) = delete;

    // ========================================
    // 基本処理
    // ========================================

    // 初期化
    bool Initialize(
        ID3D12Device* device,
        SpriteCommon* spriteCommon,
        D3D12_GPU_DESCRIPTOR_HANDLE textureHandle
    );

    // TextureManagerが保持するSRVと元画像サイズを使う。
    bool Initialize(
        ID3D12Device* device,
        SpriteCommon* spriteCommon,
        const TextureManager& textureManager,
        TextureHandle texture
    );

    // 更新
    void Update(
        float screenWidth,
        float screenHeight
    );

    // 描画
    void Draw(
        ID3D12GraphicsCommandList* commandList,
        D3D12_GPU_VIRTUAL_ADDRESS lightAddress
    ) const;

    // ========================================
    // Setter
    // ========================================

    // 座標
    void SetPosition(const Vector2& position) {
        position_ = position;
    }

    // サイズ
    void SetSize(const Vector2& size) {
        size_ = size;
    }

    // 回転
    void SetRotation(float rotation) {
        rotation_ = rotation;
    }

    // 色
    void SetColor(const Vector4& color) {
        color_ = color;
    }

    // アンカーポイント
    void SetAnchorPoint(const Vector2& anchorPoint) {
        anchorPoint_ = anchorPoint;
    }

    // UV移動
    void SetUVTranslate(const Vector2& translate) {
        uvTranslate_ = translate;
    }

    // UV拡大縮小
    void SetUVScale(const Vector2& scale) {
        uvScale_ = scale;
    }

    // UV回転
    void SetUVRotation(float rotation) {
        uvRotation_ = rotation;
    }

    // テクスチャ変更
    void SetTexture(
        D3D12_GPU_DESCRIPTOR_HANDLE textureHandle
    ) {
        textureHandle_ = textureHandle;
    }

    // テクスチャ全体のサイズ（ピクセル単位）
    void SetTextureSize(const Vector2& size) {
        textureSize_ = size;
    }

    // テクスチャの矩形切り出し
    void SetTextureRect(
        const Vector2& leftTop,
        const Vector2& size
    ) {
        textureLeftTop_ = leftTop;
        textureRectSize_ = size;
        useTextureRect_ = true;
    }

    // 矩形切り出しの解除
    void ResetTextureRect() {
        useTextureRect_ = false;
    }

    // 表示・非表示
    void SetVisible(bool visible) {
        isVisible_ = visible;
    }

    // ========================================
    // Getter
    // ========================================

    const Vector2& GetPosition() const {
        return position_;
    }

    const Vector2& GetSize() const {
        return size_;
    }

    float GetRotation() const {
        return rotation_;
    }

    const Vector4& GetColor() const {
        return color_;
    }

    const Vector2& GetAnchorPoint() const {
        return anchorPoint_;
    }

    const Vector2& GetUVTranslate() const {
        return uvTranslate_;
    }

    const Vector2& GetUVScale() const {
        return uvScale_;
    }

    float GetUVRotation() const {
        return uvRotation_;
    }

    bool IsVisible() const {
        return isVisible_;
    }

    // ========================================
    // テクスチャ関連のGetter
    // ========================================

    // 元のテクスチャサイズを取得
    const Vector2& GetTextureSize() const {
        return textureSize_;
    }

    // 切り抜き開始座標を取得
    const Vector2& GetTextureLeftTop() const {
        return textureLeftTop_;
    }

    // 切り抜きサイズを取得
    const Vector2& GetTextureRectSize() const {
        return textureRectSize_;
    }

    // 切り抜きが有効か取得
    bool IsTextureRectEnabled() const {
        return useTextureRect_;
    }


private:

    // ========================================
    // GPUリソース生成
    // ========================================

    bool CreateVertexResource(ID3D12Device* device);
    bool CreateIndexResource(ID3D12Device* device);
    bool CreateMaterialResource(ID3D12Device* device);
    bool CreateTransformationResource(ID3D12Device* device);

    // ========================================
    // 更新処理
    // ========================================

    void UpdateVertices();
    void UpdateMaterial();

    void UpdateTransformation(
        float screenWidth,
        float screenHeight
    );

private:

    // ========================================
    // 共通描画設定
    // ========================================

    // 共通描画設定への参照（非所有）
    // SpriteCommonはSpriteより長く生存する必要がある
    SpriteCommon* spriteCommon_ = nullptr;

    // ========================================
    // GPUリソース
    // ========================================

    Microsoft::WRL::ComPtr<ID3D12Resource>
        vertexResource_;

    Microsoft::WRL::ComPtr<ID3D12Resource>
        indexResource_;

    Microsoft::WRL::ComPtr<ID3D12Resource>
        materialResource_;

    Microsoft::WRL::ComPtr<ID3D12Resource>
        transformationResource_;

    // ========================================
    // BufferView
    // ========================================

    D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};
    D3D12_INDEX_BUFFER_VIEW indexBufferView_{};

    // ========================================
    // マッピング済みデータ
    // ========================================

    VertexData* vertexData_ = nullptr;
    uint32_t* indexData_ = nullptr;
    Material* materialData_ = nullptr;
    TransformationMatrix* transformationData_ = nullptr;

    // ========================================
    // Spriteの基本情報
    // ========================================

    Vector2 position_ = { 0.0f, 0.0f };
    Vector2 size_ = { 640.0f, 360.0f };

    float rotation_ = 0.0f;

    Vector4 color_ = {
        1.0f, 1.0f, 1.0f, 1.0f
    };

    Vector2 anchorPoint_ = {
        0.0f, 0.0f
    };

    // ========================================
    // UV Transform
    // ========================================

    Vector2 uvTranslate_ = { 0.0f, 0.0f };
    Vector2 uvScale_ = { 1.0f, 1.0f };

    float uvRotation_ = 0.0f;

    // ========================================
    // テクスチャ情報
    // ========================================

    D3D12_GPU_DESCRIPTOR_HANDLE textureHandle_{};

    Vector2 textureSize_ = { 0.0f, 0.0f };
    Vector2 textureLeftTop_ = { 0.0f, 0.0f };
    Vector2 textureRectSize_ = { 0.0f, 0.0f };

    bool useTextureRect_ = false;

    // ========================================
    // 管理フラグ
    // ========================================

    bool isVisible_ = true;
    bool isInitialized_ = false;

    // ========================================
    // 頂点数・インデックス数
    // ========================================

    static constexpr uint32_t kVertexCount = 4;
    static constexpr uint32_t kIndexCount = 6;
};
