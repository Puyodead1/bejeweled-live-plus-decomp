// Microsoft.Xna.Framework math: Vector2/3/4, Matrix, Color, Point, Rectangle, MathHelper.
// Same layouts and formulas as XNA 4 (row vectors, translation in M41..M43, Color packed as ABGR).
// Included by cpp/generated/stubs/stubs.h (see tools/cs2cpp/provided.json).
#pragma once
#include "cs/Lang.h"

#include <cmath>
#include <cstdint>

namespace Microsoft::Xna::Framework {

struct Matrix;

class MathHelper : public virtual ::cs::Object
{
public:
    static constexpr float Pi = 3.14159274f;
    static float ToRadians(float degrees) { return float(degrees * 0.017453292519943295769236907684886); }
    static float ToDegrees(float radians) { return float(radians * 57.295779513082320876798154814105); }
    static float Clamp(float v, float lo, float hi) { return v > hi ? hi : (v < lo ? lo : v); }
    static float Lerp(float a, float b, float t) { return a + (b - a) * t; }
};

struct Vector2
{
    float X{}, Y{};

    Vector2() = default;
    constexpr Vector2(float x, float y) : X(x), Y(y) {}
    explicit constexpr Vector2(float v) : X(v), Y(v) {}

    static Vector2 Zero() { return {}; }
    static Vector2 One() { return {1, 1}; }

    float Length() const { return std::sqrt(X * X + Y * Y); }
    float LengthSquared() const { return X * X + Y * Y; }
    void Normalize()
    {
        float inv = 1.0f / std::sqrt(X * X + Y * Y);
        X *= inv;
        Y *= inv;
    }
    static float Distance(const Vector2& a, const Vector2& b)
    {
        float dx = a.X - b.X, dy = a.Y - b.Y;
        return std::sqrt(dx * dx + dy * dy);
    }
    static float Dot(const Vector2& a, const Vector2& b) { return a.X * b.X + a.Y * b.Y; }
    static Vector2 Transform(const Vector2& v, const Matrix& m);

    static Vector2 op_Addition(const Vector2& a, const Vector2& b) { return {a.X + b.X, a.Y + b.Y}; }
    static Vector2 op_Subtraction(const Vector2& a, const Vector2& b) { return {a.X - b.X, a.Y - b.Y}; }
    static Vector2 op_Multiply(const Vector2& a, float s) { return {a.X * s, a.Y * s}; }
    static Vector2 op_Division(const Vector2& a, float s)
    {
        float inv = 1.0f / s;
        return {a.X * inv, a.Y * inv};
    }
    static Vector2 op_UnaryNegation(const Vector2& a) { return {-a.X, -a.Y}; }
    static bool op_Equality(const Vector2& a, const Vector2& b) { return a.X == b.X && a.Y == b.Y; }
    static bool op_Inequality(const Vector2& a, const Vector2& b) { return !op_Equality(a, b); }

    bool Equals(const Vector2& o) const { return X == o.X && Y == o.Y; }
    int32_t GetHashCode() const { return ::cs::EqualityComparer<float>::Hash(X) + ::cs::EqualityComparer<float>::Hash(Y); }
    ::cs::String ToString() const;
};

struct Vector3
{
    float X{}, Y{}, Z{};

    Vector3() = default;
    constexpr Vector3(float x, float y, float z) : X(x), Y(y), Z(z) {}
    constexpr Vector3(const Vector2& v, float z) : X(v.X), Y(v.Y), Z(z) {}

    static Vector3 Zero() { return {}; }
    static Vector3 One() { return {1, 1, 1}; }
    static Vector3 Up() { return {0, 1, 0}; }

