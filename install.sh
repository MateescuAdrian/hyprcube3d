#!/usr/bin/env bash
set -euo pipefail

REPO_URL="https://github.com/MateescuAdrian/hyprcube3d.git"
PLUGIN_NAME="hyprcube3d"
INSTALL_DIR="${HYPRCUBE3D_INSTALL_DIR:-$HOME/.local/share/hyprland-plugins}"
BIN_DIR="${HYPRCUBE3D_BIN_DIR:-$HOME/.local/bin}"
APP_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
HYPR_CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/hypr"
HYPR_CONF="$HYPR_CONFIG_DIR/hyprland.conf"
KEYBIND="ALT, SPACE"
MODE="auto" # auto | plugin | standalone
DO_CONFIG=1
DO_LOAD=1
DO_UNINSTALL=0

RED=$'\033[0;31m'
GREEN=$'\033[0;32m'
YELLOW=$'\033[1;33m'
BLUE=$'\033[0;34m'
BOLD=$'\033[1m'
NC=$'\033[0m'

info()  { printf "%s==>%s %s%s%s\n" "$BLUE" "$NC" "$BOLD" "$*" "$NC"; }
ok()    { printf "%s✓%s %s\n" "$GREEN" "$NC" "$*"; }
warn()  { printf "%s!%s %s\n" "$YELLOW" "$NC" "$*"; }
err()   { printf "%s✗%s %s\n" "$RED" "$NC" "$*" >&2; }

usage() {
    cat <<EOF
hyprcube3d installer — Universal Linux 3D Desktop Cube (Hyprland plugin + Standalone OpenGL app)

Usage:
  ./install.sh [options]

Options:
  --mode MODE            auto (default), plugin (Hyprland only), or standalone (any Linux DE/WM)
  --keybind "MOD, KEY"   Toggle shortcut (default: "$KEYBIND")
  --install-dir DIR      Where to install hyprcube3d.so (default: $INSTALL_DIR)
  --bin-dir DIR          Where to install hyprcube3d binary (default: $BIN_DIR)
  --no-config            Do not edit desktop/WM config files
  --no-load              Build & install only; do not load plugin into running Hyprland
  --uninstall            Unload and remove hyprcube3d (plugin, binary, desktop entry, managed config)
  -h, --help             Show this help message

Examples:
  curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash
  curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash -s -- --mode standalone
  ./install.sh --keybind "SUPER, TAB"
  ./install.sh --uninstall
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --mode)
            MODE="${2:?--mode requires auto, plugin, or standalone}"
            shift 2
            ;;
        --keybind)
            KEYBIND="${2:?--keybind requires an argument}"
            shift 2
            ;;
        --install-dir)
            INSTALL_DIR="${2:?--install-dir requires an argument}"
            shift 2
            ;;
        --bin-dir)
            BIN_DIR="${2:?--bin-dir requires an argument}"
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

case "$MODE" in
    auto|plugin|standalone) ;;
    *) err "Invalid --mode: $MODE (expected auto, plugin, or standalone)"; exit 1 ;;
esac

PLUGIN_SO="$INSTALL_DIR/${PLUGIN_NAME}.so"
STANDALONE_BIN="$BIN_DIR/${PLUGIN_NAME}"
DESKTOP_FILE="$APP_DIR/${PLUGIN_NAME}.desktop"

remove_managed_block() {
    local file="$1"
    if [[ -f "$file" ]] && grep -q "# >>> hyprcube3d >>>" "$file"; then
        sed -i '/# >>> hyprcube3d >>>/,/# <<< hyprcube3d <<</d' "$file"
        ok "Removed managed config block from $file"
    fi
}

