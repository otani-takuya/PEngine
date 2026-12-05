#include "Sprite.h"
#include "../../Math/Matrix.h"

#include <cassert>

// ========================================
// 頂点座標・UV座標の更新
// ========================================
void Sprite::UpdateVertices() {

    assert(vertexData_ != nullptr);

    if (!vertexData_) {
        return;
    }

    // アンカーポイントを考慮した座標計算
    const float left =
        -anchorPoint_.x * size_.x;

    const float right =
        (1.0f - anchorPoint_.x) * size_.x;

    const float top =
        -anchorPoint_.y * size_.y;

    const float bottom =
        (1.0f - anchorPoint_.y) * size_.y;

    // 頂点座標の更新
    vertexData_[0].position = {
        left, bottom, 0.0f, 1.0f
    };

    vertexData_[1].position = {
        left, top, 0.0f, 1.0f
    };

    vertexData_[2].position = {
        right, bottom, 0.0f, 1.0f
    };

    vertexData_[3].position = {
        right, top, 0.0f, 1.0f
    };

    // ========================================
    // UV座標の計算
    // ========================================

    // 通常はテクスチャ全体を使用する
    float uvLeft = 0.0f;
    float uvRight = 1.0f;
    float uvTop = 0.0f;
    float uvBottom = 1.0f;

    // 矩形切り出しが有効な場合
    if (useTextureRect_) {

        // テクスチャサイズと切り出しサイズの確認
        if (textureSize_.x > 0.0f &&
            textureSize_.y > 0.0f &&
            textureRectSize_.x > 0.0f &&
            textureRectSize_.y > 0.0f) {

            // ピクセル座標をUV座標に変換
            uvLeft =
                textureLeftTop_.x / textureSize_.x;

            uvRight =
                (textureLeftTop_.x + textureRectSize_.x)
                / textureSize_.x;

            uvTop =
                textureLeftTop_.y / textureSize_.y;

            uvBottom =
                (textureLeftTop_.y + textureRectSize_.y)
                / textureSize_.y;
        }
    }

    // UV座標の更新
    vertexData_[0].texcoord = {
        uvLeft, uvBottom
    };

    vertexData_[1].texcoord = {
        uvLeft, uvTop
    };

    vertexData_[2].texcoord = {
        uvRight, uvBottom
    };

    vertexData_[3].texcoord = {
        uvRight, uvTop
    };
}


// ========================================
// Materialの更新
// ========================================
void Sprite::UpdateMaterial() {

    assert(materialData_ != nullptr);

    if (!materialData_) {
        return;
    }

    // 色・透明度の更新
    materialData_->color = color_;

    // ライティングを無効化
    materialData_->lightingType =
        static_cast<int32_t>(
            LightingType::kNone
            );

    // ========================================
    // UV Transform行列の生成
    // ========================================

    // 拡大縮小
    Matrix4x4 uvTransformMatrix =
        Matrix::MakeScaleMatrix({
            uvScale_.x,
            uvScale_.y,
            1.0f
            });

    // 回転
    uvTransformMatrix =
        Matrix::Multiply(
            uvTransformMatrix,
            Matrix::MakeRotateZMatrix(
                uvRotation_
            )
        );

    // 移動
    uvTransformMatrix =
        Matrix::Multiply(
            uvTransformMatrix,
            Matrix::MakeTranslateMatrix({
                uvTranslate_.x,
                uvTranslate_.y,
                0.0f
                })
        );

    // Materialへ反映
    materialData_->uvTransform =
        uvTransformMatrix;
}



// ========================================
// Transformationの更新
// ========================================
void Sprite::UpdateTransformation(
    float screenWidth,
    float screenHeight
) {
    assert(transformationData_ != nullptr);

    if (!transformationData_) {
        return;
    }

    // 画面サイズの異常値対策
    if (screenWidth <= 0.0f ||
        screenHeight <= 0.0f) {
        return;
    }

    // ========================================
    // World行列の生成
    // ========================================
    const Matrix4x4 worldMatrix =
        Matrix::MakeAffineMatrix(
            { 1.0f, 1.0f, 1.0f },
            { 0.0f, 0.0f, rotation_ },
            { position_.x, position_.y, 0.0f }
        );

    // ========================================
    // View行列の生成
    // ========================================
    const Matrix4x4 viewMatrix =
        Matrix::MakeIdentity4x4();

    // ========================================
    // Projection行列の生成
    // ========================================
    const Matrix4x4 projectionMatrix =
        Matrix::MakeOrthographicMatrix(
            0.0f,
            0.0f,
            screenWidth,
            screenHeight,
            0.0f,
            100.0f
        );

    // ========================================
    // WVP行列の計算
    // ========================================
    const Matrix4x4 worldViewMatrix =
        Matrix::Multiply(
            worldMatrix,
            viewMatrix
        );

    const Matrix4x4 worldViewProjectionMatrix =
        Matrix::Multiply(
            worldViewMatrix,
            projectionMatrix
        );

    // ========================================
    // GPUデータへ反映
    // ========================================
    transformationData_->WVP =
        worldViewProjectionMatrix;

    transformationData_->World =
        worldMatrix;
}


