#include "cube.hpp"
#include <algorithm>
#include <any>
#include <array>
#include <cmath>
#include <numeric>
#include <unordered_map>

#define private public
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/render/OpenGL.hpp>
#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/desktop/state/FocusState.hpp>
#include <hyprland/src/config/ConfigValue.hpp>
#include <hyprland/src/config/ConfigManager.hpp>
#include <hyprland/src/devices/IPointer.hpp>
#include <hyprland/src/managers/animation/AnimationManager.hpp>
#include <hyprland/src/managers/animation/DesktopAnimationManager.hpp>
#include <hyprland/src/managers/cursor/CursorShapeOverrideController.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>
#include <hyprland/src/managers/eventLoop/EventLoopManager.hpp>
#include <hyprland/src/helpers/time/Time.hpp>
#undef private

#include "CubePassElement.hpp"

namespace {

constexpr float CUBE_PI = 3.14159265358979323846f;
inline float    deg2rad(float d) { return d * CUBE_PI / 180.0f; }

struct Mat4 {
    float m[16] = {};

    static Mat4 identity() {
        Mat4 r;
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }

    static Mat4 perspective(float fovYRad, float aspect, float zn, float zf) {
        Mat4  r;
        float f = 1.0f / std::tan(fovYRad * 0.5f);
        r.m[0]  = f / aspect;
        r.m[5]  = f;
        r.m[10] = (zf + zn) / (zn - zf);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * zf * zn) / (zn - zf);
        return r;
    }

    static Mat4 translate(float x, float y, float z) {
        Mat4 r  = identity();
        r.m[12] = x;
        r.m[13] = y;
        r.m[14] = z;
        return r;
    }

    static Mat4 rotateX(float rad) {
        Mat4  r = identity();
        float c = std::cos(rad), s = std::sin(rad);
        r.m[5]  = c;
        r.m[6]  = s;
        r.m[9]  = -s;
        r.m[10] = c;
        return r;
    }

    static Mat4 rotateY(float rad) {
        Mat4  r = identity();
        float c = std::cos(rad), s = std::sin(rad);
        r.m[0]  = c;
        r.m[2]  = -s;
        r.m[8]  = s;
        r.m[10] = c;
        return r;
    }

    static Mat4 scale(float x, float y, float z) {
        Mat4 r = identity();
        r.m[0] = x;
        r.m[5] = y;
        r.m[10] = z;
        return r;
    }
};

Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
                sum += a.m[k * 4 + row] * b.m[col * 4 + k];
            r.m[col * 4 + row] = sum;
        }
    }
    return r;
}

struct Vec3 {
    float x, y, z;
};

Vec3 transformPoint(const Mat4& mat, Vec3 p) {
    return {
        mat.m[0] * p.x + mat.m[4] * p.y + mat.m[8] * p.z + mat.m[12],
        mat.m[1] * p.x + mat.m[5] * p.y + mat.m[9] * p.z + mat.m[13],
        mat.m[2] * p.x + mat.m[6] * p.y + mat.m[10] * p.z + mat.m[14],
    };
}

Vec3 transformDir(const Mat4& mat, Vec3 v) {
    return {
        mat.m[0] * v.x + mat.m[4] * v.y + mat.m[8] * v.z,
        mat.m[1] * v.x + mat.m[5] * v.y + mat.m[9] * v.z,
        mat.m[2] * v.x + mat.m[6] * v.y + mat.m[10] * v.z,
    };
}

const char* FACE_VS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
uniform mat4 u_mvp;
out vec2 v_uv;
void main() {
    v_uv = a_uv;
    gl_Position = u_mvp * vec4(a_pos, 0.0, 1.0);
}
)";

const char* FACE_FS = R"(#version 300 es
precision highp float;
in vec2 v_uv;
uniform sampler2D u_tex;
uniform float u_shade;
uniform float u_zoom;
uniform float u_isFront;
out vec4 fragColor;
void main() {
    vec4 tex = texture(u_tex, v_uv);
    vec3 col = tex.rgb * u_shade;

    // Crisp subtle glass edge highlight when in 3D cube view
    float edgeDist = min(min(v_uv.x, 1.0 - v_uv.x), min(v_uv.y, 1.0 - v_uv.y));
    float border = (1.0 - smoothstep(0.002, 0.009, edgeDist)) * u_zoom;
    vec3 borderCol = mix(vec3(0.45, 0.52, 0.68), vec3(0.48, 0.64, 0.97), u_isFront);
    col = mix(col, borderCol, border * 0.55);

    fragColor = vec4(col, 1.0);
}
)";