uninstall_all() {
    info "Uninstalling $PLUGIN_NAME..."
    if command -v hyprctl >/dev/null 2>&1 && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
        hyprctl plugin unload "$PLUGIN_SO" >/dev/null 2>&1 || true
        ok "Unloaded plugin from active Hyprland session"
    fi
    for f in "$PLUGIN_SO" "$STANDALONE_BIN" "$DESKTOP_FILE"; do
        if [[ -f "$f" ]]; then
            rm -f "$f"
            ok "Removed $f"
        fi
    done
    remove_managed_block "$HYPR_CONF"
    remove_managed_block "${XDG_CONFIG_HOME:-$HOME/.config}/sway/config"
    remove_managed_block "${XDG_CONFIG_HOME:-$HOME/.config}/i3/config"
    ok "Uninstall complete."
    exit 0
}

if [[ "$DO_UNINSTALL" -eq 1 ]]; then
    uninstall_all
fi

TMP_DIR=""
cleanup() {
    if [[ -n "$TMP_DIR" && -d "$TMP_DIR" ]]; then
        rm -rf "$TMP_DIR"
    fi
}
trap cleanup EXIT

detect_pkg_mgr() {
    for pm in pacman apt-get dnf zypper apk; do
        if command -v "$pm" >/dev/null 2>&1; then
            echo "$pm"
            return
        fi
    done
    echo "unknown"
}

PKG_MGR="$(detect_pkg_mgr)"

# Ensure C++ compiler and make exist
missing_tools=()
for tool in g++ make; do
    command -v "$tool" >/dev/null 2>&1 || missing_tools+=("$tool")
done
if [[ ${#missing_tools[@]} -gt 0 ]]; then
    err "Missing required build tools: ${missing_tools[*]}"
    case "$PKG_MGR" in
        apt-get) echo "Install them with: sudo apt install -y build-essential pkg-config git libsdl2-2.0-0" ;;
        pacman)  echo "Install them with: sudo pacman -S --needed base-devel pkgconf git sdl2" ;;
        dnf)     echo "Install them with: sudo dnf install -y gcc-c++ make pkgconf-pkg-config git SDL2" ;;
        zypper)  echo "Install them with: sudo zypper install -y gcc-c++ make pkg-config git libSDL2-2_0-0" ;;
        apk)     echo "Install them with: sudo apk add g++ make pkgconf git sdl2" ;;
        *)       echo "Please install g++, make, git, and SDL2 runtime library." ;;
    esac
    exit 1
fi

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

# Detect desktop environment / compositor
IS_HYPRLAND=0
if [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]] || command -v Hyprland >/dev/null 2>&1; then
    IS_HYPRLAND=1
fi

# ============================================================================
# 1. Build & install universal standalone binary (works on ANY Linux desktop!)
# ============================================================================
build_and_install_standalone() {
    info "Compiling universal Linux standalone binary ($PLUGIN_NAME)..."
    make -C "$SRC_DIR" standalone
    mkdir -p "$BIN_DIR"
    install -Dm755 "$SRC_DIR/$PLUGIN_NAME" "$STANDALONE_BIN"
    ok "Installed standalone binary to $STANDALONE_BIN"

    mkdir -p "$APP_DIR"
    cat > "$DESKTOP_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=3D Desktop Cube (hyprcube3d)
Comment=Zorin-style 3D Desktop Cube workspace switcher
Exec=$STANDALONE_BIN
Icon=preferences-desktop-display
Terminal=false
Categories=System;Utility;
EOF
    ok "Created desktop launcher at $DESKTOP_FILE"

    # Check SDL2 runtime library availability
    if ! ldconfig -p 2>/dev/null | grep -q "libSDL2-2.0.so.0"; then
        warn "libSDL2-2.0.so.0 runtime library was not found in ldconfig cache."
        case "$PKG_MGR" in
            apt-get) echo "  Install it with: sudo apt install -y libsdl2-2.0-0" ;;
            pacman)  echo "  Install it with: sudo pacman -S --needed sdl2" ;;
            dnf)     echo "  Install it with: sudo dnf install -y SDL2" ;;
            zypper)  echo "  Install it with: sudo zypper install -y libSDL2-2_0-0" ;;
            apk)     echo "  Install it with: sudo apk add sdl2" ;;
            *)       echo "  Install SDL2 runtime library (libSDL2-2.0.so.0) from your package manager." ;;
        esac
    fi
}

