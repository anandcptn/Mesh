#include "shader.h"
#include "gl_utils.h"
#include <cstring>

// ─────────────────────────────────────────────────────────────────────────────
//  All GLSL ES 3.0 shader sources
// ─────────────────────────────────────────────────────────────────────────────

// ── Shadow depth pass ──────────────────────────────────────────────────────
static const char* kShadowVert = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=3) in vec4 aBone;  // for skeletal (unused here but aligned)
uniform mat4 uLightMVP;
void main() { gl_Position = uLightMVP * vec4(aPos, 1.0); }
)";
static const char* kShadowFrag = R"(#version 300 es
precision mediump float;
void main() { /* depth is written automatically */ }
)";

// ── Main lit shader (Blinn-Phong + shadow map + optional normal map) ────────
static const char* kLitVert = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
layout(location=3) in vec4 aTangent;
layout(location=4) in vec4 aColor;

uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat4 uNormalMat;
uniform mat4 uLightMVP;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out vec4 vLightSpacePos;
out mat3 vTBN;
out vec4 vColor;

void main() {
    vec4 world = uModel * vec4(aPos, 1.0);
    vWorldPos     = world.xyz;
    vNormal       = normalize(mat3(uNormalMat) * aNormal);
    vUV           = aUV;
    vColor        = aColor;
    vLightSpacePos= uLightMVP * world;

    vec3 T = normalize(mat3(uNormalMat) * aTangent.xyz);
    vec3 N = vNormal;
    T = normalize(T - dot(T, N) * N);
    vec3 B = cross(N, T) * aTangent.w;
    vTBN = mat3(T, B, N);

    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

static const char* kLitFrag = R"(#version 300 es
precision mediump float;

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec4 vLightSpacePos;
in mat3 vTBN;
in vec4 vColor;

uniform sampler2D   uAlbedo;
uniform sampler2D   uNormalMap;
uniform sampler2DShadow uShadowMap;
uniform samplerCube uEnvMap;

uniform vec3  uCamPos;
uniform vec3  uLightDir;    // directional light dir (world space, normalised)
uniform vec3  uLightColor;
uniform vec3  uAmbient;
uniform float uShininess;
uniform float uRoughness;
uniform float uMetallic;
uniform int   uHasNormalMap;
uniform int   uReceiveShadow;
uniform float uEmissive;
uniform vec4  uTintColor;

out vec4 fragColor;

float shadowPCF(vec3 lsPos) {
    vec3 proj = lsPos * 0.5 + 0.5;
    if (proj.z > 1.0) return 1.0;
    float bias = 0.002;
    proj.z -= bias;
    float shadow = 0.0;
    vec2 texelSize = vec2(1.0/2048.0);
    for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++) {
        shadow += texture(uShadowMap, proj + vec3(vec2(x,y)*texelSize, 0.0));
    }
    return shadow / 9.0;
}

void main() {
    vec4 albedo = texture(uAlbedo, vUV) * vColor * uTintColor;
    if (albedo.a < 0.05) discard;

    // Normal
    vec3 N = normalize(vNormal);
    if (uHasNormalMap == 1) {
        vec3 nm = texture(uNormalMap, vUV).rgb * 2.0 - 1.0;
        N = normalize(vTBN * nm);
    }

    // Lighting vectors
    vec3 L = normalize(-uLightDir);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 H = normalize(L + V);

    // Diffuse + specular (Blinn-Phong)
    float NdotL = max(dot(N, L), 0.0);
    float NdotH = max(dot(N, H), 0.0);
    float spec  = pow(NdotH, uShininess) * (1.0 - uRoughness);

    // Shadow
    float shadowFactor = 1.0;
    if (uReceiveShadow == 1) {
        shadowFactor = shadowPCF(vLightSpacePos.xyz / vLightSpacePos.w);
    }

    vec3 diffuse  = albedo.rgb * uLightColor * NdotL * shadowFactor;
    vec3 specular = uLightColor * spec * shadowFactor * uMetallic;
    vec3 ambient  = albedo.rgb * uAmbient;
    vec3 emissive = albedo.rgb * uEmissive;

    vec3 color = ambient + diffuse + specular + emissive;

    // Simple tone mapping
    color = color / (color + vec3(1.0));
    color = pow(color, vec3(1.0/2.2));

    fragColor = vec4(color, albedo.a);
}
)";

// ── Procedural sky ──────────────────────────────────────────────────────────
static const char* kSkyVert = R"(#version 300 es
layout(location=0) in vec3 aPos;
uniform mat4 uVP;
out vec3 vDir;
void main() {
    vDir = aPos;
    vec4 pos = uVP * vec4(aPos, 1.0);
    gl_Position = pos.xyww;
}
)";

