#include "font.h"
#include "shader.h"
#include "gl_utils.h"
#include <cstring>
#include <cstdio>

bool FontRenderer::init() {
    // VAO / VBO for batched glyph quads
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    // allocate max space (4 verts * 4096 glyphs)
    glBufferData(GL_ARRAY_BUFFER, sizeof(GlyphVertex) * 4 * 4096, nullptr, GL_DYNAMIC_DRAW);

    // pos(x,y)  uv(u,v)  color(r,g,b,a)
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(GlyphVertex),
                          (void*)offsetof(GlyphVertex, x));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(GlyphVertex),
                          (void*)offsetof(GlyphVertex, u));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(GlyphVertex),
                          (void*)offsetof(GlyphVertex, r));

    glBindVertexArray(0);

    buildGlyphTable();
    m_ortho = Mat4::Ortho(0, 1080, 0, 1920, -1, 1);
    return true;
}

void FontRenderer::destroy() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    m_vao = m_vbo = 0;
}

void FontRenderer::setOrtho(const Mat4& ortho) { m_ortho = ortho; }

void FontRenderer::buildGlyphTable() {
    // Atlas layout: 16 cols × 6 rows, covering ASCII 32–127
    for (int ch = 32; ch < 128; ch++) {
        int idx  = ch - 32;
        int col  = idx % ATLAS_COLS;
        int row  = idx / ATLAS_COLS;
        float u0 = (float)(col * GLYPH_W) / ATLAS_SIZE;
        float v0 = (float)(row * GLYPH_H) / ATLAS_SIZE;
        float u1 = u0 + (float)GLYPH_W / ATLAS_SIZE;
        float v1 = v0 + (float)GLYPH_H / ATLAS_SIZE;
        m_glyphs[ch] = { u0, v0, u1, v1, 0.65f };
    }
    // Wider chars
    m_glyphs['W'].advance = 0.85f;
    m_glyphs['M'].advance = 0.85f;
    m_glyphs['i'].advance = 0.35f;
    m_glyphs['l'].advance = 0.35f;
    m_glyphs['1'].advance = 0.45f;
    m_glyphs['.'].advance = 0.35f;
    m_glyphs[','].advance = 0.35f;
    m_glyphs[' '].advance = 0.45f;
}

void FontRenderer::pushGlyph(float x, float y, float w, float h,
                              const GlyphInfo& g, const Vec4& c) {
    // Two triangles (6 verts as 3+3, but we'll use indexed-quad expansion in flush)
    GlyphVertex v[4];
    v[0]={x,   y,   g.u0,g.v0, c.x,c.y,c.z,c.w};
    v[1]={x+w, y,   g.u1,g.v0, c.x,c.y,c.z,c.w};
    v[2]={x+w, y+h, g.u1,g.v1, c.x,c.y,c.z,c.w};
    v[3]={x,   y+h, g.u0,g.v1, c.x,c.y,c.z,c.w};
    // Expand to 6 verts
    m_batch.push_back(v[0]); m_batch.push_back(v[1]); m_batch.push_back(v[2]);
    m_batch.push_back(v[0]); m_batch.push_back(v[2]); m_batch.push_back(v[3]);
}

void FontRenderer::beginBatch() {
    m_batch.clear();
}

void FontRenderer::endBatch() {
    flush();
}

void FontRenderer::flush() {
    if (m_batch.empty()) return;

    auto& sh = ShaderLibrary::get().text();
    sh.use();
    sh.setMat4("uOrtho", m_ortho);
    sh.setInt("uFontAtlas", 0);
    sh.setFloat("uSmoothness", smoothness);

    TextureCache::get().fontAtlas().bind(0);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    size_t byteSize = m_batch.size() * sizeof(GlyphVertex);
    // If too large, draw in chunks
    size_t maxVerts = 4096 * 6;
    size_t drawn    = 0;

    while (drawn < m_batch.size()) {
        size_t chunk = std::min(m_batch.size() - drawn, maxVerts);
        glBufferSubData(GL_ARRAY_BUFFER, 0,
                        chunk * sizeof(GlyphVertex), &m_batch[drawn]);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)chunk);
        drawn += chunk;
    }

    glBindVertexArray(0);
    m_batch.clear();
}

float FontRenderer::measureWidth(const std::string& text, float size, float spacing) const {
    float w = 0;
    for (char c : text) {
        if (c < 32 || c >= 128) continue;
        w += (m_glyphs[(uint8_t)c].advance + spacing) * size;
    }
    return w;
}

void FontRenderer::drawText(const std::string& text,
                            float x, float y,
                            float size,
                            const Vec4& color,
                            TextAlign align,
                            float spacing) {
    if (text.empty()) return;

    float totalW = measureWidth(text, size, spacing);
    float cursor = x;
    if      (align == TextAlign::Center) cursor = x - totalW * 0.5f;
    else if (align == TextAlign::Right)  cursor = x - totalW;

    float glyphH = size;
    float glyphW = size * 0.6f;  // aspect ratio of glyph cell

    for (char ch : text) {
        uint8_t c = (uint8_t)ch;
        if (c < 32 || c >= 128) { cursor += size * 0.4f; continue; }
        const GlyphInfo& g = m_glyphs[c];
        float gw = glyphW * (g.advance / 0.65f);
        pushGlyph(cursor, y, gw, glyphH, g, color);
        cursor += (g.advance + spacing) * size;
    }
}

void FontRenderer::drawScore(int64_t score, float cx, float y, float size, const Vec4& color) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%lld", (long long)score);
    drawText(buf, cx, y, size * 1.4f, color, TextAlign::Center, 0.05f);
}
