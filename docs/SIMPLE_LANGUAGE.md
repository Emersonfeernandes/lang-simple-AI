# Simple (`.si`) — Complete Language Documentation

**Simple** is a lightweight, statically typed scripting language written in pure C11 and designed to be embedded in game engines (e.g., Raylib). `.si` scripts compile to **binary bytecode (`.sic`)** and run on a **stack-based Virtual Machine** with **cooperative coroutines** (`wait`), **no Garbage Collector**, and **zero `malloc` during the game loop**.

- Source extension: `.si` — compiled bytecode: `.sic` (format v3)
- Executables: `simple` / `simple.exe` (headless CLI & packager) and `motor_si` / `motor_si.exe` (3D Raylib engine)

---

## Table of Contents

1. [Getting Started](#1-getting-started)
2. [Basic Syntax](#2-basic-syntax)
3. [Data Types](#3-data-types)
4. [Variables, Arrays, and Structs](#4-variables-arrays-and-structs)
5. [Operators](#5-operators)
6. [Control Flow](#6-control-flow)
7. [Functions (`fn`)](#7-functions-fn)
8. [Coroutines: `wait()`](#8-coroutines-wait)
9. [Standard Library — All 94 Built-in Functions](#9-standard-library--all-94-built-in-functions)
10. [Event Bus](#10-event-bus)
11. [Multi-Script Execution (Scheduler)](#11-multi-script-execution-scheduler)
12. [Tools: CLI, Packager, AOT C11 Transpiler, Disassembler, and 3D Engine](#12-tools-cli-packager-aot-c11-transpiler-disassembler-and-3d-engine)
13. [Error Messages](#13-error-messages)
14. [VM Limits](#14-vm-limits)
15. [Embedding Simple in C](#15-embedding-simple-in-c)
16. [Known Limitations and Caveats](#16-known-limitations-and-caveats)
17. [Quick Grammar Reference](#17-quick-grammar-reference)

---

## 1. Getting Started

### Building the Project

```powershell
# Headless CLI (pure C11, zero external dependencies)
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude src/main.c src/si_lexer.c src/si_compiler.c src/si_vm.c src/si_stdlib.c src/si_physics_default.c src/si_scheduler.c src/si_events.c src/si_disasm.c src/si_package.c -o simple.exe -lm

# 3D Engine with Raylib
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude src/motor_raylib.c src/si_lexer.c src/si_compiler.c src/si_vm.c src/si_stdlib.c src/si_physics_default.c src/si_scheduler.c src/si_events.c src/si_disasm.c src/si_package.c -o motor_si.exe -lraylib -lopengl32 -lgdi32 -lwinmm -lm
```

You can also use the included `Makefile` (`make simple`, `make motor_si`, `make all`) or the VS Code build task (`Ctrl+Shift+B`).

### Your First Script

```c
# hello.si
int counter = 0

while counter < 3 {
    print("Counter:", counter)
    counter += 1
    wait(0.5)
}

print("Done!")
```

```cmd
simple hello.si
```

---

## 2. Basic Syntax

| Rule | Description |
|---|---|
| **Comments** | Start with `#` and run until the end of the line. |
| **Blocks** | Explicitly delimited by curly braces `{ ... }`. |
| **Semicolons** | **Optional** (ignored if present). |
| **Condition parentheses** | **Not required** in `if` / `while` / `for`: `if x > 3 { ... }`. |
| **Newlines** | End a statement. Binary `+`/`-`, call `(`, index `[`, and field `.` **must stay on the same line** as the preceding operand. |
| **Strings** | Double-quoted, supporting `\n \t \r \" \\`. Cannot span multiple lines. |
| **Numbers** | `42` (`int`) and `3.14` (`float`). Floats require digits on both sides of `.` (`1.0`, not `1.` or `.5`). |
| **Identifiers** | Letters, digits, and `_`, not starting with a digit (max 63 characters). |

**Reserved keywords:**
`int float bool str vec2 vec3 quat color entity clip scene if else while for break continue fn return struct use from true false and or not`

---

## 3. Data Types

Every value fits inline inside a tagged union — **no dynamic heap allocation per value**.

| Type | Description | Example |
|---|---|---|
| `int` | 64-bit signed integer | `int lives = 3` |
| `float` | Floating-point (`double` internally) | `float t = 0.5` |
| `bool` | `true` / `false` | `bool alive = true` |
| `str` | String (literal in arena or concatenated temp) | `str name = "Alex"` |
| `vec2` | 2D vector `(x, y)` | `vec2 p = vec2(1.0, 2.0)` |
| `vec3` | 3D vector `(x, y, z)` | `vec3 p = vec3(0.0, 1.0, 0.0)` |
| `quat` | Quaternion `(x, y, z, w)` | `quat r = quat_euler(0.0, 90.0, 0.0)` |
| `color` | Normalized RGBA (`0.0`–`1.0`) | `color c = color(1.0, 0.0, 0.0, 1.0)` |
| `entity` | Generational entity handle (`uint32_t`) | `entity e = entity_find("Player")` |
| `clip` / `scene` | Reserved engine handle types | — |
| array | Fixed-size array (1–64 elements) | `int scores[8]` |
| `struct` | User-defined composite type | see [§4](#4-variables-arrays-and-structs) |

### Conversions

- `int` → `float` is promoted **automatically**. `float` → `int` is **not** implicit.
- No implicit conversions between other types; mismatches fail at compile time.
- Mixed `int` ⊕ `float` arithmetic yields `float`. `int / int` performs **integer division**.

### Vector and Color Fields

```c
vec3 p = vec3(1.0, 2.0, 3.0)
p.x += 4.0
float height = p.y

color c = color(0.2, 0.8, 0.2, 1.0)
c.r = 1.0           # r, g, b, a (aliases for x, y, z, w)
```

| Type | Valid Fields |
|---|---|
| `vec2` | `.x .y` |
| `vec3` | `.x .y .z` |
| `quat` | `.x .y .z .w` |
| `color` | `.r .g .b .a` (or `.x .y .z .w`) — written values are clamped to `0.0`–`1.0` |

Chained postfix field reads on function returns also work: `transform_get_pos(ent).y`.

---

## 4. Variables, Arrays, and Structs

### Variables

Every scalar variable requires an **explicit type and initializer**:

```c
int x = 10
float speed = 2.5
vec3 pos = vec3(0.0, 0.0, 0.0)
```

- Block-scoped `{ }`: inner blocks may shadow outer variables, but redeclaring in the same block is a compile error.
- Using an undeclared variable or assigning an incompatible type is a **compile-time error** with exact line number.
- Variables map to fixed stack slots — `O(1)` access with zero string lookup at runtime.

### Assignment and Compound Assignment

```c
x = 5
x += 2    x -= 1    x *= 3    x /= 2
x++       x--
p.x += 1.0
p.y++
scores[2] += 5
scores[2]++
```

### Fixed-Size Arrays

```c
entity squad[4]     # 4 slots, initialized to void
squad[0] = entity_spawn("Soldier", vec3(0.0, 0.0, 0.0), quat_euler(0.0, 0.0, 0.0))
int i = 2
squad[i] = squad[0]
```

- Size must be a **constant integer literal from 1 to 64**.
- Index must be `int`; out-of-range access triggers a safe **runtime error** (`Out of Bounds`).
- Arrays live in a pre-allocated VM pool (max **32 arrays per script**) and are **not freed** until the script ends — avoid declaring arrays inside long loops.
- Arrays can hold any type, including structs.

### Structs

```c
struct Soldier {
    entity ent
    float hp
    bool alerted
}

Soldier s1                 # auto-instantiated (fields start as void)
s1.hp = 100.0
s1.alerted = false
s1.hp -= 35.0
```

- Declared at **top level** before use. Up to 16 fields per struct; fields may be built-in types or previously declared structs.
- Structs have **reference semantics**: passing `s1` to a `fn` allows mutating the original instance's fields.
- **Initialize fields before reading** — unassigned fields hold `void`.
- VM pool: max **64 struct instances** per script.

---

## 5. Operators

From **lowest** to **highest** precedence:

| Level | Operators | Notes |
|---|---|---|
| 1 | `or` `\|\|` | Short-circuit; `bool` operands |
| 2 | `and` `&&` | Short-circuit; `bool` operands |
| 3 | `==` `!=` | Matching types or numeric; works on `vec`, `quat`, `color`, `str`, `entity`... |
| 4 | `<` `<=` `>` `>=` | `int` / `float` only |
| 5 | `+` `-` | Numeric, `vec2 ± vec2`, `vec3 ± vec3`, and `str` concatenation |
| 6 | `*` `/` | `int` / `float` only (division by zero = runtime error) |
| 7 (unary) | `-x` `!x` `not x` | `!` / `not` require `bool` |
| 8 (postfix) | `.field` `[index]` `f(args)` | |

### String Concatenation

`+` with at least one `str` operand converts the other operand (`int`, `float` to 2 decimal places, `bool`, `vec`, `entity`...) and concatenates them:

```c
debug_log("HP: " + s1.hp + " | Pos: " + transform_get_pos(ent))
```

> Concatenated strings live in a temporary ring buffer (32 slots × 256 chars) with zero `malloc`. Use them immediately (logging, `print`, arguments); storing a concatenated string across many later concatenations may overwrite its slot. Strings longer than 255 characters are truncated.

---

## 6. Control Flow

### `if` / `else if` / `else`

```c
if hp <= 0 {
    print("Dead")
} else if hp < 30 {
    print("Critical")
} else {
    print("OK")
}
```

Conditions **must evaluate to `bool`**.

### `while`

```c
while entity_is_valid(enemy) {
    # ...
    wait(0.0)      # yield 1 frame — required in continuous loops!
}
```

### `for`

The three clauses are separated by **commas**:

```c
for int i = 0, i < 10, i++ {
    print(i)
}

# Compound step also works (i += 1, i += 2, i--, etc.)
for int i = 0, i < 10, i += 2 {
    print(i)
}
```

The initializer may be a typed variable declaration or an expression. The loop variable is scoped to the `for` loop.

### `break` and `continue`

```c
for int i = 0, i < 4, i += 1 {
    if i == 1 { continue }
    if i == 3 { break }
}
```

In `for`, `continue` jumps to the increment clause. Using `break`/`continue` outside a loop is a compile error.

### Infinite-Loop Protection

Each script has a **per-frame budget of 10,000 instructions** (`SI_MAX_INSTRUCTIONS_PER_FRAME`, without calling `wait`). Exceeding it cleanly stops that script with a runtime error so a runaway loop can never freeze the game.

> **Troubleshooting symptom:** If models, sprites, and `draw_text` HUD elements suddenly disappear after running for a while — while the window and C engine FPS counter stay responsive — check whether a `while`/`for` loop inside your frame is growing unbounded over time and tripping the 10,000-instruction budget.

#### Best Practice: Use `O(1)` Incremental Frame Counters

Avoid converting an ever-growing `float` timer to an `int` frame index with a `while` loop (e.g., after ~30 seconds at 30 FPS, `timer = 900.0` runs 900 iterations per frame and exceeds 10,000 bytecode instructions):

```simple
# BAD: O(N) per frame — grows with elapsed time and aborts the script after ~30s!
self.anim_time += dt * 30.0
int frame = 0
float f = self.anim_time
while f >= 1.0 {
    f -= 1.0
    frame++
}

# GOOD: O(1) per frame — runs 0 or 1 iteration per frame, safe for hours!
self.anim_time += dt * 30.0
while self.anim_time >= 1.0 {
    self.anim_time -= 1.0
    self.current_frame++
    if self.current_frame >= max_frames {
        self.current_frame = 0
    }
}
```

---

## 7. Functions (`fn`)

```c
fn factorial(int n) {
    if n <= 1 {
        return 1
    }
    return n * factorial(n - 1)
}

fn apply_damage(Soldier s, float dmg) {
    s.hp -= dmg
    wait(0.05)               # wait() works inside nested functions!
}

int f5 = factorial(5)        # 120
```

Rules:

- Declared at **top level** before being called. Recursion is supported.
- Parameters: any built-in type or **struct** (arrays cannot be passed as parameters).
- Return type is **inferred from the first `return expr`** (or `void` if omitted).
- **Top-level globals** declared *before* a function can be read and mutated inside it in `O(1)`:

  ```c
  str last_event = "none"
  fn on_alert(str s) { last_event = s }
  ```
- Arity is checked at compile time.
- Max call depth: **64 frames** (`Call stack overflow` if exceeded).

### Importing Modules (`use`)

All 94 built-in Runtime API functions are available automatically without any import. When you want to **reuse custom `struct`s and `fn` functions** across multiple `.si` files, use the top-level `use` statement (resolved entirely at compile time with zero runtime overhead and automatically bundled by `simple build`):

```c
# Import everything (structs, fn functions, and top-level declarations)
use "combate_lib.si"

# Import only struct definitions from a module
use structs from "combate_lib.si"

# Import only fn functions from a module
use fns from "combate_lib.si"

# Import specific named symbols (structs and/or fn functions)
use Soldado, aplicar_dano from "combate_lib.si"
```

Rules for `use`:
- Relative paths resolve against the directory of the current `.si` file first (falling back to the current working directory).
- Repeated or circular imports are automatically deduplicated (max nesting depth: 16).
- Must be declared at the top level of the script.

---

## 8. Coroutines: `wait()`

```c
wait(1.5)    # pause THIS script for 1.5 game seconds
wait(0.0)    # yield control for exactly 1 frame
```

- Preserves `IP`, `SP`, call stack, and remaining timer, returning control immediately to the C game loop.
- Accepts `int` or `float` (negative values behave as `0.0`).
- Respects `time_scale(...)`: `0.0` pauses all `wait` timers, `0.5` runs in slow motion.
- Each script runs as an independent cooperative coroutine.

---

## 9. Standard Library — All 94 Built-in Functions

All **94 built-in functions** have arity and argument types **validated at compile time** and `O(1)` function-pointer dispatch in the VM. Angles for `quat_euler`, `quat_to_euler`, `transform_rotate`, and `camera_set_fov` are in **degrees**; `math_sin`, `math_cos`, and `math_atan2` use **radians**. Entity forward is **+Z** and up is **+Y**.

### Core (2)

| Function | Returns | Description |
|---|---|---|
| `print(...)` | `void` | Prints any number of values separated by spaces to stdout |
| `wait(float seconds)` | `void` | Pauses the coroutine for `seconds` (`0.0` = yield 1 frame) |

### A. Vectors, Quaternions, and Colors (25)

| Function | Returns | Description |
|---|---|---|
| `vec2(float x, float y)` | `vec2` | Constructs a 2D vector |
| `vec2_add(vec2 a, vec2 b)` | `vec2` | Adds `a + b` |
| `vec2_sub(vec2 a, vec2 b)` | `vec2` | Subtracts `a - b` |
| `vec2_scale(vec2 v, float s)` | `vec2` | Scales `v` by `s` |
| `vec2_length(vec2 v)` | `float` | Magnitude of 2D vector |
| `vec2_normalize(vec2 v)` | `vec2` | Unit vector in same direction (zero vector if null) |
| `vec2_distance(vec2 a, vec2 b)` | `float` | Euclidean distance between `a` and `b` |
| `vec2_dot(vec2 a, vec2 b)` | `float` | Dot product of `a` and `b` |
| `vec3(float x, float y, float z)` | `vec3` | Constructs a 3D vector |
| `vec3_add(vec3 a, vec3 b)` | `vec3` | Adds `a + b` |
| `vec3_sub(vec3 a, vec3 b)` | `vec3` | Subtracts `a - b` |
| `vec3_scale(vec3 v, float s)` | `vec3` | Scales `v` by `s` |
| `vec3_length(vec3 v)` | `float` | Magnitude of 3D vector |
| `vec3_normalize(vec3 v)` | `vec3` | Unit vector in same direction (zero vector if null) |
| `vec3_distance(vec3 a, vec3 b)` | `float` | 3D Euclidean distance between `a` and `b` |
| `vec3_dot(vec3 a, vec3 b)` | `float` | Dot product of `a` and `b` |
| `vec3_cross(vec3 a, vec3 b)` | `vec3` | Cross product of `a` and `b` |
| `vec3_lerp(vec3 a, vec3 b, float t)` | `vec3` | Linear interpolation between `a` and `b` by `t` |
| `quat(float x, float y, float z, float w)` | `quat` | Constructs a quaternion directly |
| `quat_euler(float pitch, float yaw, float roll)` | `quat` | Creates a quaternion from Euler angles in degrees |
| `quat_to_euler(quat q)` | `vec3` | Converts a quaternion to Euler `(pitch, yaw, roll)` in degrees |
| `quat_slerp(quat a, quat b, float t)` | `quat` | Spherical linear interpolation between rotations `a` and `b` |
| `quat_look_rotation(vec3 forward, vec3 up)` | `quat` | Computes rotation orienting `+Z` along `forward` with `up` |
| `color(float r, float g, float b, float a)` | `color` | Constructs a normalized RGBA color (`0.0`–`1.0`) |
| `color_lerp(color a, color b, float t)` | `color` | Linear interpolation between colors `a` and `b` |

> `+` and `-` also work directly on `vec2` and `vec3` operands.

### B. Math Utilities (10)

| Function | Returns | Description |
|---|---|---|
| `math_clamp(float val, float min, float max)` | `float` | Clamps `val` to `[min, max]` |
| `math_lerp(float a, float b, float t)` | `float` | Linear interpolation `a + (b - a) * t` |
| `math_sin(float rad)` | `float` | Sine of `rad` (radians) |
| `math_cos(float rad)` | `float` | Cosine of `rad` (radians) |
| `math_atan2(float y, float x)` | `float` | Arc tangent of `y / x` in radians (`[-π, π]`) |
| `math_abs(float val)` | `float` | Absolute value of `val` |
| `math_sqrt(float val)` | `float` | Square root (`0.0` if `val <= 0`) |
| `math_min(float a, float b)` | `float` | Minimum of `a` and `b` |
| `math_max(float a, float b)` | `float` | Maximum of `a` and `b` |
| `math_random_range(float min, float max)` | `float` | Pseudo-random float in `[min, max)` (deterministic xorshift32) |

### C. Time (3)

| Function | Returns | Description |
|---|---|---|
| `time_delta()` | `float` | Frame delta time in seconds (scaled by `time_scale`) |
| `time_elapsed()` | `float` | Total elapsed game time in seconds |
| `time_scale(float scale)` | `void` | Sets global time scale (`1.0` normal, `0.5` slow-mo, `0.0` paused) |

### D. Entities & Lifecycle (8)

| Function | Returns | Description |
|---|---|---|
| `entity_spawn(str prefab, vec3 pos, quat rot)` | `entity` | Spawns an entity (name & tag = `prefab`); returns null handle if pool (256) is full |
| `entity_destroy(entity target, float delay)` | `void` | Destroys entity after `delay` seconds (`0.0` = immediate) |
| `entity_find(str name)` | `entity` | Finds first **active** entity with matching name (or null handle) |
| `entity_is_valid(entity target)` | `bool` | Returns `true` if the generational handle is still alive |
| `entity_set_active(entity target, bool state)` | `void` | Enables or disables an entity |
| `entity_set_color(entity target, color col)` | `void` | Sets entity tint color (rendered by `motor_si`) |
| `entity_get_tag(entity target)` | `str` | Returns entity tag (`""` if invalid) |
| `entity_has_tag(entity target, str tag)` | `bool` | Returns `true` if entity matches `tag` |

> Operations on invalid handles **never crash**: they safely return neutral values (`vec3(0,0,0)`, `""`, `false`).

### E. Spatial Transform & Hierarchy (12)

| Function | Returns | Description |
|---|---|---|
| `transform_get_pos(entity target)` | `vec3` | Gets entity position |
| `transform_set_pos(entity target, vec3 pos)` | `void` | Sets entity position |
| `transform_get_rot(entity target)` | `quat` | Gets entity rotation |
| `transform_set_rot(entity target, quat rot)` | `void` | Sets entity rotation (auto-normalized) |
| `transform_get_scale(entity target)` | `vec3` | Gets local scale |
| `transform_set_scale(entity target, vec3 scale)` | `void` | Sets local scale |
| `transform_translate(entity target, vec3 delta)` | `void` | Adds `delta` to current position |
| `transform_rotate(entity target, vec3 euler_deg)` | `void` | Applies incremental rotation in degrees `(pitch, yaw, roll)` |
| `transform_look_at(entity target, vec3 world_target)` | `void` | Orients `+Z` axis toward `world_target` |
| `transform_get_forward(entity target)` | `vec3` | Normalized local forward (`+Z`) vector |
| `transform_get_right(entity target)` | `vec3` | Normalized local right (`+X`) vector |
| `transform_set_parent(entity child, entity parent)` | `void` | Attaches `child` to `parent` in spatial hierarchy |

### F. Physics, Collision & Raycasting (7)

Dispatched through the pluggable `SiPhysicsBackend` (see §15). The built-in C backend provides linear kinematics and ray-vs-sphere intersection (ignoring any sphere containing the ray origin).

| Function | Returns | Description |
|---|---|---|
| `physics_add_force(entity target, vec3 force, int mode)` | `void` | Applies force (`mode = 0`: continuous × dt; `mode = 1`: instant impulse) |
| `physics_set_velocity(entity target, vec3 vel)` | `void` | Sets linear velocity |
| `physics_get_velocity(entity target)` | `vec3` | Gets current linear velocity |
| `physics_raycast(vec3 origin, vec3 dir, float max_dist)` | `bool` | Casts a ray and returns `true` on hit within `max_dist` |
| `physics_raycast_entity(vec3 origin, vec3 dir, float max_dist)` | `entity` | Returns handle of first hit entity (or null handle) |
| `physics_raycast_point(vec3 origin, vec3 dir, float max_dist)` | `vec3` | Returns exact 3D hit coordinates |
| `physics_overlap_sphere(vec3 center, float radius)` | `int` | Counts active entities intersecting the sphere |

### G. Input (6)

`key_code` uses Raylib key codes (e.g., `W` = `87`, `SPACE` = `32`). In headless `simple`, inputs return `false` / `0`.

| Function | Returns | Description |
|---|---|---|
| `input_key_down(int key_code)` | `bool` | `true` while key is held down |
| `input_key_pressed(int key_code)` | `bool` | `true` only on the frame the key was pressed |
| `input_key_released(int key_code)` | `bool` | `true` only on the frame the key was released |
| `input_get_axis(str axis_name)` | `float` | Returns `-1.0` to `1.0` for `"Horizontal"` or `"Vertical"` |
| `input_mouse_pos()` | `vec2` | Mouse cursor position in pixels |
| `input_mouse_button(int button)` | `bool` | `true` if mouse button is down (`0` left, `1` right, `2` middle) |

### H. Camera & Projection (5)

| Function | Returns | Description |
|---|---|---|
| `camera_set_pos(vec3 pos)` | `void` | Sets active camera position |
| `camera_set_target(vec3 target)` | `void` | Sets camera look-at target |
| `camera_set_fov(float fov)` | `void` | Sets field of view in degrees (clamped to `10.0`–`170.0`) |
| `camera_screen_to_world_ray(vec2 screen_pos)` | `vec3` | Converts 2D screen coordinates into a normalized 3D world ray |
| `camera_world_to_screen(vec3 world_pos)` | `vec2` | Projects 3D world position to 2D pixels (`(-1, -1)` if behind camera) |

### I. Audio (4)

| Function | Returns | Description |
|---|---|---|
| `audio_play_2d(str sound_id, float volume, float pitch)` | `void` | Plays a global 2D sound effect (UI / narration) |
| `audio_play_3d(str sound_id, vec3 pos, float volume)` | `void` | Plays a spatialized 3D sound at `pos` |
| `audio_play_music(str track_id, float volume, bool loop)` | `void` | Starts background music playback |
| `audio_stop_music()` | `void` | Stops the active music track |

> In the reference implementation these functions log calls to stdout (`[AUDIO 3D] ...`); hook them to your audio backend in `src/si_stdlib.c`.

### J. Scenes & Diagnostics (6)

| Function | Returns | Description |
|---|---|---|
| `scene_load(str scene_name)` | `void` | Loads / switches the active scene |
| `scene_get_current()` | `str` | Returns the active scene name |
| `debug_log(str msg)` | `void` | Prints `[LOG]` message to stdout |
| `debug_warn(str msg)` | `void` | Prints `[WARN]` message to stdout |
| `debug_error(str msg)` | `void` | Prints `[ERROR]` message to stderr |
| `debug_draw_line(vec3 start, vec3 end, color col, float duration)` | `void` | Draws a 3D debug line in `motor_si` (or logs in headless `simple`) |

### K. Script Control — Scheduler (3)

| Function | Returns | Description |
|---|---|---|
| `script_run(str filepath)` | `int` | Compiles (or reuses cache) and spawns a `.si`/`.sic` script in parallel; returns slot or `-1` |
| `script_stop(str tag)` | `void` | Stops all active scripts matching `tag` / filepath |
| `script_count()` | `int` | Returns the number of currently active scripts in `SiScheduler` |

### L. Event Bus (3)

| Function | Returns | Description |
|---|---|---|
| `event_on(str event_name, str fn_name)` | `bool` | Subscribes a local `fn` in this script to `event_name` |
| `event_off(str event_name)` | `void` | Unsubscribes this script from `event_name` |
| `event_emit(str event_name, [payload])` | `void` | Enqueues a global event with an optional payload of any type |

---

## 10. Event Bus

Decoupled communication between scripts (and between C engine code and scripts):

```c
str last_sector = "none"

fn on_alert(str sector) {
    last_sector = sector
    debug_log("Alert in: " + sector)
}

event_on("sector_alert", "on_alert")
event_emit("sector_alert", "North Sector")
wait(0.0)
```

Behavior:

- Events are **dispatched once per frame** before scripts step (`si_event_bus_dispatch`).
- Callbacks run inside the subscribing script's VM; if the `fn` has ≥ 1 parameter, the first receives the payload.
- Callbacks may call `wait()` and access top-level globals.
- Invoking a callback **wakes a waiting listener** (it resumes where it left off once the callback returns).
- Listeners belonging to finished scripts are cleaned up automatically.
- C code can emit events directly via `si_event_bus_emit(&bus, "name", payload, has_payload)`.

---

## 11. Multi-Script Execution (Scheduler)

`SiScheduler` runs up to **32 concurrent scripts**, each with an isolated `SiVM` and coroutine timer, backed by a **32-chunk bytecode cache** (each file is compiled/loaded once and shared across instances).

```c
int slot = script_run("examples/missao.si")
script_stop("examples/missao.si")
int active = script_count()
```

- `script_run` accepts both `.si` (compiles) and `.sic` (loads binary directly).
- A runtime error in one script stops only that script without affecting others.

---

## 12. Tools: CLI, Packager, AOT C11 Transpiler, Disassembler, and 3D Engine

### `simple` — compile, inspect, transpile, package, and run

```cmd
simple <file.si> [output.sic] [--disasm]
simple --emit-c <file.si> [-o output.c]
simple build <file.si> [-o output.exe] [--console] [--aot]
simple --disasm <file.sic>
```

- **`simple <file.si>`**: compiles `file.si` → `file.sic`, reloads it from disk, and runs a 60 FPS headless simulation (`dt = 0.016`) using the SIMD-accelerated VM.
- **`simple --emit-c <file.si> [-o output.c]`**: transpiles the `.si` script (including all resolved `use` imports, `struct`s, `fn`s, arrays, and `wait()` coroutines) into a standalone, zero-`malloc` **C11** source file using a `switch (ctx->state_pc)` stackless coroutine state machine and direct `goto` loops.
- **`simple build <file.si>`**: compiles and bundles the script into a **standalone double-click `.exe`**:
  - Default mode: bundles with `motor_si.exe` (3D Raylib window).
  - `--console`: bundles with `simple.exe` (console window that waits for `ENTER` before closing).
  - `--aot`: transpiles `.si` → C11 and compiles natively via `gcc -std=c11 -O3 -march=native` for near-native C/SIMD performance (inlining `vec3*`, `math_*`, `time_*`, and `wait()`).
- **`--disasm` / `-d`**: prints constants, natives, structs, functions, and human-readable bytecode.

Packaging & AOT examples (`simple build` / `--emit-c`):

```cmd
:: Generates missao.exe (opens the 3D Raylib window on double-click!)
simple build examples\missao.si

:: Generates teste.exe in console mode (waits for ENTER when double-clicked)
simple build examples\teste.si --console

:: Choose a custom output path:
simple build examples\missao.si -o my_game.exe

:: Paths with spaces — wrap each path in its own quotes (keep -o outside the quotes):
simple play "examples\The snake will smoke\main.si"
simple build "examples\The snake will smoke\main.si" -o "examples\The snake will smoke\The snake will smoke.exe"

:: Pack assets/ into a single assets.sipak archive next to the .exe (transparent VFS — no code changes needed):
simple build "examples\The snake will smoke\main.si" --pack "examples\The snake will smoke\assets" -o "examples\The snake will smoke\The snake will smoke.exe"

:: Transpile .si to pure C11 source code:
simple --emit-c benchmarks\particles.si -o particles.c

:: Compile .si ahead-of-time (AOT) into a native -O3 -march=native executable:
simple build --aot benchmarks\particles.si -o particles_aot.exe
```

### SIMD Acceleration (Phase 1)

`SiVec2`, `SiVec3`, `SiQuat`, and `SiColor` are 16-byte aligned (`alignas(16)`) in `include/si_common.h`, enabling aligned 128-bit SIMD vector/quaternion/color math in both the bytecode VM and AOT-generated C11 code via `include/si_simd.h`:

- **x86 / x64**: `<immintrin.h>` (SSE / SSE2 / SSE4.1 `_mm_dp_ps`).
- **ARM64**: `<arm_neon.h>` (NEON).
- **Fallback**: portable pure C11 scalar implementation.

Benchmark script: [`benchmarks/particles.si`](../benchmarks/particles.si) (updates 64 `vec3` particle positions and velocities over 100 frames with `wait(0.0)` to compare VM+SIMD vs. AOT C11).

Sample disassembler output:

```text
0006 [L5  ] OP_GET_LOCAL         slot=0
0011 [L5  ] OP_LESS
0012 [L5  ] OP_JUMP_IF_FALSE     0012 -> 0058 (+43)
0027 [L7  ] OP_CALL_NATIVE       nat[0] 'print' (argc=1)
```

### `motor_si` — 3D Raylib Engine

```cmd
motor_si                       # runs the embedded patrol mission
motor_si examples\missao.si    # runs an external .si or .sic script
```

- `WASD`: moves the blue `"Player"` cube.
- `SPACE`: spawns a parallel drone script via `SiScheduler` (reusing cached bytecode).
- Renders entities (`entity_set_color`), yellow forward direction vectors, and `debug_draw_line` segments.

---

## 13. Error Messages

All errors report the **exact `.si` line number** and never cause a segmentation fault.

- **Compile errors**: `[Erro Linha N] em 'token': ...` (missing `}`, undeclared variable, type mismatch, wrong native argument type/arity, non-bool condition, invalid struct field, `break`/`continue` outside loop). No `.sic` is emitted if any error occurs.
- **Runtime errors**: `[Erro Runtime Linha N] ...` (frame instruction budget exceeded, array `Out of Bounds`, division by zero, stack/call-stack overflow, pool exhausted, unregistered native on load).

---

## 14. VM Limits

All structures are pre-allocated — nothing grows at runtime.

| Resource | Limit |
|---|---|
| Value stack | 512 |
| Call stack frames | 64 |
| Variables per function / root scope | 256 |
| `fn` functions per script | 64 |
| Distinct natives per script | 256 |
| Constants | 1,024 |
| Bytecode size | 65,536 bytes (jump offsets up to 65,535) |
| String literal arena | 64 KB |
| Arrays per script / max array length | 32 / 64 |
| Struct definitions / fields / instances | 32 / 16 / 64 |
| Temp string ring buffer (concat) | 32 × 256 chars |
| Arguments per call | 16 |
| Nested loops / `break`s per loop | 16 / 32 |
| Instructions per frame (without `wait`) | 10,000 |
| Concurrent scripts / bytecode cache | 32 / 32 |
| Entities / 3D debug lines | 256 / 256 |
| Event Bus listeners / queue | 64 / 64 |

---

## 15. Embedding Simple in C

### Architecture

```text
include/                         src/
  si_common.h     Value, OpCode    si_lexer.c            Lexer
  si_simd.h       128-bit SIMD     si_compiler.c         Parser + codegen + .sic + use
  si_lexer.h                       si_vm.c               Stack VM dispatch loop (SIMD)
  si_compiler.h                    si_stdlib.c           94 Natives + EngineContext
  si_vm.h                          si_physics_default.c  Default pure-C physics
  si_stdlib.h                      si_scheduler.c        Multi-script + cache
  si_physics.h    Physics vtable   si_events.c           Event Bus
  si_scheduler.h                   si_disasm.c           Bytecode disassembler
  si_events.h                      si_package.c          Standalone .exe packager
  si_disasm.h                      si_codegen_c.c        AOT C11 transpiler
  si_package.h                     main.c / motor_raylib.c  Executables
  si_codegen_c.h
```

### Minimal VM Integration

```c
#include "si_compiler.h"
#include "si_vm.h"
#include "si_stdlib.h"

static SiEngineContext engine;   // large static pools: keep in .bss, not on the C stack
static SiVM vm;

int main(void) {
    SiChunk chunk;
    if (!si_compile_file("script.si", &chunk)) return 1;

    si_engine_init(&engine);
    si_vm_init(&vm);                 // pre-registers print and wait
    vm.user_data = &engine;          // accessible to native functions
    si_stdlib_register_all(&vm);     // registers all Runtime API natives
    si_vm_load(&vm, &chunk);         // resolves native pointers in O(1)

    SiVMState st = SI_VM_READY;
    while (st != SI_VM_FINISHED && st != SI_VM_ERROR) {
        si_engine_update(&engine, 0.016f);
        st = si_vm_step(&vm, engine.delta_time);
    }
    si_chunk_free(&chunk);
}
```

### Registering Custom C Natives

```c
SiValue my_double(SiVM* vm, int argc, SiValue* argv) {
    (void)vm; (void)argc;
    return si_val_int(argv[0].as.i * 2);
}

si_register_native(&vm, "my_double", my_double);
```

### Pluggable Physics Backend

```c
SiPhysicsBackend jolt = {
    .user_data = my_jolt_world,
    .step = cb_step, .on_entity_spawn = cb_spawn, .on_entity_destroy = cb_destroy,
    .add_force = cb_force, .set_velocity = cb_setvel, .get_velocity = cb_getvel,
    .raycast = cb_raycast, .overlap_sphere = cb_overlap
};
si_engine_set_physics(&engine, jolt);   // JoltC / ODE / Box2D — .si scripts stay unchanged
```

---

## 16. Known Limitations and Caveats

- Explicit types and initializers are required for scalar variables (structs and arrays auto-initialize).
- No nested functions, closures, forward declarations, or overloading; functions only see globals declared *above* them.
- Arrays and structs are allocated from fixed per-script pools and are not freed until the script finishes.
- Arrays cannot be passed as function parameters or compared by value.
- No string indexing/slicing; concatenated strings live in a 32-slot temporary ring buffer.
- Conditions must be strictly `bool`.
- Continuous loops must call `wait(0.0)` to avoid exceeding the 10,000-instruction frame budget.
- Newlines terminate statements (`+`, `-`, `(`, `[`, `.` must stay on the same line).
- Audio and scene natives are console stubs in the reference runtime.
- `.sic` bytecode is versioned (currently v3); older binaries must be recompiled.

---

## 17. Quick Grammar Reference

```ebnf
program      = { declaration } ;
declaration  = struct_decl | fn_decl | var_decl | statement ;

struct_decl  = "struct" ID "{" { type ID [","|";"] } "}" ;
fn_decl      = "fn" ID "(" [ type ID { "," type ID } ] ")" block ;
var_decl     = type ID "=" expr
             | type ID "[" INT "]"            (* fixed array *)
             | STRUCT_ID ID ;                 (* struct instance *)

statement    = if | while | for | "break" | "continue"
             | "return" [ expr ] | block | expr ;
if           = "if" expr block [ "else" ( if | block ) ] ;
while        = "while" expr block ;
for          = "for" ( var_decl | expr ) "," expr "," expr block ;
block        = "{" { declaration } "}" ;

expr         = or ;
or           = and { ("or" | "||") and } ;
and          = equality { ("and" | "&&") equality } ;
equality     = comparison { ("==" | "!=") comparison } ;
comparison   = term { ("<" | "<=" | ">" | ">=") term } ;
term         = factor { ("+" | "-") factor } ;
factor       = unary { ("*" | "/") unary } ;
unary        = ("-" | "!" | "not") unary | postfix ;
postfix      = primary { "." ID | "[" expr "]" } ;
primary      = INT | FLOAT | STRING | "true" | "false" | "(" expr ")"
             | ID [ "(" [ expr { "," expr } ] ")" ]
               [ ("=" | "+=" | "-=" | "*=" | "/=") expr ] ;
type         = "int" | "float" | "bool" | "str" | "vec2" | "vec3" | "quat"
             | "color" | "entity" | "clip" | "scene" ;
```

---

### Complete Example

```c
struct Soldier {
    entity ent
    float hp
}

fn damage(Soldier s, float amount) {
    s.hp -= amount
    debug_log("HP: " + s.hp)
}

entity player = entity_find("Player")
Soldier s
s.ent = entity_spawn("Soldier", vec3(10.0, 0.0, 25.0), quat_euler(0.0, 180.0, 0.0))
s.hp = 100.0

while entity_is_valid(s.ent) {
    vec3 pp = transform_get_pos(player)
    vec3 sp = transform_get_pos(s.ent)

    if vec3_distance(pp, sp) < 15.0 {
        transform_look_at(s.ent, pp)
        if physics_raycast(sp, transform_get_forward(s.ent), 15.0) {
            debug_draw_line(sp, pp, color(1.0, 0.0, 0.0, 1.0), 0.2)
            audio_play_3d("shot.wav", sp, 0.8)
            damage(s, 10.0)
            wait(1.0)
        }
    }

    if s.hp <= 0.0 {
        entity_destroy(s.ent, 0.0)
    }
    wait(0.0)
}
```

---

## Unified Zero-Dependency Engine Architecture

Simple now ships as a **single unified executable (`simple.exe`)** — **100% Raylib-free** with zero external libraries required to build or run:

- **Modular self-contained `engine/`** connected to the VM via the `SiGfxBackend` vtable (`include/si_gfx_backend.h`), preserving **zero `malloc` in the game loop** and static generational-handle pools:
  - `engine/core/`: native Win32 window, OpenGL context, high-resolution timer (`QueryPerformanceCounter`), and embedded runner (`si_engine_run_window`).
  - `engine/input/`: keyboard, mouse, scroll wheel, and dynamic **XInput** gamepad support.
  - `engine/graphics/`: built-in OpenGL extension loader (`si_gl_loader.c` + `include/third_party/SDL_opengl_glext.h` via `wglGetProcAddress`), 3D perspective/lit renderer + HUD, and **GLSL Shaders** (`si_shader.c`, static 32-shader pool).
  - `engine/resources/`: `stb_image.h` (PNG/JPG/BMP/TGA → OpenGL textures) and `cgltf.h` (`.glb`/`.gltf` uploaded to **GPU VBOs/EBOs** + keyframe animations).
  - `engine/2d/` & `engine/3d/`: orthographic sprites, rectangles, circles, and indexed VBO 3D meshes.
  - `engine/audio/`: real 2D sound, 3D spatialized sound (distance attenuation + stereo pan), and music streaming via `miniaudio.h`.

### Unified `simple.exe` CLI

```bash
# Headless console mode (instant, no window opened)
simple examples\oop_demo.si
simple examples\gamemain_demo.si

# Interactive 2D/3D OpenGL + Audio + Shader window mode
simple play examples\missao.si
simple --window examples\missao.si

# Package standalone double-click executable (bundles simple.exe itself)
simple build examples\missao.si                 # launches in 2D/3D Window mode
simple build examples\teste.si --console        # launches in Console mode
simple build --aot benchmarks\particles.si      # native C11 AOT build (-O3 -march=native)
```

---

## New Built-in Natives (Engine, Shaders, Procedural Math & Components)

### Window & Extended Input
- `window_set_size(int w, int h)` / `window_set_title(str title)`
- `input_mouse_wheel() -> float`
- `input_gamepad_available(int pad) -> bool`
- `input_gamepad_button_pressed(int pad, int btn) -> bool`
- `input_gamepad_axis(int pad, int axis) -> float`

### Procedural Noise & Deterministic PRNG (`stb_perlin.h` + `rprand.h`)
- `math_random_seed(int seed)` — sets the deterministic Xoshiro128** seed used by `math_random_range`.
- `math_perlin(float x, float y, float z) -> float` — 3D Perlin noise for procedural terrain and effects.

### Images, Textures, 2D & 3D Models (Generational Handles)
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

### GLSL Shaders
- `shader_load(str vert_path, str frag_path) -> int` *(passing `""` for `vert_path` uses the built-in default vertex shader)*
- `shader_unload(int handle)`
- `shader_begin(int handle)` / `shader_end()`
- `shader_set_float(int handle, str uniform, float val)`
- `shader_set_vec3(int handle, str uniform, vec3 val)`

### Entity Components & Tag Queries
- `entity_find_with_tag(str tag) -> entity`
- `entity_count_with_tag(str tag) -> int`
- `entity_add_component(entity target, str comp_name) -> int`
- `entity_get_component(entity target, str comp_name) -> int`

---

## Object-Oriented Programming (Level-3 OOP — `.sic` v4)

Simple supports **full zero-`malloc` OOP with O(1) polymorphic dispatch** via a static vtable (`OP_CALL_VIRTUAL`):

- `class Name { ... }` and `abstract class Base { ... }` (abstract classes **cannot be instantiated directly** — enforced at compile time).
- **Single inheritance**: `class Boss : Entidade { ... }` (parent fields keep identical O(1) memory offsets; methods and vtable entries are inherited automatically).
- **Constructors & `self`**: `fn init(...)` runs automatically on `Boss("Dragon", 500.0, 20.0)`; `self` is implicitly bound in slot 0 of every method.
- **Polymorphic `override`**: `override fn speak()` updates the static vtable slot. Base-typed variables and arrays (`Entidade group[2]`) dispatch to the concrete subclass method in O(1), including cooperative `wait()` inside methods!

See [`examples/oop_demo.si`](../examples/oop_demo.si) for a full working example.

---

## `GameMain` Base Class (`stdlib/game_main.si`)

For Unity-style MonoBehaviour/GameObject gameplay architecture, import [`stdlib/game_main.si`](../stdlib/game_main.si):

```simple
use "../stdlib/game_main.si"

class Player : GameMain {
    override fn awake() { self.add_component("RigidBody") }
    override fn start() { print("Started!") }
    override fn update() { /* per-frame gameplay logic */ }
}
```

`GameMain` is declared as an `abstract class` (always inherited, never instantiated directly) and provides:
- **Lifecycle callbacks:** `awake()`, `on_enable()`, `on_disable()`, `start()`, `update()`, `fixed_update()`, `late_update()`, `on_destroy()`.
- **Object, components & scene queries:** `set_active(bool)`, `get_component(str)`, `add_component(str)`, `compare_tag(str)`, `find(str)`, `find_with_tag(str)`, `find_game_objects_with_tag(str)`, `create_primitive(str, vec3)`.
- **3D & 2D Collision / Trigger hooks:** `on_collision_enter/stay/exit` (+ `_2d`) and `on_trigger_enter/stay/exit` (+ `_2d`).
- **Coroutines, delayed invokes & prefabs:** `start_coroutine(str)`, `stop_coroutine(str)`, `invoke(str, float)`, `invoke_repeating(str, float, float, int)`, `instantiate(str, vec3, quat)`, `destroy(entity, float)`.
- **Lifecycle driver:** `gamemain_run(GameMain obj, int max_frames)` (see [`examples/gamemain_demo.si`](../examples/gamemain_demo.si)).

---

## Advanced 2D/3D Engine Subsystems (Pure C23 — 205 Built-in Natives)

The embedded engine inside `simple.exe` (compiled under strict **C23** `-std=c23 -Wall -Wextra -Wpedantic -Werror -O3 -march=x86-64 -static`, **zero external dependencies**) includes:

### 1. Single-File VFS Asset Packaging (`assets.sipak`)
Run `simple build game.si --pack assets/ -o game.exe` to bundle all textures, audio, JSON, `.glb`, and `.obj`/`.mtl` assets into one `assets.sipak` archive next to the executable, mounted transparently in RAM.

### 2. 2D & 3D Graphics Pipeline
- **2D Sprite Batching:** static 16,384-command queue batched into 2,048-quad dynamic VBO/EBO draw calls (`glDrawElements`).
- **GLSL GPU Skinning:** skeletal bone deformation directly in the Vertex Shader (with automatic CPU fallback on legacy OpenGL drivers).
- **3D Frustum Culling (`O(1)`):** automatically discards off-screen 3D models using precomputed local bounding spheres.
- **Dynamic Shadow Mapping (`2048×2048` PCF 3×3):** real-time directional shadows + exponential atmospheric fog (`fog_set`).
- **`.glb`/`.gltf` & `.obj`/`.mtl` Models:** up to **256 submeshes** per model, full glTF node-hierarchy world transforms (`cgltf_node_transform_world`), and a pure-C23 Wavefront **`.obj` + `.mtl`** loader via `model_load_obj(obj_path, mtl_path)` (also auto-detected by `model_load("file.obj")`).
- **3D Walkable Ground Raycast (`model_ground_height`):** precomputed `64×64` spatial triangle grid for `O(1)` height sampling on roads, sidewalks, ramps, and bridges.

### 3. Native C23 Composition: `ActorController` (`actor_*`) & `Animator` (`animator_*`)
Instead of repeating gravity, sliding, and frame-counting boilerplate in `.si` scripts, Simple provides two zero-`malloc` 64-slot static pools attached directly to `entity` handles:
- **`ActorController` (`actor_attach`, `actor_set_ground`, `actor_move`, `actor_jump`, `actor_is_grounded`, `actor_set_gravity`, `actor_get_velocity`, `actor_detach`):** solid capsule slide against entities, automatic sidewalk/ramp step-up, gravity, and ledge falling.
- **`Animator` (`animator_attach`, `animator_add_state`, `animator_play`, `animator_set_speed`, `animator_get_state`, `animator_detach`):** named skeletal state machine automatically ticked by the engine each frame with smooth **quaternion SLERP bone crossfading**.

### 4. 3D Physics (`O(1)` Spatial Hash Grid + Optional JoltC)
- Pure-C23 default backend with a **3D Spatial Hash Grid** (`256` buckets, `O(1)`, zero `malloc`), `physics_set_radius`, `physics_set_gravity`, `physics_get_gravity`, and `physics_set_use_gravity`.
- Optional local **JoltC** backend in `vendor/joltc/` enabled via `make USE_JOLT=1`.

See full Unity-style examples for all **205 built-in functions** in [`docs/API_REFERENCE.md`](API_REFERENCE.md).

---

*Simple v0.4 — compiler, VM, AOT C23 & zero-dependency 2D/3D engine in `src/` and `engine/`, standard library in `stdlib/`, examples in `examples/`.*
