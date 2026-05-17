#pragma once
#include "math_utils.h"
#include "gl_utils.h"
#include "mesh.h"
#include "shader.h"
#include "texture.h"
#include "particle.h"
#include "world.h"
#include "obstacle.h"
#include "player.h"
#include <vector>

// ─────────────────────────────────────────────────────────────────────────────
//  Camera state
// ─────────────────────────────────────────────────────────────────────────────
struct Camera {
    Vec3  pos       = {0, 5, 5};
    Vec3  target    = {0, 0, 0};
    Vec3  up        = {0, 1, 0};
    float fovY      = 60.0f * DEG2RAD;
    float aspect    = 16.0f / 9.0f;
    float nearPlane = 0.2f;
    float farPlane  = 200.0f;

    // Smoothed follow offset from player
    Vec3  posOffset  = {0, 5.5f, 6.5f};
    Vec3  lookOffset = {0, 1.5f, -8.0f};
    float smoothK    = 6.0f;   // damping

    Mat4 view() const { return Mat4::LookAt(pos, target, up); }
    Mat4 proj() const { return Mat4::Perspective(fovY, aspect, nearPlane, farPlane); }
    Mat4 vp()   const { return proj() * view(); }

    Vec3 right()   const { return (target-pos).normalized().cross(up).normalized(); }
    Vec3 camUp()   const { return right().cross((target-pos).normalized()); }

    void follow(const Vec3& playerPos, float leanAngle, float dt);
    void shake(float strength, float dt);

private:
    float m_shakeTimer = 0;
    float m_shakeMag   = 0;
    Vec3  m_shakeOff   = {};
};

// ─────────────────────────────────────────────────────────────────────────────
//  Draw call descriptor
// ─────────────────────────────────────────────────────────────────────────────
struct DrawCall {
    const Mesh*      mesh       = nullptr;
    Mat4             model;
    const Texture2D* albedo     = nullptr;
    const Texture2D* normalMap  = nullptr;
    Vec4             tintColor  = {1,1,1,1};
    float            emissive   = 0.0f;
    float            roughness  = 0.5f;
    float            metallic   = 0.0f;
    float            shininess  = 64.0f;
    bool             receiveShadow = true;
    bool             castShadow    = true;
    bool             transparent   = false;
    GLenum           cullMode   = GL_BACK;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Renderer — manages all rendering passes
// ─────────────────────────────────────────────────────────────────────────────
class Renderer {
public:
    static Renderer& get();

    bool init(int screenW, int screenH);
    void destroy();
    void resize(int screenW, int screenH);

    // Main render entry point
    void render(float dt,
                const Player&          player,
                const WorldManager&    world,
                const ObstacleManager& obstacles);

    Camera& camera()      { return m_camera; }
    int     screenW()     const { return m_screenW; }
    int     screenH()     const { return m_screenH; }

    // Post-process settings
    float   exposure      = 1.0f;
    float   bloomStrength = 0.4f;
    float   contrast      = 1.05f;
    float   saturation    = 1.1f;

    // Debug modes
    bool    debugShadowMap = false;
    bool    wireframe      = false;

private:
    Renderer() = default;

    int     m_screenW = 0, m_screenH = 0;
    Camera  m_camera;

    // Framebuffers
    Framebuffer  m_shadowFBO;      // 2048×2048 depth-only shadow map
    Framebuffer  m_hdrFBO;         // Screen-size HDR + bright-pass color
    PingPong     m_bloomFBO;       // Half-res blur ping-pong

    ScreenQuad   m_screenQuad;

    // Shadow light matrices
    Mat4  m_lightView;
    Mat4  m_lightProj;
    Mat4  m_lightVP;

    // Draw call queues
    std::vector<DrawCall> m_opaque;
    std::vector<DrawCall> m_transparent;

    // Persistent frame state
    float m_time = 0;

    // ── Render passes ────────────────────────────────────────────────────────
    void pass_Shadow();
    void pass_Scene(const LightingState& light);
    void pass_Sky(const LightingState& light);
    void pass_Ground(const LightingState& light);
    void pass_World(const WorldManager& world, const LightingState& light);
    void pass_Obstacles(const ObstacleManager& obs);
    void pass_Pickups(const ObstacleManager& obs);
    void pass_Player(const Player& player);
    void pass_Particles();
    void pass_Bloom();
    void pass_Tonemap(const LightingState& light);

    // ── Helpers ──────────────────────────────────────────────────────────────
    void submitDraw(const DrawCall& dc);
    void flushOpaque(ShaderProgram& sh, const LightingState& light, bool shadowPass);
    void flushTransparent(ShaderProgram& sh, const LightingState& light);
    void drawMeshLit(const Mesh& mesh, const Mat4& model,
                     const Texture2D* albedo, const Texture2D* nmap,
                     const Vec4& tint, float roughness, float metallic,
                     float emissive, bool receiveShadow,
                     const LightingState& light);
    void drawMeshUnlit(const Mesh& mesh, const Mat4& model,
                       const Texture2D* tex, const Vec4& tint, float alpha = 1.0f);
    void drawBodyPart(const Mesh& mesh, const Mat4& parentWorld, const Transform& bone,
                      const Texture2D* albedo, const Vec4& tint,
                      const LightingState& light);
    void setupLitUniforms(ShaderProgram& sh, const LightingState& light,
                          const Mat4& model, const Mat4& mvp);
    void updateLightMatrices(const LightingState& light);
};
