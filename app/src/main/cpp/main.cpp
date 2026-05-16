#include <android/log.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <android/input.h>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <random>
#include <algorithm>

#define LOG_TAG "StreetDash"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ==================== MATH ====================

struct Vec3 { float x, y, z; };

struct Mat4 {
    float m[16];

    static Mat4 identity() {
        Mat4 r = {};
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }

    static Vec3 vsub(Vec3 a, Vec3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
    static Vec3 vcross(Vec3 a, Vec3 b) { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
    static float vdot(Vec3 a, Vec3 b)  { return a.x*b.x + a.y*b.y + a.z*b.z; }
    static Vec3 vnorm(Vec3 v) { float l = sqrtf(vdot(v,v)); return {v.x/l, v.y/l, v.z/l}; }

    static Mat4 perspective(float fovyDeg, float aspect, float n, float f) {
        Mat4 r = {};
        float t = 1.0f / tanf(fovyDeg * 0.5f * (float)M_PI / 180.0f);
        r.m[0]  = t / aspect;
        r.m[5]  = t;
        r.m[10] = (f + n) / (n - f);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * f * n) / (n - f);
        return r;
    }

    static Mat4 lookAt(Vec3 eye, Vec3 center, Vec3 up) {
        Vec3 f = vnorm(vsub(center, eye));
        Vec3 s = vnorm(vcross(f, up));
        Vec3 u = vcross(s, f);
        Mat4 r = identity();
        r.m[0]=s.x; r.m[4]=s.y; r.m[8]=s.z;
        r.m[1]=u.x; r.m[5]=u.y; r.m[9]=u.z;
        r.m[2]=-f.x; r.m[6]=-f.y; r.m[10]=-f.z;
        r.m[12]=-vdot(s,eye); r.m[13]=-vdot(u,eye); r.m[14]=vdot(f,eye);
        return r;
    }

    static Mat4 translate(float tx, float ty, float tz) {
        Mat4 r = identity();
        r.m[12]=tx; r.m[13]=ty; r.m[14]=tz;
        return r;
    }

    static Mat4 scale(float sx, float sy, float sz) {
        Mat4 r = identity();
        r.m[0]=sx; r.m[5]=sy; r.m[10]=sz;
        return r;
    }

    static Mat4 rotateX(float a) {
        Mat4 r = identity();
        float c=cosf(a), s=sinf(a);
        r.m[5]=c; r.m[6]=-s; r.m[9]=s; r.m[10]=c;
        return r;
    }

    static Mat4 rotateY(float a) {
        Mat4 r = identity();
        float c=cosf(a), s=sinf(a);
        r.m[0]=c; r.m[2]=s; r.m[8]=-s; r.m[10]=c;
        return r;
    }

    Mat4 operator*(const Mat4& b) const {
        Mat4 r = {};
        for(int i=0;i<4;i++) for(int j=0;j<4;j++) for(int k=0;k<4;k++)
            r.m[i+j*4] += m[i+k*4]*b.m[k+j*4];
        return r;
    }
};

// ==================== SHADERS ====================

static const char* VS_SRC = R"(
attribute vec4 a_Pos;
attribute vec4 a_Color;
uniform mat4 u_MVP;
varying vec4 v_Color;
void main() {
    gl_Position = u_MVP * a_Pos;
    v_Color = a_Color;
}
)";

static const char* FS_SRC = R"(
precision mediump float;
varying vec4 v_Color;
void main() {
    gl_FragColor = v_Color;
}
)";

// Simple 2D overlay shader
static const char* VS_2D = R"(
attribute vec2 a_Pos;
attribute vec4 a_Color;
uniform vec2 u_Screen;
varying vec4 v_Color;
void main() {
    vec2 clip = (a_Pos / u_Screen) * 2.0 - 1.0;
    gl_Position = vec4(clip.x, -clip.y, 0.0, 1.0);
    v_Color = a_Color;
}
)";

static const char* FS_2D = R"(
precision mediump float;
varying vec4 v_Color;
void main() {
    gl_FragColor = v_Color;
}
)";

// ==================== GL HELPERS ====================

static GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if(!ok) {
        char log[512]; glGetShaderInfoLog(s, 512, nullptr, log);
        LOGE("Shader compile error: %s", log);
    }
    return s;
}

static GLuint linkProgram(const char* vs, const char* fs) {
    GLuint prog = glCreateProgram();
    glAttachShader(prog, compileShader(GL_VERTEX_SHADER, vs));
    glAttachShader(prog, compileShader(GL_FRAGMENT_SHADER, fs));
    glLinkProgram(prog);
    GLint ok; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if(!ok) {
        char log[512]; glGetProgramInfoLog(prog, 512, nullptr, log);
        LOGE("Program link error: %s", log);
    }
    return prog;
}

// ==================== GEOMETRY BUILDER ====================

struct Vertex {
    float x, y, z;
    float r, g, b, a;
};

struct Mesh {
    std::vector<Vertex> verts;
    std::vector<unsigned short> idx;

