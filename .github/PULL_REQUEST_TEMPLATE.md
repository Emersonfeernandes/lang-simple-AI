## Summary
Briefly describe what this Pull Request changes and why.

Related Issue: #(issue)

## Type of Change
- [ ] Bug fix
- [ ] New language feature (lexer / compiler / VM)
- [ ] Runtime API / stdlib / physics / scheduler / event bus
- [ ] Documentation or examples
- [ ] Build / CI / cross-platform improvement

## Checklist
- [ ] Compiles cleanly with `-std=c11 -Wall -Wextra -Wpedantic -Werror`
- [ ] No `malloc`/`free` added inside `si_vm_step()`
- [ ] Tested with `examples/teste.si`, `examples/soldado.si`, and `examples/v02_demo.si`
- [ ] Documentation (`docs/LINGUAGEM_SIMPLE.md`) updated if syntax or natives changed
- [ ] No compiled binaries (`.exe`, `.o`, `.sic`) committed
