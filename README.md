# Language Simple (`.si`)

An open-source, lightweight, statically typed programming language written in **pure C23**, built for **game development** with **zero external dependencies**, a stack-based bytecode VM (`.sic` v4), portable 128-bit SIMD acceleration, an AOT C23 transpiler (`--aot`), cooperative coroutines (`wait`), full Level-3 OOP (`class`, `abstract class`, inheritance, O(1) static vtable polymorphism), and an embedded **native Win32 + OpenGL + `miniaudio` + GLSL Shader** 2D/3D engine — all inside a single unified, statically linked `simple.exe`.

> **Built with C23. Improved by the community.**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Language: C23](https://img.shields.io/badge/C-C23-brightgreen.svg)]()
[![CI](https://github.com/Emersonfeernandes/lang-simple-AI/actions/workflows/build.yml/badge.svg)](https://github.com/Emersonfeernandes/lang-simple-AI/actions/workflows/build.yml)

---

## Highlights

- **100% Zero External Dependencies**: No Raylib, no SDL, no GLFW, no GLAD required. Compiles cleanly under strict **C23** (`-std=c23 -Wall -Wextra -Wpedantic -Werror`) using only standard OS libraries (`-static -lopengl32 -lgdi32 -lwinmm -luser32 -lole32 -lm` on Windows, `-lm` on Linux/macOS).
- **Single Unified Executable (`simple.exe`)**: Compiler, bytecode VM, disassembler, AOT C23 transpiler, standalone packager, and the full 2D/3D OpenGL + Audio + Shader engine in one self-contained binary (no MinGW/third-party DLLs required).
- **Clean Python-inspired Syntax with `{ }` Blocks**: No mandatory semicolons, no mandatory parentheses around `if`/`while`/`for` conditions, `#` comments, `i++`/`i--`, compound assignments (`+=`, `-=`, `*=`, `/=`), and modular imports (`use "file.si"` / `use structs from "file.si"`).
- **Full Level-3 OOP (Zero `malloc`, Zero GC)**: `class`, `abstract class`, single inheritance (`class Boss : Entidade`), constructors (`fn init`), implicit `self`, and polymorphic `override` dispatched in **O(1)** via a static vtable (`OP_CALL_VIRTUAL`), including `wait()` inside methods!
- **Standard `.si` OOP Libraries (`stdlib/`)**:
  - `stdlib/game_main.si` (`abstract class GameMain`): Unity-inspired MonoBehaviour/GameObject lifecycle base class (`awake`, `on_enable`, `start`, `fixed_update`, `update`, `late_update`, `on_collision_*`, `on_trigger_*`, `set_active`, `add_component`, `get_component`, `instantiate`, `destroy`, `invoke`, `start_coroutine`).
  - `stdlib/state_machine.si` (`abstract class State` + `StateMachine`): Unity Animator/FSM-inspired state machine with polymorphic `on_enter()`, `on_update(dt)`, and `on_exit()`.
  - `stdlib/bounds.si` (`Rect` & `Bounds`): 2D/3D Axis-Aligned Bounding Boxes (`contains`, `intersects`, `closest_point`, `expand`, `encapsulate`, `clamp_camera`, `sqr_distance`).
- **SIMD Acceleration & AOT C23 Backend**: Portable 128-bit SIMD (`x86 SSE` / `ARM NEON` / scalar fallback) + `simple build --aot` transpiling `.si` (including `wait()` stackless coroutines) to native `-std=c23 -O3 -march=native` binaries.
- **205 Built-in Game Runtime Natives**: `vec2`, `vec3`, `quat`, `color`, `math_*` (including `math_perlin`, deterministic Xoshiro128** `math_random_seed`, `math_smooth_damp`, `math_move_towards`, `math_lerp_angle`, `math_ping_pong`, `math_remap`), `time_*`, `window_*` (including borderless fullscreen `window_get_full`), `cursor_*`, `app_*`, `prefs_*` (PlayerPrefs-style local persistence), `json_get_str`, `input_*` (keyboard, mouse, mouse delta, scroll wheel, XInput gamepad), `image_*`, `texture_*`, `draw_*` (2D **Sprite Batching** up to 16,384 commands, sprite sheets, text, shapes, `camera2d_set`, 2D collision helpers), `model_*` (`.glb`/`.gltf` with node hierarchy & 256 submeshes + Wavefront `.obj`/`.mtl` via `model_load_obj`, GPU VBOs, **3D Frustum Culling**, **2048×2048 Shadow Mapping PCF 3×3**, and `O(1)` 3D ground raycast via `model_ground_height`), `anim_*` (**GLSL GPU Skinning** with CPU fallback), `actor_*` (**ActorController** capsule slide + 3D sidewalks/ramps + gravity), `animator_*` (**Animator** state machine with **SLERP bone crossfade**), `shader_*` (GLSL), `light_*`, `fog_set`, `entity_*` (tags & components), `transform_*`, `physics_*` (**O(1) 3D Spatial Hash Grid** default + optional **JoltC** backend via `vendor/` & `make USE_JOLT=1`), `camera_*`, `audio_*` (`miniaudio.h`), `scene_*`, `debug_*` (`debug_draw_line`, `debug_draw_box`, `debug_draw_sphere`, `debug_draw_ray`), `script_*`, and `event_*`.
- **Single-File VFS Asset Packaging (`assets.sipak`)**: `simple build game.si --pack assets/ -o game.exe` bundles all textures, audio, JSON, `.glb`, and `.obj`/`.mtl` files into one `assets.sipak` archive loaded transparently in RAM.

### Modern C23 Architecture (ISO/IEC 9899:2024)

The core compiler, VM, and runtime leverage modern C23 features verified with **0 errors and 0 warnings** under `-std=c23 -Wall -Wextra -Wpedantic -Werror`:

- **Fixed-width enums (`enum : uint8_t`)** in `include/si_common.h`: `SiType` and `SiOpCode` have an explicit 1-byte underlying type for exact ABI and `.sic` bytecode layout.
- **Message-free `static_assert`** in `include/si_common.h`: compile-time guarantees for `sizeof`/`alignof` of 16-byte SIMD types (`SiVec3`, `SiQuat`, `SiColor`), 1-byte enums, and opcode bounds (`OP_HALT < 256`).
- **`[[nodiscard]]` attributes** in `include/si_compiler.h`, `include/si_vm.h`, and `include/si_package.h`: enforces checking critical `bool` return values at compile time.
- **Checked integer arithmetic (`<stdckdint.h>`)** in `src/si_compiler.c`: `ckd_add` and `ckd_mul` protect dynamic buffer growth (`realloc`) against integer overflow.
- **Unnamed parameters** in `src/si_stdlib.c`: eliminates 155 unused-parameter `(void)` workarounds across native bindings.
- **Type-safe `nullptr`** across `src/*.c`: replaces all legacy `NULL` macros in the core runtime and compiler.

---

## Example (`.si`) — OOP & `GameMain`

```simple
use "../stdlib/game_main.si"

class Jogador : GameMain {
    float velocidade

    fn init(str nome, float vel) {
        self.name = nome
        self.tag = "jogador"
        self.active = true
        self.velocidade = vel
        self.game_object = self.find("Player")
    }

    override fn awake() {
        self.add_component("RigidBody")
    }

    override fn update() {
        print(self.name, "movendo com velocidade:", self.velocidade)
    }
}

Jogador p = Jogador("Heroi", 7.5)
gamemain_run(p, 3)
```

---

## Building from Source

### Prerequisites
- Only a **C23** compiler (`gcc 14+` / MSYS2 UCRT64 `gcc 15+`, or `clang 19+`). **No external libraries to install.**

### Compile

```bash
# Builds unified simple / simple.exe (includes 2D/3D OpenGL + Audio + Shaders on Windows)
make

# Optional: link local JoltC physics backend from vendor/joltc/
make USE_JOLT=1
```

Manual GCC command (Windows MSYS2/MinGW, portable `-march=x86-64`):
```powershell
gcc -std=c23 -Wall -Wextra -Wpedantic -Werror -O3 -march=x86-64 -DSI_ENABLE_ENGINE -Iinclude -I. src/si_lexer.c src/si_compiler.c src/si_vm.c src/si_stdlib.c src/si_physics_default.c src/si_scheduler.c src/si_events.c src/si_disasm.c src/si_package.c src/si_vfs.c src/si_codegen_c.c engine/core/si_window.c engine/core/si_timer.c engine/core/si_backend_bind.c engine/core/si_engine_runner.c engine/input/si_input.c engine/graphics/si_gl_loader.c engine/graphics/si_renderer.c engine/graphics/si_shader.c engine/resources/si_resources.c engine/2d/si_renderer2d.c engine/3d/si_renderer3d.c engine/audio/si_audio.c src/main.c -o simple.exe -static -lopengl32 -lgdi32 -lwinmm -luser32 -lole32 -lm
```

---

## Quick Usage

```bash
# Compile .si -> .sic and run in the 60 FPS headless simulator
./simple examples/oop_demo.si
./simple examples/gamemain_demo.si

# Open the interactive 2D/3D OpenGL + Audio + Shader engine window
./simple play examples/missao.si
./simple play "examples/The snake will smoke/main.si"

# Package a .si script into a standalone double-click executable (2D/3D Window or Console)
./simple build examples/missao.si
./simple build examples/teste.si --console
./simple build examples/missao.si -o my_game.exe

# Paths with spaces: wrap each path in its own quotes (keep -o outside the quotes)
./simple build "examples/The snake will smoke/main.si" -o "examples/The snake will smoke/The snake will smoke.exe"

# Pack an assets folder into a single assets.sipak VFS archive next to the .exe (no loose assets folder needed!)
./simple build "examples/The snake will smoke/main.si" --pack "examples/The snake will smoke/assets" -o "examples/The snake will smoke/The snake will smoke.exe"

# Transpile to C23 AOT and compile with GCC -std=c23 -O3 -march=native
./simple --emit-c benchmarks/particles.si
./simple build --aot benchmarks/particles.si -o particles_aot.exe

# Inspect compiled bytecode with the disassembler
./simple --disasm examples/oop_demo.sic

# Open the interactive 3D Scene Editor (position / rotation / scale of models, light and camera)
./simple edit3d examples/example3D/main.si
```

---

## 3D Scene Editor (`simple edit3d`)

An interactive 3D editor built into `simple.exe` (pure C23, **zero external dependencies**, no animation running while editing, borderless fullscreen like `window_get_full()`).

```powershell
.\simple.exe edit3d examples\example3D\main.si
```

The editor runs **only the first frame** of your game (following every `use "..."` import), automatically captures every `.glb` / `.gltf` / `.obj` model drawn with `model_draw` / `model_draw_ex` (position, rotation, scale), plus the **directional light** and the **game camera**, then freezes logic and animations and hands control to a free fly camera at a steady 60 FPS.

### Controls

| Action | Keys |
|---|---|
| **Exit without saving** | `Esc` |
| **Save and exit** | `Shift + F4` |
| **Save (keep editing)** | `Ctrl + S` |
| Fly camera | Hold **right mouse button** + drag to look, `W A S D` move, `Q` / `E` down / up, `Shift` = 4x faster, `Alt` = fine |
| Zoom | Mouse scroll (adaptive to distance; `Shift` = 3x faster) |
| Select object | **Left click** (3D raycast) or `Tab` to cycle |
| Select light / game camera | `L` / `C` |
| Move / Rotate / Scale mode | `G` / `R` / `S` |
| Axis lock | `X` / `Y` / `Z` (press again or `Backspace` = all axes) |
| Edit values | Arrow keys; `PageUp` / `PageDown` or `U` / `J` for the Y axis (with `Y` locked, `Up` / `Down` move Y) |
| Snap to ground | `F` (uses `model_ground_height` on the city / terrain model) |
| Wireframe | `F2` |
| **Instant views** (Numpad or number row) | `0` scene center, `5` focus selected, `4` left, `6` right, `8` top, `2` bottom |

The 3D gizmo shows the X (red), Y (green) and Z (blue) axes; the light is drawn as a sun with its direction ray and the game camera as a cyan frustum.

### Saved output & Automatic Application

`Shift + F4` / `Ctrl + S` write two files:

1. **`<script>.siscene`** — lightweight text layout file storing both final transforms and relative **deltas** (`dpos`, `drot`, `scale_mul`) plus `light` and `camera`. **Automatically loaded and applied** with zero code changes whenever you run `simple play`, reopen `simple edit3d` (resuming where you left off), or package with `simple build` (which copies `<output>.siscene` next to your `.exe` automatically). Static objects snap to their edited transforms while dynamic actors keep moving normally from their new spawn point.
2. **`<script folder>/scene_layout.si`** — optional human-readable `.si` reference (`SCENE_LIGHT_DIR`, `SCENE_CAM_POS`, `SCENE_CAM_TARGET`, `SCENE_CAM_FOV`, and `pos_<name>`, `rot_<name>`, `scale_<name>`) ready to import with `use "scene_layout.si"` if desired.

---

## Optional 3D Jolt Physics (`make USE_JOLT=1`)

By default (`make`), Simple compiles with **zero external dependencies** using its built-in pure-C23 **3D Spatial Hash Grid** (`simple.exe` ~1.7 MB). For AAA multithreaded 3D rigid-body simulation (focused on 3D; 2D stays ultra-lightweight/native), you can statically link **Jolt Physics (`JoltC`)** locally from `vendor/joltc/`:

```bash
# Links vendor/joltc/lib/libjoltc.a + libJolt.a statically (~6.8 MB single .exe, zero external DLLs)
make USE_JOLT=1
```

Games packaged with `simple build` inherit the statically linked Jolt backend automatically — players double-click the `.exe` with no Jolt, MinGW, or runtime DLLs required.

---

## Project Structure

```text
lang-simple-AI/
├── .github/                 # Issue templates, PR template, and GitHub Actions CI
├── benchmarks/              # Performance benchmarks (particles.si)
├── docs/                    # Full documentation (SIMPLE_LANGUAGE.md, LINGUAGEM_SIMPLE.md, API_REFERENCE.md)
├── engine/                  # Zero-dependency modular 2D/3D engine (Win32, OpenGL, VBOs, GLSL, XInput, miniaudio)
│   ├── core/                # Window (incl. borderless fullscreen), high-res timer, backend binder, engine runner
│   ├── editor/              # Interactive 3D Scene Editor (simple edit3d, gizmos, .siscene delta auto-apply)
│   ├── input/               # Keyboard, mouse, scroll wheel, dynamic XInput gamepad
│   ├── graphics/            # OpenGL extension loader (SDL_opengl_glext.h), 3D renderer, GLSL shaders
│   ├── resources/           # Generational-handle pools (stb_image, cgltf, Wavefront .obj/.mtl, GPU VBOs/EBOs)
│   ├── 2d/                  # 2D orthographic Sprite Batching, sprite sheets, text, shapes, 2D camera
│   ├── 3d/                  # Indexed VBO mesh drawing, GPU GLSL Skinning, SLERP blending, Frustum Culling & Shadow Mapping
│   └── audio/               # 2D/3D spatialized sound & music streaming (miniaudio.h)
├── examples/                # Sample scripts & full 2D/3D games (example2D/, example3D/, oop_demo, gamemain_demo, stdlib_utils_demo)
├── include/                 # Public C23 headers + single-header third_party/ libraries
├── src/                     # Compiler, VM, Stdlib (205 natives), VFS, SIMD, AOT C23 Codegen, Spatial Hash Physics, Scheduler, EventBus, Packager
├── stdlib/                  # Standard .si libraries (game_main.si, state_machine.si, bounds.si)
├── vendor/                  # Optional local third-party physics backends (e.g. JoltC via make USE_JOLT=1)
├── vscode-si/               # VS Code syntax highlighting & English snippets extension (205 natives)
├── Makefile
├── CONTRIBUTING.md
├── CODE_OF_CONDUCT.md
├── SECURITY.md
└── LICENSE
```

Full language documentation:
- **English**: [`docs/SIMPLE_LANGUAGE.md`](docs/SIMPLE_LANGUAGE.md)
- **Português**: [`docs/LINGUAGEM_SIMPLE.md`](docs/LINGUAGEM_SIMPLE.md)
- **API Reference (all 205 built-ins + 3D Scene Editor)**: [`docs/API_REFERENCE.md`](docs/API_REFERENCE.md)

---

## Contributing

Contributions from developers of all experience levels are welcome!
Please read [`CONTRIBUTING.md`](CONTRIBUTING.md) and our [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md) before opening an Issue or Pull Request.

## License

This project is licensed under the **MIT License** — see [`LICENSE`](LICENSE) for details.
