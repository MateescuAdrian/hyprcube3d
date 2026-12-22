#define WLR_USE_UNSTABLE

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/render/Renderer.hpp>

#include "globals.hpp"
#include "compat.hpp"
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
    if (!g_pCube || g_pCube->pMonitor != cubecompat::monSelf(PMONITOR) || g_pCube->blockDamageReporting) {
        ((origAddDamageA)g_pAddDamageHookA->m_original)(thisptr, box);
        return;
    }
    g_pCube->onDamageReported();
}

static void hkAddDamageB(void* thisptr, const pixman_region32_t* rg) {
    const auto PMONITOR = (CMonitor*)thisptr;
    if (!g_pCube || g_pCube->pMonitor != cubecompat::monSelf(PMONITOR) || g_pCube->blockDamageReporting) {
        ((origAddDamageB)g_pAddDamageHookB->m_original)(thisptr, rg);
        return;
    }
    g_pCube->onDamageReported();
}

static void handleCubeDispatch(const std::string& arg) {
    if (arg == "next" || arg == "right") {
        if (g_pCube)
            g_pCube->spinStep(1);
        return;
    }
    if (arg == "prev" || arg == "left") {
        if (g_pCube)
            g_pCube->spinStep(-1);
        return;
    }
    if (arg == "off" || arg == "close") {
        if (g_pCube)
            g_pCube->close();
        return;
    }
    if (arg == "toggle") {
        if (g_pCube) {
            g_pCube->close();
        } else {
            auto mon = cubecompat::focusedMonitor();
            if (!mon)
                return;
            renderingCube = true;
            g_pCube       = std::make_unique<CCubeOverview>(cubecompat::monActiveWs(mon));
            renderingCube = false;
        }
        return;
    }
    if (!g_pCube) {
        auto mon = cubecompat::focusedMonitor();
        if (!mon)
            return;
        renderingCube = true;
        g_pCube       = std::make_unique<CCubeOverview>(cubecompat::monActiveWs(mon));
        renderingCube = false;
    }
}

static void failNotif(const std::string& reason) {
    HyprlandAPI::addNotification(PHANDLE, "[hyprcube3d] " + reason, CHyprColor{1.0, 0.2, 0.2, 1.0}, 5000);
}

static void* findMonitorAddDamage(const char* paramNeedle) {
    auto fns = HyprlandAPI::findFunctionsByName(PHANDLE, "addDamage");
    for (const auto& fn : fns) {
        if (fn.demangled.find("CMonitor::addDamage") != std::string::npos &&
            fn.demangled.find(paramNeedle) != std::string::npos)
            return fn.address;
    }
    return nullptr;
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    PHANDLE = handle;

    const std::string HASH        = __hyprland_api_get_hash();
    const std::string CLIENT_HASH = __hyprland_api_get_client_hash();
    if (HASH != CLIENT_HASH) {
        failNotif("Hyprland version mismatch — rebuild plugin for your current Hyprland version");
        throw std::runtime_error("[hyprcube3d] Version mismatch");
    }

    auto FNS = HyprlandAPI::findFunctionsByName(PHANDLE, "renderWorkspace");
    void* renderWsAddr = nullptr;
    for (const auto& fn : FNS) {
        if (fn.demangled.find("CHyprRenderer::renderWorkspace") != std::string::npos) {
            renderWsAddr = fn.address;
            break;
        }
    }
    if (!renderWsAddr && !FNS.empty())
        renderWsAddr = FNS[0].address;
    if (!renderWsAddr)
        throw std::runtime_error("[hyprcube3d] Could not find renderWorkspace");
    g_pRenderWorkspaceHook = HyprlandAPI::createFunctionHook(PHANDLE, renderWsAddr, (void*)hkRenderWorkspace);

    void* addDamageBAddr = findMonitorAddDamage("pixman_region32");
    if (!addDamageBAddr) {
        auto fallback = HyprlandAPI::findFunctionsByName(PHANDLE, "addDamageEPK15pixman_region32");
        if (!fallback.empty())
            addDamageBAddr = fallback[0].address;
    }
    if (!addDamageBAddr)
        throw std::runtime_error("[hyprcube3d] Could not find CMonitor::addDamage(pixman_region32_t*)");
    g_pAddDamageHookB = HyprlandAPI::createFunctionHook(PHANDLE, addDamageBAddr, (void*)hkAddDamageB);

    void* addDamageAAddr = findMonitorAddDamage("CBox");
    if (!addDamageAAddr) {
        auto fallback = HyprlandAPI::findFunctionsByName(PHANDLE, "_ZN8CMonitor9addDamageERKN9Hyprutils4Math4CBoxE");
        if (!fallback.empty())
            addDamageAAddr = fallback[0].address;
    }
    if (!addDamageAAddr)
        throw std::runtime_error("[hyprcube3d] Could not find CMonitor::addDamage(CBox)");
    g_pAddDamageHookA = HyprlandAPI::createFunctionHook(PHANDLE, addDamageAAddr, (void*)hkAddDamageA);

    if (!g_pRenderWorkspaceHook->hook() || !g_pAddDamageHookA->hook() || !g_pAddDamageHookB->hook())
        throw std::runtime_error("[hyprcube3d] Failed hooking Hyprland render/damage functions");

    static auto P = HyprlandAPI::registerCallbackDynamic(PHANDLE, "preRender", [](void*, SCallbackInfo&, std::any) {
        if (g_pCube)
            g_pCube->onPreRender();
    });

    cubecompat::registerCubeDispatcher(PHANDLE, "hyprcube3d:cube", handleCubeDispatch);

    return {"hyprcube3d", "Zorin-style 3D Desktop Cube overview", "Mateescu Adrian", "1.1"};
}

APICALL EXPORT void PLUGIN_EXIT() {
    g_pCube.reset();
    cubecompat::renderPass().removeAllOfType("CCubePassElement");
}