    void addQuad(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, float r, float g, float b, float a=1.0f) {
        unsigned short base = (unsigned short)verts.size();
        verts.push_back({p0.x,p0.y,p0.z, r,g,b,a});
        verts.push_back({p1.x,p1.y,p1.z, r,g,b,a});
        verts.push_back({p2.x,p2.y,p2.z, r,g,b,a});
        verts.push_back({p3.x,p3.y,p3.z, r,g,b,a});
        idx.insert(idx.end(), {base,(unsigned short)(base+1),(unsigned short)(base+2),
                                base,(unsigned short)(base+2),(unsigned short)(base+3)});
    }

    void addBox(float cx, float cy, float cz, float hw, float hh, float hd,
                float r, float g, float b, float a=1.0f) {
        float x0=cx-hw, x1=cx+hw, y0=cy-hh, y1=cy+hh, z0=cz-hd, z1=cz+hd;
        float dr=r*0.7f, dg=g*0.7f, db=b*0.7f;
        float tr=std::min(r*1.2f,1.0f), tg=std::min(g*1.2f,1.0f), tb=std::min(b*1.2f,1.0f);
        // front
        addQuad({x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}, r,g,b,a);
        // back
        addQuad({x1,y0,z0},{x0,y0,z0},{x0,y1,z0},{x1,y1,z0}, dr,dg,db,a);
        // left
        addQuad({x0,y0,z0},{x0,y0,z1},{x0,y1,z1},{x0,y1,z0}, dr,dg,db,a);
        // right
        addQuad({x1,y0,z1},{x1,y0,z0},{x1,y1,z0},{x1,y1,z1}, dr,dg,db,a);
        // top
        addQuad({x0,y1,z1},{x1,y1,z1},{x1,y1,z0},{x0,y1,z0}, tr,tg,tb,a);
        // bottom
        addQuad({x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}, dr*0.5f,dg*0.5f,db*0.5f,a);
    }

    void clear() { verts.clear(); idx.clear(); }
};

// ==================== GAME CONSTANTS ====================

static const float LANE_X[3] = {-2.2f, 0.0f, 2.2f};
static const float GROUND_Y  = 0.0f;
static const float PLAYER_HEIGHT = 1.8f;

enum GameState { STATE_MENU, STATE_PLAYING, STATE_DEAD };

enum ObstacleType { OBS_TRAIN, OBS_BARRIER_HIGH, OBS_BARRIER_LOW, OBS_TWIN };

struct Obstacle {
    ObstacleType type;
    int lane;        // lane index (0,1,2), -1 means spans multiple
    int lane2;       // second lane for TWIN
    float z;
    float width, height, depth;
    float r,g,b;
    bool passed;
    bool active;
};

struct Coin {
    int lane;
    float z;
    float y;
    float rot;
    bool collected;
    bool active;
};

struct Powerup {
    int type; // 0=magnet, 1=boost, 2=multiplier
    int lane;
    float z;
    bool collected;
    bool active;
};

// ==================== GAME STATE ====================

struct Game {
    GameState state;
    float score;
    int coins;
    int lives;
    float speed;
    float spawnTimer;
    float coinTimer;
    float powerupTimer;
    float distance;

    // Player
    int playerLane;
    float playerY;       // world Y
    float playerYVel;
    bool  isJumping;
    bool  isRolling;
    float rollTimer;
    float laneX;         // actual X (lerps toward LANE_X[playerLane])
    float laneXVel;
    float playerRot;     // lean angle
    float runAnim;       // running animation angle

    // Power-ups
    float magnetTime;
    float boostTime;
    float multiplierTime;

    // Hit flash
    float hitFlash;

    // Menu
    float menuAnim;

    std::vector<Obstacle> obstacles;
    std::vector<Coin>     coinList;
    std::vector<Powerup>  powerups;

    // Touch
    float touchStartX, touchStartY;
    bool  touching;
    double touchStartTime;

    // RNG
    std::mt19937 rng;

    void init() {
        state      = STATE_MENU;
        score      = 0;
        coins      = 0;
        lives      = 3;
        speed      = 12.0f;
        spawnTimer = 0;
        coinTimer  = 0;
        powerupTimer = 0;
        distance   = 0;

        playerLane = 1;
        playerY    = GROUND_Y;
        playerYVel = 0;
        isJumping  = false;
        isRolling  = false;
        rollTimer  = 0;
        laneX      = LANE_X[1];
        laneXVel   = 0;
        playerRot  = 0;
        runAnim    = 0;

        magnetTime     = 0;
        boostTime      = 0;
        multiplierTime = 0;
        hitFlash       = 0;
        menuAnim       = 0;

        touching = false;
        obstacles.clear();
        coinList.clear();
        powerups.clear();
        rng.seed((unsigned)time(nullptr));
    }

    void startGame() {
        init();
        state = STATE_PLAYING;
        lives = 3;
        speed = 12.0f;
    }

    int randLane() { return rng() % 3; }
    float randF()  { return (rng() % 1000) / 1000.0f; }

