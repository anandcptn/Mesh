#include "mesh.h"
#include "gl_utils.h"
#include <cstring>
#include <cmath>
#include <algorithm>

GameMeshes gMeshes;

// ─────────────────────────────────────────────────────────────────────────────
//  Mesh
// ─────────────────────────────────────────────────────────────────────────────
void Mesh::create(const std::vector<Vertex>& verts,
                  const std::vector<uint32_t>& indices,
                  GLenum usage) {
    destroy();
    m_vertCount  = (int)verts.size();
    m_indexCount = (int)indices.size();

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glGenBuffers(1, &m_ibo);

    glBindVertexArray(m_vao);

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), usage);
    Vertex::bindAttribs();

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint32_t),
                 indices.data(), usage);

    glBindVertexArray(0);
}

void Mesh::updateVertices(const std::vector<Vertex>& verts) {
    m_vertCount = (int)verts.size();
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Mesh::updateIndices(const std::vector<uint32_t>& indices) {
    m_indexCount = (int)indices.size();
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint32_t),
                 indices.data(), GL_DYNAMIC_DRAW);
    glBindVertexArray(0);
}

void Mesh::draw(GLenum mode) const {
    if (!m_vao || m_indexCount == 0) return;
    glBindVertexArray(m_vao);
    glDrawElements(mode, m_indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void Mesh::drawInstanced(int count, GLenum mode) const {
    if (!m_vao || m_indexCount == 0 || count == 0) return;
    glBindVertexArray(m_vao);
    glDrawElementsInstanced(mode, m_indexCount, GL_UNSIGNED_INT, nullptr, count);
    glBindVertexArray(0);
}

void Mesh::destroy() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    if (m_ibo) glDeleteBuffers(1, &m_ibo);
    m_vao = m_vbo = m_ibo = 0;
    m_indexCount = m_vertCount = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
//  MeshBuilder
// ─────────────────────────────────────────────────────────────────────────────
MeshBuilder& MeshBuilder::clear() { verts.clear(); indices.clear(); return *this; }

uint32_t MeshBuilder::addVertex(const Vertex& v) {
    verts.push_back(v);
    return (uint32_t)(verts.size() - 1);
}

MeshBuilder& MeshBuilder::addQuad(const Vec3& bl, const Vec3& br, const Vec3& tr, const Vec3& tl,
                                  const Vec4& color, bool flipNormal) {
    Vec3 edge1 = br - bl, edge2 = tl - bl;
    Vec3 n = edge1.cross(edge2).normalized();
    if (flipNormal) n = -n;

    uint32_t base = (uint32_t)verts.size();
    auto mkV = [&](const Vec3& p, const Vec2& uv) {
        Vertex v; v.pos=p; v.normal=n; v.uv=uv; v.color=color;
        v.tangent={edge1.normalized().x, edge1.normalized().y, edge1.normalized().z, 1.0f};
        verts.push_back(v);
    };
    mkV(bl, {0,0}); mkV(br, {1,0}); mkV(tr, {1,1}); mkV(tl, {0,1});
    indices.insert(indices.end(), {base,base+1,base+2, base,base+2,base+3});
    return *this;
}

MeshBuilder& MeshBuilder::addBox(const Vec3& hs, const Vec3& center, const Vec4& color, float uvs) {
    Vec3 c = center;
    // +Y (top)
    addQuad(c+Vec3(-hs.x,hs.y,-hs.z), c+Vec3(hs.x,hs.y,-hs.z),
            c+Vec3(hs.x,hs.y,hs.z),   c+Vec3(-hs.x,hs.y,hs.z), color);
    // -Y (bottom)
    addQuad(c+Vec3(-hs.x,-hs.y,hs.z), c+Vec3(hs.x,-hs.y,hs.z),
            c+Vec3(hs.x,-hs.y,-hs.z), c+Vec3(-hs.x,-hs.y,-hs.z), color);
    // +Z (front)
    addQuad(c+Vec3(-hs.x,-hs.y,hs.z), c+Vec3(hs.x,-hs.y,hs.z),
            c+Vec3(hs.x,hs.y,hs.z),   c+Vec3(-hs.x,hs.y,hs.z), color);
    // -Z (back)
    addQuad(c+Vec3(hs.x,-hs.y,-hs.z), c+Vec3(-hs.x,-hs.y,-hs.z),
            c+Vec3(-hs.x,hs.y,-hs.z), c+Vec3(hs.x,hs.y,-hs.z), color);
    // +X (right)
    addQuad(c+Vec3(hs.x,-hs.y,hs.z), c+Vec3(hs.x,-hs.y,-hs.z),
            c+Vec3(hs.x,hs.y,-hs.z),  c+Vec3(hs.x,hs.y,hs.z), color);
    // -X (left)
    addQuad(c+Vec3(-hs.x,-hs.y,-hs.z), c+Vec3(-hs.x,-hs.y,hs.z),
            c+Vec3(-hs.x,hs.y,hs.z),   c+Vec3(-hs.x,hs.y,-hs.z), color);
    (void)uvs;
    return *this;
}

MeshBuilder& MeshBuilder::addPlane(float w, float d, int divsW, int divsD,
                                   const Vec3& center, const Vec4& color, float uvs) {
    float stepX = w / divsW, stepZ = d / divsD;
    float x0 = center.x - w * 0.5f, z0 = center.z - d * 0.5f;
    uint32_t base = (uint32_t)verts.size();

    for (int j = 0; j <= divsD; j++) for (int i = 0; i <= divsW; i++) {
        Vertex v;
        v.pos    = {x0 + i*stepX, center.y, z0 + j*stepZ};
        v.normal = {0,1,0};
        v.uv     = {(float)i/divsW * uvs, (float)j/divsD * uvs};
        v.color  = color;
        v.tangent= {1,0,0,1};
        verts.push_back(v);
    }
    for (int j = 0; j < divsD; j++) for (int i = 0; i < divsW; i++) {
        uint32_t a = base + j*(divsW+1)+i;
        uint32_t b = a + 1, c = a + (divsW+1), dd = c + 1;
        indices.insert(indices.end(), {a,b,dd, a,dd,c});
    }
    return *this;
}

MeshBuilder& MeshBuilder::addSphere(float radius, int stacks, int slices,
                                    const Vec3& center, const Vec4& color) {
    uint32_t base = (uint32_t)verts.size();
    for (int i = 0; i <= stacks; i++) {
        float phi = PI * i / stacks;
        for (int j = 0; j <= slices; j++) {
            float theta = TWO_PI * j / slices;
            Vertex v;
            v.normal = {sinf(phi)*cosf(theta), cosf(phi), sinf(phi)*sinf(theta)};
            v.pos    = center + v.normal * radius;
            v.uv     = {(float)j/slices, (float)i/stacks};
            v.color  = color;
            v.tangent= {-sinf(theta), 0, cosf(theta), 1};
            verts.push_back(v);
        }
    }
    for (int i = 0; i < stacks; i++) for (int j = 0; j < slices; j++) {
        uint32_t a = base + i*(slices+1)+j;
        uint32_t b = a+1, c = a+(slices+1), d = c+1;
        indices.insert(indices.end(), {a,b,d, a,d,c});
    }
    return *this;
}

MeshBuilder& MeshBuilder::addCylinder(float radius, float height, int slices, bool caps,
                                       const Vec3& center, const Vec4& color) {
    float yb = center.y - height*0.5f, yt = center.y + height*0.5f;
    uint32_t base = (uint32_t)verts.size();

    // Side
    for (int j = 0; j <= 1; j++) for (int i = 0; i <= slices; i++) {
        float theta = TWO_PI * i / slices;
        float cx    = cosf(theta), cz = sinf(theta);
        Vertex v;
        v.pos    = {center.x + cx*radius, j ? yt : yb, center.z + cz*radius};
        v.normal = {cx, 0, cz};
        v.uv     = {(float)i/slices, (float)j};
        v.color  = color;
        v.tangent= {-sinf(theta), 0, cosf(theta), 1};
        verts.push_back(v);
    }
    for (int i = 0; i < slices; i++) {
        uint32_t a = base+i, b = a+1, c = base+(slices+1)+i, d = c+1;
        indices.insert(indices.end(), {a,c,d, a,d,b});
    }
    if (caps) {
        // Bottom cap
        uint32_t ctr = (uint32_t)verts.size();
        {Vertex v; v.pos={center.x,yb,center.z}; v.normal={0,-1,0}; v.color=color; verts.push_back(v);}
        for (int i = 0; i <= slices; i++) {
            float theta=TWO_PI*i/slices;
            Vertex v; v.pos={center.x+cosf(theta)*radius,yb,center.z+sinf(theta)*radius};
            v.normal={0,-1,0}; v.uv={0.5f+cosf(theta)*0.5f,0.5f+sinf(theta)*0.5f}; v.color=color;
            verts.push_back(v);
        }
        for (int i=0;i<slices;i++) indices.insert(indices.end(),{ctr,ctr+i+2,ctr+i+1});
        // Top cap
        uint32_t ctr2=(uint32_t)verts.size();
        {Vertex v; v.pos={center.x,yt,center.z}; v.normal={0,1,0}; v.color=color; verts.push_back(v);}
        for (int i=0;i<=slices;i++) {
            float theta=TWO_PI*i/slices;
            Vertex v; v.pos={center.x+cosf(theta)*radius,yt,center.z+sinf(theta)*radius};
            v.normal={0,1,0}; v.uv={0.5f+cosf(theta)*0.5f,0.5f+sinf(theta)*0.5f}; v.color=color;
            verts.push_back(v);
        }
        for (int i=0;i<slices;i++) indices.insert(indices.end(),{ctr2,ctr2+i+1,ctr2+i+2});
    }
    return *this;
}

MeshBuilder& MeshBuilder::addCapsule(float radius, float height, int stacks, int slices,
                                     const Vec3& center, const Vec4& color) {
    float halfH = height * 0.5f;
    // Bottom hemisphere
    for (int i = 0; i <= stacks/2; i++) {
        float phi = PI * i / stacks;
        uint32_t base = (uint32_t)verts.size();
        for (int j = 0; j <= slices; j++) {
            float theta=TWO_PI*j/slices;
            Vertex v;
            v.normal={sinf(phi)*cosf(theta),-cosf(phi),sinf(phi)*sinf(theta)};
            v.pos=center+v.normal*radius+Vec3{0,-halfH,0};
            v.uv={(float)j/slices,(float)i/stacks*0.5f}; v.color=color;
            verts.push_back(v);
        }
        if (i > 0) for (int j=0;j<slices;j++) {
            uint32_t a=base-slices-1+j,b=a+1,c=base+j,d=c+1;
            indices.insert(indices.end(),{a,b,d,a,d,c});
        }
    }
    addCylinder(radius, height, slices, false, center, color);
    // Top hemisphere
    for (int i = stacks/2; i <= stacks; i++) {
        float phi=PI*i/stacks;
        uint32_t base=(uint32_t)verts.size();
        for (int j=0;j<=slices;j++) {
            float theta=TWO_PI*j/slices;
            Vertex v;
            v.normal={sinf(phi)*cosf(theta),cosf(phi),sinf(phi)*sinf(theta)};
            v.pos=center+v.normal*radius+Vec3{0,halfH,0};
            v.uv={(float)j/slices,0.5f+(float)(i-stacks/2)/stacks*0.5f}; v.color=color;
            verts.push_back(v);
        }
        if (i>stacks/2) for (int j=0;j<slices;j++) {
            uint32_t a=base-slices-1+j,b=a+1,c=base+j,d=c+1;
            indices.insert(indices.end(),{a,b,d,a,d,c});
        }
    }
    return *this;
}

MeshBuilder& MeshBuilder::addRing(float outerR, float innerR, int slices,
                                  const Vec3& center, const Vec4& color) {
    uint32_t base = (uint32_t)verts.size();
    for (int i = 0; i <= slices; i++) {
        float theta = TWO_PI * i / slices;
        float cx = cosf(theta), cz = sinf(theta);
        Vertex vo, vi;
        vo.pos={center.x+cx*outerR,center.y,center.z+cz*outerR}; vo.normal={0,1,0};
        vo.uv={(float)i/slices,0}; vo.color=color;
        vi.pos={center.x+cx*innerR,center.y,center.z+cz*innerR}; vi.normal={0,1,0};
        vi.uv={(float)i/slices,1}; vi.color=color;
        verts.push_back(vo); verts.push_back(vi);
    }
    for (int i=0;i<slices;i++) {
        uint32_t a=base+i*2, b=a+1, c=a+2, d=a+3;
        indices.insert(indices.end(),{a,b,d,a,d,c});
    }
    return *this;
}

MeshBuilder& MeshBuilder::computeTangents() {
    for (size_t i=0;i+2<indices.size();i+=3) {
        auto& v0=verts[indices[i]]; auto& v1=verts[indices[i+1]]; auto& v2=verts[indices[i+2]];
        Vec3 e1=v1.pos-v0.pos, e2=v2.pos-v0.pos;
        Vec2 du1={v1.uv.x-v0.uv.x,v1.uv.y-v0.uv.y};
        Vec2 du2={v2.uv.x-v0.uv.x,v2.uv.y-v0.uv.y};
        float f=1.0f/(du1.x*du2.y-du2.x*du1.y+1e-8f);
        Vec3 T={(f*(du2.y*e1.x-du1.y*e2.x)),
                (f*(du2.y*e1.y-du1.y*e2.y)),
                (f*(du2.y*e1.z-du1.y*e2.z))};
        T=T.normalized();
        for (auto idx:{indices[i],indices[i+1],indices[i+2]})
            verts[idx].tangent={T.x,T.y,T.z,1};
    }
    return *this;
}

MeshBuilder& MeshBuilder::translate(const Vec3& offset) {
    for (auto& v : verts) v.pos = v.pos + offset; return *this; }
MeshBuilder& MeshBuilder::scale(const Vec3& s) {
    for (auto& v : verts) { v.pos={v.pos.x*s.x,v.pos.y*s.y,v.pos.z*s.z}; } return *this; }
MeshBuilder& MeshBuilder::rotate(const Vec3& axis, float angle) {
    Mat4 r = Mat4::RotateAxis(axis,angle);
    for (auto& v : verts) { v.pos=r.transformDir(v.pos); v.normal=r.transformDir(v.normal); }
    return *this;
}
MeshBuilder& MeshBuilder::setColor(const Vec4& c) {
    for (auto& v : verts) v.color=c; return *this; }

void MeshBuilder::build(Mesh& out, GLenum usage) {
    computeTangents();
    out.bounds = computeAABB();
    out.create(verts, indices, usage);
}

AABB MeshBuilder::computeAABB() const {
    AABB box;
    for (auto& v : verts) box.expand(v.pos);
    return box;
}

// ─────────────────────────────────────────────────────────────────────────────
//  GameMeshes builders
// ─────────────────────────────────────────────────────────────────────────────
void GameMeshes::buildPlayer() {
    MeshBuilder mb;
    // Torso
    mb.clear().addBox({0.18f,0.26f,0.12f},{0,0.8f,0},{0.2f,0.5f,0.9f,1.0f});
    mb.build(pTorso);
    // Head
    mb.clear().addSphere(0.15f,8,12,{0,1.12f,0},{0.9f,0.75f,0.6f,1.0f});
    mb.build(pHead);
    // Upper arm (capsule)
    mb.clear().addCapsule(0.06f,0.22f,6,8,{},{0.2f,0.5f,0.9f,1.0f});
    mb.build(pUpperArm);
    // Lower arm
    mb.clear().addCapsule(0.05f,0.18f,6,8,{},{0.9f,0.75f,0.6f,1.0f});
    mb.build(pLowerArm);
    // Upper leg
    mb.clear().addCapsule(0.08f,0.26f,6,8,{},{0.15f,0.15f,0.7f,1.0f});
    mb.build(pUpperLeg);
    // Lower leg
    mb.clear().addCapsule(0.07f,0.24f,6,8,{},{0.15f,0.15f,0.7f,1.0f});
    mb.build(pLowerLeg);
    // Foot
    mb.clear().addBox({0.09f,0.05f,0.15f},{0,-0.05f,0.04f},{0.1f,0.1f,0.1f,1.0f});
    mb.build(pFoot);
    // Backpack
    mb.clear().addBox({0.12f,0.2f,0.08f},{0,0.8f,-0.15f},{0.8f,0.3f,0.1f,1.0f});
    mb.build(pBackpack);
}

void GameMeshes::buildObstacles() {
    MeshBuilder mb;

    // Train car (large elongated box)
    mb.clear();
    mb.addBox({1.2f,1.4f,3.0f},{0,1.4f,0},{0.2f,0.2f,0.8f,1.0f}); // body
    mb.addBox({1.25f,0.1f,3.1f},{0,0,0},{0.15f,0.15f,0.5f,1.0f});  // base
    mb.addBox({0.1f,0.2f,3.0f},{-1.2f,0.3f,0},{0.1f,0.1f,0.1f,1.0f}); // wheel L
    mb.addBox({0.1f,0.2f,3.0f},{1.2f,0.3f,0},{0.1f,0.1f,0.1f,1.0f});  // wheel R
    mb.build(trainCar);

    // Low barrier (duck under)
    mb.clear().addBox({0.8f,0.35f,0.2f},{0,0.35f,0},{1.0f,0.4f,0.0f,1.0f});
    mb.addBox({0.05f,0.35f,0.2f},{-0.8f,0.35f,0},{1.0f,0.4f,0.0f,1.0f});
    mb.addBox({0.05f,0.35f,0.2f},{0.8f,0.35f,0},{1.0f,0.4f,0.0f,1.0f});
    mb.build(barrierLow);

    // High barrier (jump over)
    mb.clear().addBox({0.8f,0.7f,0.2f},{0,0.7f,0},{1.0f,0.2f,0.0f,1.0f});
    mb.addBox({0.05f,0.8f,0.2f},{-0.8f,0.4f,0},{0.8f,0.1f,0.0f,1.0f});
    mb.addBox({0.05f,0.8f,0.2f},{0.8f,0.4f,0},{0.8f,0.1f,0.0f,1.0f});
    mb.build(barrierHigh);

    // Bollard
    mb.clear().addCylinder(0.15f,0.9f,10,true,{0,0.45f,0},{1.0f,0.6f,0.0f,1.0f});
    mb.addRing(0.18f,0.12f,10,{0,0.85f,0},{0.8f,0.8f,0.8f,1.0f});
    mb.build(bollard);

    // Crate
    mb.clear().addBox({0.45f,0.45f,0.45f},{0,0.45f,0},{0.6f,0.4f,0.2f,1.0f});
    mb.build(crate);

    // Traffic cone
    mb.clear().addCylinder(0.0f,0.75f,8,false,{0,0.375f,0},{1.0f,0.4f,0.0f,1.0f});
    mb.addCylinder(0.22f,0.06f,8,true,{0,0.03f,0},{1.0f,1.0f,1.0f,1.0f});
    mb.build(cone);
}

void GameMeshes::buildEnvironment() {
    MeshBuilder mb;

    // Ground (large XZ plane, subdivided for shadow quality)
    mb.clear().addPlane(60.0f, 200.0f, 4, 40, {0,0,0}, {1,1,1,1}, 20.0f);
    mb.build(ground);

    // Sidewalk L
    mb.clear().addPlane(8.0f, 200.0f, 2, 40, {-14.0f, 0.08f, 0}, {0.7f,0.7f,0.7f,1.0f}, 10.0f);
    mb.build(sidewalkL);

    // Sidewalk R
    mb.clear().addPlane(8.0f, 200.0f, 2, 40, {14.0f, 0.08f, 0}, {0.7f,0.7f,0.7f,1.0f}, 10.0f);
    mb.build(sidewalkR);

    // Rail (low guard rail on sides)
    mb.clear().addBox({0.08f,0.5f,100.0f},{0,0.25f,0},{0.7f,0.7f,0.7f,1.0f});
    mb.build(rail);

    // Buildings (4 variants)
    float bColors[4][3]={{0.55f,0.55f,0.6f},{0.45f,0.48f,0.52f},{0.6f,0.55f,0.5f},{0.4f,0.4f,0.45f}};
    float bW[4]={4.0f,5.5f,3.5f,6.0f}, bH[4]={18.0f,12.0f,25.0f,15.0f};
    for (int i=0;i<4;i++) {
        mb.clear();
        mb.addBox({bW[i],bH[i],bW[i]*0.8f},{0,bH[i],0},
                  {bColors[i][0],bColors[i][1],bColors[i][2],1.0f});
        // Roof ledge
        mb.addBox({bW[i]+0.3f,0.3f,bW[i]*0.8f+0.3f},{0,bH[i]*2.0f+0.3f,0},
                  {0.3f,0.3f,0.35f,1.0f});
        mb.build(building[i]);
    }

    // Billboard
    mb.clear();
    mb.addBox({0.1f,2.5f,0.1f},{-1.2f,1.25f,0},{0.3f,0.3f,0.3f,1.0f}); // post L
    mb.addBox({0.1f,2.5f,0.1f},{1.2f,1.25f,0},{0.3f,0.3f,0.3f,1.0f});  // post R
    mb.addQuad({-1.3f,1.0f,0.05f},{1.3f,1.0f,0.05f},{1.3f,3.0f,0.05f},{-1.3f,3.0f,0.05f},{1,1,1,1});
    mb.build(billboard);

    // Lamp post
    mb.clear();
    mb.addCylinder(0.06f,4.5f,8,false,{0,2.25f,0},{0.3f,0.3f,0.35f,1.0f}); // pole
    mb.addBox({0.6f,0.1f,0.1f},{0,4.6f,0},{0.3f,0.3f,0.35f,1.0f});          // arm
    mb.addSphere(0.15f,6,8,{0.5f,4.6f,0},{1.0f,0.95f,0.7f,1.0f});           // bulb
    mb.build(lampPost);

    // Tree
    mb.clear();
    mb.addCylinder(0.12f,2.0f,8,false,{0,1.0f,0},{0.4f,0.25f,0.1f,1.0f});  // trunk
    mb.addSphere(0.9f,8,10,{0,2.5f,0},{0.15f,0.55f,0.15f,1.0f});            // foliage
    mb.addSphere(0.6f,6,8,{0.5f,2.2f,0},{0.12f,0.45f,0.12f,1.0f});
    mb.build(tree);

    // Fence segment
    mb.clear();
    for (int i=0;i<5;i++) {
        float x=-1.5f+i*0.75f;
        mb.addCylinder(0.03f,1.2f,6,false,{x,0.6f,0},{0.7f,0.7f,0.7f,1.0f});
    }
    mb.addBox({1.7f,0.05f,0.03f},{0,1.15f,0},{0.7f,0.7f,0.7f,1.0f});
    mb.addBox({1.7f,0.05f,0.03f},{0,0.6f,0},{0.7f,0.7f,0.7f,1.0f});
    mb.build(fence);

    // Sky dome (inverted sphere, large)
    mb.clear().addSphere(500.0f,16,32);
    // Flip normals to point inward
    for (auto& idx : mb.indices) {} // normals will be handled in shader
    mb.build(skyDome);
}

void GameMeshes::buildPickups() {
    MeshBuilder mb;

    // Coin (flat disc)
    mb.clear().addCylinder(0.25f,0.06f,16,true,{0,0.25f,0},{1.0f,0.85f,0.0f,1.0f});
    mb.addRing(0.27f,0.22f,16,{0,0.28f,0},{1.0f,1.0f,0.5f,1.0f});
    mb.build(coin);

    // Magnet power-up
    mb.clear();
    mb.addRing(0.35f,0.2f,12,{0,0.4f,0},{0.9f,0.1f,0.1f,1.0f});
    mb.addBox({0.15f,0.1f,0.35f},{-0.3f,0.25f,0},{0.9f,0.1f,0.1f,1.0f});
    mb.addBox({0.15f,0.1f,0.35f},{0.3f,0.25f,0},{0.1f,0.1f,0.9f,1.0f});
    mb.build(powerupMagnet);

    // Shield (translucent sphere shell)
    mb.clear().addSphere(0.5f,8,12,{},{0.2f,0.8f,1.0f,0.5f});
    mb.build(powerupShield);

    // Multiplier (star shape)
    mb.clear();
    for (int i=0;i<5;i++) {
        float a=TWO_PI*i/5-HALF_PI;
        float a2=TWO_PI*(i+0.5f)/5-HALF_PI;
        Vec3 outerPt={cosf(a)*0.45f,0.45f+sinf(a)*0.45f,0};
        Vec3 innerPt={cosf(a2)*0.18f,0.45f+sinf(a2)*0.18f,0};
        Vec3 ctr={0,0.45f,0};
        Vec3 nxt={cosf(TWO_PI*(i+1)/5-HALF_PI)*0.45f,0.45f+sinf(TWO_PI*(i+1)/5-HALF_PI)*0.45f,0};
        mb.addQuad(ctr,outerPt,{outerPt.x,outerPt.y,0.08f},{ctr.x,ctr.y,0.08f},{1.0f,0.9f,0.0f,1.0f});
        mb.addQuad(ctr,innerPt,{innerPt.x,innerPt.y,0.08f},{ctr.x,ctr.y,0.08f},{1.0f,0.9f,0.0f,1.0f});
        (void)nxt;
    }
    mb.build(powerupMulti);

    // Boost (rocket shape)
    mb.clear();
    mb.addCylinder(0.14f,0.5f,8,false,{0,0.55f,0},{0.8f,0.2f,0.2f,1.0f});
    mb.addCylinder(0.0f,0.2f,8,false,{0,0.8f,0},{0.9f,0.9f,0.9f,1.0f}); // nose
    mb.addCylinder(0.18f,0.08f,8,true,{0,0.3f,0},{0.6f,0.6f,0.6f,1.0f}); // fin
    mb.build(powerupBoost);
}

void GameMeshes::buildAll() {
    buildPlayer();
    buildObstacles();
    buildEnvironment();
    buildPickups();
    LOGI("GameMeshes: all meshes built");
}

void GameMeshes::destroyAll() {
    ground.destroy(); sidewalkL.destroy(); sidewalkR.destroy(); rail.destroy();
    trainCar.destroy(); barrierLow.destroy(); barrierHigh.destroy();
    bollard.destroy(); crate.destroy(); cone.destroy();
    coin.destroy(); powerupMagnet.destroy(); powerupShield.destroy();
    powerupMulti.destroy(); powerupBoost.destroy();
    pTorso.destroy(); pHead.destroy(); pUpperArm.destroy(); pLowerArm.destroy();
    pUpperLeg.destroy(); pLowerLeg.destroy(); pFoot.destroy(); pBackpack.destroy();
    for (auto& b : building) b.destroy();
    billboard.destroy(); lampPost.destroy(); tree.destroy(); fence.destroy();
    skyDome.destroy();
}
