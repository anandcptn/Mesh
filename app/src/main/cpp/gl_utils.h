#pragma once
#include <GLES3/gl3.h>
#include <EGL/egl.h>
#include <android/log.h>
#include <string>

#define LOG_TAG "StreetDash"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

// ─────────────────────────────────────────────────────────────────────────────
//  GL error checking
// ─────────────────────────────────────────────────────────────────────────────
inline const char* glErrorString(GLenum err) {
    switch (err) {
        case GL_NO_ERROR:                      return "GL_NO_ERROR";
        case GL_INVALID_ENUM:                  return "GL_INVALID_ENUM";
        case GL_INVALID_VALUE:                 return "GL_INVALID_VALUE";
        case GL_INVALID_OPERATION:             return "GL_INVALID_OPERATION";
        case GL_OUT_OF_MEMORY:                 return "GL_OUT_OF_MEMORY";
        case GL_INVALID_FRAMEBUFFER_OPERATION: return "GL_INVALID_FRAMEBUFFER_OPERATION";
        default:                               return "UNKNOWN_ERROR";
    }
}

inline bool _checkGLError(const char* file, int line) {
    bool ok = true;
    GLenum err;
    while ((err = glGetError()) != GL_NO_ERROR) {
        LOGE("GL ERROR [%s:%d] %s (0x%04x)", file, line, glErrorString(err), err);
        ok = false;
    }
    return ok;
}

#define GL_CHECK()        _checkGLError(__FILE__, __LINE__)
#define GL_CALL(x)        do { x; _checkGLError(__FILE__, __LINE__); } while(0)

// ─────────────────────────────────────────────────────────────────────────────
//  Framebuffer helpers
// ─────────────────────────────────────────────────────────────────────────────
struct Framebuffer {
    GLuint fbo       = 0;
    GLuint colorTex  = 0;
    GLuint depthTex  = 0;
    GLuint depthRbo  = 0;
    int    width     = 0;
    int    height    = 0;

    // Color + depth renderbuffer (for scene rendering)
    bool createColorDepth(int w, int h, GLenum colorFormat = GL_RGBA16F) {
        width = w; height = h;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        glGenTextures(1, &colorTex);
        glBindTexture(GL_TEXTURE_2D, colorTex);
        glTexImage2D(GL_TEXTURE_2D, 0, colorFormat, w, h, 0,
                     (colorFormat == GL_RGBA16F || colorFormat == GL_RGBA) ? GL_RGBA : GL_RGBA,
                     GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);

        glGenRenderbuffers(1, &depthRbo);
        glBindRenderbuffer(GL_RENDERBUFFER, depthRbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthRbo);

        bool ok = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (!ok) LOGE("Framebuffer incomplete (colorDepth %dx%d)", w, h);
        return ok;
    }

    // Shadow map (depth only)
    bool createDepthOnly(int w, int h) {
        width = w; height = h;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        glGenTextures(1, &depthTex);
        glBindTexture(GL_TEXTURE_2D, depthTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0,
                     GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTex, 0);

        GLenum drawBufs[1] = {GL_NONE};
        glDrawBuffers(1, drawBufs);
        glReadBuffer(GL_NONE);

        bool ok = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (!ok) LOGE("Framebuffer incomplete (depthOnly %dx%d)", w, h);
        return ok;
    }

    // Dual color buffers (ping-pong bloom)
    GLuint colorTex2 = 0;
    bool createDualColor(int w, int h) {
        width = w; height = h;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        GLuint* textures[2] = {&colorTex, &colorTex2};
        GLenum attachments[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
        for (int i=0; i<2; i++) {
            glGenTextures(1, textures[i]);
            glBindTexture(GL_TEXTURE_2D, *textures[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, attachments[i], GL_TEXTURE_2D, *textures[i], 0);
        }
        glDrawBuffers(2, attachments);

        glGenRenderbuffers(1, &depthRbo);
        glBindRenderbuffer(GL_RENDERBUFFER, depthRbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRbo);

        bool ok = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return ok;
    }

    void bind()   { glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0,0,width,height); }
    void unbind() { glBindFramebuffer(GL_FRAMEBUFFER, 0); }

    void destroy() {
        if (fbo)      { glDeleteFramebuffers(1,  &fbo);      fbo=0; }
        if (colorTex) { glDeleteTextures(1,       &colorTex); colorTex=0; }
        if (colorTex2){ glDeleteTextures(1,       &colorTex2);colorTex2=0; }
        if (depthTex) { glDeleteTextures(1,       &depthTex); depthTex=0; }
        if (depthRbo) { glDeleteRenderbuffers(1,  &depthRbo); depthRbo=0; }
    }
};

// ─────────────────────────────────────────────────────────────────────────────
//  Ping-pong framebuffers for blur passes
// ─────────────────────────────────────────────────────────────────────────────
struct PingPong {
    GLuint fbo[2]  = {};
    GLuint tex[2]  = {};
    int    width   = 0;
    int    height  = 0;