    float Length() const { return std::sqrt(X * X + Y * Y + Z * Z); }
    float LengthSquared() const { return X * X + Y * Y + Z * Z; }
    void Normalize()
    {
        float inv = 1.0f / std::sqrt(X * X + Y * Y + Z * Z);
        X *= inv;
        Y *= inv;
        Z *= inv;
    }
    static Vector3 Normalize(const Vector3& v)
    {
        Vector3 r = v;
        r.Normalize();
        return r;
    }
    static Vector3 Cross(const Vector3& a, const Vector3& b)
    {
        return {a.Y * b.Z - a.Z * b.Y, a.Z * b.X - a.X * b.Z, a.X * b.Y - a.Y * b.X};
    }
    static float Dot(const Vector3& a, const Vector3& b) { return a.X * b.X + a.Y * b.Y + a.Z * b.Z; }
    static Vector3 Multiply(const Vector3& a, const Vector3& b) { return {a.X * b.X, a.Y * b.Y, a.Z * b.Z}; }
    static Vector3 Divide(const Vector3& a, const Vector3& b) { return {a.X / b.X, a.Y / b.Y, a.Z / b.Z}; }
    static Vector3 Divide(const Vector3& a, float d)
    {
        float inv = 1.0f / d;
        return {a.X * inv, a.Y * inv, a.Z * inv};
    }
    static Vector3 Transform(const Vector3& v, const Matrix& m);
    static void Transform(Vector3& v, Matrix& m, Vector3& result) { result = Transform(v, static_cast<const Matrix&>(m)); }

    static Vector3 op_Addition(const Vector3& a, const Vector3& b) { return {a.X + b.X, a.Y + b.Y, a.Z + b.Z}; }
    static Vector3 op_Subtraction(const Vector3& a, const Vector3& b) { return {a.X - b.X, a.Y - b.Y, a.Z - b.Z}; }
    static Vector3 op_Multiply(const Vector3& a, float s) { return {a.X * s, a.Y * s, a.Z * s}; }
    static bool op_Equality(const Vector3& a, const Vector3& b) { return a.X == b.X && a.Y == b.Y && a.Z == b.Z; }

    bool Equals(const Vector3& o) const { return X == o.X && Y == o.Y && Z == o.Z; }
    int32_t GetHashCode() const
    {
        return ::cs::EqualityComparer<float>::Hash(X) + ::cs::EqualityComparer<float>::Hash(Y) + ::cs::EqualityComparer<float>::Hash(Z);
    }
};

struct Vector4
{
    float X{}, Y{}, Z{}, W{};

    Vector4() = default;
    constexpr Vector4(float x, float y, float z, float w) : X(x), Y(y), Z(z), W(w) {}

    static Vector4 Lerp(const Vector4& a, const Vector4& b, float t)
    {
        return {a.X + (b.X - a.X) * t, a.Y + (b.Y - a.Y) * t, a.Z + (b.Z - a.Z) * t, a.W + (b.W - a.W) * t};
    }

    bool Equals(const Vector4& o) const { return X == o.X && Y == o.Y && Z == o.Z && W == o.W; }
    int32_t GetHashCode() const
    {
        return ::cs::EqualityComparer<float>::Hash(X) + ::cs::EqualityComparer<float>::Hash(Y) +
               ::cs::EqualityComparer<float>::Hash(Z) + ::cs::EqualityComparer<float>::Hash(W);
    }
};

struct Matrix
{
    float M11{}, M12{}, M13{}, M14{};
    float M21{}, M22{}, M23{}, M24{};
    float M31{}, M32{}, M33{}, M34{};
    float M41{}, M42{}, M43{}, M44{};

    Matrix() = default;
    constexpr Matrix(float m11, float m12, float m13, float m14, float m21, float m22, float m23, float m24,
                     float m31, float m32, float m33, float m34, float m41, float m42, float m43, float m44)
        : M11(m11), M12(m12), M13(m13), M14(m14), M21(m21), M22(m22), M23(m23), M24(m24),
          M31(m31), M32(m32), M33(m33), M34(m34), M41(m41), M42(m42), M43(m43), M44(m44)
    {
    }

    static Matrix Identity() { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; }

