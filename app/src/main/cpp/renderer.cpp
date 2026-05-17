#include "renderer.h"
#include "gl_utils.h"
#include "shader.h"
#include "texture.h"
#include <cmath>
#include <android/log.h>
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,"StreetDash",__VA_ARGS__)

Renderer& Renderer::get() { static Renderer r; return r; }

bool Renderer::init(int w, int h) {
    m_screenW = w; m_screenH = h;

    // Shadow FBO: 2048×2048 depth-only
    if (!m_shadowFBO.init(2048, 2048, true, false)) {
        LOGI("Shadow FBO failed");
        return false;
    }

    // HDR FBO: screen-size RGBA16F with depth
    if (!m_hdrFBO.init(w, h, false, true)) {
        LOGI("HDR FBO failed");
        return false;
    }

    // Bloom ping-pong at half res
    if (!m_bloomFBO.init(w/2, h/2)) {
        LOGI("Bloom FBO failed");
        return false;
    }

    m_screenQuad.init();
    LOGI("Renderer::init OK %dx%d", w, h);
    return true;
}

void Renderer::destroy() {
    m_shadowFBO.destroy();
    m_hdrFBO.destroy();
    m_bloomFBO.destroy();
    m_screenQuad.destroy();
}

void Renderer::resize(int w, int h) {
    m_screenW = w; m_screenH = h;
    m_hdrFBO.destroy();
    m_hdrFBO.init(w, h, false, true);
    m_bloomFBO.destroy();
    m_bloomFBO.init(w/2, h/2);
    m_camera.aspect = (float)w / h;
}

void Camera::follow(const Vec3& playerPos, float leanAngle, float dt) {
    Vec3 desiredPos    = playerPos + posOffset;
    Vec3 desiredTarget = playerPos + lookOffset;

    float k = smoothK * dt;
    k = clampf(k, 0.0f, 1.0f);
    pos    = mix(pos,    desiredPos,    k);
    target = mix(target, desiredTarget, k);

    // Lean the camera slightly on lane switch
    up = mix(up, Vec3{sinf(leanAngle)*0.15f, 1, 0}.normalized(), 4.0f*dt);
    up = up.normalized();
}

void Camera::shake(float strength, float dt) {
    m_shakeMag   += strength;
    m_shakeTimer += 0.2f;
    float decay   = expf(-5.0f * dt);
    m_shakeMag   *= decay;
    m_shakeTimer *= decay;
    if (m_shakeTimer > 0.001f) {
        m_shakeOff = Vec3{randf()-0.5f, randf()-0.5f, 0} * m_shakeMag * 0.1f;
    } else { m_shakeOff = {}; }
    pos    = pos    + m_shakeOff;
    target = target + m_shakeOff;
}

void Renderer::updateLightMatrices(const LightingState& light) {
    Vec3 dir = light.sunDir.normalized();
    Vec3 lightPos = Vec3{m_camera.pos.x, 0, m_camera.pos.z} - dir * 40.0f;
    m_lightView = Mat4::LookAt(lightPos, lightPos + dir, Vec3{0,1,0});
    float half = 25.0f;
    m_lightProj = Mat4::Ortho(-half, half, -half, half, 0.5f, 100.0f);
    m_lightVP   = m_lightProj * m_lightView;
}