static const char* kSkyFrag = R"(#version 300 es
precision mediump float;
in vec3 vDir;
uniform vec3  uSkyTop;
uniform vec3  uSkyHorizon;
uniform vec3  uSkyBottom;
uniform vec3  uSunDir;
uniform float uTimeOfDay;  // 0=night 0.5=noon 1=night
out vec4 fragColor;

float sunrise(float t){ return smoothstep(0.0,0.12,t)*smoothstep(0.45,0.25,t); }
float noon(float t)   { return smoothstep(0.1,0.3,t)*smoothstep(0.9,0.7,t); }

void main() {
    vec3 dir = normalize(vDir);
    float h  = dir.y;

    // Sky gradient
    vec3 sky = mix(uSkyHorizon, uSkyTop, max(h, 0.0));
    sky = mix(uSkyBottom, sky, step(0.0, h));

    // Sun disc
    float sunDot = max(dot(dir, normalize(-uSunDir)), 0.0);
    float sun    = pow(sunDot, 128.0) * 3.0;
    float glow   = pow(sunDot, 8.0) * 0.3;
    sky += vec3(1.0, 0.9, 0.7) * sun;
    sky += vec3(1.0, 0.6, 0.3) * glow;

    // Stars (night)
    float starFade = clamp(1.0 - uTimeOfDay * 2.0, 0.0, 1.0);
    float star = step(0.996, fract(sin(dot(dir.xy, vec2(127.1,311.7)))*43758.5));
    sky += vec3(star * starFade * 0.8);

    fragColor = vec4(sky, 1.0);
}
)";

// ── Unlit + vertex colour ───────────────────────────────────────────────────
static const char* kUnlitVert = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=2) in vec2 aUV;
layout(location=4) in vec4 aColor;
uniform mat4 uMVP;
out vec2 vUV;
out vec4 vColor;
void main() {
    vUV = aUV;
    vColor = aColor;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

static const char* kUnlitFrag = R"(#version 300 es
precision mediump float;
in vec2 vUV;
in vec4 vColor;
uniform sampler2D uAlbedo;
uniform int       uUseTexture;
uniform float     uAlpha;
out vec4 fragColor;
void main() {
    vec4 col = vColor;
    if (uUseTexture == 1) col *= texture(uAlbedo, vUV);
    col.a *= uAlpha;
    if (col.a < 0.01) discard;
    fragColor = col;
}
)";

// ── Particles (instanced point sprites) ────────────────────────────────────
static const char* kParticleVert = R"(#version 300 es
layout(location=0) in vec3 aPos;      // instance center
layout(location=1) in vec4 aColor;    // instance rgba
layout(location=2) in float aSize;    // instance size
layout(location=3) in float aRotation;// instance rotation
uniform mat4 uVP;
uniform vec3 uCamRight;
uniform vec3 uCamUp;
out vec4 vColor;
out float vRot;
void main() {
    vColor = aColor;
    vRot   = aRotation;
    gl_PointSize = aSize;
    gl_Position  = uVP * vec4(aPos, 1.0);
}
)";

static const char* kParticleFrag = R"(#version 300 es
precision mediump float;
in vec4  vColor;
in float vRot;
uniform sampler2D uSprite;
uniform int       uCircle;
out vec4 fragColor;
void main() {
    vec2 uv = gl_PointCoord;
    if (uCircle == 1) {
        float d = length(uv - 0.5) * 2.0;
        float alpha = 1.0 - smoothstep(0.6, 1.0, d);
        fragColor = vec4(vColor.rgb, vColor.a * alpha);
    } else {
        float c = cos(vRot), s = sin(vRot);
        vec2 centered = uv - 0.5;
        vec2 rotated  = vec2(c*centered.x - s*centered.y,
                             s*centered.x + c*centered.y) + 0.5;
        vec4 tex = texture(uSprite, rotated);
        fragColor = tex * vColor;
    }
    if (fragColor.a < 0.01) discard;
}
)";

// ── UI / HUD (ortho 2D) ────────────────────────────────────────────────────
static const char* kUIVert = R"(#version 300 es
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
layout(location=2) in vec4 aColor;
uniform mat4 uOrtho;
out vec2 vUV;
out vec4 vColor;
void main() {
    vUV   = aUV;
    vColor= aColor;
    gl_Position = uOrtho * vec4(aPos, 0.0, 1.0);
}
)";

