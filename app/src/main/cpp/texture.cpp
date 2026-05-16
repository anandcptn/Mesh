#include "texture.h"
#include "gl_utils.h"
#include "math_utils.h"
#include <cstring>
#include <cmath>
#include <cstdlib>

// ─────────────────────────────────────────────────────────────────────────────
//  Texture2D
// ─────────────────────────────────────────────────────────────────────────────
bool Texture2D::create(int w, int h, const uint8_t* rgba,
                       GLenum wrapS, GLenum wrapT, bool mips) {
    destroy();
    m_w = w; m_h = h;
    glGenTextures(1, &m_id);
    glBindTexture(GL_TEXTURE_2D, m_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    if (mips) {
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapS);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapT);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

bool Texture2D::createF(int w, int h, const float* rgba16) {
    destroy();
    m_w = w; m_h = h;
    glGenTextures(1, &m_id);
    glBindTexture(GL_TEXTURE_2D, m_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0,
                 GL_RGBA, GL_FLOAT, rgba16);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void Texture2D::destroy() {
    if (m_id) { glDeleteTextures(1, &m_id); m_id = 0; }
}

void Texture2D::bind(int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, m_id);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Pixel helpers
// ─────────────────────────────────────────────────────────────────────────────
static inline void setPixel(std::vector<uint8_t>& buf, int w, int x, int y,
                             uint8_t r, uint8_t g, uint8_t b, uint8_t a=255) {
    int i = (y*w + x)*4;
    buf[i]=r; buf[i+1]=g; buf[i+2]=b; buf[i+3]=a;
}
static inline uint8_t clamp8(float v) {
    int i = (int)(v*255.0f);
    return (uint8_t)(i<0?0:(i>255?255:i));
}

// Value noise helper
static float vnoise(float x, float y) {
    return Noise::value2D(x, y);
}

// ─────────────────────────────────────────────────────────────────────────────
//  ProceduralTex implementations
// ─────────────────────────────────────────────────────────────────────────────
namespace ProceduralTex {

void makeWhite(Texture2D& tex) {
    uint8_t px[4] = {255,255,255,255};
    tex.create(1,1,px,GL_REPEAT,GL_REPEAT,false);
}

void makeSolid(Texture2D& tex, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    uint8_t px[4] = {r,g,b,a};
    tex.create(1,1,px,GL_REPEAT,GL_REPEAT,false);
}

void makeChecker(Texture2D& tex, int size, uint32_t colA, uint32_t colB) {
    int N = size;
    std::vector<uint8_t> buf(N*N*4);
    for (int y=0;y<N;y++) for (int x=0;x<N;x++) {
        bool on = ((x/(N/8)) + (y/(N/8))) % 2 == 0;
        uint32_t c = on ? colA : colB;
        setPixel(buf,N,x,y,(c>>16)&0xFF,(c>>8)&0xFF,c&0xFF,255);
    }
    tex.create(N,N,buf.data());
}

void makeAsphalt(Texture2D& tex, int size) {
    std::vector<uint8_t> buf(size*size*4);
    for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
        float fx = x/(float)size, fy = y/(float)size;
        float n  = vnoise(fx*8.0f, fy*8.0f) * 0.15f +
                   vnoise(fx*24.0f, fy*24.0f) * 0.05f;
        float v  = 0.22f + n;
        // occasional bright pebbles
        float grain = vnoise(fx*64.0f, fy*64.0f);
        if (grain > 0.85f) v += 0.08f;
        uint8_t c = clamp8(v);
        setPixel(buf,size,x,y,c,c,c+4,255);
    }
    tex.create(size,size,buf.data());
}

void makeConcrete(Texture2D& tex, int size) {
    std::vector<uint8_t> buf(size*size*4);
    for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
        float fx=x/(float)size, fy=y/(float)size;
        float n = Noise::fbm(fx*4,fy*4,3);
        float v = 0.55f + n * 0.12f;
        // Horizontal panel lines every 32px
        float lineY = fract(fy * 8.0f);
        if (lineY < 0.04f) v -= 0.15f;
        float lineX = fract(fx * (4.0f + floor(fy*8)*1.3f));
        if (lineX < 0.02f) v -= 0.10f;
        uint8_t c = clamp8(v);
        setPixel(buf,size,x,y,c,c+2,c+5,255);
    }
    tex.create(size,size,buf.data());
}

void makeMetal(Texture2D& tex, int size) {
    std::vector<uint8_t> buf(size*size*4);
    for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
        float fx=x/(float)size, fy=y/(float)size;
        float streak = sinf(fx*80.0f)*0.04f + sinf(fy*12.0f)*0.02f;
        float n = vnoise(fx*16,fy*16)*0.05f;
        float v = 0.65f + streak + n;
        // grid lines
        if (fract(fx*8.0f)<0.06f || fract(fy*8.0f)<0.06f) v *= 0.7f;
        uint8_t c = clamp8(v);
        uint8_t r = clamp8(v*0.9f);
        setPixel(buf,size,x,y,r,r,c,255);
    }
    tex.create(size,size,buf.data());
}

