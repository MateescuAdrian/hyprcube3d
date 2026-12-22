# hyprcube3d

A native GPU-accelerated OpenGL ES 3.0 **Zorin-style 3D Desktop Cube** workspace overview plugin for [Hyprland](https://hyprland.org/).

## Features

- **Real-time 3D perspective rendering** directly inside Hyprland's compositor render pass (OpenGL ES 3.0 shaders, subtle edge highlights, depth-sorted painter's rendering, and radial backdrop).
- **Dynamic workspace geometry**:
  - Skips empty workspaces (always includes your current workspace).
  - Uses cube geometry (90° faces) for 1–4 active workspaces, and automatically morphs into a regular **pentagon** (5), **hexagon** (6), or N-gon prism when more workspaces are open.
- **Smooth animations** using Hyprland's native `windowsMove` animation curve for zoom, yaw, and pitch.
- **Interactive mouse & scroll controls**:
  - **Left-drag**: orbit the cube freely (yaw + clamped pitch).
  - **Scroll wheel**: spin smoothly to the next / previous workspace face.
  - **Left-click** (without dragging) or **Right-click**: snap to the front-facing workspace and zoom back in.
- **Dispatcher actions**: `toggle`, `next` / `right`, `prev` / `left`, `off` / `close`.

## Quick Install

### One-line install script

```bash
curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash
```

Custom keybind (default is `ALT, SPACE`):

```bash
curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash -s -- --keybind "SUPER, TAB"
```

The install script automatically:
1. Detects Hyprland development headers (`pkg-config`, `hyprpm`, or a zero-sudo temporary `apt` header sysroot on Ubuntu/Debian).
2. Compiles `hyprcube3d.so` against your exact installed Hyprland version.
3. Installs it to `~/.local/share/hyprland-plugins/hyprcube3d.so` and hot-loads it into your running Hyprland session.
4. Appends the plugin load line and toggle keybind to `~/.config/hypr/hyprland.conf` (unless `hyprcube3d` is already configured or `--no-config` is passed).

### Install via `hyprpm`

```bash
hyprpm update
hyprpm add https://github.com/MateescuAdrian/hyprcube3d
hyprpm enable hyprcube3d
```

### Manual build

```bash
git clone https://github.com/MateescuAdrian/hyprcube3d.git
cd hyprcube3d
./install.sh
```

Or with `make` directly (when `pkg-config --cflags hyprland` is available):

```bash
make
make install
hyprctl plugin load "$HOME/.local/share/hyprland-plugins/hyprcube3d.so"
```

## Configuration

Add to your `hyprland.conf`:

```ini
plugin = ~/.local/share/hyprland-plugins/hyprcube3d.so

# Toggle 3D Desktop Cube overview
bindd = ALT, SPACE, 3D Desktop Cube, hyprcube3d:cube, toggle

# Optional: spin left/right or close via keybinds
# bind = ALT, RIGHT, hyprcube3d:cube, next
# bind = ALT, LEFT, hyprcube3d:cube, prev
# bind = , ESCAPE, hyprcube3d:cube, close
```

## Uninstall

```bash
curl -fsSL https://raw.githubusercontent.com/MateescuAdrian/hyprcube3d/main/install.sh | bash -s -- --uninstall
```

Or if you cloned the repo locally:

```bash
./install.sh --uninstall
```

## Compatibility

Tested on **Hyprland 0.53.1** (Ubuntu 25.04 / Linux x86_64). Because Hyprland plugins compile against internal compositor headers, re-run `./install.sh` whenever you upgrade Hyprland.

## License

[MIT](LICENSE)