static const char* kUIFrag = R"(#version 300 es
precision mediump float;
in vec2 vUV;
in vec4 vColor;
uniform sampler2D uTex;
uniform int       uHasTex;
uniform float     uCornerRadius;  // 0 = no rounding
uniform vec2      uSize;          // widget pixel size
out vec4 fragColor;

float roundedBox(vec2 uv, vec2 size, float radius) {
    vec2 q = abs(uv * size) - size + vec2(radius);
    return length(max(q, 0.0)) - radius;
}

void main() {
    vec4 col = vColor;
    if (uHasTex == 1) col *= texture(uTex, vUV);
    if (uCornerRadius > 0.0) {
        float d = roundedBox(vUV - 0.5, uSize, uCornerRadius);
        col.a *= 1.0 - smoothstep(-1.5, 0.5, d);
    }
    if (col.a < 0.01) discard;
    fragColor = col;
}
)";

// ── Bitmap font ─────────────────────────────────────────────────────────────
static const char* kTextVert = R"(#version 300 es
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
layout(location=2) in vec4 aColor;
uniform mat4 uOrtho;
out vec2 vUV;
out vec4 vColor;
void main() {
    vUV=aUV; vColor=aColor;
    gl_Position = uOrtho * vec4(aPos,0,1);
}
)";

static const char* kTextFrag = R"(#version 300 es
precision mediump float;
in vec2 vUV;
in vec4 vColor;
uniform sampler2D uFontAtlas;
uniform float     uSmoothness;
out vec4 fragColor;
void main() {
    float dist = texture(uFontAtlas, vUV).r;
    float alpha = smoothstep(0.5 - uSmoothness, 0.5 + uSmoothness, dist);
    fragColor = vec4(vColor.rgb, vColor.a * alpha);
}
)";

// ── Gaussian blur (horizontal and vertical in one shader via uHorizontal) ──
static const char* kBlurVert = R"(#version 300 es
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
out vec2 vUV;
void main() { vUV=aUV; gl_Position=vec4(aPos,0,1); }
)";

static const char* kBlurFrag = R"(#version 300 es
precision mediump float;
in vec2 vUV;
uniform sampler2D uImage;
uniform bool      uHorizontal;
uniform float     uWeight[5];
uniform vec2      uTexelSize;
out vec4 fragColor;
void main() {
    vec2 step = uHorizontal ? vec2(uTexelSize.x, 0.0) : vec2(0.0, uTexelSize.y);
    vec3 result = texture(uImage, vUV).rgb * uWeight[0];
    for (int i=1; i<5; i++) {
        vec2 off = float(i) * step;
        result += texture(uImage, vUV + off).rgb * uWeight[i];
        result += texture(uImage, vUV - off).rgb * uWeight[i];
    }
    fragColor = vec4(result, 1.0);
}
)";

// ── HDR Tonemap + bloom composite ──────────────────────────────────────────
static const char* kTonemapVert = kBlurVert;
static const char* kTonemapFrag = R"(#version 300 es
precision mediump float;
in vec2 vUV;
uniform sampler2D uHDR;
uniform sampler2D uBloom;
uniform float     uExposure;
uniform float     uBloomStrength;
uniform float     uContrast;
uniform float     uSaturation;
out vec4 fragColor;

vec3 aces(vec3 x) {
    float a=2.51,b=0.03,c=2.43,d=0.59,e=0.14;
    return clamp((x*(a*x+b))/(x*(c*x+d)+e), 0.0, 1.0);
}

vec3 adjustSaturation(vec3 color, float sat) {
    float lum = dot(color, vec3(0.299, 0.587, 0.114));
    return mix(vec3(lum), color, sat);
}

void main() {
    vec3 hdr   = texture(uHDR,   vUV).rgb;
    vec3 bloom = texture(uBloom, vUV).rgb;
    vec3 color = hdr + bloom * uBloomStrength;
    color *= uExposure;
    color  = aces(color);
    color  = pow(color, vec3(1.0/2.2));
    // Contrast
    color  = (color - 0.5) * uContrast + 0.5;
    color  = clamp(color, 0.0, 1.0);
    // Saturation
    color  = adjustSaturation(color, uSaturation);
    // Vignette
    vec2 vig = vUV * (1.0 - vUV.yx);
    float v  = pow(vig.x * vig.y * 15.0, 0.25);
    color   *= mix(0.7, 1.0, v);
    fragColor = vec4(color, 1.0);
}
)";