    void spawnObstacle() {
        Obstacle o;
        o.z = -55.0f;
        o.passed = false;
        o.active = true;
        int t = rng() % 10;
        if(t < 4) {
            o.type   = OBS_TRAIN;
            o.lane   = randLane();
            o.lane2  = -1;
            o.width  = 1.8f;
            o.height = 3.0f;
            o.depth  = 4.0f;
            o.r=0.85f; o.g=0.1f; o.b=0.1f;
        } else if(t < 6) {
            o.type   = OBS_BARRIER_HIGH;
            o.lane   = randLane();
            o.lane2  = -1;
            o.width  = 1.8f;
            o.height = 2.5f;
            o.depth  = 0.4f;
            o.r=0.9f; o.g=0.5f; o.b=0.0f;
        } else if(t < 8) {
            o.type   = OBS_BARRIER_LOW;
            o.lane   = randLane();
            o.lane2  = -1;
            o.width  = 1.8f;
            o.height = 1.0f;
            o.depth  = 0.4f;
            o.r=0.2f; o.g=0.2f; o.b=0.9f;
        } else {
            // Twin trains - block 2 lanes
            o.type  = OBS_TWIN;
            int l1  = rng() % 3;
            int l2  = (l1 + 1 + rng()%2) % 3;
            o.lane  = l1;
            o.lane2 = l2;
            o.width  = 1.8f;
            o.height = 3.0f;
            o.depth  = 4.0f;
            o.r=0.6f; o.g=0.0f; o.b=0.8f;
        }
        obstacles.push_back(o);
    }

    void spawnCoins() {
        int lane  = randLane();
        float y   = 0.5f + randF() * 1.5f;
        int count = 5 + rng() % 6;
        for(int i = 0; i < count; i++) {
            Coin c;
            c.lane = lane;
            c.z    = -45.0f - i * 2.5f;
            c.y    = y;
            c.rot  = randF() * 6.28f;
            c.collected = false;
            c.active    = true;
            coinList.push_back(c);
        }
    }

    void spawnPowerup() {
        if(randF() > 0.3f) return;
        Powerup p;
        p.type  = rng() % 3;
        p.lane  = randLane();
        p.z     = -55.0f;
        p.collected = false;
        p.active    = true;
        powerups.push_back(p);
    }

    void jump() {
        if(!isJumping && !isRolling) {
            isJumping  = true;
            playerYVel = 14.0f;
        }
    }

    void roll() {
        if(!isJumping) {
            isRolling = true;
            rollTimer = 0.7f;
        } else {
            // Dive down
            playerYVel = -20.0f;
        }
    }

    void moveLeft()  { if(playerLane > 0) { playerLane--; laneXVel = -30.0f; } }
    void moveRight() { if(playerLane < 2) { playerLane++; laneXVel =  30.0f; } }

    bool collidesPlayer(float ox, float oz, float ohw, float ohh, float ohd) {
        float ph = isRolling ? 0.9f : PLAYER_HEIGHT;
        float px = laneX;
        float py = playerY + ph * 0.5f;
        float pz = 0.0f;

        return fabsf(px - ox) < (0.8f + ohw) &&
               fabsf(py - (GROUND_Y + ohh*0.5f)) < (ph*0.5f + ohh*0.5f) &&
               fabsf(pz - oz) < (1.0f + ohd);
    }

    void takeDamage() {
        if(hitFlash > 0) return;
        lives--;
        hitFlash = 0.6f;
        if(lives <= 0) {
            state = STATE_DEAD;
        }
    }

