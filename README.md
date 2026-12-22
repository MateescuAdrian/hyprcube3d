# hyprcube3d

A GPU-accelerated OpenGL **Zorin-style 3D Desktop Cube** workspace overview for **any Linux desktop** — with a **native Hyprland compositor plugin** and a **universal standalone OpenGL app** that works on Hyprland, Sway, i3, Niri, GNOME, KDE Plasma, XFCE, Cinnamon, MATE, and any X11 or Wayland desktop.

## Features

- **Works on any Linux PC**:
  - **Hyprland (native compositor plugin)**: compiles directly against your installed Hyprland version (cross-version compatibility layer for Hyprland 0.45–0.54+ and dynamic demangled symbol hooking) and renders straight inside Hyprland's compositor render pass.
  - **Universal Standalone Mode (any Linux DE/WM + automatic Hyprland fallback)**: zero `-dev` header dependencies (`g++` + runtime `libSDL2-2.0.so.0` only), auto-selects Wayland or X11 and OpenGL ES 3.0 or OpenGL 3.3 Core, captures live workspace screenshots (`grim`, `spectacle`, `gnome-screenshot`, direct X11 `XGetImage`, `maim`/`scrot`/`import`), caches visited workspace faces, and renders sleek window-preview cards for unvisited workspaces.
- **Dynamic workspace geometry**:
  - Skips empty workspaces (always includes your current workspace).
  - Uses cube geometry (90° faces) for 1–4 active workspaces, and automatically morphs into a regular **pentagon** (5), **hexagon** (6), or N-gon prism when more workspaces are open.
- **Interactive controls**:
  - **Left-drag**: orbit the cube freely (yaw + clamped pitch).
  - **Scroll wheel / Left & Right arrows**: spin smoothly to the next / previous workspace face.
  - **Left-click / Enter / Space**: select the front-facing workspace and zoom back in.
  - **Right-click / Esc**: close.

## Quick Install (Any Linux Distro)

```bash
curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash
```

What `install.sh` automatically does:
1. Builds and installs the universal `hyprcube3d` binary (`~/.local/bin/hyprcube3d`) + desktop entry (`~/.local/share/applications/hyprcube3d.desktop`).
2. If **Hyprland** is detected, attempts to build and hot-load the native `hyprcube3d.so` plugin (using system `pkg-config`, cached `hyprpm` headers in `/var/cache/hyprpm` or `~/.local/share/hyprpm`, or a zero-sudo temporary `apt` sysroot on Ubuntu/Debian).
3. If native plugin compilation or loading fails on an unsupported Hyprland build, **automatically falls back** to the standalone GPU-accelerated 3D cube so it works out of the box.
4. Automatically binds `Alt + Space` on Hyprland, Sway, i3, or XFCE (unless already configured or `--no-config` is passed).

### Installer Options

```bash
# Force standalone universal mode on any desktop (no Hyprland headers needed)
curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash -s -- --mode standalone

# Force native Hyprland plugin mode (runs 'hyprpm update' interactively if headers are missing)
curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash -s -- --mode plugin

# Custom toggle keybind (default: "ALT, SPACE")
curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash -s -- --keybind "SUPER, TAB"
```

### Install via `hyprpm` (Hyprland only)

```bash
hyprpm update
hyprpm add https://github.com/MateescuAdrian/hyprcube3d
hyprpm enable hyprcube3d
```

### Manual Build

```bash
git clone https://github.com/MateescuAdrian/hyprcube3d.git
cd hyprcube3d

# Universal standalone binary (only needs g++ and runtime libSDL2)
make standalone
make install-standalone

# Native Hyprland plugin (needs Hyprland headers via pkg-config or hyprpm)
make all
make install
```

## Runtime Dependencies (Standalone Mode)

Only `g++` (to build) and the standard `SDL2` runtime library (`libSDL2-2.0.so.0`):

- **Ubuntu / Debian / Mint / Pop!_OS**: `sudo apt install build-essential libsdl2-2.0-0`
- **Arch / EndeavourOS / CachyOS / Manjaro**: `sudo pacman -S base-devel sdl2`
- **Fedora**: `sudo dnf install gcc-c++ make SDL2`
- **openSUSE**: `sudo zypper install gcc-c++ make libSDL2-2_0-0`

Optional screenshot helpers for live Wayland captures: `grim` (Hyprland/Sway/Niri), `spectacle` (KDE), `gnome-screenshot` (GNOME). X11 desktops capture directly via `libX11` with no extra tools required.

## Configuration

### Hyprland (Native Plugin)
```ini
plugin = ~/.local/share/hyprland-plugins/hyprcube3d.so
bindd = ALT, SPACE, 3D Desktop Cube, hyprcube3d:cube, toggle
```

### Hyprland / Sway / i3 / GNOME / KDE / XFCE (Standalone)
Bind your preferred shortcut (e.g. `Alt+Space`) to run:
```bash
~/.local/bin/hyprcube3d
```
Running `hyprcube3d` while it is already open toggles it closed cleanly.

## Uninstall

```bash
curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash -s -- --uninstall
```

## License

[MIT](LICENSE)
