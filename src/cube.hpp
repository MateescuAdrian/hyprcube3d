#pragma once

#define WLR_USE_UNSTABLE

#include "globals.hpp"
#include <hyprland/src/desktop/DesktopTypes.hpp>
#include <hyprland/src/render/Framebuffer.hpp>
#include <hyprland/src/helpers/AnimatedVariable.hpp>
#include <hyprland/src/managers/HookSystemManager.hpp>
#include <GLES3/gl3.h>
#include <vector>

class CMonitor;

class CCubeOverview {
  public:
    CCubeOverview(PHLWORKSPACE startedOn_);
    ~CCubeOverview();

    void render();
    void damage();
    void onDamageReported();
    void onPreRender();
    void close();
    void spinStep(int deltaFaces);

    bool          blockOverviewRendering = false;
    bool          blockDamageReporting   = false;

    PHLMONITORREF pMonitor;

  private:
    void initGL();
    void cleanupGL();
    void redrawFace(int idx);
    void redrawAll();
    void fullRender();

    int findNearestFace(float yawDeg) const;

    struct SFaceImage {
        CFramebuffer fb;
        int64_t      workspaceID = -1;
        PHLWORKSPACE pWorkspace;
    };

    std::vector<SFaceImage>            faces;
    int                                polySides = 4;
    float                              stepAngle = 90.0f;

    PHLWORKSPACE                       startedOn;
    int                                openedFace = 0;
    int                                closeFace  = 0;

    PHLANIMVAR<float>                  zoom;  // 0.0 (fullscreen) -> 1.0 (3D cube)
    PHLANIMVAR<float>                  yaw;   // degrees around Y axis
    PHLANIMVAR<float>                  pitch; // degrees around X axis

    bool                               closing     = false;
    bool                               damageDirty = false;

    // Drag state
    bool                               dragging      = false;
    bool                               dragMoved     = false;
    Vector2D                           dragStartPos  = {};
    Vector2D                           lastMousePos  = {};

    // GL resources
    GLuint                             faceProg = 0;
    GLuint                             bgProg   = 0;
    GLuint                             quadVAO  = 0;
    GLuint                             quadVBO  = 0;
    bool                               glReady  = false;

    SP<HOOK_CALLBACK_FN>               mouseMoveHook;
    SP<HOOK_CALLBACK_FN>               mouseButtonHook;
    SP<HOOK_CALLBACK_FN>               mouseAxisHook;

    friend class CCubePassElement;
};

inline std::unique_ptr<CCubeOverview> g_pCube;