    void update(float dt) {
        if(state == STATE_MENU) {
            menuAnim += dt;
            return;
        }
        if(state == STATE_DEAD) return;

        float eff_speed = speed * (boostTime > 0 ? 1.6f : 1.0f);

        // Distance & score
        distance += eff_speed * dt;
        score = distance * 0.1f + coins * 10.0f;
        if(multiplierTime > 0) score *= 2.0f;

        // Speed ramp
        speed += dt * 0.3f;
        if(speed > 35.0f) speed = 35.0f;

        // Timers
        if(magnetTime     > 0) magnetTime     -= dt;
        if(boostTime      > 0) boostTime      -= dt;
        if(multiplierTime > 0) multiplierTime -= dt;
        if(hitFlash       > 0) hitFlash       -= dt;

        // Player physics
        if(isJumping) {
            playerYVel -= 28.0f * dt;
            playerY    += playerYVel * dt;
            if(playerY <= GROUND_Y) {
                playerY    = GROUND_Y;
                playerYVel = 0;
                isJumping  = false;
            }
        }

        if(isRolling) {
            rollTimer -= dt;
            if(rollTimer <= 0) {
                isRolling = false;
                rollTimer = 0;
            }
        }

        // Lane lerp
        float targetX = LANE_X[playerLane];
        laneXVel += (targetX - laneX) * 25.0f * dt;
        laneXVel *= (1.0f - 8.0f*dt);
        laneX    += laneXVel * dt;
        if(fabsf(laneX - targetX) < 0.05f) { laneX = targetX; laneXVel = 0; }

        // Lean angle
        float targetRot = -laneXVel * 0.04f;
        playerRot += (targetRot - playerRot) * 8.0f * dt;

        // Run animation
        runAnim += dt * 8.0f;

        // Spawn timers
        spawnTimer -= dt;
        if(spawnTimer <= 0) {
            spawnObstacle();
            spawnPowerup();
            spawnTimer = 1.0f + randF() * 1.5f;
        }
        coinTimer -= dt;
        if(coinTimer <= 0) {
            spawnCoins();
            coinTimer = 0.8f + randF() * 1.0f;
        }

        // Move & check obstacles
        for(auto& o : obstacles) {
            if(!o.active) continue;
            o.z += eff_speed * dt;
            if(o.z > 8.0f) { o.active = false; continue; }
            if(!o.passed && o.z > -1.5f) {
                o.passed = true;
                // Check collision
                float ox = LANE_X[o.lane];
                bool hit = collidesPlayer(ox, o.z, o.width*0.5f, o.height, o.depth*0.5f);
                if(o.type == OBS_TWIN) {
                    float ox2 = LANE_X[o.lane2];
                    hit = hit || collidesPlayer(ox2, o.z, o.width*0.5f, o.height, o.depth*0.5f);
                }
                if(hit) takeDamage();
            }
        }

        // Move & collect coins
        for(auto& c : coinList) {
            if(!c.active) continue;
            c.z   += eff_speed * dt;
            c.rot += dt * 3.0f;
            if(c.z > 8.0f) { c.active = false; continue; }
            // Magnet pull
            if(magnetTime > 0) {
                float cx = LANE_X[c.lane];
                float dx = laneX - cx;
                float dz = 0.0f - c.z;
                float dist = sqrtf(dx*dx + dz*dz + 1e-4f);
                if(dist < 6.0f) {
                    c.lane = playerLane;
                    c.z   += dz * 4.0f * dt;
                }
            }
            // Collect
            float cx = LANE_X[c.lane];
            if(!c.collected &&
               fabsf(laneX - cx) < 1.5f &&
               fabsf(c.z) < 1.5f &&
               fabsf(c.y - (playerY + 0.8f)) < 1.5f)
            {
                c.collected = true;
                c.active    = false;
                coins++;
            }
        }

        // Power-ups
        for(auto& p : powerups) {
            if(!p.active) continue;
            p.z += eff_speed * dt;
            if(p.z > 8.0f) { p.active = false; continue; }
            float px2 = LANE_X[p.lane];
            if(!p.collected &&
               fabsf(laneX - px2) < 1.5f &&
               fabsf(p.z) < 2.0f)
            {
                p.collected = true;
                p.active    = false;
                if(p.type == 0) magnetTime     = 8.0f;
                if(p.type == 1) boostTime      = 5.0f;
                if(p.type == 2) multiplierTime = 10.0f;
            }
        }

        // Cleanup
        obstacles.erase(std::remove_if(obstacles.begin(), obstacles.end(),
            [](const Obstacle& o){ return !o.active; }), obstacles.end());
        coinList.erase(std::remove_if(coinList.begin(), coinList.end(),
            [](const Coin& c){ return !c.active; }), coinList.end());
        powerups.erase(std::remove_if(powerups.begin(), powerups.end(),
            [](const Powerup& p){ return !p.active; }), powerups.end());
    }

    // Touch input
    void onTouchDown(float x, float y) {
        touching      = true;
        touchStartX   = x;
        touchStartY   = y;
        touchStartTime = 0;
    }

    void onTouchUp(float x, float y, float W, float H, double elapsed) {
        if(!touching) return;
        touching = false;
        float dx = x - touchStartX;
        float dy = y - touchStartY;
        float adx = fabsf(dx), ady = fabsf(dy);
        float threshold = W * 0.06f;

        if(state == STATE_MENU || state == STATE_DEAD) {
            startGame();
            return;
        }

        if(adx < threshold && ady < threshold) {
            // Tap — jump
            if(state == STATE_PLAYING) jump();
            return;
        }

        if(adx > ady) {
            if(dx > 0) moveRight();
            else        moveLeft();
        } else {
            if(dy < 0) jump();
            else        roll();
        }
    }
};

// ==================== RENDERER ====================

struct Renderer {
    GLuint prog3D, prog2D;
    GLuint vbo, ebo;
    int W, H;

    Mesh mesh;

    void init(int w, int h) {
        W = w; H = h;
        prog3D = linkProgram(VS_SRC,  FS_SRC);
        prog2D = linkProgram(VS_2D,   FS_2D);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthFunc(GL_LEQUAL);
    }

