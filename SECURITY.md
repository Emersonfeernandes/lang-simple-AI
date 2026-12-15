# Security Policy

## Supported Versions

Currently, security fixes are applied to the latest `main` branch of **lang-simple-AI**.

| Version | Supported          |
| ------- | ------------------ |
| `main`  | :white_check_mark: |

## Reporting a Vulnerability

Because **lang-simple-AI** includes a C11 compiler, binary bytecode deserializer (`.sic`), and stack-based virtual machine, memory safety issues (such as buffer overflows, out-of-bounds reads/writes, or crafted `.sic` files causing crashes) are taken seriously.

If you discover a security vulnerability:

1. **Do not** open a public issue with exploit details.
2. Report it privately using **GitHub Security Advisories** (`Security` → `Advisories` → `Report a vulnerability` in this repository) or contact the repository maintainer directly.
3. Include a minimal reproduction script (`.si` or `.sic`), steps to reproduce, and your compiler/OS environment.

We will acknowledge receipt as soon as possible and work on a fix before public disclosure.
