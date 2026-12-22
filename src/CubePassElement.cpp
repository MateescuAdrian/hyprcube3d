#include "CubePassElement.hpp"
#include <hyprland/src/render/OpenGL.hpp>
#include "cube.hpp"

void CCubePassElement::draw(const CRegion& damage) {
    if (g_pCube)
        g_pCube->fullRender();
}

bool CCubePassElement::needsLiveBlur() {
    return false;
}

bool CCubePassElement::needsPrecomputeBlur() {
    return false;
}

std::optional<CBox> CCubePassElement::boundingBox() {
    if (!g_pCube || !g_pCube->pMonitor)
        return std::nullopt;
    return CBox{{}, g_pCube->pMonitor->m_size};
}

CRegion CCubePassElement::opaqueRegion() {
    if (!g_pCube || !g_pCube->pMonitor)
        return CRegion{};
    return CBox{{}, g_pCube->pMonitor->m_size};
}