    bool create(int w, int h) {
        width = w; height = h;
        glGenFramebuffers(2, fbo);
        glGenTextures(2, tex);
        for (int i=0; i<2; i++) {
            glBindFramebuffer(GL_FRAMEBUFFER, fbo[i]);
            glBindTexture(GL_TEXTURE_2D, tex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[i], 0);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return true;
    }

    void destroy() {
        glDeleteFramebuffers(2, fbo);
        glDeleteTextures(2, tex);
        fbo[0]=fbo[1]=tex[0]=tex[1]=0;
    }
};

// ─────────────────────────────────────────────────────────────────────────────
//  Screen-quad VAO for post-processing
// ─────────────────────────────────────────────────────────────────────────────
struct ScreenQuad {
    GLuint vao = 0;
    GLuint vbo = 0;

    void create() {
        float verts[] = {
            -1,-1, 0,0,  1,-1, 1,0,  1,1, 1,1,
            -1,-1, 0,0,  1, 1, 1,1, -1,1, 0,1
        };
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4*sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4*sizeof(float), (void*)(2*sizeof(float)));
        glBindVertexArray(0);
    }

    void draw() {
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
    }

    void destroy() {
        if (vao) glDeleteVertexArrays(1, &vao);
        if (vbo) glDeleteBuffers(1, &vbo);
        vao = vbo = 0;
    }
};

// ─────────────────────────────────────────────────────────────────────────────
//  Buffer helpers
// ─────────────────────────────────────────────────────────────────────────────
inline GLuint createVBO(const void* data, GLsizeiptr size, GLenum usage = GL_STATIC_DRAW) {
    GLuint vbo;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, size, data, usage);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return vbo;
}

inline GLuint createIBO(const void* data, GLsizeiptr size, GLenum usage = GL_STATIC_DRAW) {
    GLuint ibo;
    glGenBuffers(1, &ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, size, data, usage);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    return ibo;
}

inline GLuint createUBO(const void* data, GLsizeiptr size, GLenum usage = GL_DYNAMIC_DRAW) {
    GLuint ubo;
    glGenBuffers(1, &ubo);
    glBindBuffer(GL_UNIFORM_BUFFER, ubo);
    glBufferData(GL_UNIFORM_BUFFER, size, data, usage);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);
    return ubo;
}

// ─────────────────────────────────────────────────────────────────────────────
//  GL state manager (reduces redundant state changes)
// ─────────────────────────────────────────────────────────────────────────────
struct GLState {
    bool       blendEnabled   = false;
    GLenum     blendSrc       = GL_ONE;
    GLenum     blendDst       = GL_ZERO;
    bool       depthTest      = true;
    bool       depthWrite     = true;
    bool       cullFace       = true;
    GLenum     cullMode       = GL_BACK;
    GLuint     boundProgram   = 0;
    GLuint     boundVAO       = 0;
    int        activeTexUnit  = 0;
    GLuint     boundTex[16]   = {};

    void setBlend(bool enable, GLenum src=GL_SRC_ALPHA, GLenum dst=GL_ONE_MINUS_SRC_ALPHA) {
        if (blendEnabled != enable) {
            blendEnabled = enable;
            if (enable) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        }
        if (enable && (blendSrc!=src || blendDst!=dst)) {
            blendSrc=src; blendDst=dst;
            glBlendFunc(src, dst);
        }
    }
    void setDepthTest(bool enable) {
        if (depthTest!=enable) { depthTest=enable;
            if(enable) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST); }
    }
    void setDepthWrite(bool enable) {
        if (depthWrite!=enable) { depthWrite=enable; glDepthMask(enable?GL_TRUE:GL_FALSE); }
    }
    void setCullFace(bool enable, GLenum mode=GL_BACK) {
        if (cullFace!=enable) { cullFace=enable;
            if(enable) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE); }
        if (enable && cullMode!=mode) { cullMode=mode; glCullFace(mode); }
    }
    void useProgram(GLuint prog) {
        if (boundProgram!=prog) { boundProgram=prog; glUseProgram(prog); }
    }
    void bindVAO(GLuint vao) {
        if (boundVAO!=vao) { boundVAO=vao; glBindVertexArray(vao); }
    }
    void bindTexture(int unit, GLenum target, GLuint tex) {
        if (activeTexUnit!=unit) { activeTexUnit=unit; glActiveTexture(GL_TEXTURE0+unit); }
        if (boundTex[unit]!=tex) { boundTex[unit]=tex; glBindTexture(target,tex); }
    }
    void reset() {
        blendEnabled=false; blendSrc=GL_ONE; blendDst=GL_ZERO;
        depthTest=true; depthWrite=true; cullFace=true; cullMode=GL_BACK;
        boundProgram=0; boundVAO=0; activeTexUnit=0;
        memset(boundTex,0,sizeof(boundTex));
    }
};