# ============================================================================
# 2. Try building & loading native Hyprland plugin (cross-distro & cross-version)
# ============================================================================
find_hyprpm_pc_path() {
    local candidates=(
        "/var/cache/hyprpm/${USER:-$(id -un)}/headersRoot"
        "${XDG_DATA_HOME:-$HOME/.local/share}/hyprpm/headersRoot"
        "/usr/local"
    )
    for root in "${candidates[@]}"; do
        if [[ -d "$root" ]]; then
            local p="$root/share/pkgconfig:$root/lib/pkgconfig:$root/lib64/pkgconfig"
            if command -v pkg-config >/dev/null 2>&1 && \
               PKG_CONFIG_PATH="$p:${PKG_CONFIG_PATH:-}" pkg-config --exists hyprland 2>/dev/null; then
                echo "$p"
                return 0
            fi
        fi
    done
    return 1
}

try_build_hyprland_plugin() {
    local build_ok=0
    local hypr_ver=""
    if command -v Hyprland >/dev/null 2>&1; then
        hypr_ver="$(Hyprland --version 2>/dev/null | head -n 1 || true)"
        info "Detected: ${hypr_ver:-Hyprland}"
    fi

    # Strategy A: System pkg-config headers (Arch, Fedora, NixOS, Ubuntu with -dev packages)
    if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists hyprland 2>/dev/null; then
        info "Building native Hyprland plugin using system pkg-config headers..."
        if make -C "$SRC_DIR" clean >/dev/null 2>&1 && make -C "$SRC_DIR" all; then
            build_ok=1
        fi
    fi

    # Strategy B: Already-cached hyprpm headers (/var/cache/hyprpm/$USER/headersRoot or ~/.local/share/hyprpm/headersRoot)
    if [[ "$build_ok" -eq 0 ]]; then
        local hp_path=""
        if hp_path="$(find_hyprpm_pc_path)"; then
            info "Building native Hyprland plugin using cached hyprpm headers..."
            if PKG_CONFIG_PATH="$hp_path:${PKG_CONFIG_PATH:-}" make -C "$SRC_DIR" clean >/dev/null 2>&1 && \
               PKG_CONFIG_PATH="$hp_path:${PKG_CONFIG_PATH:-}" make -C "$SRC_DIR" all; then
                build_ok=1
            fi
        fi
    fi

    # Strategy C: Debian/Ubuntu zero-sudo temporary apt header sysroot
    if [[ "$build_ok" -eq 0 ]] && command -v apt-get >/dev/null 2>&1 && command -v dpkg-deb >/dev/null 2>&1; then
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
            for d in *.deb; do
                dpkg-deb -x "$d" "$sys/root"
            done
        )
        if [[ -f /usr/include/hyprland/src/Compositor.hpp || -f "$sys/root/usr/include/hyprland/src/Compositor.hpp" ]]; then
            info "Compiling native Hyprland plugin with temporary sysroot..."
            if make -C "$SRC_DIR" clean >/dev/null 2>&1 && make -C "$SRC_DIR" all SYSROOT="$sys/root"; then
                build_ok=1
            fi
        fi
    fi

    # Strategy D: Fetch exact Hyprland headers via hyprpm (only when passwordless sudo or explicit --mode plugin on a TTY)
    if [[ "$build_ok" -eq 0 ]] && command -v hyprpm >/dev/null 2>&1; then
        if sudo -n true 2>/dev/null || [[ "$MODE" == "plugin" && -t 0 ]]; then
            info "Fetching exact Hyprland headers via 'hyprpm update'..."
            local hp_path=""
            if hyprpm update && hp_path="$(find_hyprpm_pc_path)"; then
                info "Building native Hyprland plugin using hyprpm headers..."
                if PKG_CONFIG_PATH="$hp_path:${PKG_CONFIG_PATH:-}" make -C "$SRC_DIR" clean >/dev/null 2>&1 && \
                   PKG_CONFIG_PATH="$hp_path:${PKG_CONFIG_PATH:-}" make -C "$SRC_DIR" all; then
                    build_ok=1
                fi
            fi
        else
            warn "Hyprland headers not cached locally (run 'hyprpm update' once to enable native plugin build)."
        fi
    fi

    if [[ "$build_ok" -eq 0 || ! -f "$SRC_DIR/${PLUGIN_NAME}.so" ]]; then
        return 1
    fi

    mkdir -p "$INSTALL_DIR"
    cp -f "$SRC_DIR/${PLUGIN_NAME}.so" "${PLUGIN_SO}.new"
    if [[ "$DO_LOAD" -eq 1 ]] && command -v hyprctl >/dev/null 2>&1 && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
        hyprctl plugin unload "$PLUGIN_SO" >/dev/null 2>&1 || true
    fi
    mv -f "${PLUGIN_SO}.new" "$PLUGIN_SO"
    chmod 755 "$PLUGIN_SO"
    ok "Installed native Hyprland plugin to $PLUGIN_SO"

    if [[ "$DO_LOAD" -eq 1 ]] && command -v hyprctl >/dev/null 2>&1 && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
        info "Loading plugin into active Hyprland session..."
        if hyprctl plugin load "$PLUGIN_SO" >/dev/null 2>&1; then
            ok "Loaded native $PLUGIN_NAME plugin live!"
        else
            warn "Native plugin failed to load (likely Hyprland version/ABI mismatch)."
            rm -f "$PLUGIN_SO"
            return 1
        fi
    fi
    return 0
}