    void uploadMesh() {
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     mesh.verts.size() * sizeof(Vertex),
                     mesh.verts.data(), GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                     mesh.idx.size() * sizeof(unsigned short),
                     mesh.idx.data(), GL_DYNAMIC_DRAW);
    }

    void drawMesh(const Mat4& mvp) {
        if(mesh.idx.empty()) return;
        glUseProgram(prog3D);
        uploadMesh();

        GLint locMVP   = glGetUniformLocation(prog3D, "u_MVP");
        GLint locPos   = glGetAttribLocation (prog3D, "a_Pos");
        GLint locColor = glGetAttribLocation (prog3D, "a_Color");

        glUniformMatrix4fv(locMVP, 1, GL_FALSE, mvp.m);
        glEnableVertexAttribArray(locPos);
        glEnableVertexAttribArray(locColor);
        glVertexAttribPointer(locPos,   3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
        glVertexAttribPointer(locColor, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(3*sizeof(float)));
        glDrawElements(GL_TRIANGLES, (GLsizei)mesh.idx.size(), GL_UNSIGNED_SHORT, nullptr);
        glDisableVertexAttribArray(locPos);
        glDisableVertexAttribArray(locColor);
    }

    void drawRect2D(float x, float y, float w, float h, float r, float g, float b, float a=1.0f) {
        struct V2 { float x, y, r, g, b, a; };
        V2 verts[4] = {
            {x,   y,   r,g,b,a},
            {x+w, y,   r,g,b,a},
            {x+w, y+h, r,g,b,a},
            {x,   y+h, r,g,b,a}
        };
        unsigned short idx[6] = {0,1,2, 0,2,3};
        GLuint vb2, eb2;
        glGenBuffers(1, &vb2); glGenBuffers(1, &eb2);
        glBindBuffer(GL_ARRAY_BUFFER, vb2);
        glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STREAM_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, eb2);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(idx), idx, GL_STREAM_DRAW);

        glUseProgram(prog2D);
        GLint locSc  = glGetUniformLocation(prog2D, "u_Screen");
        GLint locPos = glGetAttribLocation (prog2D, "a_Pos");
        GLint locCol = glGetAttribLocation (prog2D, "a_Color");
        glUniform2f(locSc, (float)W, (float)H);
        glEnableVertexAttribArray(locPos);
        glEnableVertexAttribArray(locCol);
        glVertexAttribPointer(locPos, 2, GL_FLOAT, GL_FALSE, sizeof(V2), (void*)0);
        glVertexAttribPointer(locCol, 4, GL_FLOAT, GL_FALSE, sizeof(V2), (void*)(2*sizeof(float)));
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, nullptr);
        glDisableVertexAttribArray(locPos);
        glDisableVertexAttribArray(locCol);
        glDeleteBuffers(1, &vb2); glDeleteBuffers(1, &eb2);
    }

    // Draw a digit at pixel position using 7-segment style rectangles
    void drawDigit(int d, float px, float py, float sz, float r, float g, float b) {
        // 7 segments: top, topL, topR, mid, botL, botR, bot
        bool segs[10][7] = {
            {1,1,1,0,1,1,1}, // 0
            {0,0,1,0,0,1,0}, // 1
            {1,0,1,1,1,0,1}, // 2
            {1,0,1,1,0,1,1}, // 3
            {0,1,1,1,0,1,0}, // 4
            {1,1,0,1,0,1,1}, // 5
            {1,1,0,1,1,1,1}, // 6
            {1,0,1,0,0,1,0}, // 7
            {1,1,1,1,1,1,1}, // 8
            {1,1,1,1,0,1,1}, // 9
        };
        if(d<0||d>9) return;
        float t=sz*0.12f, w=sz*0.5f, h=sz*0.5f;
        // top
        if(segs[d][0]) drawRect2D(px+t, py,      w-2*t, t, r,g,b);
        // topL
        if(segs[d][1]) drawRect2D(px,   py+t,    t, h-2*t, r,g,b);
        // topR
        if(segs[d][2]) drawRect2D(px+w-t, py+t,  t, h-2*t, r,g,b);
        // mid
        if(segs[d][3]) drawRect2D(px+t, py+h-t/2,w-2*t, t, r,g,b);
        // botL
        if(segs[d][4]) drawRect2D(px,   py+h+t,  t, h-2*t, r,g,b);
        // botR
        if(segs[d][5]) drawRect2D(px+w-t, py+h+t,t, h-2*t, r,g,b);
        // bot
        if(segs[d][6]) drawRect2D(px+t, py+2*h-t,w-2*t, t, r,g,b);
    }

    void drawNumber(int n, float px, float py, float sz, float r, float g, float b) {
        std::string s = std::to_string(n);
        for(char c : s) {
            drawDigit(c-'0', px, py, sz, r,g,b);
            px += sz * 0.6f;
        }
    }

    void buildPlayerMesh(const Game& g) {
        float px = g.laneX;
        float py = g.playerY;
        float anim = g.runAnim;
        float roll = g.isRolling ? 0.5f : 1.0f;

        // Body (torso)
        mesh.addBox(px, py + 0.9f * roll, 0, 0.35f, 0.45f * roll, 0.2f,
                    0.2f, 0.5f, 0.9f);
        // Head
        if(!g.isRolling)
            mesh.addBox(px, py + 1.65f, 0, 0.28f, 0.28f, 0.22f,
                        0.9f, 0.75f, 0.55f);
        // Left arm
        float armAngle = sinf(anim) * 0.6f;
        mesh.addBox(px - 0.5f, py + 0.8f + armAngle * 0.15f, armAngle * 0.1f,
                    0.12f, 0.3f, 0.12f, 0.9f, 0.75f, 0.55f);
        // Right arm
        mesh.addBox(px + 0.5f, py + 0.8f - armAngle * 0.15f, -armAngle * 0.1f,
                    0.12f, 0.3f, 0.12f, 0.9f, 0.75f, 0.55f);
        // Left leg
        float legAngle = sinf(anim + (float)M_PI) * 0.5f;
        mesh.addBox(px - 0.2f, py + 0.3f + legAngle * 0.1f, legAngle * 0.15f,
                    0.15f, 0.4f, 0.15f, 0.15f, 0.15f, 0.7f);
        // Right leg
        mesh.addBox(px + 0.2f, py + 0.3f - legAngle * 0.1f, -legAngle * 0.15f,
                    0.15f, 0.4f, 0.15f, 0.15f, 0.15f, 0.7f);
    }

    void buildGroundMesh(float offset) {
        float tileLen = 8.0f;
        int numTiles  = 14;
        float startZ  = -60.0f;
        float tileOff = fmodf(offset, tileLen);
        for(int i = 0; i < numTiles; i++) {
            float z0 = startZ + i * tileLen + tileOff;
            float z1 = z0 + tileLen;
            bool alt = ((i % 2) == 0);
            float gc = alt ? 0.28f : 0.32f;
            mesh.addQuad({-4.0f, 0, z0}, {4.0f, 0, z0},
                          {4.0f, 0, z1}, {-4.0f, 0, z1},
                          gc, gc, gc);
            // Lane markers
            for(int l = 0; l < 2; l++) {
                float mx = -1.1f + l * 2.2f;
                mesh.addQuad({mx-0.05f, 0.01f, z0}, {mx+0.05f, 0.01f, z0},
                              {mx+0.05f, 0.01f, z1}, {mx-0.05f, 0.01f, z1},
                              0.9f, 0.8f, 0.0f);
            }
        }
        // Side walls (buildings suggestion)
        for(int i = 0; i < numTiles; i++) {
            float z0 = startZ + i * tileLen + tileOff;
            bool alt = ((i % 3) == 0);
            float h  = alt ? 8.0f : 5.0f;
            float wc = alt ? 0.4f : 0.5f;
            mesh.addBox(-6.5f, h*0.5f, z0+tileLen*0.5f, 2.0f, h*0.5f, tileLen*0.5f,
                        wc, wc, wc*1.1f);
            mesh.addBox(6.5f, h*0.5f, z0+tileLen*0.5f, 2.0f, h*0.5f, tileLen*0.5f,
                        wc*0.9f, wc*0.9f, wc);
        }
    }

    void buildObstacles(const Game& g) {
        for(auto& o : g.obstacles) {
            if(!o.active) continue;
            if(o.type == OBS_TWIN) {
                mesh.addBox(LANE_X[o.lane],  o.height*0.5f, o.z,
                            o.width*0.5f, o.height*0.5f, o.depth*0.5f,
                            o.r, o.g, o.b);
                mesh.addBox(LANE_X[o.lane2], o.height*0.5f, o.z,
                            o.width*0.5f, o.height*0.5f, o.depth*0.5f,
                            o.r, o.g, o.b);
            } else {
                float oy = (o.type == OBS_BARRIER_LOW) ? o.height*0.5f
                                                         : o.height*0.5f;
                mesh.addBox(LANE_X[o.lane], oy, o.z,
                            o.width*0.5f, o.height*0.5f, o.depth*0.5f,
                            o.r, o.g, o.b);
                // Glow strip on top
                float gr=std::min(o.r*1.5f,1.0f), gg=std::min(o.g*1.5f,1.0f),
                      gb=std::min(o.b*1.5f,1.0f);
                mesh.addBox(LANE_X[o.lane], o.height + 0.08f, o.z,
                            o.width*0.5f, 0.08f, o.depth*0.5f, gr,gg,gb);
            }
        }
    }

    void buildCoins(const Game& g) {
        for(auto& c : g.coinList) {
            if(!c.active) continue;
            float cx = LANE_X[c.lane];
            // Spinning coin (flattened box)
            float scale = fabsf(cosf(c.rot));
            float hw = 0.3f * scale + 0.02f;
            mesh.addBox(cx, c.y + g.playerY, c.z, hw, 0.3f, 0.04f,
                        1.0f, 0.85f, 0.0f);
        }
    }

    void buildPowerups(const Game& g) {
        float colors[3][3] = {
            {0.0f, 0.8f, 1.0f},  // magnet = cyan
            {1.0f, 0.3f, 0.0f},  // boost  = orange
            {0.8f, 0.0f, 1.0f}   // multi  = purple
        };
        for(auto& p : g.powerups) {
            if(!p.active) continue;
            int t = p.type;
            mesh.addBox(LANE_X[p.lane], 1.0f, p.z, 0.35f, 0.35f, 0.35f,
                        colors[t][0], colors[t][1], colors[t][2]);
            // Glow outer
            mesh.addBox(LANE_X[p.lane], 1.0f, p.z, 0.45f, 0.45f, 0.45f,
                        colors[t][0]*0.5f, colors[t][1]*0.5f, colors[t][2]*0.5f, 0.5f);
        }
    }

    void renderSky(const Game& g) {
        // Draw gradient sky (2D rects)
        // Top
        drawRect2D(0,0, (float)W, (float)H*0.55f, 0.05f, 0.10f, 0.35f);
        // Horizon
        drawRect2D(0,(float)H*0.45f, (float)W, (float)H*0.15f, 0.15f,0.25f,0.55f);
    }

    void renderHUD(const Game& g) {
        // Score
        drawRect2D(8, 8, 160, 44, 0,0,0, 0.5f);
        drawNumber((int)g.score, 14, 14, 34, 1,1,0.2f);

        // Coins
        drawRect2D(8, 58, 100, 36, 0,0,0, 0.5f);
        // Coin icon
        drawRect2D(14, 64, 18, 18, 1.0f,0.85f,0.0f);
        drawNumber(g.coins, 38, 64, 26, 1,1,1);

        // Lives
        for(int i=0; i<3; i++) {
            float lx = (float)W - 36.0f - i*30.0f;
            float cr = (i < g.lives) ? 1.0f : 0.3f;
            float cg = (i < g.lives) ? 0.1f : 0.1f;
            float cb = (i < g.lives) ? 0.1f : 0.1f;
            drawRect2D(lx, 8, 22, 22, cr,cg,cb);
        }

        // Power-up bars
        float bx = 8;
        float by = (float)H - 30.0f;
        if(g.magnetTime > 0) {
            drawRect2D(bx, by, g.magnetTime * 15.0f, 14, 0,0.8f,1.0f);
            bx += g.magnetTime * 15.0f + 4;
        }
        if(g.boostTime > 0) {
            drawRect2D(bx, by, g.boostTime * 20.0f, 14, 1.0f,0.4f,0.0f);
            bx += g.boostTime * 20.0f + 4;
        }
        if(g.multiplierTime > 0) {
            drawRect2D(bx, by, g.multiplierTime * 10.0f, 14, 0.8f,0,1.0f);
        }

        // Hit flash
        if(g.hitFlash > 0) {
            float fa = g.hitFlash * 0.6f;
            drawRect2D(0, 0, (float)W, (float)H, 1,0,0, fa);
        }
    }

    void renderMenu(const Game& g) {
        // Dark overlay
        drawRect2D(0, 0, (float)W, (float)H, 0, 0, 0, 0.6f);
        // Title
        float pulse = 0.7f + sinf(g.menuAnim * 2.0f) * 0.3f;
        float tw = (float)W * 0.7f, tx = ((float)W - tw) * 0.5f, ty = (float)H * 0.2f;
        drawRect2D(tx, ty, tw, 80, 0.9f*pulse, 0.6f*pulse, 0.0f);
        // S T R E E T  D A S H  letters (simplified as colored blocks)
        for(int i = 0; i < 10; i++) {
            float lx = tx + 10 + i * (tw-20) / 10.0f;
            drawRect2D(lx, ty+10, (tw-20)/11.0f - 2, 60, pulse, pulse*0.7f, 0);
        }
        // "TAP TO PLAY" blink
        if(fmodf(g.menuAnim, 1.0f) < 0.6f) {
            float py = (float)H * 0.65f;
            drawRect2D((float)W*0.25f, py, (float)W*0.5f, 50, 0.1f,0.6f,0.9f,0.9f);
        }
        // High score
        drawRect2D((float)W*0.3f, (float)H*0.8f, (float)W*0.4f, 40, 0,0,0,0.5f);
        drawNumber(0, (float)W*0.35f, (float)H*0.82f, 28, 1,1,0.5f);
    }

    void renderDead(const Game& g) {
        drawRect2D(0, 0, (float)W, (float)H, 0.1f, 0, 0, 0.7f);
        // GAME OVER
        float cx = (float)W * 0.15f, cy = (float)H * 0.25f;
        drawRect2D(cx, cy, (float)W*0.7f, 70, 0.8f,0,0, 0.9f);
        for(int i=0;i<8;i++) {
            drawRect2D(cx+8+i*(((float)W*0.7f-16)/8), cy+8,
                       (float)W*0.7f/10, 54, 1,0.2f+i*0.07f,0, 0.9f);
        }
        // Score display
        float sy = (float)H * 0.48f;
        drawRect2D((float)W*0.2f, sy, (float)W*0.6f, 50, 0,0,0,0.6f);
        drawNumber((int)g.score, (float)W*0.25f, sy+8, 34, 1,1,0.2f);
        // Coins
        drawRect2D((float)W*0.2f, sy+58, (float)W*0.6f, 40, 0,0,0,0.5f);
        drawNumber(g.coins, (float)W*0.25f, sy+66, 26, 1,0.85f,0);
        // Tap to retry
        if(fmodf(g.menuAnim, 1.0f) < 0.65f) {
            drawRect2D((float)W*0.2f, (float)H*0.78f, (float)W*0.6f, 44, 0.1f,0.5f,0.9f,0.9f);
        }
    }

    void render(const Game& g, float groundOffset) {
        glViewport(0, 0, W, H);

        // Sky
        glDisable(GL_DEPTH_TEST);
        renderSky(g);
        glEnable(GL_DEPTH_TEST);
        glClear(GL_DEPTH_BUFFER_BIT);

        // Camera
        float camX  = g.laneX * 0.4f;
        float camY  = 5.5f;
        float camZ  = 9.5f;
        float lookX = g.laneX * 0.2f;

        Mat4 proj = Mat4::perspective(60.0f, (float)W/(float)H, 0.5f, 200.0f);
        Mat4 view = Mat4::lookAt({camX,camY,camZ}, {lookX,1.0f,-10.0f}, {0,1,0});
        Mat4 vp   = proj * view;

        // Ground + scene
        mesh.clear();
        buildGroundMesh(groundOffset);
        buildObstacles(g);
        buildCoins(g);
        buildPowerups(g);
        buildPlayerMesh(g);
        drawMesh(vp);

        // HUD (2D, no depth)
        glDisable(GL_DEPTH_TEST);
        if(g.state == STATE_PLAYING) renderHUD(g);
        if(g.state == STATE_MENU)    { renderHUD(g); renderMenu(g); }
        if(g.state == STATE_DEAD)    { renderHUD(g); renderDead(g); }
        glEnable(GL_DEPTH_TEST);
    }
};

