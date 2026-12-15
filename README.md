# Language Simple (`.si`)

An open-source, lightweight, statically typed programming language written in **pure C11**, built for **game development** with a stack-based bytecode VM (`.sic`), cooperative coroutines (`wait`), zero-`malloc` runtime execution, and native Raylib 3D integration.

> **Built with C. Improved by the community.**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Language: C11](https://img.shields.io/badge/C-C11-brightgreen.svg)]()
[![CI](https://github.com/Emersonfeernandes/lang-simple-AI/actions/workflows/build.yml/badge.svg)](https://github.com/Emersonfeernandes/lang-simple-AI/actions/workflows/build.yml)

---

## Highlights

- **Clean Python-inspired syntax with `{ }` blocks**: no mandatory semicolons, no mandatory parentheses around `if`/`while`/`for` conditions, `#` comments.
- **Fast Stack-Based VM & Binary Bytecode (`.sic`)**: static type checking at compile time, `O(1)` local/global variable slots, `O(1)` native function dispatch, and **zero heap allocations inside `si_vm_step()`**.
- **Cooperative Coroutines (`wait`)**: Rockstar-style non-blocking `wait(seconds)` and `wait(0.0)` (yield 1 frame), even inside nested `fn` calls, with per-frame instruction budget protection against infinite loops.
- **Full v0.2 Language Features**: functions (`fn`/`return` + Call Stack + recursion), custom `struct`s, fixed-size arrays, vector/color field access (`.x/.y/.z/.w`, `.r/.g/.b/.a`), compound assignments (`+=`, `-=`, `*=`, `/=`), `for`/`break`/`continue`, short-circuit `&&`/`||`, and string concatenation (`+`).
- **94 Built-in Game Runtime Natives**: `vec2`, `vec3`, `quat`, `color`, `math_*`, `time_*`, `entity_*`, `transform_*`, `physics_*` (with a pluggable `SiPhysicsBackend` for JoltC/ODE/Box2D), `input_*`, `camera_*`, `audio_*`, `scene_*`, `debug_*`, `script_*` (multi-script `SiScheduler` + bytecode cache), and `event_*` (`SiEventBus`).
- **Standalone Double-Click Packaging**: `simple build script.si` bundles your compiled `.sic` into a self-contained `.exe`.
- **Built-in Disassembler**: inspect compiled `.sic` bytecode with `simple --disasm <file.sic>`.

---

## Example (`.si`)

```c
struct Soldado {
    entity ent
    float vida
}

fn aplicar_dano(Soldado s, float dano) {
    s.vida -= dano
    debug_log("Vida restante: " + s.vida)
    wait(0.1)
}

entity jogador = entity_find("Player")
Soldado s
s.ent = entity_spawn("Soldado", vec3(10.0, 0.0, 25.0), quat_euler(0.0, 180.0, 0.0))
s.vida = 100.0

while entity_is_valid(s.ent) {
    vec3 pj = transform_get_pos(jogador)
    vec3 ps = transform_get_pos(s.ent)

    if vec3_distance(pj, ps) < 15.0 {
        transform_look_at(s.ent, pj)
        if physics_raycast(ps, transform_get_forward(s.ent), 15.0) {
            debug_draw_line(ps, pj, color(1.0, 0.0, 0.0, 1.0), 0.2)
            audio_play_3d("tiro.wav", ps, 0.8)
            aplicar_dano(s, 10.0)
            wait(1.0)
        }
    }

    wait(0.0)
}
```

---

## Building from Source

### Prerequisites
- A C11 compiler (`gcc`, `clang`, or MSVC).
- *(Optional, for `motor_si`)* [Raylib](https://www.raylib.com/) installed for the 3D engine frontend.

### Compile

```bash
# Build headless CLI (pure C11, zero external dependencies)
make simple

# Build 3D Raylib engine frontend
make motor_si

# Or compile both
make all
```

Manual GCC commands (Windows MSYS2/MinGW):
```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude src/main.c src/si_lexer.c src/si_compiler.c src/si_vm.c src/si_stdlib.c src/si_physics_default.c src/si_scheduler.c src/si_events.c src/si_disasm.c src/si_package.c -o simple.exe -lm

gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude src/motor_raylib.c src/si_lexer.c src/si_compiler.c src/si_vm.c src/si_stdlib.c src/si_physics_default.c src/si_scheduler.c src/si_events.c src/si_disasm.c src/si_package.c -o motor_si.exe -lraylib -lopengl32 -lgdi32 -lwinmm -lm
```

---

## Quick Usage

```bash
# Compile .si -> .sic and run in the 60 FPS headless simulator
./simple examples/v02_demo.si

# Inspect compiled bytecode with the disassembler
./simple --disasm examples/v02_demo.sic

# Package a .si script into a standalone double-click executable
./simple build examples/missao.si
./simple build examples/teste.si --console
./simple build examples/missao.si -o my_game.exe

# Run interactively in the 3D Raylib engine (WASD = move, SPACE = spawn parallel drone script)
./motor_si examples/missao.si
```

---

## Project Structure

```text
lang-simple-AI/
├── .github/                 # Issue templates, PR template, and GitHub Actions CI
├── docs/                    # Full language documentation (docs/LINGUAGEM_SIMPLE.md)
├── examples/                # Sample .si scripts (teste, soldado, missao, v02_demo)
├── include/                 # Public C11 headers (si_common, si_compiler, si_vm, si_stdlib, ...)
├── src/                     # Compiler, VM, Stdlib, Physics, Scheduler, EventBus, Disasm, Packager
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
