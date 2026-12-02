// MathUtil.h - Minimal column-major 4x4 matrix helpers (OpenGL convention)

#pragma once

#include <cmath>
#include <cstring>

namespace Fractal {

struct Mat4 {
    float m[16];   // column-major

    static Mat4 identity() {
        Mat4 r{};
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }

    Mat4 operator*(const Mat4& b) const {
        Mat4 r{};
        for (int c = 0; c < 4; c++)
            for (int row = 0; row < 4; row++) {
                float s = 0.0f;
                for (int k = 0; k < 4; k++) s += m[k * 4 + row] * b.m[c * 4 + k];
                r.m[c * 4 + row] = s;
            }
        return r;
    }

    static Mat4 translate(float x, float y, float z) {
        Mat4 r = identity();
        r.m[12] = x; r.m[13] = y; r.m[14] = z;
        return r;
    }

    static Mat4 scale(float x, float y, float z) {
        Mat4 r = identity();
        r.m[0] = x; r.m[5] = y; r.m[10] = z;
        return r;
    }

    // Rotation of `degrees` around axis (x,y,z)
    static Mat4 rotate(float degrees, float x, float y, float z) {
        float len = std::sqrt(x * x + y * y + z * z);
        if (len < 1e-6f) return identity();
        x /= len; y /= len; z /= len;
        float a = degrees * 3.14159265f / 180.0f;
        float c = std::cos(a), s = std::sin(a), t = 1.0f - c;
        Mat4 r = identity();
        r.m[0] = t * x * x + c;     r.m[4] = t * x * y - s * z; r.m[8]  = t * x * z + s * y;
        r.m[1] = t * x * y + s * z; r.m[5] = t * y * y + c;     r.m[9]  = t * y * z - s * x;
        r.m[2] = t * x * z - s * y; r.m[6] = t * y * z + s * x; r.m[10] = t * z * z + c;
        return r;
    }

    static Mat4 perspective(float fovyDeg, float aspect, float zNear, float zFar) {
        Mat4 r{};
        float f = 1.0f / std::tan(fovyDeg * 3.14159265f / 360.0f);
        r.m[0] = f / aspect;
        r.m[5] = f;
        r.m[10] = (zFar + zNear) / (zNear - zFar);
        r.m[11] = -1.0f;
        r.m[14] = 2.0f * zFar * zNear / (zNear - zFar);
        return r;
    }

    static Mat4 ortho(float l, float r_, float b, float t, float n, float f) {
        Mat4 r = identity();
        r.m[0] = 2.0f / (r_ - l);
        r.m[5] = 2.0f / (t - b);
        r.m[10] = -2.0f / (f - n);
        r.m[12] = -(r_ + l) / (r_ - l);
        r.m[13] = -(t + b) / (t - b);
        r.m[14] = -(f + n) / (f - n);
        return r;
    }
};

// Camera used for everything drawn "in the frame": a 45 degree perspective
// camera placed so that y in -1..1 / x in -aspect..aspect at z = 0 exactly
// fills the output.
constexpr float kFrameFovY = 45.0f;

inline float frameCameraDistance() {
    return 1.0f / std::tan(kFrameFovY * 3.14159265f / 360.0f);
}

inline Mat4 frameViewProjection(int width, int height) {
    float aspect = float(width) / float(height > 0 ? height : 1);
    return Mat4::perspective(kFrameFovY, aspect, 0.05f, 200.0f) * Mat4::translate(0, 0, -frameCameraDistance());
}

} // namespace Fractal