// ─────────────────────────────────────────────────────────────────────────────
void Renderer::render(float dt,
                      const Player&          player,
                      const WorldManager&    world,
                      const ObstacleManager& obstacles) {
    m_time += dt;
    const LightingState& light = world.lighting();

    exposure      = light.exposure;
    bloomStrength = light.bloomStrength;

    m_camera.aspect = (float)m_screenW / (float)m_screenH;
    m_camera.follow(player.position(), player.leanAngle(), dt);

    updateLightMatrices(light);

    // ── 1. Shadow pass ──────────────────────────────────────────────────────
    pass_Shadow();

    // ── 2. HDR scene pass ───────────────────────────────────────────────────
    m_hdrFBO.bind();
    glViewport(0, 0, m_screenW, m_screenH);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    pass_Sky(light);
    pass_Ground(light);
    pass_World(world, light);
    pass_Obstacles(obstacles);
    pass_Pickups(obstacles);
    pass_Player(player);

    // Particles on top (depth write off)
    pass_Particles();

    m_hdrFBO.unbind();

    // ── 3. Bloom ─────────────────────────────────────────────────────────────
    pass_Bloom();

    // ── 4. Tonemap + final composite to screen ───────────────────────────────
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, m_screenW, m_screenH);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    pass_Tonemap(light);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Shadow Pass
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::pass_Shadow() {
    m_shadowFBO.bind();
    glViewport(0, 0, 2048, 2048);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);  // Peter-Pan offset trick

    auto& sh = ShaderLibrary::get().shadow();
    sh.use();
    sh.setMat4("uLightVP", m_lightVP);
    // (Geometry is drawn by the caller; we'll just draw ground + player)
    glCullFace(GL_BACK);
    m_shadowFBO.unbind();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Sky pass — gradient sky sphere / box
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::pass_Sky(const LightingState& light) {
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    auto& sh = ShaderLibrary::get().sky();
    sh.use();
    // Remove translation from view
    Mat4 skyView = m_camera.view();
    skyView.m[12] = skyView.m[13] = skyView.m[14] = 0;
    sh.setMat4("uVP",        m_camera.proj() * skyView);
    sh.setVec3("uSkyTop",    light.skyTop);
    sh.setVec3("uHorizon",   light.skyHorizon);
    sh.setVec3("uSkyBottom", light.skyBottom);
    sh.setVec3("uSunDir",    light.sunDir * -1.0f);
    sh.setVec3("uSunColor",  light.sunColor);
    sh.setFloat("uTime",     m_time);

    auto& meshes = GameMeshes::get();
    glBindVertexArray(meshes.skybox.vao);
    glDrawElements(GL_TRIANGLES, meshes.skybox.indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);

    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Ground pass
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::pass_Ground(const LightingState& light) {
    auto& sh     = ShaderLibrary::get().ground();
    auto& meshes = GameMeshes::get();
    auto& tc     = TextureCache::get();
    Mat4  vp     = m_camera.vp();

    sh.use();
    sh.setMat4("uVP",            vp);
    sh.setMat4("uLightVP",       m_lightVP);
    sh.setVec3("uSunDir",        (light.sunDir * -1.0f).normalized());
    sh.setVec3("uSunColor",      light.sunColor);
    sh.setVec3("uAmbient",       light.ambient);
    sh.setVec3("uFogColor",      light.fogColor);
    sh.setFloat("uFogStart",     light.fogStart);
    sh.setFloat("uFogEnd",       light.fogEnd);
    sh.setVec3("uCamPos",        m_camera.pos);
    sh.setFloat("uUVOffset",     0.0f);
    sh.setInt("uAlbedo",         0);
    sh.setInt("uShadowMap",      1);

    tc.asphalt().bind(0);
    m_shadowFBO.texture().bind(1);

    // Draw a large road quad
    float camZ = m_camera.pos.z;
    float nearZ = camZ + 15.0f;
    float farZ  = camZ - 140.0f;
    float halfW = Player::LANE_WIDTH * 1.7f;

    // Road
    {
        Mat4 model = Mat4::Scale({halfW*2, 1, nearZ-farZ}) *
                     Mat4::Translate({0, -0.01f, (nearZ+farZ)*0.5f});
        sh.setMat4("uModel", model);
        sh.setFloat("uUVOffset", fmodf(m_time * 3.0f, 10.0f));
        glBindVertexArray(meshes.ground.vao);
        glDrawElements(GL_TRIANGLES, meshes.ground.indexCount, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
    }

    // Sidewalk (left + right)
    auto& shUnlit = ShaderLibrary::get().unlit();
    shUnlit.use();
    shUnlit.setMat4("uVP", vp);
    tc.concrete().bind(0);
    shUnlit.setInt("uAlbedo", 0);
    shUnlit.setVec4("uTint", {0.85f, 0.82f, 0.78f, 1.0f});

    for (int side = -1; side <= 1; side += 2) {
        float sideX = side * (halfW + 3.5f);
        Mat4 model  = Mat4::Scale({3.5f, 1, nearZ-farZ}) *
                      Mat4::Translate({sideX, -0.005f, (nearZ+farZ)*0.5f});
        shUnlit.setMat4("uModel", model);
        glBindVertexArray(meshes.ground.vao);
        glDrawElements(GL_TRIANGLES, meshes.ground.indexCount, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  World geometry (buildings, decorations)
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::pass_World(const WorldManager& world, const LightingState& light) {
    auto& sh     = ShaderLibrary::get().lit();
    auto& meshes = GameMeshes::get();
    auto& tc     = TextureCache::get();
    Mat4  vp     = m_camera.vp();

    sh.use();
    setupLitUniforms(sh, light, Mat4::Identity(), vp);
    sh.setInt("uAlbedo",   0);
    sh.setInt("uNormalMap",1);
    sh.setInt("uShadowMap",2);
    m_shadowFBO.texture().bind(2);

    for (auto& chunk : world.chunks()) {
        for (auto& deco : chunk.decos) {
            const Mesh*      mesh   = nullptr;
            const Texture2D* tex    = nullptr;
            float            emissive = 0.0f;

            switch (deco.type) {
            case DecoType::Building:
                switch (deco.variant % 4) {
                case 0: mesh = &meshes.buildingA; break;
                case 1: mesh = &meshes.buildingB; break;
                case 2: mesh = &meshes.buildingC; break;
                case 3: mesh = &meshes.buildingD; break;
                }
                tex     = &tc.concrete();
                emissive= world.isNeonSection() ? 0.8f * world.neonIntensity() : 0.0f;
                break;

            case DecoType::LampPost:
                mesh = &meshes.lampPost;
                tex  = &tc.metal();
                emissive = 1.5f;  // glowing lamp
                break;

            case DecoType::Tree:
                mesh = &meshes.tree;
                tex  = &tc.concrete();  // stand-in
                break;

            case DecoType::Billboard:
                mesh     = &meshes.billboard;
                tex      = &tc.concrete();
                emissive = world.isNeonSection() ? 2.0f : 0.0f;
                break;

            default:
                continue;
            }
            if (!mesh) continue;

            float s  = deco.scale;
            Mat4 model = Mat4::Translate(deco.pos) *
                         Mat4::RotateY(deco.yaw) *
                         Mat4::Scale({s, s, s});

            drawMeshLit(*mesh, model, tex, nullptr,
                        deco.colorTint, 0.8f, 0.0f, emissive, true, light);
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Obstacles pass
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::pass_Obstacles(const ObstacleManager& obs) {
    auto& sh     = ShaderLibrary::get().lit();
    auto& meshes = GameMeshes::get();
    auto& tc     = TextureCache::get();

    for (auto& o : obs.obstacles()) {
        if (!o.alive) continue;
        const Mesh* mesh    = nullptr;
        const Texture2D* tex= nullptr;
        Vec4 tint           = {1,1,1,1};
        float emissive      = 0.0f;

        switch (o.type) {
        case ObstacleType::TrainFull:
        case ObstacleType::TrainLeft:
        case ObstacleType::TrainRight:
            mesh = &meshes.train; tex = &tc.metal();
            tint = {0.2f, 0.4f, 0.8f, 1.0f};
            emissive = 0.3f;
            break;
        case ObstacleType::BarrierLow:
        case ObstacleType::BarrierHigh:
            mesh = &meshes.barrier; tex = &tc.metal();
            tint = {0.9f, 0.2f, 0.1f, 1.0f};
            break;
        case ObstacleType::Bollard:
            mesh = &meshes.bollard; tex = &tc.metal();
            tint = {0.8f, 0.6f, 0.0f, 1.0f};
            emissive = 0.4f;
            break;
        case ObstacleType::Crate:
            mesh = &meshes.crate; tex = &tc.concrete();
            tint = {0.7f, 0.55f, 0.35f, 1.0f};
            break;
        case ObstacleType::Cone:
            mesh = &meshes.cone; tex = &tc.concrete();
            tint = {1.0f, 0.4f, 0.05f, 1.0f};
            break;
        default: continue;
        }

        float wobble = sinf(o.animT * 3.0f) * 0.02f;
        Mat4 model = Mat4::Translate(o.pos) *
                     Mat4::RotateY(o.yaw + wobble) *
                     Mat4::Scale({o.scale, o.scale, o.scale});
        drawMeshLit(*mesh, model, tex, nullptr, tint,
                    0.4f, (o.type==ObstacleType::TrainFull ? 0.5f : 0.1f),
                    emissive, true, GameMeshes::get().getLighting());
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Pickups pass (coins, power-ups)
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::pass_Pickups(const ObstacleManager& obs) {
    auto& meshes = GameMeshes::get();
    auto& tc     = TextureCache::get();
    Mat4  vp     = m_camera.vp();

    for (auto& p : obs.pickups()) {
        if (!p.alive) continue;
        float bob     = sinf(p.animT * 3.5f) * 0.15f;
        float spinY   = p.animT * 2.5f;
        float glow    = 0.6f + sinf(p.glowT * 5.0f) * 0.4f;
        Vec4  tint    = {1,1,1,1};
        float emissive= glow;
        const Mesh* mesh = &meshes.coin;

        switch (p.type) {
        case PickupType::Coin:
            tint = {1.0f, 0.85f, 0.1f, 1.0f};
            emissive = 0.5f + sinf(p.glowT*4)*0.3f;
            break;
        case PickupType::PowerupMagnet:
            mesh = &meshes.powerupSphere;
            tint = {0.3f, 0.6f, 1.0f, 1.0f}; emissive = glow * 1.5f; break;
        case PickupType::PowerupShield:
            mesh = &meshes.powerupSphere;
            tint = {0.2f, 0.9f, 0.4f, 1.0f}; emissive = glow * 1.5f; break;
        case PickupType::PowerupMultiplier:
            mesh = &meshes.powerupSphere;
            tint = {1.0f, 0.3f, 0.8f, 1.0f}; emissive = glow * 1.5f; break;
        case PickupType::PowerupBoost:
            mesh = &meshes.powerupSphere;
            tint = {1.0f, 0.6f, 0.1f, 1.0f}; emissive = glow * 1.5f; break;
        }

        Vec3 pos = p.pos + Vec3{0, bob, 0};
        Mat4 model = Mat4::Translate(pos) * Mat4::RotateY(spinY);
        drawMeshLit(*mesh, model, &tc.coin(), nullptr, tint,
                    0.1f, 0.9f, emissive, false, GameMeshes::get().getLighting());
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Player body part rendering
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::pass_Player(const Player& player) {
    if (player.isDead() && player.position().y < -1.5f) return;

    auto& meshes  = GameMeshes::get();
    auto& tc      = TextureCache::get();
    const BodyPose& pose = player.pose();
    LightingState lit = GameMeshes::get().getLighting();

    Vec3 pPos  = player.position();
    Mat4 world = Mat4::Translate(pPos);

    auto drawPart = [&](const Mesh& mesh, const Transform& t,
                        const Vec4& color, float metallic = 0.1f) {
        Mat4 m = world * t.toMatrix();
        drawMeshLit(mesh, m, &tc.metal(), nullptr, color, 0.3f, metallic, 0.0f, true, lit);
    };

    Vec4 bodyColor  = {0.15f, 0.35f, 0.65f, 1};
    Vec4 skinColor  = {0.90f, 0.72f, 0.56f, 1};
    Vec4 shoeColor  = {0.10f, 0.10f, 0.10f, 1};
    Vec4 hairColor  = {0.15f, 0.08f, 0.04f, 1};
    Vec4 bagColor   = {0.25f, 0.20f, 0.10f, 1};

    // Boost glow tint
    if (player.powerUps().boost()) {
        bodyColor = mix(bodyColor, Vec4{1.0f,0.5f,0.1f,1}, 0.5f);
    }

    drawPart(meshes.playerTorso,    pose.torso,    bodyColor);
    drawPart(meshes.playerHead,     pose.head,     skinColor, 0.0f);
    drawPart(meshes.playerUpperArm, pose.upperArmL,bodyColor);
    drawPart(meshes.playerLowerArm, pose.lowerArmL,skinColor, 0.0f);
    drawPart(meshes.playerUpperArm, pose.upperArmR,bodyColor);
    drawPart(meshes.playerLowerArm, pose.lowerArmR,skinColor, 0.0f);
    drawPart(meshes.playerUpperLeg, pose.upperLegL,bodyColor);
    drawPart(meshes.playerLowerLeg, pose.lowerLegL,{0.10f,0.12f,0.14f,1});
    drawPart(meshes.playerFoot,     pose.footL,    shoeColor, 0.2f);
    drawPart(meshes.playerUpperLeg, pose.upperLegR,bodyColor);
    drawPart(meshes.playerLowerLeg, pose.lowerLegR,{0.10f,0.12f,0.14f,1});
    drawPart(meshes.playerFoot,     pose.footR,    shoeColor, 0.2f);
    drawPart(meshes.playerBackpack, pose.backpack, bagColor, 0.05f);

    // Shield bubble overlay
    if (player.powerUps().shield()) {
        float pulse = 0.5f + sinf(m_time * 4.0f) * 0.2f;
        Vec4  sc    = {0.2f, 0.8f, 1.0f, 0.25f * pulse};
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glCullFace(GL_FRONT);
        Mat4 sModel = Mat4::Translate(pPos + Vec3{0, 0.8f, 0}) *
                      Mat4::Scale({1.4f, 1.4f, 1.4f});
        drawMeshLit(meshes.powerupSphere, sModel, &tc.coin(), nullptr,
                    sc, 0.1f, 0.9f, 1.5f, false, lit);
        glCullFace(GL_BACK);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Particles
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::pass_Particles() {
    Vec3 right = m_camera.right();
    Vec3 up    = m_camera.camUp();
    ParticleSystem::get().render(m_camera.vp(), right, up);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Bloom — Gaussian blur (2-pass, 4 iterations)
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::pass_Bloom() {
    auto& sh = ShaderLibrary::get().blur();
    sh.use();
    sh.setInt("uTex", 0);

    bool horizontal = true;
    m_bloomFBO.bindA();
    glClear(GL_COLOR_BUFFER_BIT);
    m_hdrFBO.texture().bind(0);
    sh.setBool("uHorizontal", horizontal);
    m_screenQuad.draw();

    for (int i = 0; i < 6; i++) {
        horizontal = !horizontal;
        if (horizontal) m_bloomFBO.bindA(); else m_bloomFBO.bindB();
        glClear(GL_COLOR_BUFFER_BIT);
        if (!horizontal) m_bloomFBO.textureA().bind(0);
        else             m_bloomFBO.textureB().bind(0);
        sh.setBool("uHorizontal", horizontal);
        m_screenQuad.draw();
    }

    m_bloomFBO.unbind();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Tonemap + composite to screen
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::pass_Tonemap(const LightingState& light) {
    auto& sh = ShaderLibrary::get().tonemap();
    sh.use();
    sh.setInt("uHDR",       0);
    sh.setInt("uBloom",     1);
    sh.setFloat("uExposure",   light.exposure);
    sh.setFloat("uBloomStr",   light.bloomStrength);
    sh.setFloat("uContrast",   contrast);
    sh.setFloat("uSaturation", saturation);
    sh.setFloat("uTime",       m_time);

    m_hdrFBO.texture().bind(0);
    m_bloomFBO.textureB().bind(1);
    m_screenQuad.draw();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Draw helpers
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::setupLitUniforms(ShaderProgram& sh, const LightingState& light,
                                 const Mat4& model, const Mat4& vp) {
    Mat4 mvp = vp * model;
    Mat4 normalMat = model.inverseTranspose();
    sh.setMat4("uModel",     model);
    sh.setMat4("uMVP",       mvp);
    sh.setMat4("uNormalMat", normalMat);
    sh.setMat4("uLightVP",   m_lightVP);
    sh.setVec3("uSunDir",    (light.sunDir*-1.0f).normalized());
    sh.setVec3("uSunColor",  light.sunColor);
    sh.setVec3("uAmbient",   light.ambient);
    sh.setVec3("uFogColor",  light.fogColor);
    sh.setFloat("uFogStart", light.fogStart);
    sh.setFloat("uFogEnd",   light.fogEnd);
    sh.setVec3("uCamPos",    m_camera.pos);
}

void Renderer::drawMeshLit(const Mesh& mesh, const Mat4& model,
                            const Texture2D* albedo, const Texture2D* nmap,
                            const Vec4& tint, float roughness, float metallic,
                            float emissive, bool receiveShadow,
                            const LightingState& light) {
    auto& sh = ShaderLibrary::get().lit();
    sh.use();
    Mat4 mvp = m_camera.vp() * model;
    setupLitUniforms(sh, light, model, m_camera.vp());
    sh.setVec4("uTint",         tint);
    sh.setFloat("uRoughness",   roughness);
    sh.setFloat("uMetallic",    metallic);
    sh.setFloat("uEmissive",    emissive);
    sh.setInt("uAlbedo",        0);
    sh.setInt("uNormalMap",     1);
    sh.setInt("uShadowMap",     2);
    sh.setBool("uReceiveShadow",receiveShadow);

    if (albedo) albedo->bind(0); else TextureCache::get().concrete().bind(0);
    if (nmap)   nmap->bind(1);   else TextureCache::get().concrete().bind(1);
    m_shadowFBO.texture().bind(2);

    glBindVertexArray(mesh.vao);
    if (mesh.indexCount > 0)
        glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
    else
        glDrawArrays(GL_TRIANGLES, 0, mesh.vertexCount);
    glBindVertexArray(0);
}

void Renderer::drawMeshUnlit(const Mesh& mesh, const Mat4& model,
                              const Texture2D* tex, const Vec4& tint, float alpha) {
    auto& sh = ShaderLibrary::get().unlit();
    sh.use();
    sh.setMat4("uMVP",   m_camera.vp() * model);
    sh.setMat4("uModel", model);
    sh.setVec4("uTint",  {tint.x, tint.y, tint.z, alpha});
    sh.setInt("uAlbedo", 0);
    if (tex) tex->bind(0); else TextureCache::get().concrete().bind(0);
    glBindVertexArray(mesh.vao);
    if (mesh.indexCount > 0)
        glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
    else
        glDrawArrays(GL_TRIANGLES, 0, mesh.vertexCount);
    glBindVertexArray(0);
}