void makeCoinTexture(Texture2D& tex, int size) {
    std::vector<uint8_t> buf(size*size*4);
    float cx=size/2.0f, cy=size/2.0f, rad=size*0.45f;
    for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
        float dx=x-cx, dy=y-cy;
        float d=sqrtf(dx*dx+dy*dy);
        if (d>rad) { setPixel(buf,size,x,y,0,0,0,0); continue; }
        float t = d/rad;
        // Gold gradient: bright centre, darker edge with rim highlight
        float rim = (d > rad*0.85f) ? 1.0f : 0.0f;
        float shine = 1.0f - t*0.4f;
        // Dollar '$' embossed centre (simplified: just a bright vertical bar)
        float barX = fabsf(dx/rad);
        float emboss = (barX<0.15f) ? 0.2f : 0.0f;
        uint8_t r = clamp8(0.9f*shine + emboss + rim*0.3f);
        uint8_t g = clamp8(0.72f*shine + emboss*0.5f + rim*0.2f);
        uint8_t b = clamp8(0.1f*shine + rim*0.1f);
        uint8_t a = (d < rad) ? 255 : 0;
        setPixel(buf,size,x,y,r,g,b,a);
    }
    tex.create(size,size,buf.data(),GL_CLAMP_TO_EDGE,GL_CLAMP_TO_EDGE);
}

void makeParticleSprite(Texture2D& tex, int size) {
    std::vector<uint8_t> buf(size*size*4);
    float cx=size/2.0f, cy=size/2.0f, rad=size*0.5f;
    for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
        float dx=x-cx, dy=y-cy;
        float d=sqrtf(dx*dx+dy*dy)/rad;
        float alpha = 1.0f - smoothstep(0.5f,1.0f,d);
        alpha = alpha*alpha;
        uint8_t a = clamp8(alpha);
        setPixel(buf,size,x,y,255,255,255,a);
    }
    tex.create(size,size,buf.data(),GL_CLAMP_TO_EDGE,GL_CLAMP_TO_EDGE,false);
}

void makeNeonStrip(Texture2D& tex, uint8_t r, uint8_t g, uint8_t b, int size) {
    std::vector<uint8_t> buf(size*size*4);
    for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
        float t = (float)x / size;
        float alpha = sinf(t * PI);
        float glow  = powf(alpha, 2.0f);
        setPixel(buf,size,x,y,r,g,b,clamp8(glow));
    }
    tex.create(size,size,buf.data(),GL_CLAMP_TO_EDGE,GL_CLAMP_TO_EDGE,false);
}

void makeBuildingWindows(Texture2D& tex, int size) {
    std::vector<uint8_t> buf(size*size*4);
    // Dark facade with lit windows
    for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
        int wx = x % (size/8), wy = y % (size/8);
        int wSize = size/8;
        bool window = wx > 1 && wx < wSize-2 && wy > 1 && wy < wSize-2;
        // random window lit state
        int col = (x/wSize), row = (y/wSize);
        bool lit = Noise::hash2((float)col,(float)row) > 0.4f;
        if (window && lit) {
            // warm window light
            float flicker = 0.85f + Noise::hash2(col*7.3f,row*5.1f)*0.15f;
            setPixel(buf,size,x,y,
                     clamp8(0.9f*flicker),clamp8(0.8f*flicker),clamp8(0.4f*flicker),255);
        } else if (window) {
            setPixel(buf,size,x,y,15,15,25,255);
        } else {
            float n = Noise::value2D(x/(float)size*8,y/(float)size*8)*0.05f;
            uint8_t v = clamp8(0.18f + n);
            setPixel(buf,size,x,y,v,v,v+4,255);
        }
    }
    tex.create(size,size,buf.data());
}

void makeGrass(Texture2D& tex, int size) {
    std::vector<uint8_t> buf(size*size*4);
    for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
        float fx=x/(float)size, fy=y/(float)size;
        float n = Noise::fbm(fx*6,fy*6,4);
        float r = clamp8(0.15f + n*0.1f);
        float g = clamp8(0.35f + n*0.2f);
        float b = clamp8(0.08f + n*0.05f);
        setPixel(buf,size,x,y,r,g,b,255);
    }
    tex.create(size,size,buf.data());
}

