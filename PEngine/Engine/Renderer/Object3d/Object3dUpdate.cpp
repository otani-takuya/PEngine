#include "Object3d.h"

void Object3d::Update(const Matrix4x4& viewProjectionMatrix) noexcept {
    if (!initialized_) { return; }

    // 行ベクトル規約：World * View * Projection。
    matrices_.World = Matrix::MakeAffineMatrix(
        transform_.scale, transform_.rotate, transform_.translate);
    matrices_.WVP = Matrix::Multiply(matrices_.World, viewProjectionMatrix);

    // 前フレームのGPU完了後に呼び出す（現行PEngineのフレーム同期方式）。
    *mappedMatrices_ = matrices_;
    *mappedMaterial_ = material_;
}