// ── Ground with procedural lane markings and road cracks ───────────────────
static const char* kGroundVert = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat4 uLightMVP;
out vec2 vUV;
out vec3 vWorldPos;
out vec4 vLightSpacePos;
void main() {
    vec4 world  = uModel * vec4(aPos, 1.0);
    vWorldPos   = world.xyz;
    vUV         = aUV;
    vLightSpacePos = uLightMVP * world;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

static const char* kGroundFrag = R"(#version 300 es
precision mediump float;
in vec2 vUV;
in vec3 vWorldPos;
in vec4 vLightSpacePos;
uniform sampler2DShadow uShadowMap;
uniform float uScrollZ;      // world scroll amount for road texture
uniform vec3  uRoadColor;
uniform vec3  uLineColor;
uniform float uFogStart;
uniform float uFogEnd;
uniform vec3  uFogColor;
uniform vec3  uCamPos;
out vec4 fragColor;

float rand(vec2 co){ return fract(sin(dot(co,vec2(12.9898,78.233)))*43758.5453); }

float shadowPCF(vec3 lsPos) {
    vec3 proj = lsPos * 0.5 + 0.5;
    if(proj.z > 1.0) return 1.0;
    proj.z -= 0.002;
    float s = 0.0;
    vec2 ts = vec2(1.0/2048.0);
    for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++)
        s += texture(uShadowMap, proj + vec3(vec2(x,y)*ts, 0.0));
    return s / 9.0;
}

void main() {
    // Road base
    vec3 color = uRoadColor;

    // Road noise / surface variation
    float noise = rand(floor(vUV * 40.0)) * 0.04;
    color += noise;

    // Lane lines (dashed)
    float laneWidth = 1.0 / 3.0;
    float lineW     = 0.025;
    for (int i=1; i<3; i++) {
        float lx = float(i) * laneWidth;
        float dist = abs(fract(vUV.x) - lx);  // simplified
        // dashed: dash every 0.1 uv unit
        float dashOn = step(0.5, fract((vUV.y + uScrollZ * 0.05) * 5.0));
        if (dist < lineW && dashOn > 0.0)
            color = mix(color, uLineColor, smoothstep(lineW, lineW*0.5, dist));
    }

    // Centre line (solid yellow)
    float cx = abs(fract(vUV.x) - 0.5);
    if (cx < lineW * 0.7)
        color = mix(color, vec3(1.0,0.9,0.0), smoothstep(lineW*0.7, lineW*0.3, cx));

    // Edge lines
    float ex = fract(vUV.x);
    if (ex < lineW || ex > 1.0-lineW)
        color = mix(color, uLineColor, 0.8);

    // Shadow
    float shadow = shadowPCF(vLightSpacePos.xyz / vLightSpacePos.w);
    color *= mix(0.5, 1.0, shadow);

    // Fog
    float dist2cam = length(vWorldPos - uCamPos);
    float fog = smoothstep(uFogStart, uFogEnd, dist2cam);
    color = mix(color, uFogColor, fog);

    fragColor = vec4(color, 1.0);
}
)";

// ── Speed trail ribbons ─────────────────────────────────────────────────────
static const char* kTrailVert = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=2) in vec2 aUV;
layout(location=4) in vec4 aColor;
uniform mat4 uVP;
out vec2 vUV;
out vec4 vColor;
void main() {
    vUV=aUV; vColor=aColor;
    gl_Position = uVP * vec4(aPos,1);
}
)";
static const char* kTrailFrag = R"(#version 300 es
precision mediump float;
in vec2 vUV; in vec4 vColor;
out vec4 fragColor;
void main() {
    float alpha = vUV.x * (1.0 - vUV.x) * 4.0;
    alpha *= 1.0 - vUV.y;
    fragColor = vec4(vColor.rgb, vColor.a * alpha);
}
)";