    static Matrix CreateTranslation(float x, float y, float z) { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1}; }
    static Matrix CreateScale(float x, float y, float z) { return {x, 0, 0, 0, 0, y, 0, 0, 0, 0, z, 0, 0, 0, 0, 1}; }
    static Matrix CreateRotationZ(float radians)
    {
        float c = std::cos(radians), s = std::sin(radians);
        return {c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    }
    static Matrix CreateOrthographicOffCenter(float left, float right, float bottom, float top, float zNear, float zFar)
    {
        Matrix m;
        m.M11 = 2.0f / (right - left);
        m.M22 = 2.0f / (top - bottom);
        m.M33 = 1.0f / (zNear - zFar);
        m.M41 = (left + right) / (left - right);
        m.M42 = (top + bottom) / (bottom - top);
        m.M43 = zNear / (zNear - zFar);
        m.M44 = 1.0f;
        return m;
    }
    static Matrix CreateLookAt(const Vector3& position, const Vector3& target, const Vector3& up)
    {
        Vector3 z = Vector3::Normalize(Vector3::op_Subtraction(position, target));
        Vector3 x = Vector3::Normalize(Vector3::Cross(up, z));
        Vector3 y = Vector3::Cross(z, x);
        return {x.X, y.X, z.X, 0, x.Y, y.Y, z.Y, 0, x.Z, y.Z, z.Z, 0,
                -Vector3::Dot(x, position), -Vector3::Dot(y, position), -Vector3::Dot(z, position), 1};
    }

    static Matrix Multiply(const Matrix& a, const Matrix& b)
    {
        Matrix r;
        r.M11 = a.M11 * b.M11 + a.M12 * b.M21 + a.M13 * b.M31 + a.M14 * b.M41;
        r.M12 = a.M11 * b.M12 + a.M12 * b.M22 + a.M13 * b.M32 + a.M14 * b.M42;
        r.M13 = a.M11 * b.M13 + a.M12 * b.M23 + a.M13 * b.M33 + a.M14 * b.M43;
        r.M14 = a.M11 * b.M14 + a.M12 * b.M24 + a.M13 * b.M34 + a.M14 * b.M44;
        r.M21 = a.M21 * b.M11 + a.M22 * b.M21 + a.M23 * b.M31 + a.M24 * b.M41;
        r.M22 = a.M21 * b.M12 + a.M22 * b.M22 + a.M23 * b.M32 + a.M24 * b.M42;
        r.M23 = a.M21 * b.M13 + a.M22 * b.M23 + a.M23 * b.M33 + a.M24 * b.M43;
        r.M24 = a.M21 * b.M14 + a.M22 * b.M24 + a.M23 * b.M34 + a.M24 * b.M44;
        r.M31 = a.M31 * b.M11 + a.M32 * b.M21 + a.M33 * b.M31 + a.M34 * b.M41;
        r.M32 = a.M31 * b.M12 + a.M32 * b.M22 + a.M33 * b.M32 + a.M34 * b.M42;
        r.M33 = a.M31 * b.M13 + a.M32 * b.M23 + a.M33 * b.M33 + a.M34 * b.M43;
        r.M34 = a.M31 * b.M14 + a.M32 * b.M24 + a.M33 * b.M34 + a.M34 * b.M44;
        r.M41 = a.M41 * b.M11 + a.M42 * b.M21 + a.M43 * b.M31 + a.M44 * b.M41;
        r.M42 = a.M41 * b.M12 + a.M42 * b.M22 + a.M43 * b.M32 + a.M44 * b.M42;
        r.M43 = a.M41 * b.M13 + a.M42 * b.M23 + a.M43 * b.M33 + a.M44 * b.M43;
        r.M44 = a.M41 * b.M14 + a.M42 * b.M24 + a.M43 * b.M34 + a.M44 * b.M44;
        return r;
    }
    static Matrix op_Multiply(const Matrix& a, const Matrix& b) { return Multiply(a, b); }
    static Matrix op_Multiply(const Matrix& a, float s)
    {
        Matrix r = a;
        float* p = &r.M11;
        for (int i = 0; i < 16; i++) p[i] *= s;
        return r;
    }
    static Matrix op_Addition(const Matrix& a, const Matrix& b)
    {
        Matrix r = a;
        float* p = &r.M11;
        const float* q = &b.M11;
        for (int i = 0; i < 16; i++) p[i] += q[i];
        return r;
    }
    static bool op_Equality(const Matrix& a, const Matrix& b)
    {
        const float* p = &a.M11;
        const float* q = &b.M11;
        for (int i = 0; i < 16; i++)
            if (p[i] != q[i]) return false;
        return true;
    }
    static bool op_Inequality(const Matrix& a, const Matrix& b) { return !op_Equality(a, b); }

    bool Equals(const Matrix& o) const { return op_Equality(*this, o); }
    int32_t GetHashCode() const
    {
        int32_t h = 0;
        const float* p = &M11;
        for (int i = 0; i < 16; i++) h += ::cs::EqualityComparer<float>::Hash(p[i]);
        return h;
    }
};

inline Vector2 Vector2::Transform(const Vector2& v, const Matrix& m)
{
    return {v.X * m.M11 + v.Y * m.M21 + m.M41, v.X * m.M12 + v.Y * m.M22 + m.M42};
}

inline Vector3 Vector3::Transform(const Vector3& v, const Matrix& m)
{
    return {v.X * m.M11 + v.Y * m.M21 + v.Z * m.M31 + m.M41, v.X * m.M12 + v.Y * m.M22 + v.Z * m.M32 + m.M42,
            v.X * m.M13 + v.Y * m.M23 + v.Z * m.M33 + m.M43};
}

// Packed RGBA8, R in the low byte (XNA's ABGR packing), so an array of Color uploads as GL_RGBA/GL_UNSIGNED_BYTE.
struct Color
{
    uint32_t packed_{};

