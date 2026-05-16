#pragma once
#include "gl_utils.h"
#include <string>
#include <unordered_map>
#include <vector>
#include <cstdint>

// ─────────────────────────────────────────────────────────────────────────────
//  Texture2D — owns one OpenGL texture object
// ─────────────────────────────────────────────────────────────────────────────
class Texture2D {
public:
    Texture2D() = default;
    ~Texture2D() { destroy(); }

    // Upload from raw RGBA8 pixels
    bool create(int w, int h, const uint8_t* rgba,
                GLenum wrapS = GL_REPEAT, GLenum wrapT = GL_REPEAT,
                bool   mips  = true);

    // Upload floating-point data (e.g. HDR)
    bool createF(int w, int h, const float* rgba16);

    void destroy();
    void bind(int unit = 0) const;

    GLuint id()     const { return m_id; }
    int    width()  const { return m_w; }
    int    height() const { return m_h; }
    bool   valid()  const { return m_id != 0; }

private:
    GLuint m_id = 0;
    int    m_w  = 0;
    int    m_h  = 0;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Procedural texture generators
// ─────────────────────────────────────────────────────────────────────────────
namespace ProceduralTex {
    // 1-pixel white
    void makeWhite(Texture2D& tex);
    // Solid colour
    void makeSolid(Texture2D& tex, uint8_t r, uint8_t g, uint8_t b, uint8_t a=255);
    // Checkerboard
    void makeChecker(Texture2D& tex, int size, uint32_t colA, uint32_t colB);
    // Asphalt/road surface
    void makeAsphalt(Texture2D& tex, int size=256);
    // Concrete/building facade
    void makeConcrete(Texture2D& tex, int size=256);
    // Metal/grid
    void makeMetal(Texture2D& tex, int size=256);
    // Coin/gold gradient disc
    void makeCoinTexture(Texture2D& tex, int size=64);
    // Particle softcircle
    void makeParticleSprite(Texture2D& tex, int size=64);
    // Neon glow strip (horizontal gradient)
    void makeNeonStrip(Texture2D& tex, uint8_t r, uint8_t g, uint8_t b, int size=128);
    // Building window grid
    void makeBuildingWindows(Texture2D& tex, int size=256);
    // Ground/grass
    void makeGrass(Texture2D& tex, int size=256);
    // Wood planks
    void makeWood(Texture2D& tex, int size=256);
    // Normal map (flat, pointing up)
    void makeFlatNormal(Texture2D& tex);
    // SDF glyph atlas for font
    void makeFontAtlas(Texture2D& tex);
}

// ─────────────────────────────────────────────────────────────────────────────
//  TextureCache — named texture cache (singleton)
// ─────────────────────────────────────────────────────────────────────────────
class TextureCache {
public:
    static TextureCache& get();
    void init();   // creates all procedural textures
    void destroy();

    Texture2D& white();
    Texture2D& asphalt();
    Texture2D& concrete();
    Texture2D& metal();
    Texture2D& coin();
    Texture2D& particle();
    Texture2D& neonRed();
    Texture2D& neonBlue();
    Texture2D& neonGold();
    Texture2D& buildingA();
    Texture2D& buildingB();
    Texture2D& grass();
    Texture2D& wood();
    Texture2D& flatNormal();
    Texture2D& fontAtlas();
    Texture2D& checker();

private:
    TextureCache() = default;
    Texture2D m_white, m_asphalt, m_concrete, m_metal, m_coin, m_particle;
    Texture2D m_neonR, m_neonB, m_neonG;
    Texture2D m_bldA, m_bldB, m_grass, m_wood;
    Texture2D m_flatNormal, m_fontAtlas, m_checker;
};
