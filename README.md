# Language Simple (`.si`)

An open-source, lightweight, statically typed programming language written in **pure C11**, built for **game development** with **zero external dependencies**, a stack-based bytecode VM (`.sic` v4), portable 128-bit SIMD acceleration, an AOT C11 transpiler (`--aot`), cooperative coroutines (`wait`), full Level-3 OOP (`class`, `abstract class`, inheritance, O(1) static vtable polymorphism), and an embedded **native Win32 + OpenGL + `miniaudio` + GLSL Shader** 2D/3D engine — all inside a single unified `simple.exe`.

> **Built with C. Improved by the community.**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Language: C11](https://img.shields.io/badge/C-C11-brightgreen.svg)]()
[![CI](https://github.com/Emersonfeernandes/lang-simple-AI/actions/workflows/build.yml/badge.svg)](https://github.com/Emersonfeernandes/lang-simple-AI/actions/workflows/build.yml)

---

## Highlights

- **100% Zero External Dependencies**: No Raylib, no SDL, no GLFW, no GLAD required. Compiles directly with GCC/Clang using only standard OS libraries (`-lopengl32 -lgdi32 -lwinmm -luser32 -lole32 -lm` on Windows, `-lm` on Linux/macOS).
- **Single Unified Executable (`simple.exe`)**: Compiler, bytecode VM, disassembler, AOT C11 transpiler, standalone packager, and the full 2D/3D OpenGL + Audio + Shader engine in one binary.
- **Clean Python-inspired Syntax with `{ }` Blocks**: No mandatory semicolons, no mandatory parentheses around `if`/`while`/`for` conditions, `#` comments, `i++`/`i--`, compound assignments (`+=`, `-=`, `*=`, `/=`), and modular imports (`use "file.si"` / `use structs from "file.si"`).
- **Full Level-3 OOP (Zero `malloc`, Zero GC)**: `class`, `abstract class`, single inheritance (`class Boss : Entidade`), constructors (`fn init`), implicit `self`, and polymorphic `override` dispatched in **O(1)** via a static vtable (`OP_CALL_VIRTUAL`), including `wait()` inside methods!
- **`stdlib/game_main.si` (`abstract class GameMain`)**: Unity-inspired MonoBehaviour/GameObject lifecycle base class (`awake`, `on_enable`, `start`, `fixed_update`, `update`, `late_update`, `on_collision_*`, `on_trigger_*`, `set_active`, `add_component`, `get_component`, `instantiate`, `destroy`, `invoke`, `start_coroutine`).
- **SIMD Acceleration & AOT C11 Backend**: Portable 128-bit SIMD (`x86 SSE` / `ARM NEON` / scalar fallback) + `simple build --aot` transpiling `.si` (including `wait()` stackless coroutines) to native `-O3 -march=native` C11 binaries.
- **120+ Built-in Game Runtime Natives**: `vec2`, `vec3`, `quat`, `color`, `math_*` (including `math_perlin` and deterministic Xoshiro128** `math_random_seed`), `time_*`, `window_*`, `input_*` (keyboard, mouse, scroll wheel, XInput gamepad), `image_*`, `texture_*`, `draw_*`, `model_*` (`.glb`/`.gltf` with GPU VBOs), `anim_*`, `shader_*` (GLSL), `entity_*` (tags & components), `transform_*`, `physics_*`, `camera_*`, `audio_*` (`miniaudio.h`), `scene_*`, `debug_*`, `script_*`, and `event_*`.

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
- Only a C11 compiler (`gcc`, `clang`, or MSVC). **No external libraries to install.**

### Compile

```bash
# Builds unified simple / simple.exe (includes 2D/3D OpenGL + Audio + Shaders on Windows)
make
```

Manual GCC command (Windows MSYS2/MinGW):
```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic -O3 -march=native -DSI_ENABLE_ENGINE -Iinclude -I. src/si_lexer.c src/si_compiler.c src/si_vm.c src/si_stdlib.c src/si_physics_default.c src/si_scheduler.c src/si_events.c src/si_disasm.c src/si_package.c src/si_codegen_c.c engine/core/si_window.c engine/core/si_timer.c engine/core/si_backend_bind.c engine/core/si_engine_runner.c engine/input/si_input.c engine/graphics/si_gl_loader.c engine/graphics/si_renderer.c engine/graphics/si_shader.c engine/resources/si_resources.c engine/2d/si_renderer2d.c engine/3d/si_renderer3d.c engine/audio/si_audio.c src/main.c -o simple.exe -lopengl32 -lgdi32 -lwinmm -luser32 -lole32 -lm
```

---

## Quick Usage

```bash
# Compile .si -> .sic and run in the 60 FPS headless simulator
./simple examples/oop_demo.si
./simple examples/gamemain_demo.si

# Open the interactive 2D/3D OpenGL + Audio + Shader engine window
./simple play examples/missao.si

# Package a .si script into a standalone double-click executable (2D/3D Window or Console)
./simple build examples/missao.si
./simple build examples/teste.si --console
./simple build examples/missao.si -o my_game.exe

# Transpile to C11 AOT and compile with GCC -O3 -march=native
./simple --emit-c benchmarks/particles.si
./simple build --aot benchmarks/particles.si -o particles_aot.exe

# Inspect compiled bytecode with the disassembler
./simple --disasm examples/oop_demo.sic
```

---

## Project Structure

```text
lang-simple-AI/
├── .github/                 # Issue templates, PR template, and GitHub Actions CI
├── benchmarks/              # Performance benchmarks (particles.si)
├── docs/                    # Full documentation (SIMPLE_LANGUAGE.md & LINGUAGEM_SIMPLE.md)
├── engine/                  # Zero-dependency modular 2D/3D engine (Win32, OpenGL, VBOs, GLSL, XInput, miniaudio)
│   ├── core/                # Window, high-res timer, backend vtable binder, engine runner
│   ├── input/               # Keyboard, mouse, scroll wheel, dynamic XInput gamepad
│   ├── graphics/            # OpenGL extension loader (SDL_opengl_glext.h), 3D renderer, GLSL shaders
│   ├── resources/           # Generational-handle pools (stb_image, cgltf, GPU VBOs/EBOs)
│   ├── 2d/                  # 2D orthographic sprites, rectangles, circles
│   ├── 3d/                  # Indexed VBO mesh drawing & glTF keyframe animations
│   └── audio/               # 2D/3D spatialized sound & music streaming (miniaudio.h)
├── examples/                # Sample scripts (teste, soldado, missao, v02_demo, use_demo, oop_demo, gamemain_demo)
├── include/                 # Public C11 headers + single-header third_party/ libraries
├── src/                     # Compiler, VM, Stdlib, SIMD, AOT C11 Codegen, Physics, Scheduler, EventBus, Packager
├── stdlib/                  # Standard .si libraries (game_main.si — abstract class GameMain)
├── vscode-si/               # VS Code syntax highlighting & snippets extension
├── Makefile
├── CONTRIBUTING.md
├── CODE_OF_CONDUCT.md
├── SECURITY.md
└── LICENSE
```

Full language documentation:
- **English**: [`docs/SIMPLE_LANGUAGE.md`](docs/SIMPLE_LANGUAGE.md)
- **Português**: [`docs/LINGUAGEM_SIMPLE.md`](docs/LINGUAGEM_SIMPLE.md)

---

## Contributing

Contributions from developers of all experience levels are welcome!
Please read [`CONTRIBUTING.md`](CONTRIBUTING.md) and our [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md) before opening an Issue or Pull Request.

## License

This project is licensed under the **MIT License** — see [`LICENSE`](LICENSE) for details.