    Color() = default;
    Color(int32_t r, int32_t g, int32_t b, int32_t a) { Set(Clamp(r), Clamp(g), Clamp(b), Clamp(a)); }
    Color(int32_t r, int32_t g, int32_t b) { Set(Clamp(r), Clamp(g), Clamp(b), 255); }
    explicit Color(const Vector4& v) { Set(Unit(v.X), Unit(v.Y), Unit(v.Z), Unit(v.W)); }

    static Color FromPacked(uint32_t packed)
    {
        Color c;
        c.packed_ = packed;
        return c;
    }
    static Color Black() { return FromPacked(0xFF000000u); }
    static Color White() { return FromPacked(0xFFFFFFFFu); }
    static Color Transparent() { return FromPacked(0); }

    uint8_t R() const { return uint8_t(packed_); }
    uint8_t G() const { return uint8_t(packed_ >> 8); }
    uint8_t B() const { return uint8_t(packed_ >> 16); }
    uint8_t A() const { return uint8_t(packed_ >> 24); }

    uint32_t PackedValue() const { return packed_; }
    void SetPackedValue(uint32_t v) { packed_ = v; }
    Vector4 ToVector4() const { return {R() / 255.0f, G() / 255.0f, B() / 255.0f, A() / 255.0f}; }

    static bool op_Equality(const Color& a, const Color& b) { return a.packed_ == b.packed_; }
    static bool op_Inequality(const Color& a, const Color& b) { return a.packed_ != b.packed_; }
    bool Equals(const Color& o) const { return packed_ == o.packed_; }
    int32_t GetHashCode() const { return int32_t(packed_); }

private:
    static uint32_t Clamp(int32_t v) { return uint32_t(v < 0 ? 0 : (v > 255 ? 255 : v)); }
    // XNA's PackUNorm: round to nearest after clamping to [0, 1].
    static uint32_t Unit(float v)
    {
        v = v < 0 ? 0 : (v > 1 ? 1 : v);
        return uint32_t(std::nearbyint(v * 255.0f));
    }
    void Set(uint32_t r, uint32_t g, uint32_t b, uint32_t a) { packed_ = r | (g << 8) | (b << 16) | (a << 24); }
};

struct Point
{
    int32_t X{}, Y{};

    Point() = default;
    constexpr Point(int32_t x, int32_t y) : X(x), Y(y) {}

    bool Equals(const Point& o) const { return X == o.X && Y == o.Y; }
    int32_t GetHashCode() const { return X ^ Y; }
    static bool op_Equality(const Point& a, const Point& b) { return a.Equals(b); }
    static bool op_Inequality(const Point& a, const Point& b) { return !a.Equals(b); }
};

struct Rectangle
{
    int32_t X{}, Y{}, Width{}, Height{};

    Rectangle() = default;
    constexpr Rectangle(int32_t x, int32_t y, int32_t w, int32_t h) : X(x), Y(y), Width(w), Height(h) {}

    bool Contains(int32_t x, int32_t y) const { return X <= x && x < X + Width && Y <= y && y < Y + Height; }
    ::cs::String ToString() const;

    bool Equals(const Rectangle& o) const { return X == o.X && Y == o.Y && Width == o.Width && Height == o.Height; }
    int32_t GetHashCode() const { return X ^ Y ^ Width ^ Height; }
    static bool op_Equality(const Rectangle& a, const Rectangle& b) { return a.Equals(b); }
    static bool op_Inequality(const Rectangle& a, const Rectangle& b) { return !a.Equals(b); }
};

}  // namespace Microsoft::Xna::Framework