void makeWood(Texture2D& tex, int size) {
    std::vector<uint8_t> buf(size*size*4);
    for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
        float fx=x/(float)size*3, fy=y/(float)size;
        float ring = sinf((fx + Noise::value2D(fx,fy)*0.3f)*PI*8.0f)*0.5f+0.5f;
        float n    = Noise::value2D(fx*16,fy*16)*0.1f;
        float v    = 0.4f + ring*0.2f + n;
        setPixel(buf,size,x,y,clamp8(v*0.75f),clamp8(v*0.5f),clamp8(v*0.25f),255);
    }
    tex.create(size,size,buf.data());
}

void makeFlatNormal(Texture2D& tex) {
    // Normal pointing straight up: (0,0,1) → encoded as (128,128,255)
    uint8_t px[4] = {128,128,255,255};
    tex.create(1,1,px,GL_REPEAT,GL_REPEAT,false);
}

// Simple SDF-like font atlas (8x8 bitmap font, 16 glyphs wide × 6 high = 96 chars)
// We generate a 128x128 texture with white circles to fake an atlas
// In a real project you'd embed a proper font bitmap
void makeFontAtlas(Texture2D& tex) {
    const int SIZE   = 256;
    const int COLS   = 16;
    const int ROWS   = 6;
    const int GW     = SIZE / COLS;   // 16
    const int GH     = SIZE / ROWS;   // ~42

    std::vector<uint8_t> buf(SIZE*SIZE*4, 0);

    // Embed a minimal 5×7 pixel font for ASCII 32-127
    // Stored as bitmasks (5 columns, rows top to bottom)
    static const uint8_t glyphData[96][5] = {
        {0x00,0x00,0x00,0x00,0x00}, // 32 space
        {0x00,0x00,0x5F,0x00,0x00}, // 33 !
        {0x00,0x07,0x00,0x07,0x00}, // 34 "
        {0x14,0x7F,0x14,0x7F,0x14}, // 35 #
        {0x24,0x2A,0x7F,0x2A,0x12}, // 36 $
        {0x23,0x13,0x08,0x64,0x62}, // 37 %
        {0x36,0x49,0x55,0x22,0x50}, // 38 &
        {0x00,0x05,0x03,0x00,0x00}, // 39 '
        {0x00,0x1C,0x22,0x41,0x00}, // 40 (
        {0x00,0x41,0x22,0x1C,0x00}, // 41 )
        {0x14,0x08,0x3E,0x08,0x14}, // 42 *
        {0x08,0x08,0x3E,0x08,0x08}, // 43 +
        {0x00,0x50,0x30,0x00,0x00}, // 44 ,
        {0x08,0x08,0x08,0x08,0x08}, // 45 -
        {0x00,0x60,0x60,0x00,0x00}, // 46 .
        {0x20,0x10,0x08,0x04,0x02}, // 47 /
        {0x3E,0x51,0x49,0x45,0x3E}, // 48 0
        {0x00,0x42,0x7F,0x40,0x00}, // 49 1
        {0x42,0x61,0x51,0x49,0x46}, // 50 2
        {0x21,0x41,0x45,0x4B,0x31}, // 51 3
        {0x18,0x14,0x12,0x7F,0x10}, // 52 4
        {0x27,0x45,0x45,0x45,0x39}, // 53 5
        {0x3C,0x4A,0x49,0x49,0x30}, // 54 6
        {0x01,0x71,0x09,0x05,0x03}, // 55 7
        {0x36,0x49,0x49,0x49,0x36}, // 56 8
        {0x06,0x49,0x49,0x29,0x1E}, // 57 9
        {0x00,0x36,0x36,0x00,0x00}, // 58 :
        {0x00,0x56,0x36,0x00,0x00}, // 59 ;
        {0x08,0x14,0x22,0x41,0x00}, // 60 <
        {0x14,0x14,0x14,0x14,0x14}, // 61 =
        {0x00,0x41,0x22,0x14,0x08}, // 62 >
        {0x02,0x01,0x51,0x09,0x06}, // 63 ?
        {0x32,0x49,0x79,0x41,0x3E}, // 64 @
        {0x7E,0x11,0x11,0x11,0x7E}, // 65 A
        {0x7F,0x49,0x49,0x49,0x36}, // 66 B
        {0x3E,0x41,0x41,0x41,0x22}, // 67 C
        {0x7F,0x41,0x41,0x22,0x1C}, // 68 D
        {0x7F,0x49,0x49,0x49,0x41}, // 69 E
        {0x7F,0x09,0x09,0x09,0x01}, // 70 F
        {0x3E,0x41,0x49,0x49,0x7A}, // 71 G
        {0x7F,0x08,0x08,0x08,0x7F}, // 72 H
        {0x00,0x41,0x7F,0x41,0x00}, // 73 I
        {0x20,0x40,0x41,0x3F,0x01}, // 74 J
        {0x7F,0x08,0x14,0x22,0x41}, // 75 K
        {0x7F,0x40,0x40,0x40,0x40}, // 76 L
        {0x7F,0x02,0x0C,0x02,0x7F}, // 77 M
        {0x7F,0x04,0x08,0x10,0x7F}, // 78 N
        {0x3E,0x41,0x41,0x41,0x3E}, // 79 O
        {0x7F,0x09,0x09,0x09,0x06}, // 80 P
        {0x3E,0x41,0x51,0x21,0x5E}, // 81 Q
        {0x7F,0x09,0x19,0x29,0x46}, // 82 R
        {0x46,0x49,0x49,0x49,0x31}, // 83 S
        {0x01,0x01,0x7F,0x01,0x01}, // 84 T
        {0x3F,0x40,0x40,0x40,0x3F}, // 85 U
        {0x1F,0x20,0x40,0x20,0x1F}, // 86 V
        {0x3F,0x40,0x38,0x40,0x3F}, // 87 W
        {0x63,0x14,0x08,0x14,0x63}, // 88 X
        {0x07,0x08,0x70,0x08,0x07}, // 89 Y
        {0x61,0x51,0x49,0x45,0x43}, // 90 Z
        {0x00,0x7F,0x41,0x41,0x00}, // 91 [
        {0x02,0x04,0x08,0x10,0x20}, // 92 backslash
        {0x00,0x41,0x41,0x7F,0x00}, // 93 ]
        {0x04,0x02,0x01,0x02,0x04}, // 94 ^
        {0x40,0x40,0x40,0x40,0x40}, // 95 _
        {0x00,0x01,0x02,0x04,0x00}, // 96 `
        {0x20,0x54,0x54,0x54,0x78}, // 97 a
        {0x7F,0x48,0x44,0x44,0x38}, // 98 b
        {0x38,0x44,0x44,0x44,0x20}, // 99 c
        {0x38,0x44,0x44,0x48,0x7F}, // 100 d
        {0x38,0x54,0x54,0x54,0x18}, // 101 e
        {0x08,0x7E,0x09,0x01,0x02}, // 102 f
        {0x0C,0x52,0x52,0x52,0x3E}, // 103 g
        {0x7F,0x08,0x04,0x04,0x78}, // 104 h
        {0x00,0x44,0x7D,0x40,0x00}, // 105 i
        {0x20,0x40,0x44,0x3D,0x00}, // 106 j
        {0x7F,0x10,0x28,0x44,0x00}, // 107 k
        {0x00,0x41,0x7F,0x40,0x00}, // 108 l
        {0x7C,0x04,0x18,0x04,0x78}, // 109 m
        {0x7C,0x08,0x04,0x04,0x78}, // 110 n
        {0x38,0x44,0x44,0x44,0x38}, // 111 o
        {0x7C,0x14,0x14,0x14,0x08}, // 112 p
        {0x08,0x14,0x14,0x18,0x7C}, // 113 q
        {0x7C,0x08,0x04,0x04,0x08}, // 114 r
        {0x48,0x54,0x54,0x54,0x20}, // 115 s
        {0x04,0x3F,0x44,0x40,0x20}, // 116 t
        {0x3C,0x40,0x40,0x20,0x7C}, // 117 u
        {0x1C,0x20,0x40,0x20,0x1C}, // 118 v
        {0x3C,0x40,0x30,0x40,0x3C}, // 119 w
        {0x44,0x28,0x10,0x28,0x44}, // 120 x
        {0x0C,0x50,0x50,0x50,0x3C}, // 121 y
        {0x44,0x64,0x54,0x4C,0x44}, // 122 z
        {0x00,0x08,0x36,0x41,0x00}, // 123 {
        {0x00,0x00,0x7F,0x00,0x00}, // 124 |
        {0x00,0x41,0x36,0x08,0x00}, // 125 }
        {0x10,0x08,0x08,0x10,0x08}, // 126 ~
        {0x78,0x46,0x41,0x46,0x78}, // 127 DEL (draw as box)
    };

    // Render each glyph into the atlas as a simple SDF approximation
    for (int ch=0; ch<96; ch++) {
        int col = ch % COLS;
        int row = ch / COLS;
        int ox  = col * GW;
        int oy  = row * GH;

        for (int py=0; py<GH; py++) for (int px=0; px<GW; px++) {
            // Map pixel to glyph coordinate
            int gx = (px * 5) / GW;
            int gy = (py * 7) / GH;
            bool lit = (gx < 5) && (gy < 7) && ((glyphData[ch][gx] >> gy) & 1);
            uint8_t v = lit ? 255 : 0;
            // Simple box-blur for SDF approximation
            // Sample neighbourhood
            float acc = 0;
            for (int dy=-1;dy<=1;dy++) for (int dx=-1;dx<=1;dx++) {
                int nx = ((px+dx)*5)/GW, ny = ((py+dy)*7)/GH;
                if (nx>=0&&nx<5&&ny>=0&&ny<7)
                    acc += (glyphData[ch][nx]>>ny)&1 ? 1.0f : 0.0f;
            }
            float sdf = acc / 9.0f;
            int imgX = ox+px, imgY = oy+py;
            if (imgX<SIZE && imgY<SIZE) {
                int idx = (imgY*SIZE+imgX)*4;
                buf[idx]  =255; buf[idx+1]=255; buf[idx+2]=255;
                buf[idx+3]=clamp8(sdf);
            }
        }
    }

    tex.create(SIZE,SIZE,buf.data(),GL_CLAMP_TO_EDGE,GL_CLAMP_TO_EDGE,false);
}

} // namespace ProceduralTex

