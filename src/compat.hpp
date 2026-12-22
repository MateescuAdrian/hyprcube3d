#pragma once

#include <ctime>
#include <functional>
#include <string>
#include <vector>
#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/render/OpenGL.hpp>

#if __has_include(<hyprland/src/desktop/state/FocusState.hpp>)
#include <hyprland/src/desktop/state/FocusState.hpp>
#define HYPRCUBE3D_HAS_FOCUS_STATE 1
#else
#define HYPRCUBE3D_HAS_FOCUS_STATE 0
#endif

#if __has_include(<hyprland/src/managers/cursor/CursorShapeOverrideController.hpp>)
#include <hyprland/src/managers/cursor/CursorShapeOverrideController.hpp>
#define HYPRCUBE3D_HAS_CURSOR_OVERRIDE 1
#else
#define HYPRCUBE3D_HAS_CURSOR_OVERRIDE 0
#endif

#if __has_include(<hyprland/src/managers/animation/DesktopAnimationManager.hpp>)
#include <hyprland/src/managers/animation/DesktopAnimationManager.hpp>
#define HYPRCUBE3D_HAS_DESKTOP_ANIM_MGR 1
#else
#define HYPRCUBE3D_HAS_DESKTOP_ANIM_MGR 0
#endif

#if __has_include(<hyprland/src/helpers/time/Time.hpp>)
#include <hyprland/src/helpers/time/Time.hpp>
#define HYPRCUBE3D_HAS_TIME_HELPER 1
#else
#define HYPRCUBE3D_HAS_TIME_HELPER 0
#endif