const char* BG_VS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
out vec2 v_uv;
void main() {
    v_uv = a_uv;
    gl_Position = vec4(a_pos * 2.0, 0.0, 1.0);
}
)";

const char* BG_FS = R"(#version 300 es
precision highp float;
in vec2 v_uv;
out vec4 fragColor;
void main() {
    vec2 c = v_uv - vec2(0.5, 0.48);
    float d = length(c * vec2(1.4, 1.0));
    vec3 inner = vec3(0.11, 0.13, 0.21);
    vec3 outer = vec3(0.04, 0.05, 0.08);
    vec3 col = mix(inner, outer, smoothstep(0.0, 0.95, d));
    fragColor = vec4(col, 1.0);
}
)";

GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    return s;
}

GLuint linkProgram(const char* vsSrc, const char* fsSrc) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);
    GLuint p  = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return p;
}

void damageCubeMonitor(WP<Hyprutils::Animation::CBaseAnimatedVariable>) {
    if (g_pCube)
        g_pCube->damage();
}

} // namespace

CCubeOverview::~CCubeOverview() {
    g_pHyprRenderer->makeEGLCurrent();
    cleanupGL();
    for (auto& f : faces)
        f.fb.release();
    Cursor::overrideController->unsetOverride(Cursor::CURSOR_OVERRIDE_UNKNOWN);
    if (pMonitor)
        g_pHyprOpenGL->markBlurDirtyForMonitor(pMonitor.lock());
}

void CCubeOverview::initGL() {
    if (glReady)
        return;

    faceProg = linkProgram(FACE_VS, FACE_FS);
    bgProg   = linkProgram(BG_VS, BG_FS);

    // Unit quad centered at origin: pos in [-0.5, +0.5], uv in [0, 1]
    // Top vertex (+0.5) maps to v=1.0, bottom (-0.5) maps to v=0.0 (standard GL FBO orientation).
    const float verts[] = {
        -0.5f,  0.5f, 0.0f, 1.0f,
        -0.5f, -0.5f, 0.0f, 0.0f,
         0.5f, -0.5f, 1.0f, 0.0f,
        -0.5f,  0.5f, 0.0f, 1.0f,
         0.5f, -0.5f, 1.0f, 0.0f,
         0.5f,  0.5f, 1.0f, 1.0f,
    };

    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    glReady = true;
}

void CCubeOverview::cleanupGL() {
    if (!glReady)
        return;
    if (faceProg)
        glDeleteProgram(faceProg);
    if (bgProg)
        glDeleteProgram(bgProg);
    if (quadVBO)
        glDeleteBuffers(1, &quadVBO);
    if (quadVAO)
        glDeleteVertexArrays(1, &quadVAO);
    faceProg = bgProg = quadVBO = quadVAO = 0;
    glReady                               = false;
}

