
#pragma once

#include <cstdint>
#include <cstddef>

#include "../../Math/Matrix.h"

// ========================================
// 頂点データ
// ========================================
struct VertexData {
    Vector4 position;
    Vector2 texcoord;
    Vector3 normal;
};

// ========================================
// UVを持たないモデル用頂点データ
// ========================================
struct VertexDataNoUV {
    Vector4 position;
    Vector3 normal;
};

// ========================================
// Lightingの種類
// ========================================
enum class LightingType : int32_t {
    kNone = 0,
    kLambert = 1,
    kHalfLambert = 2,
};

// ========================================
// Material
// ========================================
struct Material {
    Vector4 color;
    int32_t lightingType;
    float padding[3];
    Matrix4x4 uvTransform;
};

// ========================================
// 座標変換行列
// ========================================
struct TransformationMatrix {
    Matrix4x4 WVP;
    Matrix4x4 World;
};

// ========================================
// 平行光源
// ========================================
struct DirectionalLight {
    Vector4 color;
    Vector3 direction;
    float intensity;
};

// ========================================
// GPUデータのメモリ配置確認
// ========================================
static_assert(sizeof(VertexData) == 36);
static_assert(sizeof(VertexDataNoUV) == 28);

static_assert(offsetof(Material, lightingType) == 16);
static_assert(offsetof(Material, uvTransform) == 32);
static_assert(sizeof(Material) == 96);

static_assert(sizeof(TransformationMatrix) == 128);
static_assert(sizeof(DirectionalLight) == 32);