namespace cubecompat {

template <typename C = decltype(g_pCompositor)>
inline PHLMONITOR focusedMonitor(const C& comp = g_pCompositor) {
#if HYPRCUBE3D_HAS_FOCUS_STATE
    (void)comp;
    return Desktop::focusState()->monitor();
#else
    if constexpr (requires { comp->m_lastMonitor.lock(); })
        return comp->m_lastMonitor.lock();
    else if constexpr (requires { comp->m_pLastMonitor.lock(); })
        return comp->m_pLastMonitor.lock();
    else
        return nullptr;
#endif
}

template <typename R = decltype(g_pHyprRenderer)>
inline void setCursorGrab(const char* name, const R& rend = g_pHyprRenderer) {
#if HYPRCUBE3D_HAS_CURSOR_OVERRIDE
    (void)rend;
    if (Cursor::overrideController)
        Cursor::overrideController->setOverride(name, Cursor::CURSOR_OVERRIDE_UNKNOWN);
#else
    if constexpr (requires { rend->setCursorFromName(name); })
        rend->setCursorFromName(name);
#endif
}

template <typename R = decltype(g_pHyprRenderer)>
inline void unsetCursorGrab(const R& rend = g_pHyprRenderer) {
#if HYPRCUBE3D_HAS_CURSOR_OVERRIDE
    (void)rend;
    if (Cursor::overrideController)
        Cursor::overrideController->unsetOverride(Cursor::CURSOR_OVERRIDE_UNKNOWN);
#else
    if constexpr (requires { rend->unsetCursorImage(); })
        rend->unsetCursorImage();
#endif
}

template <typename W>
inline void startWorkspaceAnim(W ws, bool in) {
    if (!ws)
        return;
#if HYPRCUBE3D_HAS_DESKTOP_ANIM_MGR
    g_pDesktopAnimationManager->startAnimation(
        ws,
        in ? CDesktopAnimationManager::ANIMATION_TYPE_IN : CDesktopAnimationManager::ANIMATION_TYPE_OUT,
        in,
        true);
#else
    if constexpr (requires { ws->startAnim(in, true, true); })
        ws->startAnim(in, true, true);
#endif
}

inline auto steadyNow() {
#if HYPRCUBE3D_HAS_TIME_HELPER
    return Time::steadyNow();
#else
    static timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return &ts;
#endif
}

template <typename M>
inline auto& monPixelSize(const M& m) {
    if constexpr (requires { m->m_pixelSize; })
        return m->m_pixelSize;
    else
        return m->vecPixelSize;
}

template <typename M>
inline auto& monSize(const M& m) {
    if constexpr (requires { m->m_size; })
        return m->m_size;
    else
        return m->vecSize;
}

template <typename M>
inline auto& monPos(const M& m) {
    if constexpr (requires { m->m_position; })
        return m->m_position;
    else
        return m->vecPosition;
}

template <typename M>
inline auto& monActiveWs(const M& m) {
    if constexpr (requires { m->m_activeWorkspace; })
        return m->m_activeWorkspace;
    else
        return m->activeWorkspace;
}

template <typename M>
inline auto& monActiveSpecialWs(const M& m) {
    if constexpr (requires { m->m_activeSpecialWorkspace; })
        return m->m_activeSpecialWorkspace;
    else
        return m->activeSpecialWorkspace;
}

template <typename M>
inline uint32_t monDrmFormat(const M& m) {
    if constexpr (requires { m->m_output->state->state().drmFormat; })
        return m->m_output->state->state().drmFormat;
    else if constexpr (requires { m->output->state->state().drmFormat; })
        return m->output->state->state().drmFormat;
    else
        return m->drmFormat;
}

template <typename M>
inline auto monSelf(M* m) {
    if constexpr (requires { m->m_self; })
        return m->m_self;
    else
        return m->self;
}

template <typename W>
inline int64_t wsId(const W& w) {
    if constexpr (requires { w->m_id; })
        return w->m_id;
    else
        return w->m_iID;
}

template <typename W>
inline auto& wsVisible(const W& w) {
    if constexpr (requires { w->m_visible; })
        return w->m_visible;
    else
        return w->m_bVisible;
}

template <typename W>
inline bool wsIsSpecial(const W& w) {
    if constexpr (requires { w->m_isSpecialWorkspace; })
        return w->m_isSpecialWorkspace;
    else
        return w->m_bIsSpecialWorkspace;
}

template <typename T>
inline GLuint texId(const T& t) {
    if constexpr (requires { t->m_texID; })
        return t->m_texID;
    else
        return t->m_iTexID;
}

template <typename R = decltype(g_pHyprRenderer)>
inline auto& renderPass(const R& rend = g_pHyprRenderer) {
    if constexpr (requires { rend->m_renderPass; })
        return rend->m_renderPass;
    else
        return rend->m_sRenderPass;
}

template <typename G = decltype(g_pHyprOpenGL)>
inline auto& renderData(const G& gl = g_pHyprOpenGL) {
    if constexpr (requires { gl->m_renderData; })
        return gl->m_renderData;
    else
        return gl->m_RenderData;
}

template <typename R = decltype(g_pHyprRenderer)>
inline void setBlockSurfaceFeedback(bool v, const R& rend = g_pHyprRenderer) {
    if constexpr (requires { rend->m_bBlockSurfaceFeedback; })
        rend->m_bBlockSurfaceFeedback = v;
    else if constexpr (requires { rend->m_blockSurfaceFeedback; })
        rend->m_blockSurfaceFeedback = v;
}

template <typename E>
inline void pushWorkspaceElem(std::vector<PHLWORKSPACE>& out, const E& ws) {
    if (!ws)
        return;
    if constexpr (requires { ws.lock(); }) {
        if (auto locked = ws.lock())
            out.push_back(locked);
    } else {
        out.push_back(ws);
    }
}

template <typename C = decltype(g_pCompositor)>
inline std::vector<PHLWORKSPACE> listWorkspaces(const C& comp = g_pCompositor) {
    std::vector<PHLWORKSPACE> out;
    if constexpr (requires { comp->getWorkspaces(); }) {
        for (const auto& ws : comp->getWorkspaces())
            pushWorkspaceElem(out, ws);
    } else if constexpr (requires { comp->m_workspaces; }) {
        for (const auto& ws : comp->m_workspaces)
            pushWorkspaceElem(out, ws);
    } else if constexpr (requires { comp->m_vWorkspaces; }) {
        for (const auto& ws : comp->m_vWorkspaces)
            pushWorkspaceElem(out, ws);
    }
    return out;
}

template <typename Fn>
inline void registerCubeDispatcher(HANDLE handle, const std::string& name, Fn&& fn) {
    if constexpr (requires(std::function<SDispatchResult(std::string)> cb) {
                      HyprlandAPI::addDispatcherV2(handle, name, cb);
                  }) {
        HyprlandAPI::addDispatcherV2(handle, name, [f = std::forward<Fn>(fn)](std::string a) -> SDispatchResult {
            f(a);
            return {};
        });
    } else {
        HyprlandAPI::addDispatcher(handle, name, [f = std::forward<Fn>(fn)](std::string a) { f(a); });
    }
}

} // namespace cubecompat