CCubeOverview::CCubeOverview(PHLWORKSPACE startedOn_) : startedOn(startedOn_) {
    const auto PMONITOR = Desktop::focusState()->monitor();
    pMonitor            = PMONITOR;

    // Collect all non-empty workspaces (plus current workspace so we always have at least 1)
    std::vector<PHLWORKSPACE> activeList;
    for (const auto& ws : g_pCompositor->getWorkspaces()) {
        if (!ws || ws->m_id <= 0 || ws->m_isSpecialWorkspace)
            continue;
        if (ws->getWindows() > 0 || ws == startedOn)
            activeList.push_back(ws.lock());
    }
    if (activeList.empty() && startedOn)
        activeList.push_back(startedOn);

    std::sort(activeList.begin(), activeList.end(), [](const PHLWORKSPACE& a, const PHLWORKSPACE& b) {
        return a->m_id < b->m_id;
    });

    int numFaces = (int)activeList.size();
    polySides    = std::max(4, numFaces); // <=4: cube faces (90 deg); 5: pentagon; 6: hexagon; etc.
    stepAngle    = 360.0f / (float)polySides;

    faces.resize(numFaces);
    openedFace = 0;
    for (int i = 0; i < numFaces; ++i) {
        faces[i].workspaceID = activeList[i]->m_id;
        faces[i].pWorkspace  = activeList[i];
        if (activeList[i] == startedOn)
            openedFace = i;
    }
    closeFace = openedFace;

    g_pHyprRenderer->makeEGLCurrent();
    initGL();

    CBox         monbox      = {{0, 0}, pMonitor->m_pixelSize};
    PHLWORKSPACE openSpecial = PMONITOR->m_activeSpecialWorkspace;
    if (openSpecial)
        PMONITOR->m_activeSpecialWorkspace.reset();

    g_pHyprRenderer->m_bBlockSurfaceFeedback = true;
    startedOn->m_visible                     = false;

    for (int i = 0; i < numFaces; ++i) {
        auto& face = faces[i];
        face.fb.alloc(monbox.w, monbox.h, PMONITOR->m_output->state->state().drmFormat);

        CRegion fakeDamage{0, 0, INT16_MAX, INT16_MAX};
        g_pHyprRenderer->beginRender(PMONITOR, fakeDamage, RENDER_MODE_FULL_FAKE, nullptr, &face.fb);
        g_pHyprOpenGL->clear(CHyprColor{0.04, 0.05, 0.08, 1.0});

        const auto PWS = g_pCompositor->getWorkspaceByID(face.workspaceID);
        face.pWorkspace = PWS;

        if (PWS) {
            PMONITOR->m_activeWorkspace = PWS;
            g_pDesktopAnimationManager->startAnimation(PWS, CDesktopAnimationManager::ANIMATION_TYPE_IN, true, true);
            PWS->m_visible = true;

            if (PWS == startedOn)
                PMONITOR->m_activeSpecialWorkspace = openSpecial;

            g_pHyprRenderer->renderWorkspace(PMONITOR, PWS, Time::steadyNow(), monbox);

            PWS->m_visible = false;
            g_pDesktopAnimationManager->startAnimation(PWS, CDesktopAnimationManager::ANIMATION_TYPE_OUT, false, true);

            if (PWS == startedOn)
                PMONITOR->m_activeSpecialWorkspace.reset();
        } else {
            g_pHyprRenderer->renderWorkspace(PMONITOR, nullptr, Time::steadyNow(), monbox);
        }

        g_pHyprOpenGL->m_renderData.blockScreenShader = true;
        g_pHyprRenderer->endRender();
    }

    g_pHyprRenderer->m_bBlockSurfaceFeedback = false;
    PMONITOR->m_activeSpecialWorkspace       = openSpecial;
    PMONITOR->m_activeWorkspace              = startedOn;
    startedOn->m_visible                     = true;
    g_pDesktopAnimationManager->startAnimation(startedOn, CDesktopAnimationManager::ANIMATION_TYPE_IN, true, true);

    float startYaw = openedFace * stepAngle;

    auto animCfg = g_pConfigManager->getAnimationPropertyConfig("windowsMove");
    g_pAnimationManager->createAnimation(0.0f, zoom, animCfg, AVARDAMAGE_NONE);
    g_pAnimationManager->createAnimation(startYaw, yaw, animCfg, AVARDAMAGE_NONE);
    g_pAnimationManager->createAnimation(0.0f, pitch, animCfg, AVARDAMAGE_NONE);

    zoom->setUpdateCallback(damageCubeMonitor);
    yaw->setUpdateCallback(damageCubeMonitor);
    pitch->setUpdateCallback(damageCubeMonitor);

    // Smoothly zoom out into Zorin-style 3D perspective
    *zoom  = 1.0f;
    *yaw   = startYaw + (numFaces > 1 ? 18.0f : 0.0f);
    *pitch = 10.0f;

    Cursor::overrideController->setOverride("grab", Cursor::CURSOR_OVERRIDE_UNKNOWN);
    lastMousePos = g_pInputManager->getMouseCoordsInternal() - pMonitor->m_position;

    mouseMoveHook = g_pHookSystem->hookDynamic("mouseMove", [this](void*, SCallbackInfo& info, std::any) {
        if (closing)
            return;
        info.cancelled = true;
        Vector2D cur   = g_pInputManager->getMouseCoordsInternal() - pMonitor->m_position;
        if (dragging) {
            Vector2D delta = cur - lastMousePos;
            if ((cur - dragStartPos).size() > 8.0)
                dragMoved = true;

            float newYaw   = yaw->value() - (float)delta.x * 0.28f;
            float newPitch = std::clamp(pitch->value() + (float)delta.y * 0.20f, -34.0f, 34.0f);
            yaw->setValueAndWarp(newYaw);
            pitch->setValueAndWarp(newPitch);
            damage();
        }
        lastMousePos = cur;
    });

    mouseButtonHook = g_pHookSystem->hookDynamic("mouseButton", [this](void*, SCallbackInfo& info, std::any param) {
        if (closing)
            return;
        info.cancelled = true;

        auto ev = std::any_cast<IPointer::SButtonEvent>(param);
        if (ev.state == WL_POINTER_BUTTON_STATE_PRESSED) {
            if (ev.button == 273) { // Right click -> close immediately
                close();
                return;
            }
            dragging     = true;
            dragMoved    = false;
            dragStartPos = g_pInputManager->getMouseCoordsInternal() - pMonitor->m_position;
            lastMousePos = dragStartPos;
            Cursor::overrideController->setOverride("grabbing", Cursor::CURSOR_OVERRIDE_UNKNOWN);
        } else {
            Cursor::overrideController->setOverride("grab", Cursor::CURSOR_OVERRIDE_UNKNOWN);
            bool wasDragging = dragging;
            dragging         = false;
            if (wasDragging && !dragMoved) {
                // Click without drag -> select front-facing workspace and zoom in
                close();
            } else if (wasDragging && dragMoved) {
                // Gently snap pitch toward a pleasing angle if barely tilted
                damage();
            }
        }
    });

    mouseAxisHook = g_pHookSystem->hookDynamic("mouseAxis", [this](void*, SCallbackInfo& info, std::any param) {
        if (closing)
            return;
        info.cancelled = true;
        try {
            auto map = std::any_cast<std::unordered_map<std::string, std::any>>(param);
            auto ev  = std::any_cast<IPointer::SAxisEvent>(map.at("event"));
            if (ev.delta > 0.0)
                spinStep(1);
            else if (ev.delta < 0.0)
                spinStep(-1);
        } catch (...) {
            try {
                auto ev = std::any_cast<IPointer::SAxisEvent>(param);
                if (ev.delta > 0.0)
                    spinStep(1);
                else if (ev.delta < 0.0)
                    spinStep(-1);
            } catch (...) {}
        }
    });
}

