#pragma once
#include <cmath>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <cfloat>

// ─────────────────────────────────────────────────────────────────────────────
//  Constants
// ─────────────────────────────────────────────────────────────────────────────
static constexpr float PI      = 3.14159265358979323846f;
static constexpr float TWO_PI  = 6.28318530717958647692f;
static constexpr float HALF_PI = 1.57079632679489661923f;
static constexpr float DEG2RAD = PI / 180.0f;
static constexpr float RAD2DEG = 180.0f / PI;
static constexpr float EPSILON = 1e-6f;

// ─────────────────────────────────────────────────────────────────────────────
//  Scalar helpers
// ─────────────────────────────────────────────────────────────────────────────
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float smoothstep(float edge0, float edge1, float x) {
    float t = clampf((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float smootherstep(float edge0, float edge1, float x) {
    float t = clampf((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}
inline float sign(float v) { return v > 0.0f ? 1.0f : (v < 0.0f ? -1.0f : 0.0f); }
inline float fract(float v) { return v - floorf(v); }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float absf(float v) { return v < 0.0f ? -v : v; }
inline float minf(float a, float b) { return a < b ? a : b; }
inline float maxf(float a, float b) { return a > b ? a : b; }
inline float wrapAngle(float a) {
    while (a >  PI) a -= TWO_PI;
    while (a < -PI) a += TWO_PI;
    return a;
}
// pseudo-random [0,1)
inline float randf() { return (float)(rand() & 0x7FFF) / 32767.0f; }
inline float randRange(float lo, float hi) { return lo + randf() * (hi - lo); }
inline int   randInt(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

// ─────────────────────────────────────────────────────────────────────────────
//  Vec2
// ─────────────────────────────────────────────────────────────────────────────
struct Vec2 {
    float x = 0, y = 0;
    Vec2() = default;
    Vec2(float x, float y) : x(x), y(y) {}
    Vec2 operator+(const Vec2& o) const { return {x+o.x, y+o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x-o.x, y-o.y}; }
    Vec2 operator*(float s)        const { return {x*s, y*s}; }
    Vec2 operator/(float s)        const { return {x/s, y/s}; }
    Vec2& operator+=(const Vec2& o) { x+=o.x; y+=o.y; return *this; }
    Vec2& operator-=(const Vec2& o) { x-=o.x; y-=o.y; return *this; }
    Vec2& operator*=(float s)       { x*=s;   y*=s;   return *this; }
    bool operator==(const Vec2& o) const { return x==o.x && y==o.y; }
    float dot(const Vec2& o) const { return x*o.x + y*o.y; }
    float length()  const { return sqrtf(x*x + y*y); }
    float length2() const { return x*x + y*y; }
    Vec2 normalized() const {
        float l = length();
        return l > EPSILON ? Vec2{x/l, y/l} : Vec2{0,0};
    }
    Vec2 lerp(const Vec2& b, float t) const { return {mix(x,b.x,t), mix(y,b.y,t)}; }
    Vec2 perp() const { return {-y, x}; }
    static Vec2 Zero()  { return {0,0}; }
    static Vec2 One()   { return {1,1}; }
};
inline Vec2 operator*(float s, const Vec2& v) { return {s*v.x, s*v.y}; }

// ─────────────────────────────────────────────────────────────────────────────
//  Vec3
// ─────────────────────────────────────────────────────────────────────────────
struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float x, float y, float z) : x(x), y(y), z(z) {}
    explicit Vec3(float f) : x(f), y(f), z(f) {}

    Vec3 operator+(const Vec3& o) const { return {x+o.x, y+o.y, z+o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x-o.x, y-o.y, z-o.z}; }
    Vec3 operator*(float s)        const { return {x*s, y*s, z*s}; }
    Vec3 operator*(const Vec3& o)  const { return {x*o.x, y*o.y, z*o.z}; }
    Vec3 operator/(float s)        const { return {x/s, y/s, z/s}; }
    Vec3 operator-()               const { return {-x, -y, -z}; }
    Vec3& operator+=(const Vec3& o) { x+=o.x; y+=o.y; z+=o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x-=o.x; y-=o.y; z-=o.z; return *this; }
    Vec3& operator*=(float s)       { x*=s;   y*=s;   z*=s;   return *this; }
    Vec3& operator*=(const Vec3& o) { x*=o.x; y*=o.y; z*=o.z; return *this; }
    bool  operator==(const Vec3& o) const { return x==o.x && y==o.y && z==o.z; }

    float dot(const Vec3& o) const { return x*o.x + y*o.y + z*o.z; }
    Vec3  cross(const Vec3& o) const {
        return { y*o.z - z*o.y, z*o.x - x*o.z, x*o.y - y*o.x };
    }
    float length()  const { return sqrtf(x*x + y*y + z*z); }
    float length2() const { return x*x + y*y + z*z; }
    Vec3  normalized() const {
        float l = length();
        return l > EPSILON ? Vec3{x/l, y/l, z/l} : Vec3{0,0,0};
    }
    Vec3 lerp(const Vec3& b, float t) const {
        return {mix(x,b.x,t), mix(y,b.y,t), mix(z,b.z,t)};
    }
    Vec2 xy() const { return {x, y}; }
    Vec2 xz() const { return {x, z}; }

    static Vec3 Zero()    { return {0,0,0}; }
    static Vec3 One()     { return {1,1,1}; }
    static Vec3 Up()      { return {0,1,0}; }
    static Vec3 Down()    { return {0,-1,0}; }
    static Vec3 Forward() { return {0,0,-1}; }
    static Vec3 Back()    { return {0,0,1}; }
    static Vec3 Right()   { return {1,0,0}; }
    static Vec3 Left()    { return {-1,0,0}; }
};
inline Vec3 operator*(float s, const Vec3& v) { return {s*v.x, s*v.y, s*v.z}; }

inline Vec3 reflect(const Vec3& v, const Vec3& n) {
    return v - n * (2.0f * v.dot(n));
}
inline Vec3 mix(const Vec3& a, const Vec3& b, float t) {
    return {mix(a.x,b.x,t), mix(a.y,b.y,t), mix(a.z,b.z,t)};
}
inline float distance(const Vec3& a, const Vec3& b) { return (b-a).length(); }

// ─────────────────────────────────────────────────────────────────────────────
//  Vec4
// ─────────────────────────────────────────────────────────────────────────────
struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
    Vec4() = default;
    Vec4(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
    Vec4(const Vec3& v, float w) : x(v.x), y(v.y), z(v.z), w(w) {}
    explicit Vec4(float f) : x(f), y(f), z(f), w(f) {}

    Vec4 operator+(const Vec4& o) const { return {x+o.x, y+o.y, z+o.z, w+o.w}; }
    Vec4 operator-(const Vec4& o) const { return {x-o.x, y-o.y, z-o.z, w-o.w}; }
    Vec4 operator*(float s)        const { return {x*s, y*s, z*s, w*s}; }
    Vec4& operator+=(const Vec4& o) { x+=o.x; y+=o.y; z+=o.z; w+=o.w; return *this; }
    Vec4& operator*=(float s)       { x*=s;   y*=s;   z*=s;   w*=s;   return *this; }

    Vec3  xyz() const { return {x, y, z}; }
    float dot(const Vec4& o) const { return x*o.x + y*o.y + z*o.z + w*o.w; }

    static Vec4 Zero()  { return {0,0,0,0}; }
    static Vec4 One()   { return {1,1,1,1}; }
};
inline Vec4 operator*(float s, const Vec4& v) { return {s*v.x, s*v.y, s*v.z, s*v.w}; }

// Color convenience
inline Vec4 RGBA(float r, float g, float b, float a=1.0f) { return {r,g,b,a}; }
inline Vec4 ColorHex(unsigned int hex) {
    return { ((hex>>16)&0xFF)/255.0f, ((hex>>8)&0xFF)/255.0f,
             (hex&0xFF)/255.0f, ((hex>>24)&0xFF)/255.0f };
}
inline Vec4 mixColor(const Vec4& a, const Vec4& b, float t) {
    return { mix(a.x,b.x,t), mix(a.y,b.y,t), mix(a.z,b.z,t), mix(a.w,b.w,t) };
}

// ─────────────────────────────────────────────────────────────────────────────
//  Mat4  (column-major, OpenGL convention)
// ─────────────────────────────────────────────────────────────────────────────
struct Mat4 {
    float m[16] = {};  // column-major

    Mat4() { identity(); }
    void identity() {
        memset(m, 0, sizeof(m));
        m[0] = m[5] = m[10] = m[15] = 1.0f;
    }

    float& at(int row, int col)       { return m[col*4+row]; }
    float  at(int row, int col) const { return m[col*4+row]; }

    Mat4 operator*(const Mat4& o) const {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int row = 0; row < 4; ++row) {
                r.at(row,c) = 0;
                for (int k = 0; k < 4; ++k)
                    r.at(row,c) += at(row,k) * o.at(k,c);
            }
        return r;
    }

    Vec4 operator*(const Vec4& v) const {
        return {
            m[0]*v.x + m[4]*v.y + m[8]*v.z  + m[12]*v.w,
            m[1]*v.x + m[5]*v.y + m[9]*v.z  + m[13]*v.w,
            m[2]*v.x + m[6]*v.y + m[10]*v.z + m[14]*v.w,
            m[3]*v.x + m[7]*v.y + m[11]*v.z + m[15]*v.w
        };
    }

    Vec3 transformPoint(const Vec3& p) const {
        Vec4 r = (*this) * Vec4(p, 1.0f);
        return {r.x/r.w, r.y/r.w, r.z/r.w};
    }
    Vec3 transformDir(const Vec3& d) const {
        Vec4 r = (*this) * Vec4(d, 0.0f);
        return {r.x, r.y, r.z};
    }

    Mat4 transposed() const {
        Mat4 t;
        for (int r=0;r<4;r++) for (int c=0;c<4;c++) t.at(r,c)=at(c,r);
        return t;
    }

    // Inverse for affine matrices (no projection)
    Mat4 inversedAffine() const {
        Mat4 inv;
        // Extract 3x3 rotation/scale
        float a00=m[0],a10=m[1],a20=m[2];
        float a01=m[4],a11=m[5],a21=m[6];
        float a02=m[8],a12=m[9],a22=m[10];
        float det = a00*(a11*a22-a21*a12) - a01*(a10*a22-a20*a12) + a02*(a10*a21-a20*a11);
        if (fabsf(det) < EPSILON) return Mat4();
        float invDet = 1.0f / det;
        inv.m[0]  = (a11*a22-a21*a12)*invDet;
        inv.m[1]  = -(a10*a22-a20*a12)*invDet;
        inv.m[2]  = (a10*a21-a20*a11)*invDet;
        inv.m[4]  = -(a01*a22-a21*a02)*invDet;
        inv.m[5]  = (a00*a22-a20*a02)*invDet;
        inv.m[6]  = -(a00*a21-a20*a01)*invDet;
        inv.m[8]  = (a01*a12-a11*a02)*invDet;
        inv.m[9]  = -(a00*a12-a10*a02)*invDet;
        inv.m[10] = (a00*a11-a10*a01)*invDet;
        // Translation: -R^T * t
        float tx=m[12], ty=m[13], tz=m[14];
        inv.m[12] = -(inv.m[0]*tx + inv.m[4]*ty + inv.m[8]*tz);
        inv.m[13] = -(inv.m[1]*tx + inv.m[5]*ty + inv.m[9]*tz);
        inv.m[14] = -(inv.m[2]*tx + inv.m[6]*ty + inv.m[10]*tz);
        inv.m[3]=inv.m[7]=inv.m[11]=0; inv.m[15]=1;
        return inv;
    }

    // ── Factories ──────────────────────────────────────────────────────────
    static Mat4 Identity() { return Mat4(); }

    static Mat4 Translation(float x, float y, float z) {
        Mat4 m; m.m[12]=x; m.m[13]=y; m.m[14]=z; return m;
    }
    static Mat4 Translation(const Vec3& v) { return Translation(v.x,v.y,v.z); }

    static Mat4 Scale(float x, float y, float z) {
        Mat4 m; m.m[0]=x; m.m[5]=y; m.m[10]=z; return m;
    }
    static Mat4 Scale(float s) { return Scale(s,s,s); }
    static Mat4 Scale(const Vec3& v) { return Scale(v.x,v.y,v.z); }

    static Mat4 RotateX(float a) {
        Mat4 m; float c=cosf(a),s=sinf(a);
        m.m[5]=c; m.m[6]=s; m.m[9]=-s; m.m[10]=c; return m;
    }
    static Mat4 RotateY(float a) {
        Mat4 m; float c=cosf(a),s=sinf(a);
        m.m[0]=c; m.m[2]=-s; m.m[8]=s; m.m[10]=c; return m;
    }
    static Mat4 RotateZ(float a) {
        Mat4 m; float c=cosf(a),s=sinf(a);
        m.m[0]=c; m.m[1]=s; m.m[4]=-s; m.m[5]=c; return m;
    }
    static Mat4 RotateAxis(const Vec3& axis, float angle) {
        Vec3 a = axis.normalized();
        float c=cosf(angle), s=sinf(angle), ic=1-c;
        Mat4 m;
        m.m[0]  = ic*a.x*a.x + c;
        m.m[1]  = ic*a.x*a.y + s*a.z;
        m.m[2]  = ic*a.x*a.z - s*a.y;
        m.m[4]  = ic*a.x*a.y - s*a.z;
        m.m[5]  = ic*a.y*a.y + c;
        m.m[6]  = ic*a.y*a.z + s*a.x;
        m.m[8]  = ic*a.x*a.z + s*a.y;
        m.m[9]  = ic*a.y*a.z - s*a.x;
        m.m[10] = ic*a.z*a.z + c;
        return m;
    }

    static Mat4 LookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
        Vec3 f = (center - eye).normalized();
        Vec3 s = f.cross(up).normalized();
        Vec3 u = s.cross(f);
        Mat4 m;
        m.m[0]=s.x; m.m[4]=s.y; m.m[8]=s.z;
        m.m[1]=u.x; m.m[5]=u.y; m.m[9]=u.z;
        m.m[2]=-f.x; m.m[6]=-f.y; m.m[10]=-f.z;
        m.m[12]=-s.dot(eye); m.m[13]=-u.dot(eye); m.m[14]=f.dot(eye);
        return m;
    }

    static Mat4 Perspective(float fovY, float aspect, float near, float far) {
        float tanHalf = tanf(fovY * 0.5f);
        Mat4 m;
        m.m[0]  =  1.0f / (aspect * tanHalf);
        m.m[5]  =  1.0f / tanHalf;
        m.m[10] = -(far + near) / (far - near);
        m.m[11] = -1.0f;
        m.m[14] = -(2.0f * far * near) / (far - near);
        m.m[15] =  0.0f;
        return m;
    }

    static Mat4 Ortho(float left, float right, float bottom, float top, float near, float far) {
        Mat4 m;
        m.m[0]  =  2.0f / (right - left);
        m.m[5]  =  2.0f / (top - bottom);
        m.m[10] = -2.0f / (far - near);
        m.m[12] = -(right + left) / (right - left);
        m.m[13] = -(top + bottom) / (top - bottom);
        m.m[14] = -(far + near)   / (far - near);
        return m;
    }
};

inline Mat4 operator*(const Mat4& a, const Mat4& b) { return a.operator*(b); }

// ─────────────────────────────────────────────────────────────────────────────
//  Quaternion
// ─────────────────────────────────────────────────────────────────────────────
struct Quat {
    float x=0, y=0, z=0, w=1;
    Quat() = default;
    Quat(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}

    static Quat Identity() { return {0,0,0,1}; }

    static Quat FromAxisAngle(const Vec3& axis, float angle) {
        float s = sinf(angle * 0.5f);
        Vec3 a = axis.normalized();
        return { a.x*s, a.y*s, a.z*s, cosf(angle*0.5f) };
    }

    static Quat FromEuler(float pitch, float yaw, float roll) {
        float cy=cosf(yaw*0.5f), sy=sinf(yaw*0.5f);
        float cp=cosf(pitch*0.5f), sp=sinf(pitch*0.5f);
        float cr=cosf(roll*0.5f), sr=sinf(roll*0.5f);
        return {
            sr*cp*cy - cr*sp*sy,
            cr*sp*cy + sr*cp*sy,
            cr*cp*sy - sr*sp*cy,
            cr*cp*cy + sr*sp*sy
        };
    }

    Quat operator*(const Quat& o) const {
        return {
            w*o.x + x*o.w + y*o.z - z*o.y,
            w*o.y - x*o.z + y*o.w + z*o.x,
            w*o.z + x*o.y - y*o.x + z*o.w,
            w*o.w - x*o.x - y*o.y - z*o.z
        };
    }

    Quat conjugate() const { return {-x,-y,-z,w}; }

    float length() const { return sqrtf(x*x+y*y+z*z+w*w); }
    Quat normalized() const {
        float l = length();
        return l > EPSILON ? Quat{x/l,y/l,z/l,w/l} : Identity();
    }

    Vec3 rotate(const Vec3& v) const {
        Vec3 qv{x,y,z};
        Vec3 uv = qv.cross(v);
        Vec3 uuv = qv.cross(uv);
        return v + (uv * (2.0f*w)) + (uuv * 2.0f);
    }

    Mat4 toMat4() const {
        Mat4 m;
        float x2=x+x, y2=y+y, z2=z+z;
        float xx=x*x2, xy=x*y2, xz=x*z2;
        float yy=y*y2, yz=y*z2, zz=z*z2;
        float wx=w*x2, wy=w*y2, wz=w*z2;
        m.m[0]=1-(yy+zz); m.m[1]=xy+wz;    m.m[2]=xz-wy;
        m.m[4]=xy-wz;    m.m[5]=1-(xx+zz); m.m[6]=yz+wx;
        m.m[8]=xz+wy;    m.m[9]=yz-wx;     m.m[10]=1-(xx+yy);
        return m;
    }

    static Quat Slerp(const Quat& a, const Quat& b, float t) {
        float dot = a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w;
        Quat bb = b;
        if (dot < 0.0f) { bb={-b.x,-b.y,-b.z,-b.w}; dot=-dot; }
        if (dot > 0.9995f) {
            Quat r{a.x+(bb.x-a.x)*t, a.y+(bb.y-a.y)*t,
                   a.z+(bb.z-a.z)*t, a.w+(bb.w-a.w)*t};
            return r.normalized();
        }
        float theta0 = acosf(dot), theta = theta0*t;
        float s1 = sinf(theta) / sinf(theta0);
        float s0 = cosf(theta) - dot * s1;
        return { s0*a.x+s1*bb.x, s0*a.y+s1*bb.y, s0*a.z+s1*bb.z, s0*a.w+s1*bb.w };
    }
};

// ─────────────────────────────────────────────────────────────────────────────
//  AABB (Axis-Aligned Bounding Box)
// ─────────────────────────────────────────────────────────────────────────────
struct AABB {
    Vec3 min, max;
    AABB() : min(FLT_MAX,FLT_MAX,FLT_MAX), max(-FLT_MAX,-FLT_MAX,-FLT_MAX) {}
    AABB(const Vec3& min, const Vec3& max) : min(min), max(max) {}
    AABB(const Vec3& center, float halfX, float halfY, float halfZ)
        : min(center.x-halfX, center.y-halfY, center.z-halfZ),
          max(center.x+halfX, center.y+halfY, center.z+halfZ) {}

    Vec3 center() const { return {(min.x+max.x)*0.5f,(min.y+max.y)*0.5f,(min.z+max.z)*0.5f}; }
    Vec3 size()   const { return {max.x-min.x, max.y-min.y, max.z-min.z}; }
    Vec3 half()   const { Vec3 s=size(); return {s.x*0.5f,s.y*0.5f,s.z*0.5f}; }

    bool intersects(const AABB& o) const {
        return max.x>o.min.x && min.x<o.max.x &&
               max.y>o.min.y && min.y<o.max.y &&
               max.z>o.min.z && min.z<o.max.z;
    }
    bool contains(const Vec3& p) const {
        return p.x>=min.x && p.x<=max.x &&
               p.y>=min.y && p.y<=max.y &&
               p.z>=min.z && p.z<=max.z;
    }
    void expand(const Vec3& p) {
        min.x=minf(min.x,p.x); min.y=minf(min.y,p.y); min.z=minf(min.z,p.z);
        max.x=maxf(max.x,p.x); max.y=maxf(max.y,p.y); max.z=maxf(max.z,p.z);
    }
    AABB transformed(const Mat4& m) const {
        Vec3 corners[8] = {
            {min.x,min.y,min.z},{max.x,min.y,min.z},{min.x,max.y,min.z},{max.x,max.y,min.z},
            {min.x,min.y,max.z},{max.x,min.y,max.z},{min.x,max.y,max.z},{max.x,max.y,max.z}
        };
        AABB result;
        for (auto& c : corners) result.expand(m.transformPoint(c));
        return result;
    }
};

// ─────────────────────────────────────────────────────────────────────────────
//  Ray
// ─────────────────────────────────────────────────────────────────────────────
struct Ray {
    Vec3 origin, direction;
    Vec3 at(float t) const { return origin + direction * t; }

    bool intersectAABB(const AABB& box, float& tMin, float& tMax) const {
        tMin = -FLT_MAX; tMax = FLT_MAX;
        const float* dirs[3] = {&direction.x,&direction.y,&direction.z};
        const float* bmin[3] = {&box.min.x,&box.min.y,&box.min.z};
        const float* bmax[3] = {&box.max.x,&box.max.y,&box.max.z};
        const float* origs[3]= {&origin.x,&origin.y,&origin.z};
        for (int i=0;i<3;i++) {
            if (fabsf(*dirs[i]) < EPSILON) {
                if (*origs[i] < *bmin[i] || *origs[i] > *bmax[i]) return false;
            } else {
                float t1 = (*bmin[i] - *origs[i]) / *dirs[i];
                float t2 = (*bmax[i] - *origs[i]) / *dirs[i];
                if (t1>t2) std::swap(t1,t2);
                tMin = maxf(tMin, t1);
                tMax = minf(tMax, t2);
                if (tMin > tMax) return false;
            }
        }
        return tMax >= 0;
    }
};

// ─────────────────────────────────────────────────────────────────────────────
//  Color palette helpers
// ─────────────────────────────────────────────────────────────────────────────
namespace Color {
    inline Vec4 White()       { return {1,1,1,1}; }
    inline Vec4 Black()       { return {0,0,0,1}; }
    inline Vec4 Red()         { return {1,0,0,1}; }
    inline Vec4 Green()       { return {0,1,0,1}; }
    inline Vec4 Blue()        { return {0,0,1,1}; }
    inline Vec4 Yellow()      { return {1,1,0,1}; }
    inline Vec4 Cyan()        { return {0,1,1,1}; }
    inline Vec4 Magenta()     { return {1,0,1,1}; }
    inline Vec4 Orange()      { return {1,0.5f,0,1}; }
    inline Vec4 Gold()        { return {1,0.84f,0,1}; }
    inline Vec4 SkyBlue()     { return {0.53f,0.81f,0.98f,1}; }
    inline Vec4 DarkBlue()    { return {0.05f,0.05f,0.35f,1}; }
    inline Vec4 Gray(float v) { return {v,v,v,1}; }
    inline Vec4 Transparent() { return {0,0,0,0}; }
    inline Vec4 fromHSV(float h, float s, float v) {
        float c=v*s, x=c*(1-fabsf(fmodf(h/60.0f,2)-1)), m=v-c;
        float r=0,g=0,b=0;
        if      (h<60)  {r=c;g=x;}
        else if (h<120) {r=x;g=c;}
        else if (h<180) {g=c;b=x;}
        else if (h<240) {g=x;b=c;}
        else if (h<300) {r=x;b=c;}
        else            {r=c;b=x;}
        return {r+m,g+m,b+m,1};
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Noise (value noise for procedural generation)
// ─────────────────────────────────────────────────────────────────────────────
namespace Noise {
    inline float hash1(float n) {
        return fract(sinf(n) * 43758.5453123f);
    }
    inline float hash2(float x, float y) {
        return fract(sinf(x*127.1f + y*311.7f) * 43758.5453123f);
    }
    inline float value1D(float x) {
        float i = floorf(x);
        float f = fract(x);
        float u = f*f*(3.0f-2.0f*f);
        return mix(hash1(i), hash1(i+1.0f), u);
    }
    inline float value2D(float x, float y) {
        float ix=floorf(x), iy=floorf(y);
        float fx=fract(x),  fy=fract(y);
        float ux=fx*fx*(3-2*fx), uy=fy*fy*(3-2*fy);
        float a=hash2(ix,iy), b=hash2(ix+1,iy);
        float c=hash2(ix,iy+1), d=hash2(ix+1,iy+1);
        return mix(mix(a,b,ux),mix(c,d,ux),uy);
    }
    inline float fbm(float x, float y, int octaves=4) {
        float v=0, a=0.5f, freq=1;
        for (int i=0;i<octaves;i++) {
            v += a * value2D(x*freq, y*freq);
            a *= 0.5f; freq *= 2.0f;
        }
        return v;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Transform (TRS)
// ─────────────────────────────────────────────────────────────────────────────
struct Transform {
    Vec3 position;
    Quat rotation;
    Vec3 scale{1,1,1};

    Mat4 toMat4() const {
        return Mat4::Translation(position) * rotation.toMat4() * Mat4::Scale(scale);
    }
    Vec3 forward() const { return rotation.rotate(Vec3::Forward()); }
    Vec3 right()   const { return rotation.rotate(Vec3::Right());   }
    Vec3 up()      const { return rotation.rotate(Vec3::Up());      }

    static Transform Identity() { return {}; }
    static Transform lerp(const Transform& a, const Transform& b, float t) {
        return { a.position.lerp(b.position,t), Quat::Slerp(a.rotation,b.rotation,t),
                 a.scale.lerp(b.scale,t) };
    }
};

// ─────────────────────────────────────────────────────────────────────────────
//  Easing functions
// ─────────────────────────────────────────────────────────────────────────────
namespace Ease {
    inline float inQuad(float t)    { return t*t; }
    inline float outQuad(float t)   { return t*(2-t); }
    inline float inOutQuad(float t) { return t<0.5f?2*t*t:(-1+(4-2*t)*t); }
    inline float inCubic(float t)   { return t*t*t; }
    inline float outCubic(float t)  { float s=1-t; return 1-s*s*s; }
    inline float inOutCubic(float t){ return t<0.5f?4*t*t*t:(1+(t-1)*(2*t-2)*(2*t-2)*4); }
    inline float inElastic(float t) {
        if (t==0||t==1) return t;
        return -powf(2,10*t-10)*sinf((t*10-10.75f)*(TWO_PI/3));
    }
    inline float outElastic(float t) {
        if (t==0||t==1) return t;
        return powf(2,-10*t)*sinf((t*10-0.75f)*(TWO_PI/3))+1;
    }
    inline float outBounce(float t) {
        if (t<1/2.75f)      return 7.5625f*t*t;
        else if(t<2/2.75f)  { t-=1.5f/2.75f;   return 7.5625f*t*t+0.75f; }
        else if(t<2.5f/2.75f){t-=2.25f/2.75f;  return 7.5625f*t*t+0.9375f;}
        else                 { t-=2.625f/2.75f; return 7.5625f*t*t+0.984375f;}
    }
    inline float inBack(float t,float s=1.70158f){ return t*t*((s+1)*t-s); }
    inline float outBack(float t,float s=1.70158f){ float t2=t-1; return t2*t2*((s+1)*t2+s)+1;}
}