// ==================== APP ENGINE ====================

struct Engine {
    android_app* app;
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    int W, H;
    bool initialized;
    bool hasFocus;

    Game     game;
    Renderer renderer;
    float    groundOffset;
    double   lastTime;

    Engine() : app(nullptr), display(EGL_NO_DISPLAY), surface(EGL_NO_SURFACE),
               context(EGL_NO_CONTEXT), W(0), H(0), initialized(false),
               hasFocus(false), groundOffset(0), lastTime(0) {}

    bool initDisplay() {
        display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        eglInitialize(display, nullptr, nullptr);

        const EGLint attribs[] = {
            EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
            EGL_BLUE_SIZE,  8, EGL_GREEN_SIZE, 8, EGL_RED_SIZE, 8,
            EGL_DEPTH_SIZE, 24,
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
            EGL_NONE
        };
        EGLConfig config;
        EGLint numConfigs;
        eglChooseConfig(display, attribs, &config, 1, &numConfigs);
        if(!numConfigs) {
            const EGLint fallback[] = {
                EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                EGL_BLUE_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_RED_SIZE, 8,
                EGL_DEPTH_SIZE, 16,
                EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                EGL_NONE
            };
            eglChooseConfig(display, fallback, &config, 1, &numConfigs);
        }

        EGLint fmt;
        eglGetConfigAttrib(display, config, EGL_NATIVE_VISUAL_ID, &fmt);

        surface = eglCreateWindowSurface(display, config, app->window, nullptr);
        const EGLint ctxAttribs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
        context = eglCreateContext(display, config, EGL_NO_CONTEXT, ctxAttribs);

        if(eglMakeCurrent(display, surface, surface, context) == EGL_FALSE) {
            LOGE("eglMakeCurrent failed");
            return false;
        }

        eglQuerySurface(display, surface, EGL_WIDTH,  &W);
        eglQuerySurface(display, surface, EGL_HEIGHT, &H);
        LOGI("Display %dx%d", W, H);

        renderer.init(W, H);
        game.init();
        initialized = true;
        return true;
    }

