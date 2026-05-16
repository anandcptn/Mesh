#pragma once
#include "math_utils.h"
#include "gl_utils.h"
#include <string>
#include <unordered_map>

// ─────────────────────────────────────────────────────────────────────────────
//  ShaderProgram — compiles, links, and manages uniform uploads
// ─────────────────────────────────────────────────────────────────────────────
class ShaderProgram {
public:
    ShaderProgram() = default;
    ~ShaderProgram() { destroy(); }

    bool compile(const char* vertSrc, const char* fragSrc, const char* debugName = "");
    void destroy();

    void use()   { glUseProgram(m_prog); }
    GLuint id()  const { return m_prog; }
    bool   valid() const { return m_prog != 0; }

    // Uniform setters
    void setInt  (const char* name, int v);
    void setFloat(const char* name, float v);
    void setVec2 (const char* name, const Vec2& v);
    void setVec3 (const char* name, const Vec3& v);
    void setVec4 (const char* name, const Vec4& v);
    void setMat4 (const char* name, const Mat4& m, bool transpose = false);
    void setIntArr(const char* name, int count, const int* v);

    // Cached uniform location
    GLint loc(const char* name);

    // Bind a UBO block
    void bindUniformBlock(const char* blockName, GLuint bindingPoint);

private:
    GLuint m_prog = 0;
    std::unordered_map<std::string, GLint> m_cache;

    GLuint compileStage(GLenum type, const char* src, const char* debugName);
};

// ─────────────────────────────────────────────────────────────────────────────
//  ShaderLibrary — named shader store (singleton)
// ─────────────────────────────────────────────────────────────────────────────
class ShaderLibrary {
public:
    static ShaderLibrary& get();
    void init();        // compile all built-in shaders
    void destroy();

    ShaderProgram& shadow();    // depth-only shadow pass
    ShaderProgram& lit();       // Blinn-Phong + shadow + normal map
    ShaderProgram& sky();       // procedural skybox/gradient
    ShaderProgram& unlit();     // simple unlit + vertex colour
    ShaderProgram& particle();  // instanced point-sprite particles
    ShaderProgram& ui();        // 2D UI / HUD (ortho, textured + colour)
    ShaderProgram& text();      // bitmap font
    ShaderProgram& blur();      // separable Gaussian blur (bloom)
    ShaderProgram& tonemap();   // HDR tonemap + bloom composite
    ShaderProgram& ground();    // ground with procedural lane markings
    ShaderProgram& trail();     // player speed trail ribbons

private:
    ShaderLibrary() = default;
    ShaderProgram m_shadow, m_lit, m_sky, m_unlit, m_particle;
    ShaderProgram m_ui, m_text, m_blur, m_tonemap, m_ground, m_trail;
};