int CCubeOverview::findNearestFace(float yawDeg) const {
    if (faces.empty())
        return 0;
    int   bestIdx  = 0;
    float bestDiff = 1e9f;
    for (int i = 0; i < (int)faces.size(); ++i) {
        float faceAng = i * stepAngle;
        float diff    = std::fmod(yawDeg - faceAng, 360.0f);
        if (diff > 180.0f) diff -= 360.0f;
        if (diff < -180.0f) diff += 360.0f;
        if (std::fabs(diff) < bestDiff) {
            bestDiff = std::fabs(diff);
            bestIdx  = i;
        }
    }
    return bestIdx;
}

void CCubeOverview::spinStep(int deltaFaces) {
    if (closing || faces.size() <= 1)
        return;
    int   cur  = findNearestFace(yaw->goal());
    int   next = (cur + deltaFaces + (int)faces.size()) % (int)faces.size();
    float curAng  = yaw->goal();
    float tgtAng  = next * stepAngle;
    float diff    = std::fmod(tgtAng - curAng, 360.0f);
    if (diff > 180.0f) diff -= 360.0f;
    if (diff < -180.0f) diff += 360.0f;
    *yaw = curAng + diff;
    damage();
}

void CCubeOverview::redrawFace(int idx) {
    if (!pMonitor || idx < 0 || idx >= (int)faces.size())
        return;

    blockOverviewRendering = true;
    g_pHyprRenderer->makeEGLCurrent();

    CBox  monbox = {{0, 0}, pMonitor->m_pixelSize};
    auto& face   = faces[idx];

    if (face.fb.m_size != monbox.size()) {
        face.fb.release();
        face.fb.alloc(monbox.w, monbox.h, pMonitor->m_output->state->state().drmFormat);
    }

    CRegion fakeDamage{0, 0, INT16_MAX, INT16_MAX};
    g_pHyprRenderer->beginRender(pMonitor.lock(), fakeDamage, RENDER_MODE_FULL_FAKE, nullptr, &face.fb);
    g_pHyprOpenGL->clear(CHyprColor{0.04, 0.05, 0.08, 1.0});

    PHLWORKSPACE openSpecial = pMonitor->m_activeSpecialWorkspace;
    if (openSpecial)
        pMonitor->m_activeSpecialWorkspace.reset();

    startedOn->m_visible = false;

    const auto PWS = g_pCompositor->getWorkspaceByID(face.workspaceID);
    face.pWorkspace = PWS;

    if (PWS) {
        pMonitor->m_activeWorkspace = PWS;
        g_pDesktopAnimationManager->startAnimation(PWS, CDesktopAnimationManager::ANIMATION_TYPE_IN, true, true);
        PWS->m_visible = true;
        if (PWS == startedOn)
            pMonitor->m_activeSpecialWorkspace = openSpecial;

        g_pHyprRenderer->renderWorkspace(pMonitor.lock(), PWS, Time::steadyNow(), monbox);

        PWS->m_visible = false;
        g_pDesktopAnimationManager->startAnimation(PWS, CDesktopAnimationManager::ANIMATION_TYPE_OUT, false, true);
        if (PWS == startedOn)
            pMonitor->m_activeSpecialWorkspace.reset();
    } else {
        g_pHyprRenderer->renderWorkspace(pMonitor.lock(), nullptr, Time::steadyNow(), monbox);
    }

    g_pHyprOpenGL->m_renderData.blockScreenShader = true;
    g_pHyprRenderer->endRender();

    pMonitor->m_activeSpecialWorkspace = openSpecial;
    pMonitor->m_activeWorkspace        = startedOn;
    startedOn->m_visible               = true;
    g_pDesktopAnimationManager->startAnimation(startedOn, CDesktopAnimationManager::ANIMATION_TYPE_IN, true, true);

    blockOverviewRendering = false;
}

