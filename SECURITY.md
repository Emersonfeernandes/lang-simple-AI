# Security Policy

## Supported Versions

Currently, security fixes are applied to the latest `main` branch of **lang-simple-AI**.

| Version | Supported          |
| ------- | ------------------ |
| `main`  | :white_check_mark: |

## Reporting a Vulnerability

Because **lang-simple-AI** includes a **C23** compiler (`-std=c23 -Wall -Wextra -Wpedantic -Werror`), binary bytecode deserializer (`.sic`), VFS archive reader (`assets.sipak`), 3D/2D asset loaders (`.glb`/`.gltf`, `.obj`/`.mtl`, `.siscene`, JSON, `stb_image`, `miniaudio`), a stack-based virtual machine, and an optional statically linked **JoltC** 3D physics backend (`vendor/joltc/`), memory safety issues (such as buffer overflows, integer overflows, out-of-bounds reads/writes, or crafted `.sic`/`.sipak`/asset files causing crashes) are taken seriously.

### Security Hardening in Place
- **Strict C23 compilation** (`-std=c23 -Wall -Wextra -Wpedantic -Werror`) with checked integer arithmetic (`<stdckdint.h>` `ckd_add`/`ckd_mul`) guarding compiler buffer growth.
- **Zero-`malloc` game loop** with bounded static pools and generational handles (`SiHandle`) preventing use-after-free on destroyed entities, textures, models, actors, and animators.
- **Zero external runtime DLLs** on Windows (`-static`), avoiding DLL search-order hijacking for third-party libraries.

If you discover a security vulnerability:

1. **Do not** open a public issue with exploit details.
2. Report it privately using **GitHub Security Advisories** (`Security` → `Advisories` → `Report a vulnerability` in this repository) or contact the repository maintainer directly.
3. Include a minimal reproduction script (`.si`, `.sic`, `.sipak`, or `.siscene`), steps to reproduce, and your compiler/OS environment (including whether `USE_JOLT=1` was enabled).

We will acknowledge receipt as soon as possible and work on a fix before public disclosure.
