#!/usr/bin/env bash
set -euo pipefail

REPO_URL="https://github.com/MateescuAdrian/hyprcube3d.git"
PLUGIN_NAME="hyprcube3d"
INSTALL_DIR="${HYPRCUBE3D_INSTALL_DIR:-$HOME/.local/share/hyprland-plugins}"
HYPR_CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/hypr"
HYPR_CONF="$HYPR_CONFIG_DIR/hyprland.conf"
KEYBIND="ALT, SPACE"
DO_CONFIG=1
DO_LOAD=1
DO_UNINSTALL=0

RED=$'\033[0;31m'
GREEN=$'\033[0;32m'
YELLOW=$'\033[1;33m'
BLUE=$'\033[0;34m'
BOLD=$'\033[1m'
NC=$'\033[0m'

info()  { printf "${BLUE}==>${NC} ${BOLD}%s${NC}\n" "$*"; }
ok()    { printf "${GREEN}✓${NC} %s\n" "$*"; }
warn()  { printf "${YELLOW}!${NC} %s\n" "$*"; }
err()   { printf "${RED}✗${NC} %s\n" "$*" >&2; }

usage() {
    cat <<EOF
hyprcube3d installer — Zorin-style 3D Desktop Cube plugin for Hyprland

Usage:
  ./install.sh [options]

Options:
  --keybind "MOD, KEY"   Keybind to toggle the 3D cube (default: "$KEYBIND")
  --install-dir DIR      Where to install hyprcube3d.so (default: $INSTALL_DIR)
  --no-config            Do not edit Hyprland config files
  --no-load              Build & install only; do not load into running Hyprland
  --uninstall            Unload and remove hyprcube3d (and its managed config block)
  -h, --help             Show this help message

Examples:
  curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash
  ./install.sh --keybind "SUPER, TAB"
  ./install.sh --uninstall
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --keybind)
            KEYBIND="${2:?--keybind requires an argument}"
            shift 2
            ;;
        --install-dir)
            INSTALL_DIR="${2:?--install-dir requires an argument}"
            shift 2
            ;;
        --no-config)
            DO_CONFIG=0
            shift
            ;;
        --no-load)
            DO_LOAD=0
            shift
            ;;
        --uninstall)
            DO_UNINSTALL=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            err "Unknown option: $1"
            usage
            exit 1
            ;;
    esac
done

PLUGIN_SO="$INSTALL_DIR/${PLUGIN_NAME}.so"

uninstall_plugin() {
    info "Uninstalling $PLUGIN_NAME..."
    if command -v hyprctl >/dev/null 2>&1 && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
        hyprctl plugin unload "$PLUGIN_SO" >/dev/null 2>&1 || true
        ok "Unloaded plugin from active Hyprland session"
    fi

    if [[ -f "$PLUGIN_SO" ]]; then
        rm -f "$PLUGIN_SO"
        ok "Removed $PLUGIN_SO"
    else
        warn "$PLUGIN_SO not found"
    fi

    if [[ -f "$HYPR_CONF" ]] && grep -q "# >>> hyprcube3d >>>" "$HYPR_CONF"; then
        sed -i '/# >>> hyprcube3d >>>/,/# <<< hyprcube3d <<</d' "$HYPR_CONF"
        ok "Removed managed config block from $HYPR_CONF"
    fi

    ok "Uninstall complete."
    exit 0
}

if [[ "$DO_UNINSTALL" -eq 1 ]]; then
    uninstall_plugin
fi

TMP_DIR=""
cleanup() {
    if [[ -n "$TMP_DIR" && -d "$TMP_DIR" ]]; then
        rm -rf "$TMP_DIR"
    fi
}
trap cleanup EXIT

# Check basic build tools
for tool in g++ make; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        err "Missing required build tool: $tool"
        echo "Install your distro's C++ build tools first:"
        echo "  Ubuntu/Debian: sudo apt install build-essential pkg-config git"
        echo "  Arch Linux:    sudo pacman -S base-devel pkgconf git"
        echo "  Fedora:        sudo dnf install gcc-c++ make pkgconf-pkg-config git"
        exit 1
    fi
done

