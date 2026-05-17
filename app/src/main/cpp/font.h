#pragma once
#include "math_utils.h"
#include "gl_utils.h"
#include "texture.h"
#include <string>
#include <vector>

// ─────────────────────────────────────────────────────────────────────────────
//  FontRenderer  — batched 2D bitmap-font text rendering (SDF atlas)
// ─────────────────────────────────────────────────────────────────────────────
enum class TextAlign { Left, Center, Right };

struct GlyphVertex {
    float x, y, u, v;
    float r, g, b, a;
};

class FontRenderer {
public:
    FontRenderer() = default;
    ~FontRenderer() { destroy(); }

    bool init();   // creates VAO/VBO, links to shader
    void destroy();

    // Set orthographic projection (call on resize)
    void setOrtho(const Mat4& ortho);

    // Begin/end text batch
    void beginBatch();
    void endBatch();   // uploads vertices + draws

    // Add text to current batch
    void drawText(const std::string& text,
                  float x, float y,
                  float size,
                  const Vec4& color   = {1,1,1,1},
                  TextAlign   align   = TextAlign::Left,
                  float       spacing = 0.0f);

    // Measure text width in pixels (before scaling)
    float measureWidth(const std::string& text, float size, float spacing = 0.0f) const;

    // Draw number as large 7-segment-style glyphs
    void drawScore(int64_t score, float cx, float y, float size, const Vec4& color);

    // SDF smoothness (0.05 = crisp, 0.15 = blurry anti-alias)
    float smoothness = 0.08f;

private:
    static constexpr int ATLAS_COLS  = 16;
    static constexpr int ATLAS_ROWS  = 6;
    static constexpr int GLYPH_W     = 256 / ATLAS_COLS;   // 16px
    static constexpr int GLYPH_H     = 256 / ATLAS_ROWS;   // 42px
    static constexpr float ATLAS_SIZE= 256.0f;

    struct GlyphInfo {
        float u0, v0, u1, v1;    // atlas UVs
        float advance;             // normalized advance
    };

    GlyphInfo  m_glyphs[128];

    GLuint  m_vao = 0;
    GLuint  m_vbo = 0;

    std::vector<GlyphVertex> m_batch;
    Mat4    m_ortho;

    void buildGlyphTable();
    void pushGlyph(float x, float y, float w, float h,
                   const GlyphInfo& g, const Vec4& color);
    void flush();
};
