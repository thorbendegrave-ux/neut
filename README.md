# ⚡ Neut v2.0.2

**Windows x64 JIT • Native C Speed • Built-in 3D Engine**

🌐 **Docs & Wiki:** [thorbendegrave-ux.github.io/neut](https://github.io)

## ✨ Overview

**Neut** combines clean, indentation-based syntax with a dual execution engine. Pure logic scripts run in microseconds via an in-memory **x86_64 JIT compiler** with **O(1) loop folding**, while 2D/3D games and standalone `.exe` builds compile straight to native machine code (`-O3`).

## 🚀 Windows Setup

Run the installer command in Windows PowerShell to configure the compiler, 3D SDK, and editor support:

```powershell
irm https://thorbendegrave-ux.github.io/neut/install.ps1 | iex
```

Check your installed version afterward:

```powershell
neut --version
```

## 🎮 Examples

### 1. 3D Voxel Scene (`scene.neut`)
```python
import 3d
window_3d(1280, 720, "Neut Voxel Demo")
voxel_world()
game_loop:
    voxel_update()
    begin_3d(120, 190, 240)
    voxel_render()
    end_3d()
```

Run directly or export a standalone Windows binary:
```powershell
neut scene.neut
neut scene.neut -o MyGame.exe
```

### 2. High-Speed Math (x64 JIT + O(1) Folding)
```python
int acc = 0
for idx in range(100000000):
    acc = acc + (idx % 7) - (idx % 3)
print(acc)
```

## ⚡ Speed Comparison (100M Iterations)

1. **Neut v2.0.2 (x64 JIT):** `0.06 ms` compile | `0.03 ms` run (O(1) folded)
2. **C (`gcc -O2`):** `1050 ms` compile | `148.66 ms` run
3. **Node.js (V8):** `0 ms` compile | `~850 ms` run
4. **Python 3:** `0 ms` compile | `~12,500 ms` run

## 🛠 Core Highlights

* **Sub-Millisecond JIT:** Allocates executable memory on Windows (`VirtualAlloc`) to run pure logic without external compiler wait times.
* **Integrated 3D Graphics:** Includes camera controls, 3D shapes, terrain noise, and chunked voxel rendering out of the box.
* **Single-File Distribution:** Package projects into standalone `.exe` files that run on any Windows PC.

📖 Explore the full syntax guide on the [Neut Website](https://thorbendegrave-ux.github.io/neut/).