# Locate or clone source directory
SCRIPT_DIR=""
if [[ -n "${BASH_SOURCE[0]:-}" && -f "${BASH_SOURCE[0]}" ]]; then
    SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
fi

if [[ -n "$SCRIPT_DIR" && -f "$SCRIPT_DIR/Makefile" && -f "$SCRIPT_DIR/src/main.cpp" ]]; then
    SRC_DIR="$SCRIPT_DIR"
    info "Using local source in $SRC_DIR"
else
    if ! command -v git >/dev/null 2>&1; then
        err "git is required to clone $REPO_URL"
        exit 1
    fi
    TMP_DIR="$(mktemp -d -t hyprcube3d-XXXXXX)"
    SRC_DIR="$TMP_DIR/repo"
    info "Cloning $REPO_URL..."
    git clone --depth 1 "$REPO_URL" "$SRC_DIR"
fi

# Verify Hyprland is installed
if command -v Hyprland >/dev/null 2>&1; then
    HYPR_VER="$(Hyprland --version 2>/dev/null | head -n 1 || true)"
    info "Detected: ${HYPR_VER:-Hyprland}"
else
    warn "Hyprland binary not found in PATH — continuing build anyway."
fi

# Resolve Hyprland headers and build
BUILD_OUT="$SRC_DIR/${PLUGIN_NAME}.so"
HYPRPM_ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/hyprpm/headersRoot"
SYSROOT_ARG=""

build_with_pkg_config() {
    make -C "$SRC_DIR" clean >/dev/null 2>&1 || true
    make -C "$SRC_DIR" all
}

