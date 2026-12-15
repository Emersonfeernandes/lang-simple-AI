# Contributing to lang-simple-AI

Thank you for your interest in contributing to **lang-simple-AI**!

Our goal is to build and improve a simple, fast, embeddable programming language focused on game development, written in pure C11. Contributions from developers of all experience levels are welcome.

---

## How to Contribute

1. **Fork** this repository.
2. **Clone** your fork locally:
   ```bash
   git clone https://github.com/<your-username>/lang-simple-AI.git
   cd lang-simple-AI
   ```
3. **Create a new branch** for your changes:
   ```bash
   git checkout -b feat/your-feature-name
   ```
4. **Implement** your improvement or bug fix.
5. **Build and test** your changes with strict warnings enabled (`-std=c11 -Wall -Wextra -Wpedantic -Werror`):
   ```bash
   make simple
   ./simple examples/teste.si
   ./simple examples/soldado.si
   ./simple examples/v02_demo.si
   ```
6. **Commit** your changes with a clear, descriptive message.
7. **Push** your branch and open a **Pull Request** explaining your contribution.

---

## Development Guidelines

- **Pure C11 core**: Keep the compiler, VM, stdlib, scheduler, and event bus free of external dependencies (`motor_raylib.c` is the only file that includes `raylib.h`).
- **Zero `malloc` in the VM execution loop**: Never allocate heap memory inside `si_vm_step()`. Use pre-allocated static pools or stack values.
- **Zero compiler warnings**: Code must compile cleanly with `-std=c11 -Wall -Wextra -Wpedantic -Werror`.
- **Safe error handling**: Syntax errors, type mismatches, and runtime errors (out-of-bounds, stack overflow, infinite loops) must report line numbers cleanly without crashing.
- **Document new features**: Update `docs/LINGUAGEM_SIMPLE.md` and add a working example in `examples/` when introducing new syntax or native functions.
- **Do not commit binaries**: Avoid committing `.exe`, `.o`, or `.sic` files (binaries are distributed via GitHub Releases).

---

## Areas Where We Need Contributions

- Lexer, parser, and compiler improvements.
- Virtual machine optimizations and new bytecode features.
- New language constructs (e.g., `switch`, `const`, string helpers, module imports).
- Game engine bindings (Raylib audio/models, SDL3, Sokol).
- Physics backend adapters (`SiPhysicsBackend` for JoltC, ODE, Box2D).
- Cross-platform testing and build improvements (Linux, Windows, macOS).
- Bug fixes, unit tests, documentation, and example scripts.

---

## Pull Requests

All contributions must be submitted through Pull Requests. The project maintainer will review submitted changes before merging them into `main`.

Thank you for helping improve **lang-simple-AI**!