// ─────────────────────────────────────────────────────────────────────────────
//  TextureCache
// ─────────────────────────────────────────────────────────────────────────────
TextureCache& TextureCache::get() { static TextureCache tc; return tc; }

void TextureCache::init() {
    LOGI("TextureCache: generating procedural textures...");
    ProceduralTex::makeWhite(m_white);
    ProceduralTex::makeAsphalt(m_asphalt);
    ProceduralTex::makeConcrete(m_concrete);
    ProceduralTex::makeMetal(m_metal);
    ProceduralTex::makeCoinTexture(m_coin);
    ProceduralTex::makeParticleSprite(m_particle);
    ProceduralTex::makeNeonStrip(m_neonR, 255, 80,  80);
    ProceduralTex::makeNeonStrip(m_neonB,  80, 160, 255);
    ProceduralTex::makeNeonStrip(m_neonG, 255, 200,  50);
    ProceduralTex::makeBuildingWindows(m_bldA, 256);
    ProceduralTex::makeBuildingWindows(m_bldB, 256);
    ProceduralTex::makeGrass(m_grass);
    ProceduralTex::makeWood(m_wood);
    ProceduralTex::makeFlatNormal(m_flatNormal);
    ProceduralTex::makeFontAtlas(m_fontAtlas);
    ProceduralTex::makeChecker(m_checker, 256, 0xFF888888, 0xFF444444);
    LOGI("TextureCache: done");
}