build_with_apt_sysroot() {
    info "Preparing temporary Debian/Ubuntu header sysroot (no sudo required)..."
    if [[ -z "$TMP_DIR" ]]; then
        TMP_DIR="$(mktemp -d -t hyprcube3d-XXXXXX)"
    fi
    local sys="$TMP_DIR/sysroot"
    mkdir -p "$sys/debs" "$sys/root"

    local pkgs=(
        libaquamarine-dev libhyprutils-dev libhyprlang-dev libhyprcursor-dev libhyprgraphics-dev
        libxcb-xfixes0-dev libxcb-icccm4-dev libxcb-composite0-dev libxcb-res0-dev libxcb-ewmh-dev libxcb-errors-dev
        libxcb1-dev libxcb-render0-dev libxcb-shape0-dev libxcb-util-dev
        libdisplay-info-dev libliftoff-dev libgbm-dev libgl-dev libglx-dev libgles-dev libegl-dev
        libpixman-1-dev libdrm-dev libinput-dev libudev-dev libwayland-dev libxkbcommon-dev
        libcairo2-dev libpango1.0-dev libtomlplusplus-dev libseat-dev libpugixml-dev libmagic-dev
    )
    if [[ ! -f /usr/include/hyprland/src/Compositor.hpp ]]; then
        pkgs+=(hyprland-dev)
    fi

    (
        cd "$sys/debs"
        if ! apt-get download "${pkgs[@]}" >/dev/null 2>&1; then
            for pkg in "${pkgs[@]}"; do
                apt-get download "$pkg" >/dev/null 2>&1 || true
            done
        fi
        shopt -s nullglob
        local debs=(*.deb)
        if [[ ${#debs[@]} -eq 0 ]]; then
            err "Failed to download Hyprland header packages via apt-get."
            exit 1
        fi
        for d in "${debs[@]}"; do
            dpkg-deb -x "$d" "$sys/root"
        done
    )

    if [[ ! -f /usr/include/hyprland/src/Compositor.hpp && ! -f "$sys/root/usr/include/hyprland/src/Compositor.hpp" ]]; then
        err "Could not locate Hyprland C++ headers (/usr/include/hyprland or hyprland-dev package)."
        echo "Try running 'hyprpm update' or installing Hyprland development headers for your distro."
        exit 1
    fi

    info "Compiling ${PLUGIN_NAME}.so..."
    make -C "$SRC_DIR" clean >/dev/null 2>&1 || true
    make -C "$SRC_DIR" all SYSROOT="$sys/root"
}

if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists hyprland 2>/dev/null; then
    info "Building with system pkg-config headers..."
    build_with_pkg_config
elif [[ -d "$HYPRPM_ROOT" ]] && command -v pkg-config >/dev/null 2>&1 && \
     PKG_CONFIG_PATH="$HYPRPM_ROOT/share/pkgconfig:$HYPRPM_ROOT/lib/pkgconfig:${PKG_CONFIG_PATH:-}" pkg-config --exists hyprland 2>/dev/null; then
    info "Building with hyprpm headers ($HYPRPM_ROOT)..."
    PKG_CONFIG_PATH="$HYPRPM_ROOT/share/pkgconfig:$HYPRPM_ROOT/lib/pkgconfig:${PKG_CONFIG_PATH:-}" build_with_pkg_config
elif command -v apt-get >/dev/null 2>&1 && command -v dpkg-deb >/dev/null 2>&1; then
    build_with_apt_sysroot
else
    err "Hyprland development headers were not found via pkg-config."
    echo "Install Hyprland headers and re-run this script:"
    echo "  Arch Linux:    hyprpm update  (or ensure hyprland headers are installed)"
    echo "  Fedora:        sudo dnf install hyprland-devel pixman-devel libdrm-devel"
    echo "  Ubuntu/Debian: sudo apt install hyprland-dev"
    exit 1
fi

ok "Compiled $BUILD_OUT"

# Install plugin .so atomically
mkdir -p "$INSTALL_DIR"
cp -f "$BUILD_OUT" "${PLUGIN_SO}.new"

if [[ "$DO_LOAD" -eq 1 ]] && command -v hyprctl >/dev/null 2>&1 && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
    hyprctl plugin unload "$PLUGIN_SO" >/dev/null 2>&1 || true
fi

mv -f "${PLUGIN_SO}.new" "$PLUGIN_SO"
chmod 755 "$PLUGIN_SO"
ok "Installed $PLUGIN_SO"

# Load live into Hyprland
if [[ "$DO_LOAD" -eq 1 ]] && command -v hyprctl >/dev/null 2>&1 && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
    info "Loading plugin into active Hyprland session..."
    if hyprctl plugin load "$PLUGIN_SO"; then
        ok "Loaded $PLUGIN_NAME live!"
    else
        warn "hyprctl plugin load returned an error (check Hyprland version match or run 'hyprctl plugins list')."
    fi
else
    warn "Skipping live load (not in an active Hyprland session or --no-load specified)."
fi

# Configure Hyprland if not already configured
if [[ "$DO_CONFIG" -eq 1 ]]; then
    if [[ -d "$HYPR_CONFIG_DIR" ]] && grep -rq "hyprcube3d" "$HYPR_CONFIG_DIR" 2>/dev/null; then
        ok "Existing hyprcube3d configuration detected in $HYPR_CONFIG_DIR — leaving your config untouched."
    elif [[ -f "$HYPR_CONF" ]]; then
        info "Adding plugin & keybind ($KEYBIND) to $HYPR_CONF..."
        cat >> "$HYPR_CONF" <<EOF

# >>> hyprcube3d >>>
plugin = $PLUGIN_SO
bindd = $KEYBIND, 3D Desktop Cube, hyprcube3d:cube, toggle
# <<< hyprcube3d <<<
EOF
        ok "Updated $HYPR_CONF"
        if command -v hyprctl >/dev/null 2>&1 && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
            hyprctl reload >/dev/null 2>&1 || true
        fi
    else
        warn "No $HYPR_CONF found. Add these lines to your Hyprland config manually:"
        cat <<EOF

  plugin = $PLUGIN_SO
  bindd = $KEYBIND, 3D Desktop Cube, hyprcube3d:cube, toggle
EOF
    fi
fi

echo ""
ok "Done! Press ${BOLD}$KEYBIND${NC} to toggle the 3D Desktop Cube."
echo "Controls while open:"
echo "  • Left-drag       Rotate the 3D cube freely (yaw & pitch)"
echo "  • Scroll wheel    Spin to next / previous workspace face"
echo "  • Left-click      Select the front-facing workspace and zoom in"
echo "  • Right-click     Close and zoom into the front-facing workspace"
