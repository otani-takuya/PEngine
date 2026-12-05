
#pragma once

#include "Matrix.h"

// ========================================
// オブジェクトの座標・回転・拡大縮小
// ========================================
struct Transform {
    Vector3 scale;
    Vector3 rotate;
    Vector3 translate;
};