# ============================================================================
# 3. Configure desktop/WM keybind automatically
# ============================================================================
configure_hyprland() {
    local use_plugin="$1"
    if [[ -d "$HYPR_CONFIG_DIR" ]] && grep -rq "hyprcube3d" "$HYPR_CONFIG_DIR" 2>/dev/null; then
        ok "Existing hyprcube3d configuration detected in $HYPR_CONFIG_DIR — leaving your config untouched."
        return
    fi
    if [[ ! -f "$HYPR_CONF" ]]; then
        warn "No $HYPR_CONF found. Add this to your Hyprland config manually:"
        if [[ "$use_plugin" -eq 1 ]]; then
            echo "  plugin = $PLUGIN_SO"
            echo "  bindd = $KEYBIND, 3D Desktop Cube, hyprcube3d:cube, toggle"
        else
            echo "  bindd = $KEYBIND, 3D Desktop Cube, exec, $STANDALONE_BIN --standalone"
        fi
        return
    fi

    info "Adding hyprcube3d shortcut ($KEYBIND) to $HYPR_CONF..."
    if [[ "$use_plugin" -eq 1 ]]; then
        cat >> "$HYPR_CONF" <<EOF

# >>> hyprcube3d >>>
plugin = $PLUGIN_SO
bindd = $KEYBIND, 3D Desktop Cube, hyprcube3d:cube, toggle
# <<< hyprcube3d <<<
EOF
    else
        cat >> "$HYPR_CONF" <<EOF

# >>> hyprcube3d >>>
bindd = $KEYBIND, 3D Desktop Cube, exec, $STANDALONE_BIN --standalone
# <<< hyprcube3d <<<
EOF
    fi
    ok "Updated $HYPR_CONF"
    if command -v hyprctl >/dev/null 2>&1 && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
        hyprctl reload >/dev/null 2>&1 || true
    fi
}

