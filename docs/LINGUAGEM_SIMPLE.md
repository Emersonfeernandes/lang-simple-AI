# Simple (`.si`) — Documentação Completa da Linguagem

**Simple** é uma linguagem de script de tipagem estática leve, escrita em C11 puro e projetada para ser embarcada em game engines (ex.: Raylib). Os scripts `.si` são compilados para **bytecode binário (`.sic`)** e executados por uma **VM baseada em pilha** com **corrotinas cooperativas** (`wait`), **sem Garbage Collector** e **sem `malloc` durante o game loop**.

- Extensão de código-fonte: `.si` — bytecode: `.sic` (formato v3)
- Executáveis: `simple.exe` (CLI headless) e `motor_si.exe` (motor 3D com Raylib)

---

## Índice

1. [Primeiros passos](#1-primeiros-passos)
2. [Sintaxe básica](#2-sintaxe-básica)
3. [Tipos de dados](#3-tipos-de-dados)
4. [Variáveis, arrays e structs](#4-variáveis-arrays-e-structs)
5. [Operadores](#5-operadores)
6. [Controle de fluxo](#6-controle-de-fluxo)
7. [Funções (`fn`)](#7-funções-fn)
8. [Corrotinas: `wait()`](#8-corrotinas-wait)
9. [Biblioteca padrão — Todas as Funções Internas (94 nativas)](#9-biblioteca-padrão--todas-as-funções-internas-94-nativas)
10. [Event Bus](#10-event-bus)
11. [Múltiplos scripts (Scheduler)](#11-múltiplos-scripts-scheduler)
12. [Ferramentas: CLI, Disassembler e motor 3D](#12-ferramentas-cli-disassembler-e-motor-3d)
13. [Mensagens de erro](#13-mensagens-de-erro)
14. [Limites da VM](#14-limites-da-vm)
15. [Embarcando a linguagem em C](#15-embarcando-a-linguagem-em-c)
16. [Limitações conhecidas e armadilhas](#16-limitações-conhecidas-e-armadilhas)
17. [Referência rápida da gramática](#17-referência-rápida-da-gramática)

---

## 1. Primeiros passos

### Compilar o projeto

```powershell
# CLI headless
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude src/main.c src/si_lexer.c src/si_compiler.c src/si_vm.c src/si_stdlib.c src/si_physics_default.c src/si_scheduler.c src/si_events.c src/si_disasm.c -o simple.exe -lm

# Motor 3D com Raylib
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude src/motor_raylib.c src/si_lexer.c src/si_compiler.c src/si_vm.c src/si_stdlib.c src/si_physics_default.c src/si_scheduler.c src/si_events.c src/si_disasm.c -o motor_si.exe -lraylib -lopengl32 -lgdi32 -lwinmm -lm
```

Também há um `Makefile` (`make simple`, `make motor_si`) e a task `Ctrl+Shift+B` do VS Code.

### Seu primeiro script

```c
# ola.si
int contador = 0

while contador < 3 {
    print("Contador:", contador)
    contador += 1
    wait(0.5)
}

print("Fim!")
```

```cmd
simple ola.si
```

---

## 2. Sintaxe básica

| Regra | Descrição |
|---|---|
| **Comentários** | Começam com `#` e vão até o fim da linha. |
| **Blocos** | Sempre delimitados por chaves `{ ... }`. |
| **Ponto-e-vírgula** | **Opcional** (ignorado se presente). |
| **Parênteses em `if`/`while`** | **Não** são necessários: `if x > 3 { ... }`. |
| **Quebra de linha** | Termina o comando. Operadores binários `+`/`-`, `(` de chamada, `[` e `.` **devem estar na mesma linha** do operando anterior. |
| **Strings** | Entre aspas duplas, com escapes `\n \t \r \" \\`. Não podem conter quebra de linha. |
| **Números** | `42` (int) e `3.14` (float). Floats exigem dígitos dos dois lados do ponto (`1.0`, não `1.` nem `.5`). |
| **Identificadores** | Letras, dígitos e `_`, sem começar por dígito (máx. 63 caracteres). |

**Palavras reservadas:**
`int float bool str vec2 vec3 quat color entity clip scene if else while for break continue fn return struct use from true false and or not`

---

## 3. Tipos de dados

Todos os tipos cabem em um valor *tagged* de 64 bits+tag — **nenhum exige alocação dinâmica**.

| Tipo | Descrição | Exemplo |
|---|---|---|
| `int` | Inteiro de 64 bits | `int vidas = 3` |
| `float` | Ponto flutuante (double internamente) | `float t = 0.5` |
| `bool` | `true` / `false` | `bool vivo = true` |
| `str` | Texto (literal ou resultado de concatenação) | `str nome = "Ana"` |
| `vec2` | Vetor 2D `(x, y)` | `vec2 p = vec2(1.0, 2.0)` |
| `vec3` | Vetor 3D `(x, y, z)` | `vec3 p = vec3(0.0, 1.0, 0.0)` |
| `quat` | Quatérnio `(x, y, z, w)` | `quat r = quat_euler(0.0, 90.0, 0.0)` |
| `color` | RGBA normalizado (0.0–1.0) | `color c = color(1.0, 0.0, 0.0, 1.0)` |
| `entity` | *Generational handle* de entidade | `entity e = entity_find("Player")` |
| `clip` / `scene` | *Handles* reservados para engine | — |
| array | Vetor de tamanho fixo (1–64) | `int notas[8]` |
| `struct` | Tipo composto definido pelo usuário | ver [§4](#4-variáveis-arrays-e-structs) |

### Conversões

- `int` → `float` é **automática** (promoção segura). O inverso **não** existe.
- Não há conversão implícita entre outros tipos; o compilador reporta erro de tipo.
- Em operações mistas `int` ⊕ `float`, o resultado é `float`. Divisão `int / int` é **inteira**.

### Campos de vetores e cores

```c
vec3 p = vec3(1.0, 2.0, 3.0)
p.x += 4.0          # componente x
float altura = p.y

color c = color(0.2, 0.8, 0.2, 1.0)
c.r = 1.0           # r, g, b, a  (alias de x, y, z, w)
```

| Tipo | Campos válidos |
|---|---|
| `vec2` | `.x .y` |
| `vec3` | `.x .y .z` |
| `quat` | `.x .y .z .w` |
| `color` | `.r .g .b .a` (ou `.x .y .z .w`) — valores escritos são limitados a 0.0–1.0 |

Acesso encadeado em retornos de função também funciona: `transform_get_pos(ent).y`.

---

## 4. Variáveis, arrays e structs

### Variáveis

Toda variável é declarada com **tipo explícito e valor inicial**:

```c
int x = 10
float vel = 2.5
vec3 pos = vec3(0.0, 0.0, 0.0)
```

- Escopo por bloco `{ }`; é permitido **sombrear** uma variável de um bloco externo, mas **não** redeclarar no mesmo bloco.
- Usar variável não declarada ou atribuir tipo incompatível é **erro de compilação** (com linha).
- Variáveis locais usam índices fixos na pilha — acesso em `O(1)`, sem busca por string em runtime.

### Atribuição e atribuição composta

```c
x = 5
x += 2    x -= 1    x *= 3    x /= 2
x++       x--
p.x += 1.0
p.y++
notas[2] += 5
notas[2]++
```

Atribuição é uma expressão, mas na prática use-a como comando.

### Arrays de tamanho fixo

```c
entity esquadrao[4]     # 4 posições, todas 'void' até serem atribuídas
esquadrao[0] = entity_spawn("Soldado", vec3(0.0, 0.0, 0.0), quat_euler(0.0, 0.0, 0.0))
int i = 2
esquadrao[i] = esquadrao[0]
```

- Tamanho deve ser **literal inteiro entre 1 e 64**.
- O índice deve ser `int`; fora do intervalo gera **erro de runtime** (`Out of Bounds`) — nunca crash.
- Arrays são alocados em um *pool* pré-alocado da VM (máx. **32 arrays por script**). Eles **não são liberados** durante a execução do script; evite declarar arrays dentro de laços longos.
- Arrays podem conter qualquer tipo, inclusive structs.

### Structs

```c
struct Soldado {
    entity ent
    float vida
    bool em_alerta
}

Soldado s1                 # instancia (campos começam como 'void')
s1.vida = 100.0
s1.em_alerta = false
s1.vida -= 35.0
```

- Devem ser declaradas no **escopo raiz**, antes do uso. Até 16 campos por struct; campos podem ser tipos básicos ou outra struct já declarada.
- Structs têm **semântica de referência**: passar `s1` para uma função permite que ela altere os campos do original.
- **Inicialize todos os campos antes de ler** — um campo nunca atribuído contém `void`.
- Pool da VM: máx. **64 instâncias** de struct por script.

---

## 5. Operadores

Do **menor** para o **maior** nível de precedência:

| Nível | Operadores | Observações |
|---|---|---|
| 1 | `or` `\|\|` | Curto-circuito; operandos `bool` |
| 2 | `and` `&&` | Curto-circuito; operandos `bool` |
| 3 | `==` `!=` | Tipos iguais ou numéricos; funciona em `vec`, `quat`, `color`, `str`, `entity`... |
| 4 | `<` `<=` `>` `>=` | Apenas `int`/`float` |
| 5 | `+` `-` | Numéricos, `vec2 ± vec2`, `vec3 ± vec3` e concatenação de `str` |
| 6 | `*` `/` | Apenas `int`/`float` (divisão por zero = erro de runtime) |
| 7 (unário) | `-x` `!x` `not x` | `!`/`not` exigem `bool` |
| 8 (pós-fixo) | `.campo` `[indice]` `f(args)` | |

Atribuições (`=`, `+=`, `-=`, `*=`, `/=`) são resolvidas na posição de operando.

### Concatenação de strings

`+` com ao menos um operando `str` concatena, convertendo o outro automaticamente (`int`, `float` com 2 casas, `bool`, `vec`, `entity`...):

```c
debug_log("Vida: " + s1.vida + " | Pos: " + transform_get_pos(ent))
```

> O resultado da concatenação vive em um *ring-buffer* temporário (32 slots × 256 caracteres). Use-o imediatamente (log, `print`, argumento). Guardar o resultado em uma variável por muito tempo pode fazê-lo ser sobrescrito por concatenações posteriores. Textos maiores que 255 caracteres são truncados.

---

## 6. Controle de fluxo

### `if` / `else if` / `else`

```c
if vida <= 0 {
    print("Morto")
} else if vida < 30 {
    print("Crítico")
} else {
    print("Ok")
}
```

A condição **deve ser `bool`** (`if x` com `int x` é erro).

### `while`

```c
while entity_is_valid(inimigo) {
    # ...
    wait(0.0)      # cede 1 frame — obrigatório em loops contínuos!
}
```

### `for`

Os três componentes são separados por **vírgulas** (não `;`):

```c
for int i = 0, i < 10, i++ {
    print(i)
}

# Também aceita incremento composto (i += 1, i += 2, i--, etc.)
for int i = 0, i < 10, i += 2 {
    print(i)
}
```

O inicializador pode ser uma declaração tipada ou uma expressão. A variável do `for` vive apenas no laço.

### `break` e `continue`

```c
for int i = 0, i < 4, i += 1 {
    if i == 1 { continue }
    if i == 3 { break }
}
```

Em `for`, `continue` salta para o incremento. Usar fora de laços é erro de compilação.

### Proteção contra loop infinito

Cada script tem um **orçamento de 10.000 instruções por frame** (`SI_MAX_INSTRUCTIONS_PER_FRAME`, sem `wait`). Se estourar, a VM encerra o script com `Orcamento de 10000 instrucoes por frame excedido (possivel loop infinito sem wait)` — o jogo nunca trava.

> **Sintoma de diagnóstico:** Se modelos 3D, sprites 2D e textos de HUD (`draw_text`) sumirem de repente após alguns segundos de jogo — enquanto a janela e o contador de FPS do motor C continuam respondendo — verifique se algum laço `while`/`for` dentro do frame está crescendo indefinidamente com o tempo e estourando o orçamento de 10.000 instruções.

#### Boa prática: use contadores incrementais `O(1)` para animações

Evite converter um acumulador `float` crescente em índice `int` usando `while` a cada frame (ex.: após ~30 segundos a 30 FPS, `tempo_anim = 900.0` executa 900 iterações por frame e ultrapassa 10.000 instruções de bytecode):

```simple
# RUIM: O(N) por frame — cresce com o tempo e aborta o script após ~30s!
self.tempo_anim += dt * 30.0
int frame = 0
float f = self.tempo_anim
while f >= 1.0 {
    f -= 1.0
    frame++
}

# BOM: O(1) por frame — roda 0 ou 1 iteração por frame, seguro por horas!
self.tempo_anim += dt * 30.0
while self.tempo_anim >= 1.0 {
    self.tempo_anim -= 1.0
    self.frame_atual++
    if self.frame_atual >= max_frames {
        self.frame_atual = 0
    }
}
```

---

## 7. Funções (`fn`)

```c
fn fatorial(int n) {
    if n <= 1 {
        return 1
    }
    return n * fatorial(n - 1)
}

fn aplicar_dano(Soldado s, float dano) {
    s.vida -= dano
    wait(0.05)               # wait() dentro de funções é permitido
}

int f5 = fatorial(5)         # 120
```

Regras:

- Declaradas no **escopo raiz** (não dentro de blocos ou outras funções) e **antes** de serem chamadas. Recursão é permitida.
- Parâmetros: tipos básicos (`int`, `float`, `bool`, `str`, `vec2`, `vec3`, `quat`, `color`, `entity`, `clip`, `scene`) ou **structs**. (Arrays não podem ser parâmetros.)
- Sem anotação de tipo de retorno: o tipo é **inferido do primeiro `return expr`**. Sem `return`, a função retorna `void`.
- **Variáveis globais** (declaradas no escopo raiz *antes* da função) são visíveis e atribuíveis dentro dela:

  ```c
  str ultimo = "nenhum"
  fn registrar(str s) { ultimo = s }
  ```
- Aridade é verificada em compilação (`Funcao 'x' espera N argumento(s)`).
- Profundidade máxima de chamadas: **64 frames**; excedê-la gera erro de runtime (`Call stack overflow`).
- Funções nativas e funções `fn` compartilham a mesma sintaxe de chamada; funções `fn` têm prioridade em caso de nome igual.

### Importando módulos (`use`)

Todas as 94 funções internas já estão disponíveis sem importação. Quando você quiser **reutilizar `struct`s e funções `fn` próprias** entre vários arquivos `.si`, use a declaração `use` no escopo raiz (resolvida em tempo de compilação, sem custo em runtime e empacotada automaticamente pelo `simple build`):

```c
# Importa tudo (structs, funções fn e declarações do módulo)
use "combate_lib.si"

# Importa apenas as definições de struct do módulo
use structs from "combate_lib.si"

# Importa apenas as funções fn do módulo
use fns from "combate_lib.si"

# Importa símbolos específicos por nome (structs e/ou funções fn)
use Soldado, aplicar_dano from "combate_lib.si"
```

Regras de `use`:
- Caminhos relativos são resolvidos primeiro a partir da pasta do arquivo `.si` atual (com fallback para o diretório de trabalho).
- Importações repetidas ou circulares são deduplicadas automaticamente (limite de profundidade: 16).
- Deve aparecer no escopo raiz do script.

---

## 8. Corrotinas: `wait()`

```c
wait(1.5)    # pausa ESTE script por 1,5 s (segundos de jogo)
wait(0.0)    # cede o controle por exatamente 1 frame
```

- Salva `IP`, `SP` e o timer restante; o loop principal em C continua normalmente e a VM retoma **exatamente do ponto onde parou**.
- Aceita `int` ou `float`. Valores negativos são tratados como `0.0`.
- O tempo respeita `time_scale(...)`: com `time_scale(0.0)` todos os `wait` ficam congelados; `0.5` = câmera lenta.
- Cada script é uma corrotina independente — milhares de `wait` simultâneos em scripts diferentes não bloqueiam a engine.

---

## 9. Biblioteca padrão — Todas as Funções Internas (94 nativas)

Todas as **94 funções internas** da linguagem `.si` têm aridade e tipos **validados em tempo de compilação** e despacho `O(1)` na VM. Ângulos de `quat_euler`, `quat_to_euler`, `transform_rotate` e `camera_set_fov` estão em **graus**; `math_sin`, `math_cos` e `math_atan2` usam **radianos**. O eixo frontal de uma entidade é **+Z** e o eixo "cima" é **+Y**.

### Núcleo (2)

| Função | Retorno | Descrição |
|---|---|---|
| `print(...)` | `void` | Imprime qualquer quantidade de valores separados por espaço no console |
| `wait(float seconds)` | `void` | Pausa a corrotina pelo tempo informado (`0.0` = cede exatamente 1 frame) |

### A. Vetores, Quatérnios e Cores (25)

| Função | Retorno | Descrição |
|---|---|---|
| `vec2(float x, float y)` | `vec2` | Constrói um vetor 2D |
| `vec2_add(vec2 a, vec2 b)` | `vec2` | Soma `a + b` |
| `vec2_sub(vec2 a, vec2 b)` | `vec2` | Subtração `a - b` |
| `vec2_scale(vec2 v, float s)` | `vec2` | Multiplica o vetor `v` pelo escalar `s` |
| `vec2_length(vec2 v)` | `float` | Comprimento (magnitude) do vetor 2D |
| `vec2_normalize(vec2 v)` | `vec2` | Vetor unitário na mesma direção (vetor zero se nulo) |
| `vec2_distance(vec2 a, vec2 b)` | `float` | Distância euclidiana entre `a` e `b` |
| `vec2_dot(vec2 a, vec2 b)` | `float` | Produto escalar (*dot product*) de `a` e `b` |
| `vec3(float x, float y, float z)` | `vec3` | Constrói um vetor 3D |
| `vec3_add(vec3 a, vec3 b)` | `vec3` | Soma `a + b` |
| `vec3_sub(vec3 a, vec3 b)` | `vec3` | Subtração `a - b` |
| `vec3_scale(vec3 v, float s)` | `vec3` | Multiplica o vetor `v` pelo escalar `s` |
| `vec3_length(vec3 v)` | `float` | Comprimento (magnitude) do vetor 3D |
| `vec3_normalize(vec3 v)` | `vec3` | Vetor unitário na mesma direção (vetor zero se nulo) |
| `vec3_distance(vec3 a, vec3 b)` | `float` | Distância euclidiana 3D entre `a` e `b` |
| `vec3_dot(vec3 a, vec3 b)` | `float` | Produto escalar (*dot product*) de `a` e `b` |
| `vec3_cross(vec3 a, vec3 b)` | `vec3` | Produto vetorial (*cross product*) de `a` e `b` |
| `vec3_lerp(vec3 a, vec3 b, float t)` | `vec3` | Interpolação linear entre `a` e `b` pelo fator `t` |
| `quat(float x, float y, float z, float w)` | `quat` | Constrói um quatérnio diretamente |
| `quat_euler(float pitch, float yaw, float roll)` | `quat` | Cria um quatérnio a partir de ângulos de Euler em graus |
| `quat_to_euler(quat q)` | `vec3` | Converte o quatérnio para ângulos de Euler `(pitch, yaw, roll)` em graus |
| `quat_slerp(quat a, quat b, float t)` | `quat` | Interpolação esférica suave entre rotações `a` e `b` |
| `quat_look_rotation(vec3 forward, vec3 up)` | `quat` | Calcula a rotação que aponta `+Z` para `forward` usando `up` |
| `color(float r, float g, float b, float a)` | `color` | Constrói uma cor RGBA normalizada (`0.0` a `1.0`) |
| `color_lerp(color a, color b, float t)` | `color` | Interpolação linear entre cores `a` e `b` |

> Os operadores `+` e `-` também funcionam diretamente entre dois `vec2` ou dois `vec3`.

### B. Matemática Utilitária (10)

| Função | Retorno | Descrição |
|---|---|---|
| `math_clamp(float val, float min, float max)` | `float` | Restringe `val` ao intervalo `[min, max]` |
| `math_lerp(float a, float b, float t)` | `float` | Interpolação linear `a + (b - a) * t` |
| `math_sin(float rad)` | `float` | Seno de `rad` (em radianos) |
| `math_cos(float rad)` | `float` | Cosseno de `rad` (em radianos) |
| `math_atan2(float y, float x)` | `float` | Arco-tangente de `y / x` em radianos (`[-π, π]`) |
| `math_abs(float val)` | `float` | Valor absoluto de `val` |
| `math_sqrt(float val)` | `float` | Raiz quadrada (`0.0` se `val <= 0`) |
| `math_min(float a, float b)` | `float` | Menor valor entre `a` e `b` |
| `math_max(float a, float b)` | `float` | Maior valor entre `a` e `b` |
| `math_random_range(float min, float max)` | `float` | Número pseudoaleatório em `[min, max)` (xorshift32 determinístico) |

### C. Tempo (3)

| Função | Retorno | Descrição |
|---|---|---|
| `time_delta()` | `float` | Delta time do frame atual em segundos (já multiplicado por `time_scale`) |
| `time_elapsed()` | `float` | Tempo total de jogo decorrido em segundos |
| `time_scale(float scale)` | `void` | Define a escala de passagem do tempo (`1.0` normal, `0.5` câmera lenta, `0.0` pausado) |

### D. Entidades e Ciclo de Vida (8)

| Função | Retorno | Descrição |
|---|---|---|
| `entity_spawn(str prefab, vec3 pos, quat rot)` | `entity` | Instancia entidade (nome e tag = `prefab`); retorna handle nulo se o pool (256) estiver cheio |
| `entity_destroy(entity target, float delay)` | `void` | Remove a entidade após `delay` segundos (`0.0` = remoção imediata) |
| `entity_find(str name)` | `entity` | Busca a primeira entidade **ativa** com o nome informado (ou handle nulo) |
| `entity_is_valid(entity target)` | `bool` | Retorna `true` se o *generational handle* ainda está vivo na memória |
| `entity_set_active(entity target, bool state)` | `void` | Ativa ou desativa a entidade |
| `entity_set_color(entity target, color col)` | `void` | Define a cor de renderização da entidade (usada pelo `motor_si`) |
| `entity_get_tag(entity target)` | `str` | Retorna a tag de grupo da entidade (`""` se inválida) |
| `entity_has_tag(entity target, str tag)` | `bool` | Retorna `true` se a entidade possui a tag informada |

> Funções chamadas com handles inválidos **não causam erro**: retornam valores neutros (`vec3(0,0,0)`, `""`, `false`).

### E. Transformação Espacial e Hierarquia (12)

| Função | Retorno | Descrição |
|---|---|---|
| `transform_get_pos(entity target)` | `vec3` | Lê a posição da entidade |
| `transform_set_pos(entity target, vec3 pos)` | `void` | Define a posição da entidade |
| `transform_get_rot(entity target)` | `quat` | Lê a rotação da entidade |
| `transform_set_rot(entity target, quat rot)` | `void` | Define a rotação da entidade (normalizada automaticamente) |
| `transform_get_scale(entity target)` | `vec3` | Lê a escala local da entidade |
| `transform_set_scale(entity target, vec3 scale)` | `void` | Define a escala local da entidade |
| `transform_translate(entity target, vec3 delta)` | `void` | Soma `delta` à posição atual da entidade |
| `transform_rotate(entity target, vec3 euler_deg)` | `void` | Aplica rotação incremental em graus `(pitch, yaw, roll)` |
| `transform_look_at(entity target, vec3 world_target)` | `void` | Orienta o eixo `+Z` da entidade para apontar para `world_target` |
| `transform_get_forward(entity target)` | `vec3` | Vetor direcional frontal local (`+Z`) normalizado |
| `transform_get_right(entity target)` | `vec3` | Vetor direcional direito local (`+X`) normalizado |
| `transform_set_parent(entity child, entity parent)` | `void` | Vincula `child` como filho espacial de `parent` |

### F. Física, Colisão e Raycasting (7)

Despachadas via backend plugável (`SiPhysicsBackend`, ver §15). O backend padrão em C puro implementa cinemática linear e interseção raio-vs-esfera (ignorando a esfera que contém a própria origem do raio).

| Função | Retorno | Descrição |
|---|---|---|
| `physics_add_force(entity target, vec3 force, int mode)` | `void` | Aplica força (`mode = 0`: contínua × dt; `mode = 1`: impulso instantâneo) |
| `physics_set_velocity(entity target, vec3 vel)` | `void` | Define a velocidade linear da entidade |
| `physics_get_velocity(entity target)` | `vec3` | Lê a velocidade linear atual da entidade |
| `physics_raycast(vec3 origin, vec3 dir, float max_dist)` | `bool` | Dispara um raio e retorna `true` se atingir alguma entidade até `max_dist` |
| `physics_raycast_entity(vec3 origin, vec3 dir, float max_dist)` | `entity` | Retorna o handle da primeira entidade atingida pelo raio (ou handle nulo) |
| `physics_raycast_point(vec3 origin, vec3 dir, float max_dist)` | `vec3` | Retorna a coordenada 3D exata do impacto |
| `physics_overlap_sphere(vec3 center, float radius)` | `int` | Retorna a quantidade de entidades ativas dentro da esfera |

### G. Entrada de Controles (6)

`key_code` segue os códigos de tecla do Raylib (ex.: `W` = `87`, `ESPAÇO` = `32`). No `simple.exe` (headless) todas as entradas retornam `false` / `0`.

| Função | Retorno | Descrição |
|---|---|---|
| `input_key_down(int key_code)` | `bool` | `true` enquanto a tecla estiver pressionada |
| `input_key_pressed(int key_code)` | `bool` | `true` apenas no frame em que a tecla foi pressionada |
| `input_key_released(int key_code)` | `bool` | `true` apenas no frame em que a tecla foi solta |
| `input_get_axis(str axis_name)` | `float` | Valor de `-1.0` a `1.0` para `"Horizontal"` ou `"Vertical"` |
| `input_mouse_pos()` | `vec2` | Posição atual do cursor do mouse na janela (em pixels) |
| `input_mouse_button(int button)` | `bool` | `true` se o botão do mouse estiver pressionado (`0` esq., `1` dir., `2` meio) |

### H. Câmera e Projeção (5)

| Função | Retorno | Descrição |
|---|---|---|
| `camera_set_pos(vec3 pos)` | `void` | Define a posição da câmera ativa |
| `camera_set_target(vec3 target)` | `void` | Define o ponto 3D para onde a câmera olha |
| `camera_set_fov(float fov)` | `void` | Define o campo de visão em graus (limitado a `10.0`–`170.0`) |
| `camera_screen_to_world_ray(vec2 screen_pos)` | `vec3` | Converte coordenada 2D da tela em direção de raio 3D normalizada |
| `camera_world_to_screen(vec3 world_pos)` | `vec2` | Projeta posição 3D do mundo para pixels 2D (`(-1, -1)` se atrás da câmera) |

### I. Áudio (4)

| Função | Retorno | Descrição |
|---|---|---|
| `audio_play_2d(str sound_id, float volume, float pitch)` | `void` | Reproduz efeito sonoro global (UI / narração) |
| `audio_play_3d(str sound_id, vec3 pos, float volume)` | `void` | Reproduz som espacializado na coordenada 3D `pos` |
| `audio_play_music(str track_id, float volume, bool loop)` | `void` | Inicia reprodução de trilha musical contínua |
| `audio_stop_music()` | `void` | Para a trilha musical ativa |

> Na implementação de referência estas funções registram a chamada no console (`[AUDIO 3D] ...`); conecte-as ao seu backend de áudio em `src/si_stdlib.c`.

### J. Cenas e Diagnóstico (6)

| Função | Retorno | Descrição |
|---|---|---|
| `scene_load(str scene_name)` | `void` | Carrega/troca a cena ativa |
| `scene_get_current()` | `str` | Retorna o nome da cena ativa |
| `debug_log(str msg)` | `void` | Emite mensagem `[LOG]` no console |
| `debug_warn(str msg)` | `void` | Emite aviso `[WARN]` no console |
| `debug_error(str msg)` | `void` | Emite erro `[ERROR]` em `stderr` |
| `debug_draw_line(vec3 start, vec3 end, color col, float duration)` | `void` | Desenha linha 3D de depuração no `motor_si` (ou imprime no CLI `simple`) |

### K. Controle de Scripts — Scheduler (3)

| Função | Retorno | Descrição |
|---|---|---|
| `script_run(str filepath)` | `int` | Compila (ou usa cache) e inicia um arquivo `.si`/`.sic` em paralelo; retorna o slot ou `-1` |
| `script_stop(str tag)` | `void` | Encerra todos os scripts ativos com a tag/caminho informado |
| `script_count()` | `int` | Retorna a quantidade de scripts rodando simultaneamente no `SiScheduler` |

### L. Barramento de Eventos — Event Bus (3)

| Função | Retorno | Descrição |
|---|---|---|
| `event_on(str event_name, str fn_name)` | `bool` | Inscreve a função `fn` deste script no evento informado |
| `event_off(str event_name)` | `void` | Remove a inscrição deste script no evento informado |
| `event_emit(str event_name, [payload])` | `void` | Enfileira um evento global com payload opcional (qualquer tipo) |

---

## 10. Event Bus

Comunicação desacoplada entre scripts (e entre a engine C e scripts):

```c
str ultimo = "nenhum"

fn ao_receber_alerta(str setor) {
    ultimo = setor
    debug_log("Alerta em: " + setor)
}

event_on("alerta_setor", "ao_receber_alerta")   # inscreve a fn neste script
event_emit("alerta_setor", "Setor Norte")       # enfileira o evento (payload opcional)
wait(0.0)                                       # o callback roda no próximo despacho
```

| Função | Descrição |
|---|---|
| `event_on(str evento, str nome_da_fn) -> bool` | Registra uma `fn` **deste script** como *listener*. `false` se a fn não existir ou a tabela (64) estiver cheia |
| `event_off(str evento)` | Remove as inscrições deste script para o evento |
| `event_emit(str evento, [payload])` | Enfileira um evento (fila de 64). Payload opcional de qualquer tipo |

Comportamento:

- Eventos são **despachados uma vez por frame**, antes da atualização dos scripts (`si_event_bus_dispatch`).
- O callback é executado **na VM do script que se inscreveu**. Se a `fn` tem ao menos 1 parâmetro, o primeiro recebe o payload.
- O callback pode usar `wait()` e variáveis globais do script.
- A chamada de callback **interrompe um `wait()` pendente** do script ouvinte (o script retoma de onde estava após o handler terminar).
- Listeners de scripts que terminaram são removidos automaticamente.
- Pode-se emitir eventos pelo C com `si_event_bus_emit(&bus, "nome", payload, has_payload)`.

---

## 11. Múltiplos scripts (Scheduler)

O `SiScheduler` executa até **32 scripts simultâneos**, cada um com sua própria VM e corrotina, mantendo um **cache de até 32 bytecodes** (cada arquivo é compilado/carregado uma só vez e reutilizado em novas instâncias).

```c
int id = script_run("examples/missao.si")   # compila (ou usa cache) e inicia em paralelo
script_stop("examples/missao.si")           # para todas as instâncias com essa tag (caminho)
int n = script_count()                      # scripts ativos agora
```

- `script_run` aceita `.si` (compila) ou `.sic` (carrega direto). Retorna o slot ou `-1` em erro.
- Scripts terminam sozinhos ao chegar ao fim ou ao ocorrer erro de runtime (erro de um script não derruba os demais).

---

## 12. Ferramentas: CLI, Disassembler e motor 3D

### `simple` — compilar, inspecionar, empacotar e executar

```cmd
simple <arquivo.si> [saida.sic] [--disasm]
simple build <arquivo.si> [-o saida.exe] [--console]
simple --disasm <arquivo.sic>
```

* **`simple <arquivo.si>`**: compila `arquivo.si` → `arquivo.sic`, carrega na VM e executa em um game loop simulado a 60 FPS (`dt = 0.016`).
* **`simple build <arquivo.si>`**: compila e empacota o script em um **executável `.exe` autônomo** pronto para abrir com dois cliques (por padrão usa o Motor 3D `motor_si.exe`; passe `--console` para gerar um `.exe` de terminal que aguarda `ENTER` ao finalizar).
* **`--disasm` / `-d`**: imprime constantes, nativas, structs, funções e o bytecode legível.

Exemplos de empacotamento (`simple build`):

```cmd
:: Gera missao.exe (abre a janela 3D do Raylib ao dar dois cliques!)
simple build examples\missao.si

:: Gera teste.exe em modo console (ao dar dois cliques, executa e espera ENTER para nao fechar a janela)
simple build examples\teste.si --console

:: Escolher nome/pasta de saida:
simple build examples\missao.si -o meu_jogo.exe

:: Caminhos com espacos — coloque cada caminho entre suas proprias aspas (deixe o -o fora das aspas):
simple play "examples\The snake will smoke\main.si"
simple build "examples\The snake will smoke\main.si" -o "examples\The snake will smoke\The snake will smoke.exe"

:: Empacotar a pasta assets/ em um unico arquivo assets.sipak ao lado do .exe (VFS transparente — sem mudar codigo .si):
simple build "examples\The snake will smoke\main.si" --pack "examples\The snake will smoke\assets" -o "examples\The snake will smoke\The snake will smoke.exe"
```

Exemplo de saída do disassembler:

```text
0006 [L5  ] OP_GET_LOCAL         slot=0
0011 [L5  ] OP_LESS
0012 [L5  ] OP_JUMP_IF_FALSE     0012 -> 0058 (+43)
0027 [L7  ] OP_CALL_NATIVE       nat[0] 'print' (argc=1)
```

### `motor_si` — motor 3D com Raylib

```cmd
motor_si                       # roda a missão embutida
motor_si examples\missao.si    # roda um script .si/.sic externo
```

- `WASD`: move o jogador (cubo azul, entidade `"Player"`).
- `ESPAÇO`: dispara um script paralelo (drone temporário) via Scheduler.
- Renderiza entidades (cor via `entity_set_color`), vetor frontal em amarelo e as linhas de `debug_draw_line`.

---

## 13. Mensagens de erro

Todos os erros mostram a **linha exata** do `.si` e nunca causam *segmentation fault*.

**Compilação** (formato `[Erro Linha N] em 'token': mensagem`):

| Situação | Exemplo de mensagem |
|---|---|
| Chave faltando | `Esperado '}' para fechar o bloco.` |
| Variável inexistente | `Variavel nao declarada.` |
| Tipo incompatível | `Tipo incompativel na declaracao: esperado 'int', obtido 'str'.` |
| Argumento errado em nativa | `Argumento 1 de 'vec3_distance' incompativel: esperado 'vec3', obtido 'str'.` |
| Aridade | `Funcao 'x' espera 2 argumento(s), mas recebeu 1.` |
| Condição não-bool | `A condicao do 'if' deve resultar em um valor bool.` |
| Campo inválido | `Campo inexistente nesta struct.` |
| Fluxo | `Nao e permitido usar 'break' fora de um laco.` |

O compilador usa *panic mode* e se ressincroniza no próximo comando, mas **não gera bytecode** se houve qualquer erro.

**Execução** (`[Erro Runtime Linha N] ...`): orçamento de instruções estourado, `Out of Bounds` em arrays, divisão por zero, `Stack overflow`, `Call stack overflow`, pool de arrays/structs esgotado, função nativa não registrada (erro de *load*). O script com erro é encerrado; os outros seguem normalmente.

---

## 14. Limites da VM

Todos pré-alocados — nada cresce em runtime.

| Recurso | Limite |
|---|---|
| Pilha de valores | 512 |
| Call stack (frames) | 64 |
| Variáveis por escopo de função/raiz | 256 |
| Funções `fn` por script | 64 |
| Funções nativas distintas por script | 256 |
| Constantes | 1.024 |
| Tamanho do bytecode | 65.536 bytes (saltos de até 65.535) |
| Arena de strings literais | 64 KB |
| Arrays por script / tamanho de array | 32 / 64 |
| Definições de struct / campos / instâncias | 32 / 16 / 64 |
| Strings temporárias (concatenação) | 32 × 256 chars |
| Argumentos por chamada | 16 |
| Laços aninhados / `break` por laço | 16 / 32 |
| Instruções por frame (sem `wait`) | 10.000 |
| Scripts simultâneos / cache | 32 / 32 |
| Entidades / linhas de debug | 256 / 256 |
| Listeners / fila do Event Bus | 64 / 64 |

---

## 15. Embarcando a linguagem em C

### Arquitetura

```
include/                 src/
  si_common.h   Value, OpCode, SiChunk     si_lexer.c      Analisador léxico
  si_lexer.h                               si_compiler.c   Parser + codegen + .sic
  si_compiler.h                            si_vm.c         VM (dispatch loop)
  si_vm.h                                  si_stdlib.c     Runtime API + EngineContext
  si_stdlib.h                              si_physics_default.c  Física padrão
  si_physics.h  SiPhysicsBackend           si_scheduler.c  Multi-script + cache
  si_scheduler.h                           si_events.c     Event Bus
  si_events.h                              si_disasm.c     Disassembler
  si_disasm.h                              main.c / motor_raylib.c  Executáveis
```

### Uso mínimo da VM

```c
#include "si_compiler.h"
#include "si_vm.h"
#include "si_stdlib.h"

static SiEngineContext engine;   // grande: prefira memória estática (.bss), não a stack
static SiVM vm;

int main(void) {
    SiChunk chunk;
    if (!si_compile_file("script.si", &chunk)) return 1;

    si_engine_init(&engine);
    si_vm_init(&vm);                 // já registra print e wait
    vm.user_data = &engine;          // contexto acessível pelas nativas
    si_stdlib_register_all(&vm);     // Runtime API completa
    si_vm_load(&vm, &chunk);         // resolve nativas -> ponteiros (O(1) em runtime)

    SiVMState st = SI_VM_READY;
    while (st != SI_VM_FINISHED && st != SI_VM_ERROR) {
        si_engine_update(&engine, 0.016f);
        st = si_vm_step(&vm, engine.delta_time);   // 1x por frame
    }
    si_chunk_free(&chunk);
}
```

Salvar/carregar bytecode: `si_chunk_save(&chunk, "x.sic")` / `si_chunk_load(&chunk, "x.sic")`.

> `SiVM` e `SiEngineContext` são structs grandes (pools embutidos). Em programas reais declare-as `static` ou globais para não estourar a stack.

### Registrar uma função nativa própria

```c
SiValue minha_nativa(SiVM* vm, int argc, SiValue* argv) {
    SiEngineContext* ctx = (SiEngineContext*)vm->user_data;
    int64_t n = argv[0].as.i;
    return si_val_int(n * 2);
}

si_register_native(&vm, "dobro", minha_nativa);
```

Em `.si`: `int x = dobro(21)`. Nativas customizadas (fora da tabela da stdlib) têm retorno de tipo `any` — o compilador **não valida** seus argumentos/retorno. Para validação estática completa, adicione uma linha em `k_stdlib_sigs[]` (`src/si_stdlib.c`).

Construtores de valor: `si_val_int/float/bool/str/vec2/vec3/quat/color/entity(...)`.

### Backend de física plugável

```c
SiPhysicsBackend jolt = {
    .user_data = meu_mundo_jolt,
    .step = cb_step, .on_entity_spawn = cb_spawn, .on_entity_destroy = cb_destroy,
    .add_force = cb_force, .set_velocity = cb_setvel, .get_velocity = cb_getvel,
    .raycast = cb_raycast, .overlap_sphere = cb_overlap
};
si_engine_set_physics(&engine, jolt);   // JoltC / ODE / Box2D — scripts .si não mudam
```

### Integração com o game loop

A cada frame (ordem usada pelo `motor_si`): sincronizar entrada em `SiEngineContext` → `si_engine_update(dt)` → `si_event_bus_dispatch` → `si_scheduler_update`. Desenhe o mundo lendo `engine.entities[]` e `engine.debug_lines[]`.

---

## 16. Limitações conhecidas e armadilhas

- **Tipos explícitos obrigatórios** e inicializador obrigatório (exceto `struct` e arrays).
- **Sem funções aninhadas, sem closures, sem *forward declaration*, sem sobrecarga.** Funções só enxergam globais declaradas *antes* delas.
- **Arrays e structs não são liberados** durante a vida do script (pools fixos); evite criá-los em laços longos.
- **Arrays não podem ser passados como parâmetro** nem comparados por conteúdo.
- **Sem indexação ou fatiamento de `str`**; strings concatenadas são temporárias (ver §5).
- **Condições exigem `bool`** — não há "verdadeiro/falso" implícito para números.
- **Loops sem `wait()` no corpo** esgotam o orçamento de 10.000 instruções em um frame. Use `wait(0.0)` em loops contínuos.
- **Quebra de linha é significativa:** um `-` ou `+` no início da linha seguinte não continua a expressão anterior.
- **Áudio, cena e debug** são *stubs* de console na implementação de referência — ligue-os ao seu motor.
- Bytecode `.sic` tem **versão** (atual: 3); arquivos de versões antigas devem ser recompilados.

---

## 17. Referência rápida da gramática

```ebnf
programa     = { declaracao } ;
declaracao   = struct_decl | fn_decl | var_decl | comando ;

struct_decl  = "struct" ID "{" { tipo ID [","|";"] } "}" ;
fn_decl      = "fn" ID "(" [ tipo ID { "," tipo ID } ] ")" bloco ;
var_decl     = tipo ID "=" expr
             | tipo ID "[" INT "]"            (* array *)
             | ID_STRUCT ID ;                 (* instancia de struct *)

comando      = if | while | for | "break" | "continue"
             | "return" [ expr ] | bloco | expr ;
if           = "if" expr bloco [ "else" ( if | bloco ) ] ;
while        = "while" expr bloco ;
for          = "for" ( var_decl | expr ) "," expr "," expr bloco ;
bloco        = "{" { declaracao } "}" ;

expr         = ou ;
ou           = e { ("or" | "||") e } ;
e            = igualdade { ("and" | "&&") igualdade } ;
igualdade    = comparacao { ("==" | "!=") comparacao } ;
comparacao   = termo { ("<" | "<=" | ">" | ">=") termo } ;
termo        = fator { ("+" | "-") fator } ;
fator        = unario { ("*" | "/") unario } ;
unario       = ("-" | "!" | "not") unario | posfixo ;
posfixo      = primario { "." ID | "[" expr "]" } ;
primario     = INT | FLOAT | STRING | "true" | "false" | "(" expr ")"
             | ID [ "(" [ expr { "," expr } ] ")" ]
               [ ("=" | "+=" | "-=" | "*=" | "/=") expr ] ;
tipo         = "int" | "float" | "bool" | "str" | "vec2" | "vec3" | "quat"
             | "color" | "entity" | "clip" | "scene" ;
```

---

### Exemplo completo

```c
struct Soldado {
    entity ent
    float vida
}

fn dano(Soldado s, float valor) {
    s.vida -= valor
    debug_log("Vida: " + s.vida)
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
            dano(s, 10.0)
            wait(1.0)
        }
    }

    if s.vida <= 0.0 {
        entity_destroy(s.ent, 0.0)
    }
    wait(0.0)
}
```

---

## Arquitetura Modular Unificada (Zero Dependências Externas)

A Simple agora é entregue em um **único executável unificado (`simple.exe`)** — **100% livre da Raylib** e sem nenhuma dependência externa para compilar ou executar:

- **Engine própria em `engine/`** conectada à VM via *vtable* `SiGfxBackend` (`include/si_gfx_backend.h`), mantendo **zero `malloc` no game loop** e pools estáticos com *Generational Handles*:
  - `engine/core/`: janela Win32 nativa, contexto OpenGL, timer de alta precisão (`QueryPerformanceCounter`) e runner integrado (`si_engine_run_window`).
  - `engine/input/`: teclado, mouse, scroll e gamepad via **XInput dinâmico**.
  - `engine/graphics/`: loader OpenGL próprio (`si_gl_loader.c` + `include/third_party/SDL_opengl_glext.h` via `wglGetProcAddress`), renderer 3D com câmera perspectiva/iluminação/HUD e **Shaders GLSL** (`si_shader.c`, pool de 32 shaders).
  - `engine/resources/`: `stb_image.h` (PNG/JPG/BMP/TGA → texturas OpenGL) e `cgltf.h` (`.glb`/`.gltf` com **VBOs/EBOs na VRAM** + animações).
  - `engine/2d/` e `engine/3d/`: sprites, retângulos, círculos e malhas indexadas 3D.
  - `engine/audio/`: áudio real 2D, 3D espacializado (atenuação + pan) e streaming de música via `miniaudio.h`.

### Comandos do `simple.exe` Unificado

```bash
# Modo console (rápido, sem abrir janela)
simple examples\oop_demo.si
simple examples\gamemain_demo.si

# Modo Janela 2D/3D OpenGL + Áudio + Shaders
simple play examples\missao.si
simple --window examples\missao.si

# Empacotar executável standalone (usa o próprio simple.exe como base!)
simple build examples\missao.si                 # abre em modo Janela 2D/3D
simple build examples\teste.si --console        # abre em modo Console
simple build --aot benchmarks\particles.si      # transpilação AOT C11 (-O3 -march=native)
```

---

## Novas Funções Nativas (Engine, Shaders, Ruído & Componentes)

### Janela e Entrada Avançada
- `window_set_size(int w, int h)` / `window_set_title(str title)`
- `input_mouse_wheel() -> float`
- `input_gamepad_available(int pad) -> bool`
- `input_gamepad_button_pressed(int pad, int btn) -> bool`
- `input_gamepad_axis(int pad, int axis) -> float`

### Matemática Procedural e PRNG Determinístico (`stb_perlin.h` + `rprand.h`)
- `math_random_seed(int seed)` — define a semente determinística do gerador Xoshiro128** usado por `math_random_range`.
- `math_perlin(float x, float y, float z) -> float` — ruído Perlin 3D para terrenos e geração procedural.

### Imagens, Texturas, 2D e Modelos 3D (Handles Geracionais)
- `image_load(str path) -> int` / `image_unload(int handle)`
- `texture_load(str path) -> int` / `texture_from_image(int img) -> int` / `texture_unload(int handle)`
- `draw_texture(int tex, float x, float y, color tint)`
- `draw_texture_ex(int tex, vec2 pos, float rot, float scale, color tint)`
- `draw_rect(float x, float y, float w, float h, color col)`
- `draw_circle(float x, float y, float radius, color col)`
- `model_load(str path) -> int` / `model_unload(int handle)`
- `model_draw(int mdl, vec3 pos, float scale, color tint)`
- `model_draw_ex(int mdl, vec3 pos, vec3 axis, float angle, vec3 scale, color tint)`
- `anim_load(str path) -> int` / `anim_unload(int handle)` / `anim_update(int mdl, int anim, int idx, int frame)` / `anim_is_valid(int mdl, int anim, int idx) -> bool`

### Shaders GLSL
- `shader_load(str vert_path, str frag_path) -> int` *(passar `""` em `vert_path` usa o vertex shader padrão embutido)*
- `shader_unload(int handle)`
- `shader_begin(int handle)` / `shader_end()`
- `shader_set_float(int handle, str uniform, float val)`
- `shader_set_vec3(int handle, str uniform, vec3 val)`

### Componentes e Consultas por Tag
- `entity_find_with_tag(str tag) -> entity`
- `entity_count_with_tag(str tag) -> int`
- `entity_add_component(entity target, str comp_name) -> int`
- `entity_get_component(entity target, str comp_name) -> int`

---

## Orientação a Objetos (OOP Nível 3 — Bytecode `.sic` v4)

A Simple suporta **OOP completa com zero `malloc` e despacho polimórfico O(1)** via *vtable* estática (`OP_CALL_VIRTUAL`):

- `class Nome { ... }` e `abstract class Base { ... }` (classes abstratas **não podem ser instanciadas diretamente** — erro garantido em tempo de compilação).
- **Herança simples**: `class Boss : Entidade { ... }` (campos da classe pai preservam o mesmo índice em memória; métodos e vtable são herdados automaticamente).
- **Construtores e `self`**: `fn init(...)` é invocado automaticamente em `Boss("Dragao", 500.0, 20.0)`; `self` é o parâmetro implícito de todo método.
- **Polimorfismo com `override`**: `override fn falar()` atualiza a entrada na *vtable* estática. Variáveis ou arrays do tipo pai (`Entidade grupo[2]`) despacham para o método da subclasse em O(1), inclusive com `wait()` dentro de métodos!

Exemplo completo em [`examples/oop_demo.si`](../examples/oop_demo.si).

---

## Classe Base `GameMain` (`stdlib/game_main.si`)

Para desenvolvimento de jogos no estilo orientado a componentes/ciclo de vida, importe [`stdlib/game_main.si`](../stdlib/game_main.si):

```simple
use "../stdlib/game_main.si"

class Jogador : GameMain {
    override fn awake() { self.add_component("RigidBody") }
    override fn start() { print("Iniciado!") }
    override fn update() { /* lógica por frame */ }
}
```

`GameMain` é declarada como `abstract class` (sempre herdada, nunca instanciada diretamente) e fornece:
- **Ciclo de vida:** `awake()`, `on_enable()`, `on_disable()`, `start()`, `update()`, `fixed_update()`, `late_update()`, `on_destroy()`.
- **Objeto, componentes e busca:** `set_active(bool)`, `get_component(str)`, `add_component(str)`, `compare_tag(str)`, `find(str)`, `find_with_tag(str)`, `find_game_objects_with_tag(str)`, `create_primitive(str, vec3)`.
- **Colisões e Triggers (3D e 2D):** `on_collision_enter/stay/exit` (+ `_2d`) e `on_trigger_enter/stay/exit` (+ `_2d`).
- **Corrotinas, agendamentos e prefabs:** `start_coroutine(str)`, `stop_coroutine(str)`, `invoke(str, float)`, `invoke_repeating(str, float, float, int)`, `instantiate(str, vec3, quat)`, `destroy(entity, float)`.
- **Driver de execução:** `gamemain_run(GameMain obj, int max_frames)` (veja [`examples/gamemain_demo.si`](../examples/gamemain_demo.si)).

---

## Recursos Avançados da Engine 2D/3D (C23 Puro — 205 Funções Nativas)

A versão atual do motor embutido em `simple.exe` (compilado em **C23 estrito** `-std=c23 -Wall -Wextra -Wpedantic -Werror -O3 -march=x86-64 -static`, **zero dependências externas**) inclui:

### 1. Empacotamento VFS (`assets.sipak`)
Com `simple build jogo.si --pack assets/ -o jogo.exe`, toda a pasta de assets (texturas, áudios, JSONs, `.glb` e `.obj`/`.mtl`) é empacotada em um único arquivo `assets.sipak` ao lado do `.exe`, montado automaticamente em RAM.

### 2. Pipeline Gráfico 2D & 3D
- **2D Sprite Batching:** fila estática de até 16.384 comandos agrupados em lotes de 2.048 quads por textura via VBO/EBO (`glDrawElements`).
- **GLSL GPU Skinning:** deformação esquelética diretamente no Vertex Shader (com fallback automático para CPU em drivers OpenGL legados).
- **3D Frustum Culling (`O(1)`):** descarta automaticamente modelos fora do campo de visão da câmera usando esfera delimitadora pré-calculada.
- **Shadow Mapping Dinâmico (`2048×2048` com PCF 3×3):** sombras em tempo real projetadas pela luz direcional + névoa atmosférica (`fog_set`).
- **Modelos `.glb`/`.gltf` e `.obj`/`.mtl`:** até **256 submeshes** por modelo, suporte completo a hierarquia de nós glTF (`cgltf_node_transform_world`), e carregador nativo Wavefront **`.obj` + `.mtl`** via `model_load_obj(obj_path, mtl_path)` (ou automático via `model_load("arquivo.obj")`).
- **Altura de Terreno 3D (`model_ground_height`):** grid espacial `64×64` pré-computado de triângulos caminháveis para consulta `O(1)` de ruas, calçadas, rampas e pontes.

### 3. Composição Nativa em C23: `ActorController` (`actor_*`) e `Animator` (`animator_*`)
Em vez de repetir gravidade, colisão e contagem de frames em todo script `.si`, a Simple oferece dois pools estáticos de 64 slots (`zero malloc`) ligados diretamente ao handle `entity`:
- **`ActorController` (`actor_attach`, `actor_set_ground`, `actor_move`, `actor_jump`, `actor_is_grounded`, `actor_set_gravity`, `actor_get_velocity`, `actor_detach`):** cápsula de colisão sólida com deslize horizontal, subida automática de calçadas/rampas, gravidade e queda natural de bordas.
- **`Animator` (`animator_attach`, `animator_add_state`, `animator_play`, `animator_set_speed`, `animator_get_state`, `animator_detach`):** máquina de estados esquelética avançada automaticamente pelo motor a cada frame com **crossfade SLERP suave nos quaternions dos ossos**.

### 4. Física 3D (`O(1)` Spatial Hash Grid + JoltC Opcional)
- Backend padrão em C23 puro com **Spatial Hash Grid 3D** (`256` buckets, `O(1)`, zero `malloc`), `physics_set_radius`, `physics_set_gravity`, `physics_get_gravity` e `physics_set_use_gravity`.
- Suporte a backend opcional **JoltC** isolado na pasta local `vendor/joltc/` via `make USE_JOLT=1`.

Consulte exemplos prontos de todas as **205 funções nativas** em [`docs/API_REFERENCE.md`](API_REFERENCE.md).

---

*Simple v0.4 — compilador, VM, AOT C23 e engine 2D/3D zero-dependências em `src/` e `engine/`, biblioteca padrão em `stdlib/`, exemplos em `examples/`.*