// ─────────────────────────────────────────────────────────────────────────────
//  ShaderProgram implementation
// ─────────────────────────────────────────────────────────────────────────────
GLuint ShaderProgram::compileStage(GLenum type, const char* src, const char* debugName) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        LOGE("Shader compile error [%s / %s]:\n%s",
             debugName, type==GL_VERTEX_SHADER?"vert":"frag", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

bool ShaderProgram::compile(const char* vertSrc, const char* fragSrc, const char* debugName) {
    GLuint vs = compileStage(GL_VERTEX_SHADER,   vertSrc, debugName);
    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragSrc, debugName);
    if (!vs || !fs) { glDeleteShader(vs); glDeleteShader(fs); return false; }

    m_prog = glCreateProgram();
    glAttachShader(m_prog, vs);
    glAttachShader(m_prog, fs);
    glLinkProgram(m_prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok;
    glGetProgramiv(m_prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(m_prog, sizeof(log), nullptr, log);
        LOGE("Shader link error [%s]:\n%s", debugName, log);
        glDeleteProgram(m_prog);
        m_prog = 0;
        return false;
    }
    LOGI("Shader compiled: %s", debugName);
    return true;
}

void ShaderProgram::destroy() {
    if (m_prog) { glDeleteProgram(m_prog); m_prog = 0; }
    m_cache.clear();
}

GLint ShaderProgram::loc(const char* name) {
    auto it = m_cache.find(name);
    if (it != m_cache.end()) return it->second;
    GLint l = glGetUniformLocation(m_prog, name);
    if (l < 0) LOGW("Uniform '%s' not found in shader %u", name, m_prog);
    m_cache[name] = l;
    return l;
}

void ShaderProgram::setInt  (const char* n, int v)         { GLint l=loc(n); if(l>=0) glUniform1i(l,v); }
void ShaderProgram::setFloat(const char* n, float v)       { GLint l=loc(n); if(l>=0) glUniform1f(l,v); }
void ShaderProgram::setVec2 (const char* n, const Vec2& v) { GLint l=loc(n); if(l>=0) glUniform2f(l,v.x,v.y); }
void ShaderProgram::setVec3 (const char* n, const Vec3& v) { GLint l=loc(n); if(l>=0) glUniform3f(l,v.x,v.y,v.z); }
void ShaderProgram::setVec4 (const char* n, const Vec4& v) { GLint l=loc(n); if(l>=0) glUniform4f(l,v.x,v.y,v.z,v.w); }
void ShaderProgram::setMat4 (const char* n, const Mat4& m, bool t) {
    GLint l=loc(n); if(l>=0) glUniformMatrix4fv(l,1,t?GL_TRUE:GL_FALSE,m.m);
}
void ShaderProgram::setIntArr(const char* n, int count, const int* v) {
    GLint l=loc(n); if(l>=0) glUniform1iv(l,count,v);
}
void ShaderProgram::bindUniformBlock(const char* blockName, GLuint bp) {
    GLuint idx = glGetUniformBlockIndex(m_prog, blockName);
    if (idx != GL_INVALID_INDEX) glUniformBlockBinding(m_prog, idx, bp);
}

// ─────────────────────────────────────────────────────────────────────────────
//  ShaderLibrary implementation
// ─────────────────────────────────────────────────────────────────────────────
ShaderLibrary& ShaderLibrary::get() { static ShaderLibrary lib; return lib; }

void ShaderLibrary::init() {
    m_shadow .compile(kShadowVert,  kShadowFrag,  "shadow");
    m_lit    .compile(kLitVert,     kLitFrag,     "lit");
    m_sky    .compile(kSkyVert,     kSkyFrag,     "sky");
    m_unlit  .compile(kUnlitVert,   kUnlitFrag,   "unlit");
    m_particle.compile(kParticleVert,kParticleFrag,"particle");
    m_ui     .compile(kUIVert,      kUIFrag,      "ui");
    m_text   .compile(kTextVert,    kTextFrag,    "text");
    m_blur   .compile(kBlurVert,    kBlurFrag,    "blur");
    m_tonemap.compile(kTonemapVert, kTonemapFrag, "tonemap");
    m_ground .compile(kGroundVert,  kGroundFrag,  "ground");
    m_trail  .compile(kTrailVert,   kTrailFrag,   "trail");
}

void ShaderLibrary::destroy() {
    m_shadow.destroy(); m_lit.destroy(); m_sky.destroy(); m_unlit.destroy();
    m_particle.destroy(); m_ui.destroy(); m_text.destroy();
    m_blur.destroy(); m_tonemap.destroy(); m_ground.destroy(); m_trail.destroy();
}

ShaderProgram& ShaderLibrary::shadow()   { return m_shadow;  }
ShaderProgram& ShaderLibrary::lit()      { return m_lit;     }
ShaderProgram& ShaderLibrary::sky()      { return m_sky;     }
ShaderProgram& ShaderLibrary::unlit()    { return m_unlit;   }
ShaderProgram& ShaderLibrary::particle() { return m_particle;}
ShaderProgram& ShaderLibrary::ui()       { return m_ui;      }
ShaderProgram& ShaderLibrary::text()     { return m_text;    }
ShaderProgram& ShaderLibrary::blur()     { return m_blur;    }
ShaderProgram& ShaderLibrary::tonemap()  { return m_tonemap; }
ShaderProgram& ShaderLibrary::ground()   { return m_ground;  }
ShaderProgram& ShaderLibrary::trail()    { return m_trail;   }