configure_other_desktop() {
    local desk="${XDG_CURRENT_DESKTOP:-}"
    local sway_conf="${XDG_CONFIG_HOME:-$HOME/.config}/sway/config"
    local i3_conf="${XDG_CONFIG_HOME:-$HOME/.config}/i3/config"

    if [[ -n "${SWAYSOCK:-}" && -f "$sway_conf" ]]; then
        if ! grep -q "hyprcube3d" "$sway_conf"; then
            cat >> "$sway_conf" <<EOF

# >>> hyprcube3d >>>
bindsym Mod1+space exec $STANDALONE_BIN
# <<< hyprcube3d <<<
EOF
            ok "Added Alt+Space binding to $sway_conf"
            swaymsg reload >/dev/null 2>&1 || true
        fi
    elif [[ -n "${I3SOCK:-}" && -f "$i3_conf" ]]; then
        if ! grep -q "hyprcube3d" "$i3_conf"; then
            cat >> "$i3_conf" <<EOF

# >>> hyprcube3d >>>
bindsym Mod1+space exec --no-startup-id $STANDALONE_BIN
# <<< hyprcube3d <<<
EOF
            ok "Added Alt+Space binding to $i3_conf"
            i3-msg reload >/dev/null 2>&1 || true
        fi
    elif [[ "$desk" == *XFCE* ]] && command -v xfconf-query >/dev/null 2>&1; then
        xfconf-query -c xfce4-keyboard-shortcuts -p "/commands/custom/<Alt>space" -n -t string -s "$STANDALONE_BIN" >/dev/null 2>&1 || true
        ok "Configured XFCE shortcut <Alt>space -> $STANDALONE_BIN"
    else
        info "Desktop detected: ${desk:-Generic Linux}"
        echo "  Bind a keyboard shortcut in your desktop settings to run:"
        echo "    $STANDALONE_BIN"
    fi
}

# ============================================================================
# Execute installation flow
# ============================================================================
PLUGIN_INSTALLED=0

if [[ "$MODE" == "standalone" ]]; then
    build_and_install_standalone
    if [[ "$DO_CONFIG" -eq 1 ]]; then
        if [[ "$IS_HYPRLAND" -eq 1 ]]; then
            configure_hyprland 0
        else
            configure_other_desktop
        fi
    fi
elif [[ "$MODE" == "plugin" ]]; then
    if ! try_build_hyprland_plugin; then
        err "Failed to build or load native Hyprland plugin."
        echo "Tip: Run 'hyprpm update' or install using '--mode standalone' to use the universal OpenGL version."
        exit 1
    fi
    PLUGIN_INSTALLED=1
    if [[ "$DO_CONFIG" -eq 1 ]]; then
        configure_hyprland 1
    fi
else
    # auto mode: always install standalone binary + try native plugin on Hyprland
    build_and_install_standalone
    if [[ "$IS_HYPRLAND" -eq 1 ]]; then
        if try_build_hyprland_plugin; then
            PLUGIN_INSTALLED=1
        else
            warn "Could not build/load native Hyprland plugin on this Hyprland version."
            ok "Falling back automatically to universal standalone OpenGL mode ($STANDALONE_BIN)!"
        fi
        if [[ "$DO_CONFIG" -eq 1 ]]; then
            configure_hyprland "$PLUGIN_INSTALLED"
        fi
    else
        if [[ "$DO_CONFIG" -eq 1 ]]; then
            configure_other_desktop
        fi
    fi
fi

echo ""
if [[ "$PLUGIN_INSTALLED" -eq 1 ]]; then
    ok "Installed native Hyprland plugin + universal CLI ($STANDALONE_BIN)!"
else
    ok "Installed universal Linux 3D Desktop Cube ($STANDALONE_BIN)!"
fi
echo "Press ${BOLD}$KEYBIND${NC} (or run ${BOLD}hyprcube3d${NC}) to open the 3D Desktop Cube."
echo "Controls while open:"
echo "  • Left-drag       Rotate the 3D cube freely (yaw & pitch)"
echo "  • Scroll / Arrows Spin to next / previous workspace face"
echo "  • Left-click      Select the front-facing workspace and zoom in"
echo "  • Right-click/Esc Close"

if [[ ":$PATH:" != *":$BIN_DIR:"* ]]; then
    echo ""
    warn "$BIN_DIR is not currently in your PATH. Add: export PATH=\"\$HOME/.local/bin:\$PATH\""
fi