void CCubeOverview::redrawAll() {
    for (int i = 0; i < (int)faces.size(); ++i)
        redrawFace(i);
}

void CCubeOverview::damage() {
    if (!pMonitor)
        return;
    blockDamageReporting = true;
    g_pHyprRenderer->damageMonitor(pMonitor.lock());
    blockDamageReporting = false;
}

void CCubeOverview::onDamageReported() {
    damageDirty = true;
    damage();
    if (pMonitor)
        g_pCompositor->scheduleFrameForMonitor(pMonitor.lock());
}

void CCubeOverview::onPreRender() {
    if (damageDirty) {
        damageDirty = false;
        redrawFace(closing ? closeFace : openedFace);
    }
}

void CCubeOverview::close() {
    if (closing)
        return;

    closing  = true;
    dragging = false;

    // Pick whichever existing face is closest to the camera
    int   idx       = findNearestFace(yaw->value());
    closeFace       = idx;
    float curYaw    = yaw->value();
    float faceAng   = idx * stepAngle;
    float diff      = std::fmod(faceAng - curYaw, 360.0f);
    if (diff > 180.0f) diff -= 360.0f;
    if (diff < -180.0f) diff += 360.0f;
    float snappedYaw = curYaw + diff;

    const auto& TARGET = faces[closeFace];

    if (TARGET.workspaceID != pMonitor->activeWorkspaceID()) {
        pMonitor->setSpecialWorkspace(0);
        const auto NEWWS = g_pCompositor->getWorkspaceByID(TARGET.workspaceID);
        const auto OLDWS = pMonitor->m_activeWorkspace;

        if (!NEWWS)
            g_pKeybindManager->changeworkspace(std::to_string(TARGET.workspaceID));
        else
            g_pKeybindManager->changeworkspace(NEWWS->getConfigName());

        g_pDesktopAnimationManager->startAnimation(pMonitor->m_activeWorkspace, CDesktopAnimationManager::ANIMATION_TYPE_IN, true, true);
        g_pDesktopAnimationManager->startAnimation(OLDWS, CDesktopAnimationManager::ANIMATION_TYPE_OUT, false, true);
        startedOn = pMonitor->m_activeWorkspace;
    }

    *yaw   = snappedYaw;
    *pitch = 0.0f;
    *zoom  = 0.0f;

    zoom->setCallbackOnEnd([](auto) { g_pEventLoopManager->doLater([] { g_pCube.reset(); }); });
}

void CCubeOverview::render() {
    g_pHyprRenderer->m_renderPass.add(makeUnique<CCubePassElement>());
}

