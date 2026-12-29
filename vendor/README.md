# Local Vendor Dependencies (`vendor/`)

Simple (`.si`) builds with **zero external dependencies** by default (`make`).
This folder is reserved for **optional, project-local** C/C++ libraries (such as **JoltC**) that are statically linked into `simple.exe` (or copied alongside the game executable) without installing anything globally on the developer's or player's machine.

## Enabling Jolt Physics (`make USE_JOLT=1`)

1. Place JoltC headers and static library locally inside:
   ```text
   vendor/joltc/
   ├── include/joltc.h
   └── lib/libjoltc.a
   ```
2. Build with:
   ```bash
   make USE_JOLT=1
   ```
3. Distribute your game normally (`simple build main.si --pack assets -o MyGame.exe`): end users do **not** need Jolt, MSYS2, or any runtime installed.