void TextureCache::destroy() {
    m_white.destroy(); m_asphalt.destroy(); m_concrete.destroy();
    m_metal.destroy(); m_coin.destroy(); m_particle.destroy();
    m_neonR.destroy(); m_neonB.destroy(); m_neonG.destroy();
    m_bldA.destroy(); m_bldB.destroy(); m_grass.destroy(); m_wood.destroy();
    m_flatNormal.destroy(); m_fontAtlas.destroy(); m_checker.destroy();
}

Texture2D& TextureCache::white()      { return m_white; }
Texture2D& TextureCache::asphalt()    { return m_asphalt; }
Texture2D& TextureCache::concrete()   { return m_concrete; }
Texture2D& TextureCache::metal()      { return m_metal; }
Texture2D& TextureCache::coin()       { return m_coin; }
Texture2D& TextureCache::particle()   { return m_particle; }
Texture2D& TextureCache::neonRed()    { return m_neonR; }
Texture2D& TextureCache::neonBlue()   { return m_neonB; }
Texture2D& TextureCache::neonGold()   { return m_neonG; }
Texture2D& TextureCache::buildingA()  { return m_bldA; }
Texture2D& TextureCache::buildingB()  { return m_bldB; }
Texture2D& TextureCache::grass()      { return m_grass; }
Texture2D& TextureCache::wood()       { return m_wood; }
Texture2D& TextureCache::flatNormal() { return m_flatNormal; }
Texture2D& TextureCache::fontAtlas()  { return m_fontAtlas; }
Texture2D& TextureCache::checker()    { return m_checker; }
