#define WLR_USE_UNSTABLE

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/desktop/state/FocusState.hpp>
#include <hyprland/src/render/Renderer.hpp>

#include "globals.hpp"
#include "cube.hpp"

inline CFunctionHook* g_pRenderWorkspaceHook = nullptr;
inline CFunctionHook* g_pAddDamageHookA      = nullptr;
inline CFunctionHook* g_pAddDamageHookB      = nullptr;
typedef void (*origRenderWorkspace)(void*, PHLMONITOR, PHLWORKSPACE, timespec*, const CBox&);
typedef void (*origAddDamageA)(void*, const CBox&);
typedef void (*origAddDamageB)(void*, const pixman_region32_t*);

static bool renderingCube = false;

APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

static void hkRenderWorkspace(void* thisptr, PHLMONITOR pMonitor, PHLWORKSPACE pWorkspace, timespec* now, const CBox& geometry) {
    if (!g_pCube || renderingCube || g_pCube->blockOverviewRendering || g_pCube->pMonitor != pMonitor)
        ((origRenderWorkspace)(g_pRenderWorkspaceHook->m_original))(thisptr, pMonitor, pWorkspace, now, geometry);
    else
        g_pCube->render();
}

static void hkAddDamageA(void* thisptr, const CBox& box) {
    const auto PMONITOR = (CMonitor*)thisptr;
    if (!g_pCube || g_pCube->pMonitor != PMONITOR->m_self || g_pCube->blockDamageReporting) {
        ((origAddDamageA)g_pAddDamageHookA->m_original)(thisptr, box);
        return;
    }
    g_pCube->onDamageReported();
}

static void hkAddDamageB(void* thisptr, const pixman_region32_t* rg) {
    const auto PMONITOR = (CMonitor*)thisptr;
    if (!g_pCube || g_pCube->pMonitor != PMONITOR->m_self || g_pCube->blockDamageReporting) {
        ((origAddDamageB)g_pAddDamageHookB->m_original)(thisptr, rg);
        return;
    }
    g_pCube->onDamageReported();
}

static SDispatchResult onCubeDispatcher(std::string arg) {
    if (arg == "next" || arg == "right") {
        if (g_pCube)
            g_pCube->spinStep(1);
        return {};
    }
    if (arg == "prev" || arg == "left") {
        if (g_pCube)
            g_pCube->spinStep(-1);
        return {};
    }
    if (arg == "off" || arg == "close") {
        if (g_pCube)
            g_pCube->close();
        return {};
    }
    if (arg == "toggle") {
        if (g_pCube) {
            g_pCube->close();
        } else {
            renderingCube = true;
            g_pCube       = std::make_unique<CCubeOverview>(Desktop::focusState()->monitor()->m_activeWorkspace);
            renderingCube = false;
        }
        return {};
    }
    if (!g_pCube) {
        renderingCube = true;
        g_pCube       = std::make_unique<CCubeOverview>(Desktop::focusState()->monitor()->m_activeWorkspace);
        renderingCube = false;
    }
    return {};
}

static void failNotif(const std::string& reason) {
    HyprlandAPI::addNotification(PHANDLE, "[hyprcube3d] " + reason, CHyprColor{1.0, 0.2, 0.2, 1.0}, 5000);
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    PHANDLE = handle;

    const std::string HASH        = __hyprland_api_get_hash();
    const std::string CLIENT_HASH = __hyprland_api_get_client_hash();
    if (HASH != CLIENT_HASH) {
        failNotif("Version mismatch");
        throw std::runtime_error("[hyprcube3d] Version mismatch");
    }

    auto FNS = HyprlandAPI::findFunctionsByName(PHANDLE, "renderWorkspace");
    if (FNS.empty())
        throw std::runtime_error("[hyprcube3d] No renderWorkspace");
    g_pRenderWorkspaceHook = HyprlandAPI::createFunctionHook(PHANDLE, FNS[0].address, (void*)hkRenderWorkspace);

    FNS = HyprlandAPI::findFunctionsByName(PHANDLE, "addDamageEPK15pixman_region32");
    if (FNS.empty())
        throw std::runtime_error("[hyprcube3d] No addDamageB");
    g_pAddDamageHookB = HyprlandAPI::createFunctionHook(PHANDLE, FNS[0].address, (void*)hkAddDamageB);

    FNS = HyprlandAPI::findFunctionsByName(PHANDLE, "_ZN8CMonitor9addDamageERKN9Hyprutils4Math4CBoxE");
    if (FNS.empty())
        throw std::runtime_error("[hyprcube3d] No addDamageA");
    g_pAddDamageHookA = HyprlandAPI::createFunctionHook(PHANDLE, FNS[0].address, (void*)hkAddDamageA);

    if (!g_pRenderWorkspaceHook->hook() || !g_pAddDamageHookA->hook() || !g_pAddDamageHookB->hook())
        throw std::runtime_error("[hyprcube3d] Failed hooking");

    static auto P = HyprlandAPI::registerCallbackDynamic(PHANDLE, "preRender", [](void*, SCallbackInfo&, std::any) {
        if (g_pCube)
            g_pCube->onPreRender();
    });

    HyprlandAPI::addDispatcherV2(PHANDLE, "hyprcube3d:cube", ::onCubeDispatcher);

    return {"hyprcube3d", "Zorin-style 3D Desktop Cube overview", "Adrian", "1.0"};
}

APICALL EXPORT void PLUGIN_EXIT() {
    g_pCube.reset();
    g_pHyprRenderer->m_renderPass.removeAllOfType("CCubePassElement");
}
