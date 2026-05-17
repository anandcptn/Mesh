#pragma once
#include "math_utils.h"
#include "gl_utils.h"
#include <vector>
#include <cstdint>

// ─────────────────────────────────────────────────────────────────────────────
//  Vertex  (48 bytes, aligned)
// ─────────────────────────────────────────────────────────────────────────────
struct Vertex {
    Vec3  pos     = {};   // location=0
    Vec3  normal  = {};   // location=1
    Vec2  uv      = {};   // location=2
    Vec4  tangent = {};   // location=3  (w = handedness +1/-1)
    Vec4  color   = {1,1,1,1}; // location=4

    static void bindAttribs() {
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              (void*)offsetof(Vertex, pos));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              (void*)offsetof(Vertex, normal));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              (void*)offsetof(Vertex, uv));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              (void*)offsetof(Vertex, tangent));
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              (void*)offsetof(Vertex, color));
    }
};

// ─────────────────────────────────────────────────────────────────────────────
//  Mesh  — owns VAO/VBO/IBO
// ─────────────────────────────────────────────────────────────────────────────
class Mesh {
public:
    Mesh() = default;
    ~Mesh() { destroy(); }

    // Create from arrays (STATIC_DRAW)
    void create(const std::vector<Vertex>& verts,
                const std::vector<uint32_t>& indices,
                GLenum usage = GL_STATIC_DRAW);

    // Update existing buffer data (DYNAMIC_DRAW meshes)
    void updateVertices(const std::vector<Vertex>& verts);
    void updateIndices (const std::vector<uint32_t>& indices);

    // Draw (VAO must have been built)
    void draw(GLenum mode = GL_TRIANGLES) const;
    void drawInstanced(int count, GLenum mode = GL_TRIANGLES) const;

    void destroy();
    bool valid() const { return m_vao != 0; }

    int indexCount()  const { return m_indexCount; }
    int vertexCount() const { return m_vertCount; }

    AABB bounds; // set by builder

private:
    GLuint m_vao   = 0;
    GLuint m_vbo   = 0;
    GLuint m_ibo   = 0;
    int    m_indexCount  = 0;
    int    m_vertCount   = 0;
};

// ─────────────────────────────────────────────────────────────────────────────
//  MeshBuilder  — procedural geometry factory
// ─────────────────────────────────────────────────────────────────────────────
class MeshBuilder {
public:
    std::vector<Vertex>   verts;
    std::vector<uint32_t> indices;

    MeshBuilder& clear();

    // Add a quad (two triangles) — positions given CCW from front
    MeshBuilder& addQuad(const Vec3& bl, const Vec3& br, const Vec3& tr, const Vec3& tl,
                         const Vec4& color = {1,1,1,1}, bool flipNormal = false);

    // Add a box (all 6 faces)
    MeshBuilder& addBox(const Vec3& halfSize,
                        const Vec3& center   = {},
                        const Vec4& color    = {1,1,1,1},
                        float uvScale        = 1.0f);

    // Add a subdivided plane (XZ plane, Y up)
    MeshBuilder& addPlane(float width, float depth,
                          int divsW, int divsD,
                          const Vec3& center = {},
                          const Vec4& color  = {1,1,1,1},
                          float uvScale      = 1.0f);

    // Add a UV sphere
    MeshBuilder& addSphere(float radius, int stacks, int slices,
                           const Vec3& center = {},
                           const Vec4& color  = {1,1,1,1});

    // Add a cylinder (open or capped)
    MeshBuilder& addCylinder(float radius, float height, int slices, bool caps,
                             const Vec3& center = {},
                             const Vec4& color  = {1,1,1,1});

    // Add a capsule (cylinder + 2 hemisphere caps)
    MeshBuilder& addCapsule(float radius, float height, int stacks, int slices,
                            const Vec3& center = {},
                            const Vec4& color  = {1,1,1,1});

    // Add a frustum (for shadow/camera debug)
    MeshBuilder& addFrustum(float nearW, float nearH, float farW, float farH, float depth,
                            const Vec4& color = {1,1,1,1});

    // Add a ring/torus
    MeshBuilder& addRing(float outerR, float innerR, int slices,
                         const Vec3& center = {},
                         const Vec4& color  = {1,1,1,1});

    // Compute smooth tangents from existing pos/normal/uv
    MeshBuilder& computeTangents();

    // Offset all vertices
    MeshBuilder& translate(const Vec3& offset);
    MeshBuilder& scale(const Vec3& s);
    MeshBuilder& rotate(const Vec3& axis, float angle);
    MeshBuilder& setColor(const Vec4& c);

    // Build into Mesh
    void build(Mesh& out, GLenum usage = GL_STATIC_DRAW);

    // Compute AABB of current verts
    AABB computeAABB() const;

private:
    uint32_t addVertex(const Vertex& v);
};

// ─────────────────────────────────────────────────────────────────────────────
//  Geometry presets (built once, shared)
// ─────────────────────────────────────────────────────────────────────────────
struct GameMeshes {
    // Static geometry
    Mesh ground;         // large flat road plane
    Mesh sidewalkL;      // left sidewalk
    Mesh sidewalkR;      // right sidewalk
    Mesh rail;           // guard rail

    // Obstacles
    Mesh trainCar;       // subway car body
    Mesh barrierLow;     // low barrier (duck-under)
    Mesh barrierHigh;    // high barrier (jump-over)
    Mesh bollard;        // traffic bollard
    Mesh crate;          // wooden crate
    Mesh sewer;          // sewer cover (gap)
    Mesh cone;           // traffic cone

    // Pickups
    Mesh coin;           // spinning coin disc
    Mesh powerupMagnet;  // horseshoe magnet shape
    Mesh powerupShield;  // energy bubble
    Mesh powerupMulti;   // star shape
    Mesh powerupBoost;   // rocket

    // Player body parts
    Mesh pTorso;
    Mesh pHead;
    Mesh pUpperArm;
    Mesh pLowerArm;
    Mesh pUpperLeg;
    Mesh pLowerLeg;
    Mesh pFoot;
    Mesh pBackpack;

    // Environment
    Mesh building[4];   // 4 building variants
    Mesh billboard;     // advertisement board
    Mesh lampPost;      // street lamp
    Mesh tree;          // simplified tree
    Mesh fence;         // chain-link fence
    Mesh bridge;        // bridge section
    Mesh tunnel;        // tunnel section

    // Effects
    Mesh skyDome;       // large inverted sphere for sky

    void buildAll();
    void destroyAll();

private:
    void buildPlayer();
    void buildObstacles();
    void buildEnvironment();
    void buildPickups();
    void buildWorld();
};

extern GameMeshes gMeshes;