void CCubeOverview::fullRender() {
    if (!pMonitor || !glReady)
        return;

    // Save GL state we touch so Hyprland's compositor state remains pristine
    GLint     prevProg = 0, prevVAO = 0, prevVBO = 0, prevActiveTex = 0, prevTex2D = 0;
    GLboolean prevBlend = glIsEnabled(GL_BLEND);
    GLboolean prevCull  = glIsEnabled(GL_CULL_FACE);
    GLboolean prevDepth = glIsEnabled(GL_DEPTH_TEST);
    GLboolean prevSciss = glIsEnabled(GL_SCISSOR_TEST);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prevVAO);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &prevVBO);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex2D);

    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glViewport(0, 0, (GLsizei)pMonitor->m_pixelSize.x, (GLsizei)pMonitor->m_pixelSize.y);

    // 1. Draw subtle radial gradient backdrop
    glUseProgram(bgProg);
    glBindVertexArray(quadVAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    // 2. Build 3D perspective camera for cube (<=4 faces) or regular N-gon prism (5=pentagon, 6=hexagon, ...)
    float aspect   = (float)pMonitor->m_pixelSize.x / std::max(1.0f, (float)pMonitor->m_pixelSize.y);
    float faceW    = 2.0f * aspect;
    float faceH    = 2.0f;
    float radius   = (faceW * 0.5f) / std::tan(CUBE_PI / (float)polySides);
    float fovY     = deg2rad(46.0f);
    float distFlat = radius + 1.0f / std::tan(fovY * 0.5f);
    float z        = std::clamp(zoom->value(), 0.0f, 1.2f);
    float camDist  = distFlat + z * (faceW * 0.25f);

    Mat4 proj = Mat4::perspective(fovY, aspect, 0.1f, 80.0f);
    Mat4 view = Mat4::translate(0.0f, 0.0f, -camDist) * Mat4::rotateX(deg2rad(pitch->value())) * Mat4::rotateY(deg2rad(-yaw->value()));

    int frontIdx = findNearestFace(yaw->value());

    struct DrawItem {
        int   idx;
        float depthZ;
        float shade;
        Mat4  mvp;
    };
    std::vector<DrawItem> items;
    items.reserve(faces.size());

    for (int i = 0; i < (int)faces.size(); ++i) {
        float ang   = deg2rad(i * stepAngle);
        Mat4  model = Mat4::rotateY(ang) * Mat4::translate(0.0f, 0.0f, radius) * Mat4::scale(faceW, faceH, 1.0f);
        Mat4  mv    = view * model;

        Vec3  centerView = transformPoint(mv, {0.0f, 0.0f, 0.0f});
        Vec3  normalView = transformDir(view * Mat4::rotateY(ang), {0.0f, 0.0f, 1.0f});
        float nlen       = std::sqrt(normalView.x * normalView.x + normalView.y * normalView.y + normalView.z * normalView.z);
        float ndotv      = nlen > 1e-5f ? std::clamp(normalView.z / nlen, 0.0f, 1.0f) : 1.0f;
        float shade      = 0.42f + 0.58f * ndotv;

        items.push_back({i, centerView.z, shade, proj * mv});
    }

    // Painter's algorithm: draw farthest faces first, front faces last
    std::sort(items.begin(), items.end(), [](const DrawItem& a, const DrawItem& b) { return a.depthZ < b.depthZ; });

    glUseProgram(faceProg);
    GLint locMVP   = glGetUniformLocation(faceProg, "u_mvp");
    GLint locTex   = glGetUniformLocation(faceProg, "u_tex");
    GLint locShade = glGetUniformLocation(faceProg, "u_shade");
    GLint locZoom  = glGetUniformLocation(faceProg, "u_zoom");
    GLint locFront = glGetUniformLocation(faceProg, "u_isFront");

    glUniform1i(locTex, 0);
    glUniform1f(locZoom, z);

    for (const auto& it : items) {
        auto tex = faces[it.idx].fb.getTexture();
        if (!tex || !tex->m_texID)
            continue;
        glBindTexture(GL_TEXTURE_2D, tex->m_texID);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glUniformMatrix4fv(locMVP, 1, GL_FALSE, it.mvp.m);
        glUniform1f(locShade, it.shade);
        glUniform1f(locFront, it.idx == frontIdx ? 1.0f : 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    // Restore GL state
    glBindTexture(GL_TEXTURE_2D, prevTex2D);
    glActiveTexture(prevActiveTex);
    glBindVertexArray(prevVAO);
    glBindBuffer(GL_ARRAY_BUFFER, prevVBO);
    glUseProgram(prevProg);
    if (!prevBlend) glDisable(GL_BLEND);
    if (prevCull) glEnable(GL_CULL_FACE);
    if (prevDepth) glEnable(GL_DEPTH_TEST);
    if (prevSciss) glEnable(GL_SCISSOR_TEST);
}