    void termDisplay() {
        if(display != EGL_NO_DISPLAY) {
            eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if(context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
            if(surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
            eglTerminate(display);
        }
        display     = EGL_NO_DISPLAY;
        context     = EGL_NO_CONTEXT;
        surface     = EGL_NO_SURFACE;
        initialized = false;
    }

    void frame() {
        if(!initialized) return;

        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        double now = ts.tv_sec + ts.tv_nsec * 1e-9;
        float dt   = (lastTime == 0) ? 0.016f : (float)(now - lastTime);
        lastTime   = now;
        if(dt > 0.05f) dt = 0.05f;

        // Ground scroll
        if(game.state == STATE_PLAYING) {
            float eff = game.speed * (game.boostTime > 0 ? 1.6f : 1.0f);
            groundOffset -= eff * dt;
            game.menuAnim += dt;
        } else {
            game.menuAnim += dt;
        }

        game.update(dt);
        renderer.render(game, groundOffset);

        eglSwapBuffers(display, surface);
    }

    int32_t handleInput(AInputEvent* event) {
        if(AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION) {
            int action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
            float x = AMotionEvent_getX(event, 0);
            float y = AMotionEvent_getY(event, 0);
            if(action == AMOTION_EVENT_ACTION_DOWN) {
                game.onTouchDown(x, y);
                return 1;
            }
            if(action == AMOTION_EVENT_ACTION_UP) {
                game.onTouchUp(x, y, (float)W, (float)H, 0);
                return 1;
            }
        }
        return 0;
    }
};

static Engine g_engine;

static void handleCmd(android_app* app, int32_t cmd) {
    switch(cmd) {
        case APP_CMD_INIT_WINDOW:
            if(app->window != nullptr) g_engine.initDisplay();
            break;
        case APP_CMD_TERM_WINDOW:
            g_engine.termDisplay();
            break;
        case APP_CMD_GAINED_FOCUS:
            g_engine.hasFocus = true;
            break;
        case APP_CMD_LOST_FOCUS:
            g_engine.hasFocus = false;
            break;
        case APP_CMD_SAVE_STATE:
            break;
        default:
            break;
    }
}

static int32_t handleInput(android_app* app, AInputEvent* event) {
    return g_engine.handleInput(event);
}

void android_main(android_app* state) {
    g_engine.app = state;
    state->userData     = &g_engine;
    state->onAppCmd     = handleCmd;
    state->onInputEvent = handleInput;
    g_engine.lastTime   = 0;

    LOGI("StreetDash starting");

    while(true) {
        int events;
        android_poll_source* source;
        int ident = ALooper_pollAll(g_engine.initialized && g_engine.hasFocus ? 0 : -1,
                                    nullptr, &events, (void**)&source);
        if(ident >= 0 && source != nullptr) source->process(state, source);
        if(state->destroyRequested != 0) {
            g_engine.termDisplay();
            return;
        }
        if(g_engine.initialized && g_engine.hasFocus) {
            g_engine.frame();
        }
    }
}
