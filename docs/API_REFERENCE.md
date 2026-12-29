# Simple (`.si`) Scripting API Reference

Complete Unity-style reference for all **205 built-in native functions** in the Simple programming language (94 core runtime & game API functions + 58 native engine, 2D/3D graphics, skeletal animation, collision, lighting, shader, audio, and component functions + 18 Game Feel math, FPS cursor, and application lifecycle functions + 10 PlayerPrefs-style local persistence functions + 3 3D debug gizmos + 22 3D world/physics/JSON/ActorController/Animator/OBJ functions).

> **Runtime Guarantees:** All built-in functions have arity and argument types validated at compile time and execute via `O(1)` function-pointer dispatch in the VM with **zero heap allocation (`malloc`)** inside the game loop.
>
> **Conventions:**
> - Angles for `quat_euler`, `quat_to_euler`, `transform_rotate`, and `camera_set_fov` are in **degrees**.
> - Angles for `math_sin`, `math_cos`, and `math_atan2` are in **radians**.
> - Entity local **forward** is `+Z` and **up** is `+Y`.
> - Color channels (`r`, `g`, `b`, `a`) are normalized floats in `[0.0, 1.0]`.

---

## Table of Contents

1. [Core Runtime](#1-core-runtime)
2. [2D Vectors (`vec2`)](#2-2d-vectors-vec2)
3. [3D Vectors (`vec3`)](#3-3d-vectors-vec3)
4. [Quaternions (`quat`)](#4-quaternions-quat)
5. [Colors (`color`)](#5-colors-color)
6. [Math Utilities (`math_*`)](#6-math-utilities-math_)
7. [Time Control (`time_*`)](#7-time-control-time_)
8. [Entities & Lifecycle (`entity_*`)](#8-entities--lifecycle-entity_)
9. [Spatial Transform & Hierarchy (`transform_*`)](#9-spatial-transform--hierarchy-transform_)
10. [Physics, Collision & Raycasting (`physics_*`)](#10-physics-collision--raycasting-physics_)
11. [Input (`input_*`)](#11-input-input_)
12. [Camera & Projection (`camera_*`)](#12-camera--projection-camera_)
13. [Audio (`audio_*`)](#13-audio-audio_)
14. [Scenes & Diagnostics (`scene_*` / `debug_*`)](#14-scenes--diagnostics-scene_--debug_)
15. [Cooperative Scripts (`script_*`)](#15-cooperative-scripts-script_)
16. [Event Bus (`event_*`)](#16-event-bus-event_)
17. [Window, 2D, 3D Models, Animations & GLSL Shaders](#17-window-2d-3d-models-animations--glsl-shaders)
18. [2D Camera, Collisions, 3D Lighting, Character Physics & Music Controls](#18-2d-camera-collisions-3d-lighting-character-physics--music-controls)
19. [Game Feel Math, FPS Cursor & Application Lifecycle](#19-game-feel-math-fps-cursor--application-lifecycle)
20. [Simple Persistence (`prefs_*`)](#20-simple-persistence-prefs_)
21. [3D Models (`.obj`/`.mtl`), Ground Raycast, Fog, Gravity & JSON](#21-3d-models-objmtl-ground-raycast-fog-gravity--json)
22. [ActorController (`actor_*`)](#22-actorcontroller-actor_)
23. [Animator (`animator_*` — SLERP Crossfade)](#23-animator-animator_--slerp-crossfade)
24. [Standard Library OOP Classes (`stdlib/`)](#24-standard-library-oop-classes-stdlib)
25. [3D Scene Editor (`simple edit3d`)](#25-3d-scene-editor-simple-edit3d)

---

## 1. Core Runtime

### `print`

**Declaration**
```simple
void print(any ...args)
```

**Description**
Writes one or more values of any type to standard output separated by spaces, followed by a newline.

**Example**
```simple
int score = 150
float hp = 85.5
print("Score:", score, "| HP:", hp)
```

---

### `wait`

**Declaration**
```simple
void wait(float seconds)
```

**Parameters**
- `seconds`: Duration in seconds to pause the current script coroutine. Pass `0.0` to yield until the next frame.

**Description**
Suspends the current script cooperatively without blocking the host engine or other scripts. Saves the VM Instruction Pointer, Stack Pointer, and remaining timer, resuming on the exact next instruction once the time elapses. Affected by `time_scale`.

**Example**
```simple
print("Countdown starting...")
wait(1.0)
print("1 second elapsed!")

# Yield for a single frame inside a game loop
while true {
    wait(0.0)
}
```

---

## 2. 2D Vectors (`vec2`)

### `vec2`

**Declaration**
```simple
vec2 vec2(float x, float y)
```

**Returns**
`vec2` — A 2D vector with components `(x, y)`.

**Description**
Constructs an inline 2D vector (zero heap allocation). Components can be read or written via `.x` and `.y`.

**Example**
```simple
vec2 velocity = vec2(3.0, -1.5)
print(velocity.x, velocity.y)
```

---

### `vec2_add`

**Declaration**
```simple
vec2 vec2_add(vec2 a, vec2 b)
```

**Returns**
`vec2` — Component-wise sum `a + b`.

**Description**
Adds two 2D vectors. Equivalent to using the `+` operator on `vec2` values.

**Example**
```simple
vec2 pos = vec2(10.0, 20.0)
vec2 step = vec2(2.0, -5.0)
vec2 next_pos = vec2_add(pos, step)
print(next_pos.x, next_pos.y)
```

---

### `vec2_sub`

**Declaration**
```simple
vec2 vec2_sub(vec2 a, vec2 b)
```

**Returns**
`vec2` — Component-wise difference `a - b`.

**Description**
Subtracts vector `b` from vector `a`. Commonly used to compute a direction vector from `b` to `a`.

**Example**
```simple
vec2 target = vec2(100.0, 50.0)
vec2 origin = vec2(40.0, 20.0)
vec2 delta = vec2_sub(target, origin)
print(delta.x, delta.y)
```

---

### `vec2_scale`

**Declaration**
```simple
vec2 vec2_scale(vec2 v, float s)
```

**Returns**
`vec2` — Vector `v` multiplied by scalar `s`.

**Description**
Scales both components of a 2D vector by `s`.

**Example**
```simple
vec2 dir = vec2(1.0, 0.0)
vec2 move = vec2_scale(dir, 5.0 * time_delta())
print(move.x, move.y)
```

---

### `vec2_length`

**Declaration**
```simple
float vec2_length(vec2 v)
```

**Returns**
`float` — Euclidean magnitude of `v`.

**Description**
Returns the length (`sqrt(x*x + y*y)`) of a 2D vector.

**Example**
```simple
vec2 v = vec2(3.0, 4.0)
float len = vec2_length(v)
print("Length:", len) # 5.0
```

---

### `vec2_normalize`

**Declaration**
```simple
vec2 vec2_normalize(vec2 v)
```

**Returns**
`vec2` — Unit-length vector in the same direction as `v`, or `vec2(0.0, 0.0)` if length is zero.

**Description**
Normalizes a 2D vector to length `1.0`. Useful for diagonal movement normalization.

**Example**
```simple
vec2 input = vec2(1.0, 1.0)
vec2 dir = vec2_normalize(input)
print(dir.x, dir.y) # ~0.707, ~0.707
```

---

### `vec2_distance`

**Declaration**
```simple
float vec2_distance(vec2 a, vec2 b)
```

**Returns**
`float` — Euclidean distance between points `a` and `b`.

**Description**
Computes `vec2_length(vec2_sub(a, b))`.

**Example**
```simple
vec2 a = vec2(0.0, 0.0)
vec2 b = vec2(6.0, 8.0)
print("Distance:", vec2_distance(a, b)) # 10.0
```

---

### `vec2_dot`

**Declaration**
```simple
float vec2_dot(vec2 a, vec2 b)
```

**Returns**
`float` — Dot product `a.x * b.x + a.y * b.y`.

**Description**
Computes the scalar dot product of two 2D vectors. For unit vectors, returns `cos(angle)`.

**Example**
```simple
vec2 forward = vec2(1.0, 0.0)
vec2 to_enemy = vec2_normalize(vec2(1.0, 1.0))
float alignment = vec2_dot(forward, to_enemy)
print("Alignment:", alignment)
```

---

## 3. 3D Vectors (`vec3`)

### `vec3`

**Declaration**
```simple
vec3 vec3(float x, float y, float z)
```

**Returns**
`vec3` — A 16-byte SIMD-aligned 3D vector.

**Description**
Constructs an inline 3D vector (zero heap allocation). Components can be accessed via `.x`, `.y`, and `.z`.

**Example**
```simple
vec3 spawn_pos = vec3(10.0, 1.5, -4.0)
print(spawn_pos.x, spawn_pos.y, spawn_pos.z)
```

---

### `vec3_add`

**Declaration**
```simple
vec3 vec3_add(vec3 a, vec3 b)
```

**Returns**
`vec3` — Component-wise sum `a + b` (SIMD-accelerated).

**Description**
Adds two 3D vectors using 128-bit SIMD registers on x86/ARM64.

**Example**
```simple
vec3 pos = vec3(1.0, 2.0, 3.0)
vec3 offset = vec3(0.0, 5.0, 0.0)
vec3 above = vec3_add(pos, offset)
print(above.y) # 7.0
```

---

### `vec3_sub`

**Declaration**
```simple
vec3 vec3_sub(vec3 a, vec3 b)
```

**Returns**
`vec3` — Component-wise difference `a - b` (SIMD-accelerated).

**Description**
Subtracts vector `b` from vector `a`.

**Example**
```simple
vec3 p1 = vec3(10.0, 0.0, 5.0)
vec3 p2 = vec3(4.0, 0.0, 1.0)
vec3 diff = vec3_sub(p1, p2)
print(diff.x, diff.z)
```

---

### `vec3_scale`

**Declaration**
```simple
vec3 vec3_scale(vec3 v, float s)
```

**Returns**
`vec3` — Vector `v` scaled by `s` (SIMD-accelerated).

**Description**
Multiplies all three components of `v` by scalar `s`.

**Example**
```simple
vec3 forward = vec3(0.0, 0.0, 1.0)
vec3 velocity = vec3_scale(forward, 12.0)
print(velocity.z) # 12.0
```

---

### `vec3_length`

**Declaration**
```simple
float vec3_length(vec3 v)
```

**Returns**
`float` — Euclidean magnitude of `v`.

**Description**
Returns the 3D vector length.

**Example**
```simple
vec3 vel = vec3(3.0, 4.0, 0.0)
float speed = vec3_length(vel)
print("Speed:", speed) # 5.0
```

---

### `vec3_normalize`

**Declaration**
```simple
vec3 vec3_normalize(vec3 v)
```

**Returns**
`vec3` — Unit-length 3D direction vector.

**Description**
Normalizes `v` to length `1.0`. Safely returns `vec3(0.0, 0.0, 0.0)` for zero vectors.

**Example**
```simple
vec3 aim = vec3_normalize(vec3(2.0, 1.0, 2.0))
print(vec3_length(aim)) # 1.0
```

---

### `vec3_distance`

**Declaration**
```simple
float vec3_distance(vec3 a, vec3 b)
```

**Returns**
`float` — Distance between 3D world positions `a` and `b`.

**Description**
Calculates the straight-line distance between two 3D points.

**Example**
```simple
vec3 player_pos = vec3(0.0, 0.0, 0.0)
vec3 enemy_pos = vec3(0.0, 0.0, 12.0)
if vec3_distance(player_pos, enemy_pos) < 15.0 {
    print("Enemy in range!")
}
```

---

### `vec3_dot`

**Declaration**
```simple
float vec3_dot(vec3 a, vec3 b)
```

**Returns**
`float` — Dot product of `a` and `b` (SIMD-accelerated).

**Description**
Computes the 3D scalar dot product. Positive when pointing in the same hemisphere, `0.0` when perpendicular, negative when opposite.

**Example**
```simple
vec3 fwd = vec3(0.0, 0.0, 1.0)
vec3 to_target = vec3_normalize(vec3(0.0, 0.0, -5.0))
if vec3_dot(fwd, to_target) < 0.0 {
    print("Target is behind!")
}
```

---

### `vec3_cross`

**Declaration**
```simple
vec3 vec3_cross(vec3 a, vec3 b)
```

**Returns**
`vec3` — Cross product perpendicular to both `a` and `b` (SIMD-accelerated).

**Description**
Computes the 3D cross product. Useful for surface normals and orthogonal basis vectors.

**Example**
```simple
vec3 up = vec3(0.0, 1.0, 0.0)
vec3 forward = vec3(0.0, 0.0, 1.0)
vec3 right = vec3_cross(up, forward)
print(right.x, right.y, right.z) # 1.0, 0.0, 0.0
```

---

### `vec3_lerp`

**Declaration**
```simple
vec3 vec3_lerp(vec3 a, vec3 b, float t)
```

**Returns**
`vec3` — Linearly interpolated vector `a + (b - a) * t` (SIMD-accelerated).

**Description**
Smoothly blends between two 3D vectors using interpolation factor `t` (typically `[0.0, 1.0]`).

**Example**
```simple
vec3 start = vec3(0.0, 0.0, 0.0)
vec3 goal = vec3(10.0, 4.0, 0.0)
vec3 mid = vec3_lerp(start, goal, 0.5)
print(mid.x, mid.y, mid.z) # 5.0, 2.0, 0.0
```

---

## 4. Quaternions (`quat`)

### `quat`

**Declaration**
```simple
quat quat(float x, float y, float z, float w)
```

**Returns**
`quat` — A 3D rotation quaternion.

**Description**
Constructs a quaternion directly from raw `(x, y, z, w)` components. Identity rotation is `quat(0.0, 0.0, 0.0, 1.0)`.

**Example**
```simple
quat identity = quat(0.0, 0.0, 0.0, 1.0)
print(identity.w) # 1.0
```

---

### `quat_euler`

**Declaration**
```simple
quat quat_euler(float pitch, float yaw, float roll)
```

**Parameters**
- `pitch`: Rotation around the X axis in **degrees**.
- `yaw`: Rotation around the Y axis in **degrees**.
- `roll`: Rotation around the Z axis in **degrees**.

**Returns**
`quat` — Unit quaternion representing the Euler rotation.

**Description**
Creates a gimbal-lock-free quaternion from Euler angles in degrees.

**Example**
```simple
quat facing_back = quat_euler(0.0, 180.0, 0.0)
entity guard = entity_spawn("Guard", vec3(5.0, 0.0, 5.0), facing_back)
```

---

### `quat_to_euler`

**Declaration**
```simple
vec3 quat_to_euler(quat q)
```

**Returns**
`vec3` — Euler angles `(pitch, yaw, roll)` in **degrees**.

**Description**
Converts a quaternion back into human-readable Euler angles in degrees.

**Example**
```simple
quat q = quat_euler(0.0, 90.0, 0.0)
vec3 angles = quat_to_euler(q)
print("Yaw degrees:", angles.y)
```

---

### `quat_slerp`

**Declaration**
```simple
quat quat_slerp(quat a, quat b, float t)
```

**Returns**
`quat` — Spherically interpolated rotation between `a` and `b`.

**Description**
Smoothly interpolates between two orientations along the shortest arc at constant angular velocity.

**Example**
```simple
quat rot_a = quat_euler(0.0, 0.0, 0.0)
quat rot_b = quat_euler(0.0, 90.0, 0.0)
quat smooth_rot = quat_slerp(rot_a, rot_b, 0.25)
```

---

### `quat_look_rotation`

**Declaration**
```simple
quat quat_look_rotation(vec3 forward, vec3 up)
```

**Parameters**
- `forward`: Desired forward direction (`+Z` axis).
- `up`: World up reference vector (typically `vec3(0.0, 1.0, 0.0)`).

**Returns**
`quat` — Rotation aligning `+Z` with `forward`.

**Description**
Builds an orientation quaternion that points an entity's forward axis (`+Z`) along `forward`.

**Example**
```simple
vec3 dir = vec3_normalize(vec3(1.0, 0.0, 1.0))
quat look = quat_look_rotation(dir, vec3(0.0, 1.0, 0.0))
```

---

## 5. Colors (`color`)

### `color`

**Declaration**
```simple
color color(float r, float g, float b, float a)
```

**Returns**
`color` — Normalized RGBA color (`0.0` to `1.0`).

**Description**
Constructs an inline 16-byte SIMD-aligned RGBA color. Channels are accessible via `.r`, `.g`, `.b`, and `.a`.

**Example**
```simple
color red = color(1.0, 0.1, 0.1, 1.0)
print(red.r, red.a)
```

---

### `color_lerp`

**Declaration**
```simple
color color_lerp(color a, color b, float t)
```

**Returns**
`color` — Blended RGBA color (SIMD-accelerated).

**Description**
Linearly interpolates each RGBA channel between colors `a` and `b`.

**Example**
```simple
color healthy = color(0.1, 0.9, 0.2, 1.0)
color critical = color(1.0, 0.1, 0.1, 1.0)
color hp_bar = color_lerp(critical, healthy, 0.5)
```

---

## 6. Math Utilities (`math_*`)

### `math_clamp`

**Declaration**
```simple
float math_clamp(float val, float min, float max)
```

**Returns**
`float` — `val` clamped to `[min, max]`.

**Description**
Restricts a numeric value so it never falls below `min` or exceeds `max`.

**Example**
```simple
float hp = math_clamp(125.0, 0.0, 100.0)
print(hp) # 100.0
```

---

### `math_lerp`

**Declaration**
```simple
float math_lerp(float a, float b, float t)
```

**Returns**
`float` — Linearly interpolated value `a + (b - a) * t`.

**Description**
Interpolates between two scalar values.

**Example**
```simple
float speed = math_lerp(0.0, 10.0, 0.3)
print(speed) # 3.0
```

---

### `math_sin`

**Declaration**
```simple
float math_sin(float rad)
```

**Parameters**
- `rad`: Angle in **radians**.

**Returns**
`float` — Sine of `rad`.

**Description**
Computes the trigonometric sine of an angle in radians.

**Example**
```simple
float bob_y = math_sin(time_elapsed() * 3.0) * 0.25
print(bob_y)
```

---

### `math_cos`

**Declaration**
```simple
float math_cos(float rad)
```

**Parameters**
- `rad`: Angle in **radians**.

**Returns**
`float` — Cosine of `rad`.

**Description**
Computes the trigonometric cosine of an angle in radians.

**Example**
```simple
float angle = time_elapsed()
vec3 orbit = vec3(math_cos(angle) * 5.0, 1.0, math_sin(angle) * 5.0)
```

---

### `math_atan2`

**Declaration**
```simple
float math_atan2(float y, float x)
```

**Returns**
`float` — Angle in **radians** in `[-pi, pi]`.

**Description**
Computes the two-argument arctangent of `y / x`, preserving quadrant information.

**Example**
```simple
float rad = math_atan2(1.0, 1.0)
print("Radians:", rad) # ~0.785398
```

---

### `math_abs`

**Declaration**
```simple
float math_abs(float val)
```

**Returns**
`float` — Non-negative absolute value of `val`.

**Description**
Returns `|val|`.

**Example**
```simple
float delta = math_abs(-42.5)
print(delta) # 42.5
```

---

### `math_sqrt`

**Declaration**
```simple
float math_sqrt(float val)
```

**Returns**
`float` — Square root of `val` (returns `0.0` for negative inputs).

**Description**
Safely computes the square root of a number.

**Example**
```simple
print(math_sqrt(81.0)) # 9.0
```

---

### `math_min`

**Declaration**
```simple
float math_min(float a, float b)
```

**Returns**
`float` — Smaller of `a` and `b`.

**Description**
Returns the minimum of two numbers.

**Example**
```simple
float dmg = math_min(50.0, 20.0)
print(dmg) # 20.0
```

---

### `math_max`

**Declaration**
```simple
float math_max(float a, float b)
```

**Returns**
`float` — Larger of `a` and `b`.

**Description**
Returns the maximum of two numbers.

**Example**
```simple
float dmg = math_max(5.0 - 20.0, 1.0)
print(dmg) # 1.0
```

---

### `math_random_range`

**Declaration**
```simple
float math_random_range(float min, float max)
```

**Returns**
`float` — Pseudo-random float in `[min, max)`.

**Description**
Generates a deterministic pseudo-random number using the built-in Xoshiro128** generator (`rprand.h`). Use `math_random_seed` for reproducible sequences.

**Example**
```simple
float x = math_random_range(-10.0, 10.0)
float z = math_random_range(-10.0, 10.0)
print("Random spawn:", x, z)
```

---

### `math_random_seed`

**Declaration**
```simple
void math_random_seed(int seed)
```

**Parameters**
- `seed`: Integer seed for the Xoshiro128** generator.

**Description**
Resets the deterministic PRNG state so subsequent `math_random_range` calls produce an identical sequence (ideal for procedural worlds and replays).

**Example**
```simple
math_random_seed(1337)
float first = math_random_range(0.0, 100.0)
print("Seeded roll:", first)
```

---

### `math_perlin`

**Declaration**
```simple
float math_perlin(float x, float y, float z)
```

**Returns**
`float` — Smooth 3D Perlin noise value in approximately `[-1.0, 1.0]`.

**Description**
Evaluates 3D Perlin gradient noise (`stb_perlin.h`). Ideal for procedural terrain heightmaps, clouds, and camera shake.

**Example**
```simple
float height = math_perlin(2.5, 0.0, 4.2) * 10.0
print("Terrain height:", height)
```

---

## 7. Time Control (`time_*`)

### `time_delta`

**Declaration**
```simple
float time_delta()
```

**Returns**
`float` — Scaled time in seconds since the previous frame.

**Description**
Returns the current frame delta time multiplied by the active `time_scale`. Always multiply movement speeds by `time_delta()` for frame-rate independence.

**Example**
```simple
float speed = 6.0
float move_dist = speed * time_delta()
```

---

### `time_elapsed`

**Declaration**
```simple
float time_elapsed()
```

**Returns**
`float` — Total scaled seconds elapsed since the engine started.

**Description**
Returns the accumulated simulation clock.

**Example**
```simple
print("Game running for:", time_elapsed(), "seconds")
```

---

### `time_scale`

**Declaration**
```simple
void time_scale(float scale)
```

**Parameters**
- `scale`: Time multiplier (`1.0` = normal speed, `0.5` = slow motion, `0.0` = paused).

**Description**
Scales `time_delta()`, `time_elapsed()`, and coroutine `wait()` timers globally.

**Example**
```simple
# Activate slow-motion bullet time for 0.5 scaled seconds
time_scale(0.25)
wait(0.5)
time_scale(1.0)
```

---

## 8. Entities & Lifecycle (`entity_*`)

### `entity_spawn`

**Declaration**
```simple
entity entity_spawn(str prefab_id, vec3 pos, quat rot)
```

**Parameters**
- `prefab_id`: Entity/prefab name identifier.
- `pos`: Initial world position.
- `rot`: Initial world rotation.

**Returns**
`entity` — Generational handle to the newly spawned entity (or null handle if the static pool is full).

**Description**
Allocates an entity slot from the pre-allocated static engine pool (zero `malloc`) and returns its generational handle.

**Example**
```simple
entity enemy = entity_spawn("Soldier", vec3(10.0, 0.5, 20.0), quat_euler(0.0, 180.0, 0.0))
print("Spawned valid?", entity_is_valid(enemy))
```

---

### `entity_destroy`

**Declaration**
```simple
void entity_destroy(entity target, float delay)
```

**Parameters**
- `target`: Entity handle to destroy.
- `delay`: Seconds to wait before removal (`0.0` removes immediately).

**Description**
Schedules safe destruction of an entity. Increments the slot's generation counter so stale handles immediately fail `entity_is_valid()`.

**Example**
```simple
entity projectile = entity_spawn("Bullet", vec3(0.0, 1.0, 0.0), quat(0.0, 0.0, 0.0, 1.0))
entity_destroy(projectile, 2.5) # Auto-destroy after 2.5 seconds
```

---

### `entity_find`

**Declaration**
```simple
entity entity_find(str name)
```

**Returns**
`entity` — Handle to the active entity with matching name, or an invalid handle if not found.

**Description**
Searches the active entity pool by name. Cache the returned handle once instead of calling every frame inside tight loops.

**Example**
```simple
entity player = entity_find("Player")
if entity_is_valid(player) {
    print("Found Player at:", transform_get_pos(player).z)
}
```

---

### `entity_is_valid`

**Declaration**
```simple
bool entity_is_valid(entity target)
```

**Returns**
`bool` — `true` if the generational handle points to a live entity.

**Description**
Validates both the slot index and generation counter of an entity handle. Safely detects destroyed entities without dangling pointers.

**Example**
```simple
entity boss = entity_spawn("Boss", vec3(0.0, 1.0, 10.0), quat(0.0, 0.0, 0.0, 1.0))
while entity_is_valid(boss) {
    wait(0.1)
    entity_destroy(boss, 0.0)
}
print("Boss defeated!")
```

---

### `entity_set_active`

**Declaration**
```simple
void entity_set_active(entity target, bool state)
```

**Parameters**
- `target`: Entity handle.
- `state`: `true` to enable, `false` to disable.

**Description**
Activates or deactivates an entity in the scene without destroying it.

**Example**
```simple
entity door = entity_spawn("Door", vec3(0.0, 1.0, 5.0), quat(0.0, 0.0, 0.0, 1.0))
entity_set_active(door, false) # Hide/disable door
```

---

### `entity_set_color`

**Declaration**
```simple
void entity_set_color(entity target, color col)
```

**Description**
Sets the RGBA tint color used when rendering the entity.

**Example**
```simple
entity guard = entity_spawn("Guard", vec3(4.0, 0.5, -4.0), quat(0.0, 0.0, 0.0, 1.0))
entity_set_color(guard, color(1.0, 0.2, 0.2, 1.0)) # Alert red
```

---

### `entity_get_tag`

**Declaration**
```simple
str entity_get_tag(entity target)
```

**Returns**
`str` — The entity's group tag string (e.g. `"jogador"`, `"enemy"`).

**Description**
Retrieves the tag assigned to an entity.

**Example**
```simple
entity player = entity_find("Player")
print("Tag:", entity_get_tag(player))
```

---

### `entity_has_tag`

**Declaration**
```simple
bool entity_has_tag(entity target, str tag)
```

**Returns**
`bool` — `true` if `target` is valid and has the specified tag.

**Description**
Checks whether an entity belongs to a given tag group.

**Example**
```simple
entity player = entity_find("Player")
if entity_has_tag(player, "jogador") {
    print("Confirmed player entity!")
}
```

---

### `entity_find_with_tag`

**Declaration**
```simple
entity entity_find_with_tag(str tag)
```

**Returns**
`entity` — First active entity matching `tag`, or null handle.

**Description**
Finds the first active entity in the scene with the given tag.

**Example**
```simple
entity hero = entity_find_with_tag("jogador")
print("Valid:", entity_is_valid(hero))
```

---

### `entity_count_with_tag`

**Declaration**
```simple
int entity_count_with_tag(str tag)
```

**Returns**
`int` — Number of active entities matching `tag`.

**Description**
Counts how many active entities currently share a given tag.

**Example**
```simple
int alive = entity_count_with_tag("jogador")
print("Active players:", alive)
```

---

### `entity_add_component`

**Declaration**
```simple
int entity_add_component(entity target, str comp_name)
```

**Returns**
`int` — 1-based component slot ID, or `0` if invalid or pool full (max 8 components per entity).

**Description**
Attaches a named component to an entity in its pre-allocated static component table (zero `malloc`). Idempotent if already attached.

**Example**
```simple
entity player = entity_find("Player")
int rb = entity_add_component(player, "RigidBody")
print("Attached RigidBody slot:", rb)
```

---

### `entity_get_component`

**Declaration**
```simple
int entity_get_component(entity target, str comp_name)
```

**Returns**
`int` — 1-based component slot ID if attached, or `0` if not present.

**Description**
Checks whether a named component is attached to `target`.

**Example**
```simple
entity player = entity_find("Player")
if entity_get_component(player, "RigidBody") > 0 {
    print("Player has a RigidBody!")
}
```

---

## 9. Spatial Transform & Hierarchy (`transform_*`)

### `transform_get_pos`

**Declaration**
```simple
vec3 transform_get_pos(entity target)
```

**Returns**
`vec3` — World-space position of `target` (accounting for parent hierarchy).

**Description**
Reads the current global 3D position of an entity.

**Example**
```simple
entity player = entity_find("Player")
vec3 p = transform_get_pos(player)
print(p.x, p.y, p.z)
```

---

### `transform_set_pos`

**Declaration**
```simple
void transform_set_pos(entity target, vec3 pos)
```

**Description**
Sets an entity's position directly.

**Example**
```simple
entity player = entity_find("Player")
transform_set_pos(player, vec3(0.0, 1.0, 0.0))
```

---

### `transform_get_rot`

**Declaration**
```simple
quat transform_get_rot(entity target)
```

**Returns**
`quat` — Current orientation quaternion of `target`.

**Description**
Reads an entity's rotation as a quaternion.

**Example**
```simple
entity player = entity_find("Player")
vec3 euler = quat_to_euler(transform_get_rot(player))
print("Yaw:", euler.y)
```

---

### `transform_set_rot`

**Declaration**
```simple
void transform_set_rot(entity target, quat rot)
```

**Description**
Sets an entity's orientation quaternion.

**Example**
```simple
entity player = entity_find("Player")
transform_set_rot(player, quat_euler(0.0, 90.0, 0.0))
```

---

### `transform_get_scale`

**Declaration**
```simple
vec3 transform_get_scale(entity target)
```

**Returns**
`vec3` — Local `(x, y, z)` scale of `target`.

**Description**
Reads the entity's local scale vector.

**Example**
```simple
entity box = entity_spawn("Box", vec3(0.0, 0.5, 0.0), quat(0.0, 0.0, 0.0, 1.0))
vec3 s = transform_get_scale(box)
print(s.x, s.y, s.z)
```

---

### `transform_set_scale`

**Declaration**
```simple
void transform_set_scale(entity target, vec3 scale)
```

**Description**
Sets the local 3D scale of an entity.

**Example**
```simple
entity boss = entity_spawn("Boss", vec3(0.0, 1.5, 0.0), quat(0.0, 0.0, 0.0, 1.0))
transform_set_scale(boss, vec3(2.0, 3.0, 2.0))
```

---

### `transform_translate`

**Declaration**
```simple
void transform_translate(entity target, vec3 delta)
```

**Description**
Moves an entity incrementally by adding `delta` to its position.

**Example**
```simple
entity player = entity_find("Player")
transform_translate(player, vec3(0.0, 0.0, -5.0 * time_delta()))
```

---

### `transform_rotate`

**Declaration**
```simple
void transform_rotate(entity target, vec3 euler_angles)
```

**Parameters**
- `euler_angles`: Incremental `(pitch, yaw, roll)` rotation in **degrees**.

**Description**
Applies an incremental Euler rotation in degrees to an entity.

**Example**
```simple
entity coin = entity_spawn("Coin", vec3(0.0, 1.0, 0.0), quat(0.0, 0.0, 0.0, 1.0))
transform_rotate(coin, vec3(0.0, 90.0 * time_delta(), 0.0))
```

---

### `transform_look_at`

**Declaration**
```simple
void transform_look_at(entity target, vec3 world_target)
```

**Description**
Orients `target`'s local forward axis (`+Z`) to face `world_target` with `+Y` up.

**Example**
```simple
entity turret = entity_spawn("Turret", vec3(5.0, 0.5, 5.0), quat(0.0, 0.0, 0.0, 1.0))
entity player = entity_find("Player")
transform_look_at(turret, transform_get_pos(player))
```

---

### `transform_get_forward`

**Declaration**
```simple
vec3 transform_get_forward(entity target)
```

**Returns**
`vec3` — Normalized local forward (`+Z`) direction vector in world space.

**Description**
Computes the world-space direction the entity is currently facing.

**Example**
```simple
entity guard = entity_spawn("Guard", vec3(0.0, 0.5, 0.0), quat_euler(0.0, 45.0, 0.0))
vec3 fwd = transform_get_forward(guard)
transform_translate(guard, vec3_scale(fwd, 3.0 * time_delta()))
```

---

### `transform_get_right`

**Declaration**
```simple
vec3 transform_get_right(entity target)
```

**Returns**
`vec3` — Normalized local right (`+X`) direction vector in world space.

**Description**
Computes the world-space right vector of an entity. Useful for strafing movement.

**Example**
```simple
entity player = entity_find("Player")
vec3 strafe = vec3_scale(transform_get_right(player), 4.0 * time_delta())
transform_translate(player, strafe)
```

---

### `transform_set_parent`

**Declaration**
```simple
void transform_set_parent(entity child, entity parent)
```

**Description**
Attaches `child` to `parent` in the spatial transform hierarchy so `child` inherits `parent`'s world position.

**Example**
```simple
entity tank = entity_spawn("Tank", vec3(0.0, 0.5, 0.0), quat(0.0, 0.0, 0.0, 1.0))
entity cannon = entity_spawn("Cannon", vec3(0.0, 1.0, 0.0), quat(0.0, 0.0, 0.0, 1.0))
transform_set_parent(cannon, tank)
```

---

## 10. Physics, Collision & Raycasting (`physics_*`)

### `physics_add_force`

**Declaration**
```simple
void physics_add_force(entity target, vec3 force, int mode)
```

**Parameters**
- `target`: Entity handle.
- `force`: 3D force or impulse vector.
- `mode`: `0` = continuous force (scaled by `dt`), `1` = instant impulse.

**Description**
Applies a force or impulse to an entity via the active `SiPhysicsBackend`.

**Example**
```simple
entity ball = entity_spawn("Ball", vec3(0.0, 1.0, 0.0), quat(0.0, 0.0, 0.0, 1.0))
physics_add_force(ball, vec3(0.0, 10.0, 5.0), 1) # Instant jump impulse
```

---

### `physics_set_velocity`

**Declaration**
```simple
void physics_set_velocity(entity target, vec3 vel)
```

**Description**
Directly sets an entity's linear velocity vector.

**Example**
```simple
entity missile = entity_spawn("Missile", vec3(0.0, 1.0, 0.0), quat(0.0, 0.0, 0.0, 1.0))
physics_set_velocity(missile, vec3(0.0, 0.0, 25.0))
```

---

### `physics_get_velocity`

**Declaration**
```simple
vec3 physics_get_velocity(entity target)
```

**Returns**
`vec3` — Current linear velocity of `target`.

**Description**
Reads an entity's current physics velocity.

**Example**
```simple
entity player = entity_find("Player")
vec3 v = physics_get_velocity(player)
print("Current speed:", vec3_length(v))
```

---

### `physics_raycast`

**Declaration**
```simple
bool physics_raycast(vec3 origin, vec3 dir, float max_dist)
```

**Returns**
`bool` — `true` if the ray hits any active collider within `max_dist`.

**Description**
Casts an invisible ray from `origin` along `dir` up to `max_dist` units.

**Example**
```simple
vec3 eye = vec3(0.0, 1.0, 0.0)
if physics_raycast(eye, vec3(0.0, 0.0, 1.0), 20.0) {
    print("Line of sight hit!")
}
```

---

### `physics_raycast_entity`

**Declaration**
```simple
entity physics_raycast_entity(vec3 origin, vec3 dir, float max_dist)
```

**Returns**
`entity` — Handle to the closest entity hit by the ray, or an invalid handle if none hit.

**Description**
Performs a raycast and returns the first intersected entity.

**Example**
```simple
entity hit = physics_raycast_entity(vec3(0.0, 0.5, 0.0), vec3(0.0, 0.0, 1.0), 30.0)
if entity_is_valid(hit) {
    print("Hit entity with tag:", entity_get_tag(hit))
}
```

---

### `physics_raycast_point`

**Declaration**
```simple
vec3 physics_raycast_point(vec3 origin, vec3 dir, float max_dist)
```

**Returns**
`vec3` — World-space coordinates of the ray impact point.

**Description**
Casts a ray and returns the exact 3D point of collision.

**Example**
```simple
vec3 p = physics_raycast_point(vec3(0.0, 1.0, 0.0), vec3(0.0, 0.0, 1.0), 25.0)
debug_draw_line(vec3(0.0, 1.0, 0.0), p, color(1.0, 0.0, 0.0, 1.0), 0.2)
```

---

### `physics_overlap_sphere`

**Declaration**
```simple
int physics_overlap_sphere(vec3 center, float radius)
```

**Returns**
`int` — Count of active entities intersecting the sphere.

**Description**
Queries how many entities lie within `radius` units of `center`. Ideal for explosion radius or proximity alerts.

**Example**
```simple
int nearby = physics_overlap_sphere(vec3(0.0, 0.0, 0.0), 8.0)
print("Entities in blast radius:", nearby)
```

---

## 11. Input (`input_*`)

### `input_key_down`

**Declaration**
```simple
bool input_key_down(int key_code)
```

**Returns**
`bool` — `true` every frame while the key is held down.

**Description**
Checks continuous key state using ASCII/Win32 virtual key codes (`87` = `'W'`, `32` = `SPACE`).

**Example**
```simple
if input_key_down(87) { # W key
    print("Moving forward")
}
```

---

### `input_key_pressed`

**Declaration**
```simple
bool input_key_pressed(int key_code)
```

**Returns**
`bool` — `true` only on the single frame the key transitions from up to down.

**Description**
Edge-triggered key press detection. Ideal for jumping, firing, or toggling menus.

**Example**
```simple
if input_key_pressed(32) { # SPACE
    print("Jump triggered!")
}
```

---

### `input_key_released`

**Declaration**
```simple
bool input_key_released(int key_code)
```

**Returns**
`bool` — `true` only on the single frame the key is released.

**Description**
Edge-triggered key release detection. Ideal for releasing charged attacks.

**Example**
```simple
if input_key_released(32) {
    print("Charge shot fired!")
}
```

---

### `input_get_axis`

**Declaration**
```simple
float input_get_axis(str axis_name)
```

**Parameters**
- `axis_name`: `"Horizontal"` (`A`/`D` or Left/Right arrows) or `"Vertical"` (`W`/`S` or Up/Down arrows).

**Returns**
`float` — Value in `[-1.0, 1.0]`.

**Description**
Returns directional input along a named virtual axis.

**Example**
```simple
float move_x = input_get_axis("Horizontal")
float move_z = input_get_axis("Vertical")
```

---

### `input_mouse_pos`

**Declaration**
```simple
vec2 input_mouse_pos()
```

**Returns**
`vec2` — Cursor screen coordinates `(x, y)` in pixels.

**Description**
Returns the current mouse position inside the window.

**Example**
```simple
vec2 cursor = input_mouse_pos()
draw_circle(cursor.x, cursor.y, 6.0, color(1.0, 1.0, 0.0, 1.0))
```

---

### `input_mouse_button`

**Declaration**
```simple
bool input_mouse_button(int button)
```

**Parameters**
- `button`: `0` = Left, `1` = Right, `2` = Middle.

**Returns**
`bool` — `true` while the mouse button is pressed.

**Description**
Checks whether a mouse button is currently held down.

**Example**
```simple
if input_mouse_button(0) {
    print("Primary fire!")
}
```

---

### `input_mouse_wheel`

**Declaration**
```simple
float input_mouse_wheel()
```

**Returns**
`float` — Vertical scroll wheel delta for the current frame.

**Description**
Reads mouse scroll wheel movement (positive = scroll up, negative = scroll down).

**Example**
```simple
float zoom = input_mouse_wheel()
if zoom != 0.0 {
    print("Scroll delta:", zoom)
}
```

---

### `input_gamepad_available`

**Declaration**
```simple
bool input_gamepad_available(int pad)
```

**Returns**
`bool` — `true` if XInput controller `pad` (`0`–`3`) is connected.

**Description**
Checks whether a gamepad is plugged in and active.

**Example**
```simple
if input_gamepad_available(0) {
    print("Controller 1 connected!")
}
```

---

### `input_gamepad_button_pressed`

**Declaration**
```simple
bool input_gamepad_button_pressed(int pad, int btn)
```

**Returns**
`bool` — `true` on the frame button bit `btn` (`0`–`15`) was pressed on gamepad `pad`.

**Description**
Detects edge-triggered XInput gamepad button presses.

**Example**
```simple
if input_gamepad_button_pressed(0, 12) { # XInput A button
    print("Gamepad jump!")
}
```

---

### `input_gamepad_axis`

**Declaration**
```simple
float input_gamepad_axis(int pad, int axis)
```

**Parameters**
- `pad`: Controller index (`0`–`3`).
- `axis`: `0` = Left X, `1` = Left Y, `2` = Right X, `3` = Right Y, `4` = Left Trigger, `5` = Right Trigger.

**Returns**
`float` — Normalized stick (`[-1.0, 1.0]`, with deadzone) or trigger (`[0.0, 1.0]`).

**Description**
Reads analog stick or trigger values from an XInput controller.

**Example**
```simple
float lx = input_gamepad_axis(0, 0)
float rt = input_gamepad_axis(0, 5)
```

---

## 12. Camera & Projection (`camera_*`)

### `camera_set_pos`

**Declaration**
```simple
void camera_set_pos(vec3 pos)
```

**Description**
Positions the active 3D camera in world space.

**Example**
```simple
camera_set_pos(vec3(0.0, 10.0, 14.0))
```

---

### `camera_set_target`

**Declaration**
```simple
void camera_set_target(vec3 target)
```

**Description**
Sets the 3D world point the active camera looks at.

**Example**
```simple
entity player = entity_find("Player")
camera_set_target(transform_get_pos(player))
```

---

### `camera_set_fov`

**Declaration**
```simple
void camera_set_fov(float fov)
```

**Parameters**
- `fov`: Vertical field of view in **degrees** (e.g. `45.0` to `90.0`).

**Description**
Adjusts the active camera's vertical field of view in degrees.

**Example**
```simple
camera_set_fov(60.0) # Standard perspective FOV
```

---

### `camera_screen_to_world_ray`

**Declaration**
```simple
vec3 camera_screen_to_world_ray(vec2 screen_pos)
```

**Returns**
`vec3` — Normalized 3D world-space ray direction corresponding to the 2D screen pixel.

**Description**
Unprojects a 2D screen coordinate (such as `input_mouse_pos()`) into a 3D picking ray.

**Example**
```simple
vec3 ray = camera_screen_to_world_ray(input_mouse_pos())
entity clicked = physics_raycast_entity(vec3(0.0, 10.0, 14.0), ray, 100.0)
```

---

### `camera_world_to_screen`

**Declaration**
```simple
vec2 camera_world_to_screen(vec3 world_pos)
```

**Returns**
`vec2` — Projected 2D screen coordinates in pixels.

**Description**
Projects a 3D world point to 2D screen space for HUD markers and health bars.

**Example**
```simple
entity enemy = entity_spawn("Enemy", vec3(3.0, 1.5, 0.0), quat(0.0, 0.0, 0.0, 1.0))
vec2 hud = camera_world_to_screen(transform_get_pos(enemy))
draw_rect(hud.x - 20.0, hud.y - 30.0, 40.0, 6.0, color(1.0, 0.0, 0.0, 1.0))
```

---

## 13. Audio (`audio_*`)

### `audio_play_2d`

**Declaration**
```simple
void audio_play_2d(str sound_id, float volume, float pitch)
```

**Parameters**
- `sound_id`: Path to audio file (`.wav`, `.mp3`, `.flac`, `.ogg`).
- `volume`: Volume in `[0.0, 1.0]`.
- `pitch`: Playback pitch multiplier (`1.0` = normal).

**Description**
Plays a non-spatialized 2D sound effect via `miniaudio.h` (cached in a static 32-slot pool; falls back to console logging in headless mode).

**Example**
```simple
audio_play_2d("assets/click.wav", 0.8, 1.0)
```

---

### `audio_play_3d`

**Declaration**
```simple
void audio_play_3d(str sound_id, vec3 pos, float volume)
```

**Description**
Plays a 3D spatialized sound effect attenuated by distance from the camera and stereo-panned automatically.

**Example**
```simple
audio_play_3d("assets/explosion.wav", vec3(12.0, 0.0, -5.0), 1.0)
```

---

### `audio_play_music`

**Declaration**
```simple
void audio_play_music(str track_id, float volume, bool loop)
```

**Description**
Streams a background music track from disk asynchronously via `miniaudio.h`, replacing any currently playing track.

**Example**
```simple
audio_play_music("assets/battle_theme.ogg", 0.5, true)
```

---

### `audio_stop_music`

**Declaration**
```simple
void audio_stop_music()
```

**Description**
Stops the currently playing background music stream.

**Example**
```simple
audio_stop_music()
```

---

## 14. Scenes & Diagnostics (`scene_*` / `debug_*`)

### `scene_load`

**Declaration**
```simple
void scene_load(str scene_name)
```

**Description**
Transitions the engine to a new named scene/level.

**Example**
```simple
scene_load("Level_02_Forest")
```

---

### `scene_get_current`

**Declaration**
```simple
str scene_get_current()
```

**Returns**
`str` — Name of the currently active scene.

**Description**
Queries the active scene name.

**Example**
```simple
print("Current scene:", scene_get_current())
```

---

### `debug_log`

**Declaration**
```simple
void debug_log(str msg)
```

**Description**
Outputs a formatted `[LOG]` diagnostic message to the developer console.

**Example**
```simple
debug_log("Mission objective updated.")
```

---

### `debug_warn`

**Declaration**
```simple
void debug_warn(str msg)
```

**Description**
Outputs a formatted `[WARN]` diagnostic warning.

**Example**
```simple
debug_warn("Low ammo warning!")
```

---

### `debug_error`

**Declaration**
```simple
void debug_error(str msg)
```

**Description**
Outputs a formatted `[ERROR]` diagnostic message to `stderr`.

**Example**
```simple
debug_error("Failed to locate spawn point!")
```

---

### `debug_draw_line`

**Declaration**
```simple
void debug_draw_line(vec3 start, vec3 end, color col, float duration)
```

**Parameters**
- `start` / `end`: World-space endpoints of the line.
- `col`: RGBA line color.
- `duration`: Lifetime in seconds before the line disappears.

**Description**
Queues a 3D debug line in the static debug line pool (zero `malloc`) to visualize raycasts, AI sightlines, or trajectories.

**Example**
```simple
debug_draw_line(vec3(0.0, 1.0, 0.0), vec3(5.0, 1.0, 5.0), color(0.0, 1.0, 0.0, 1.0), 0.5)
```

---

## 15. Cooperative Scripts (`script_*`)

### `script_run`

**Declaration**
```simple
int script_run(str script_path)
```

**Returns**
`int` — Scheduler slot index (`>= 0`) of the newly launched concurrent script, or `-1` on failure.

**Description**
Compiles (or reuses from the bytecode cache) and launches another `.si` script concurrently in `SiScheduler`.

**Example**
```simple
int slot = script_run("examples/patrol.si")
print("Launched coroutine in slot:", slot)
```

---

### `script_stop`

**Declaration**
```simple
void script_stop(str script_name)
```

**Description**
Stops all running concurrent script instances matching `script_name`.

**Example**
```simple
script_stop("examples/patrol.si")
```

---

### `script_count`

**Declaration**
```simple
int script_count()
```

**Returns**
`int` — Number of currently active scripts in `SiScheduler`.

**Description**
Returns how many cooperative scripts are running simultaneously.

**Example**
```simple
print("Active scripts:", script_count())
```

---

## 16. Event Bus (`event_*`)

### `event_on`

**Declaration**
```simple
bool event_on(str event_name, str callback_fn_name)
```

**Returns**
`bool` — `true` if the listener was registered.

**Description**
Subscribes a script function `fn` to a named global event in `SiEventBus`.

**Example**
```simple
fn on_alarm(str sector) {
    print("Alarm triggered in:", sector)
}

event_on("alarm", "on_alarm")
```

---

### `event_off`

**Declaration**
```simple
void event_off(str event_name)
```

**Description**
Unsubscribes the current script from `event_name`.

**Example**
```simple
event_off("alarm")
```

---

### `event_emit`

**Declaration**
```simple
void event_emit(str event_name, any ...optional_payload)
```

**Description**
Broadcasts a named event (with an optional payload argument) to all subscribed scripts in `SiEventBus`.

**Example**
```simple
event_emit("alarm", "North Sector")
```

---

## 17. Window, 2D, 3D Models, Animations & GLSL Shaders

### `window_set_size`

**Declaration**
```simple
void window_set_size(int width, int height)
```

**Description**
Resizes the native OpenGL application window and updates the viewport dimensions.

**Example**
```simple
window_set_size(1920, 1080)
```

---

### `window_set_title`

**Declaration**
```simple
void window_set_title(str title)
```

**Description**
Updates the title bar text of the active engine window.

**Example**
```simple
window_set_title("My Simple 3D Game - Level 1")
```

---

### `image_load`

**Declaration**
```simple
int image_load(str path)
```

**Returns**
`int` — Generational handle to the CPU-side RGBA image (`0` on failure).

**Description**
Decodes a PNG, JPG, BMP, or TGA image from disk into CPU memory via `stb_image.h` (stored in a static 64-slot pool).

**Example**
```simple
int img = image_load("assets/hero.png")
int tex = texture_from_image(img)
image_unload(img)
```

---

### `image_unload`

**Declaration**
```simple
void image_unload(int handle)
```

**Description**
Frees CPU pixel memory for a loaded image handle and increments its generation counter.

**Example**
```simple
int img = image_load("assets/icon.png")
image_unload(img)
```

---

### `texture_load`

**Declaration**
```simple
int texture_load(str path)
```

**Returns**
`int` — Generational handle to the uploaded OpenGL GPU texture (`0` on failure).

**Description**
Loads an image from disk and uploads it directly to GPU texture memory (static 128-slot pool).

**Example**
```simple
int sprite = texture_load("assets/player.png")
draw_texture(sprite, 100.0, 120.0, color(1.0, 1.0, 1.0, 1.0))
```

---

### `texture_from_image`

**Declaration**
```simple
int texture_from_image(int img_handle)
```

**Returns**
`int` — Generational GPU texture handle created from an existing CPU image handle.

**Description**
Uploads an already-loaded `image_load` pixel buffer to an OpenGL texture.

**Example**
```simple
int img = image_load("assets/tileset.png")
int tex = texture_from_image(img)
image_unload(img)
```

---

### `texture_unload`

**Declaration**
```simple
void texture_unload(int handle)
```

**Description**
Deletes the OpenGL texture from GPU memory and releases its pool slot.

**Example**
```simple
texture_unload(tex)
```

---

### `draw_texture`

**Declaration**
```simple
void draw_texture(int tex, float x, float y, color tint)
```

**Description**
Draws a 2D textured quad at screen coordinates `(x, y)` tinted by `tint` (use `color(1.0, 1.0, 1.0, 1.0)` for untinted).

**Example**
```simple
int hud_icon = texture_load("assets/heart.png")
draw_texture(hud_icon, 24.0, 24.0, color(1.0, 1.0, 1.0, 1.0))
```

---

### `draw_texture_ex`

**Declaration**
```simple
void draw_texture_ex(int tex, vec2 pos, float rotation, float scale, color tint)
```

**Parameters**
- `tex`: GPU texture handle.
- `pos`: 2D screen position in pixels.
- `rotation`: Rotation angle in **degrees**.
- `scale`: Uniform scale multiplier.
- `tint`: RGBA color tint.

**Description**
Draws a 2D texture with custom rotation and scale.

**Example**
```simple
int star = texture_load("assets/star.png")
draw_texture_ex(star, vec2(200.0, 150.0), 45.0, 2.0, color(1.0, 0.9, 0.2, 1.0))
```

---

### `draw_rect`

**Declaration**
```simple
void draw_rect(float x, float y, float w, float h, color col)
```

**Description**
Draws a filled 2D orthographic rectangle in screen space. Ideal for health bars, panels, and 2D games.

**Example**
```simple
# Draw a green health bar
draw_rect(20.0, 20.0, 200.0, 18.0, color(0.1, 0.85, 0.25, 1.0))
```

---

### `draw_circle`

**Declaration**
```simple
void draw_circle(float x, float y, float radius, color col)
```

**Description**
Draws a filled 2D circle centered at `(x, y)` with radius `radius` in pixels.

**Example**
```simple
draw_circle(640.0, 360.0, 32.0, color(0.2, 0.6, 1.0, 0.9))
```

---

### `model_load`

**Declaration**
```simple
int model_load(str path)
```

**Returns**
`int` — Generational handle to the loaded 3D model (`0` on failure).

**Description**
Loads a `.glb` or `.gltf` 3D mesh via `cgltf.h` and uploads its vertices, normals, and triangle indices directly to GPU **VBO/EBO** buffers (static 64-slot pool).

**Example**
```simple
int knight = model_load("assets/knight.glb")
model_draw(knight, vec3(0.0, 0.0, 0.0), 1.0, color(1.0, 1.0, 1.0, 1.0))
```

---

### `model_unload`

**Declaration**
```simple
void model_unload(int handle)
```

**Description**
Deletes the model's GPU VBO/EBO buffers, frees mesh memory, and invalidates the handle.

**Example**
```simple
model_unload(knight)
```

---

### `model_draw`

**Declaration**
```simple
void model_draw(int mdl, vec3 pos, float scale, color tint)
```

**Description**
Draws a loaded 3D model directly from GPU VRAM at `pos` with uniform `scale` and `tint`.

**Example**
```simple
model_draw(knight, vec3(2.0, 0.0, -3.0), 1.5, color(1.0, 1.0, 1.0, 1.0))
```

---

### `model_draw_ex`

**Declaration**
```simple
void model_draw_ex(int mdl, vec3 pos, vec3 rot_axis, float rot_angle, vec3 scale, color tint)
```

**Parameters**
- `rot_axis`: Axis of rotation (e.g. `vec3(0.0, 1.0, 0.0)` for Y-axis spin).
- `rot_angle`: Rotation angle in **degrees**.
- `scale`: Non-uniform `(x, y, z)` scale.

**Description**
Draws a 3D model with full position, axis-angle rotation, non-uniform scale, and tint control.

**Example**
```simple
model_draw_ex(knight, vec3(0.0, 0.0, 0.0), vec3(0.0, 1.0, 0.0), 90.0, vec3(1.0, 1.0, 1.0), color(1.0, 1.0, 1.0, 1.0))
```

---

### `anim_load`

**Declaration**
```simple
int anim_load(str path)
```

**Returns**
`int` — Generational handle to the loaded animation clip set (`0` on failure).

**Description**
Loads keyframe animation tracks from a `.glb`/`.gltf` file via `cgltf.h` (static 32-slot pool).

**Example**
```simple
int anims = anim_load("assets/knight.glb")
```

---

### `anim_unload`

**Declaration**
```simple
void anim_unload(int handle)
```

**Description**
Frees all loaded animation clips for `handle` and invalidates the handle.

**Example**
```simple
anim_unload(anims)
```

---

### `anim_update`

**Declaration**
```simple
void anim_update(int mdl, int anim_set, int anim_idx, int frame)
```

**Description**
Samples keyframe `frame` of clip `anim_idx` from `anim_set` and applies the pose to `mdl`.

**Example**
```simple
int frame = 0
while true {
    if anim_is_valid(knight, anims, 0) {
        anim_update(knight, anims, 0, frame)
    }
    frame++
    wait(0.0)
}
```

---

### `anim_is_valid`

**Declaration**
```simple
bool anim_is_valid(int mdl, int anim_set, int anim_idx)
```

**Returns**
`bool` — `true` if both the model handle and the animation clip index are valid.

**Description**
Checks compatibility and validity before calling `anim_update`.

**Example**
```simple
if anim_is_valid(knight, anims, 0) {
    anim_update(knight, anims, 0, 10)
}
```

---

### `shader_load`

**Declaration**
```simple
int shader_load(str vert_path, str frag_path)
```

**Parameters**
- `vert_path`: Path to GLSL vertex shader file, or `""` to use the built-in default passthrough vertex shader.
- `frag_path`: Path to GLSL fragment shader file.

**Returns**
`int` — Generational handle to the compiled and linked GLSL shader program (`0` on compile/link error).

**Description**
Compiles and links a native OpenGL GLSL shader program using the built-in extension loader (static 32-slot pool).

**Example**
```simple
int glow = shader_load("", "shaders/glow.frag")
```

---

### `shader_unload`

**Declaration**
```simple
void shader_unload(int handle)
```

**Description**
Deletes the GLSL shader program from the GPU and releases its pool slot.

**Example**
```simple
shader_unload(glow)
```

---

### `shader_begin`

**Declaration**
```simple
void shader_begin(int handle)
```

**Description**
Binds the GLSL shader program (`glUseProgram`) for all subsequent draw calls until `shader_end()` is called.

**Example**
```simple
shader_begin(glow)
shader_set_float(glow, "u_time", time_elapsed())
draw_rect(100.0, 100.0, 256.0, 256.0, color(1.0, 1.0, 1.0, 1.0))
shader_end()
```

---

### `shader_end`

**Declaration**
```simple
void shader_end()
```

**Description**
Unbinds the active GLSL shader program and restores the default rendering pipeline.

**Example**
```simple
shader_end()
```

---

### `shader_set_float`

**Declaration**
```simple
void shader_set_float(int handle, str uniform_name, float value)
```

**Description**
Uploads a `float` uniform value to the specified GLSL shader program.

**Example**
```simple
shader_set_float(glow, "u_intensity", 1.5)
```

---

### `shader_set_vec3`

**Declaration**
```simple
void shader_set_vec3(int handle, str uniform_name, vec3 value)
```

**Description**
Uploads a `vec3` uniform value (such as light direction or tint color) to the specified GLSL shader program.

**Example**
```simple
shader_set_vec3(glow, "u_light_dir", vec3(0.4, 0.8, 0.5))
```

---

## 18. 2D Camera, Collisions, 3D Lighting, Character Physics & Music Controls

### `window_clear`

**Declaration**
```simple
void window_clear(color col)
```

**Description**
Sets the background clear color (`glClearColor`) used at the start of every frame.

**Example**
```simple
window_clear(color(0.08, 0.10, 0.16, 1.0)) # Dark night sky
```

---

### `window_get_width`

**Declaration**
```simple
int window_get_width()
```

**Returns**
`int` — Current window width in pixels.

**Description**
Queries the active viewport width in pixels.

**Example**
```simple
float center_x = window_get_width() * 0.5
print("Screen center X:", center_x)
```

---

### `window_get_height`

**Declaration**
```simple
int window_get_height()
```

**Returns**
`int` — Current window height in pixels.

**Description**
Queries the active viewport height in pixels.

**Example**
```simple
float ground_y = window_get_height() - 64.0
```

---

### `window_get_full`

**Declaration**
```simple
void window_get_full()
```

**Description**
Switches the window into true borderless fullscreen covering the entire monitor (including over the taskbar, removing the title bar and minimize/maximize/close buttons). When `window_get_full()` is active, pressing **`ESC`** minimizes the window (ESC has no default window action outside fullscreen), and **`Shift + F4`** closes the window. `window_get_width()` and `window_get_height()` remain available and return the full monitor dimensions.

**Example**
```simple
window_get_full()
print("Fullscreen resolution:", window_get_width(), "x", window_get_height())
```

---

### `scene_set_mode_2d`

**Declaration**
```simple
void scene_set_mode_2d(bool enabled)
```

**Description**
Enables or disables pure 2D mode. When `true`, skips rendering the 3D scene pass and grid so only queued 2D sprites, shapes, and text are drawn.

**Example**
```simple
scene_set_mode_2d(true)
window_clear(color(0.1, 0.12, 0.18, 1.0))
```

---

### `camera2d_set`

**Declaration**
```simple
void camera2d_set(vec2 pos, float zoom)
```

**Parameters**
- `pos`: Top-left world offset of the 2D camera in pixels.
- `zoom`: Scale multiplier (`1.0` = 100%, `2.0` = 2x zoom in).

**Description**
Configures the 2D orthographic camera transform applied to all queued 2D draw calls (`draw_rect`, `draw_circle`, `draw_line_2d`, `draw_texture*`).

**Example**
```simple
camera2d_set(vec2(player_x - 540.0, 0.0), 1.0)
```

---

### `texture_set_filter`

**Declaration**
```simple
void texture_set_filter(int tex, bool pixel_art)
```

**Parameters**
- `tex`: GPU texture handle.
- `pixel_art`: `true` enables crisp `GL_NEAREST` filtering (ideal for pixel art); `false` enables smooth `GL_LINEAR`.

**Description**
Changes the OpenGL magnification and minification filter mode of a loaded texture.

**Example**
```simple
int tile = texture_load("assets/pixel_tiles.png")
texture_set_filter(tile, true)
```

---

### `texture_get_size`

**Declaration**
```simple
vec2 texture_get_size(int tex)
```

**Returns**
`vec2` — Width (`x`) and height (`y`) of the texture in pixels (or `vec2(0.0, 0.0)` if invalid).

**Description**
Returns the pixel dimensions of a loaded GPU texture. Useful for computing sprite sheet frame sizes dynamically.

**Example**
```simple
int sheet = texture_load("assets/wolf_run.png")
vec2 sz = texture_get_size(sheet)
float frame_w = sz.x / 9.0
```

---

### `draw_texture_rec`

**Declaration**
```simple
void draw_texture_rec(int tex, vec2 src_pos, vec2 src_size, vec2 dst_pos, color tint)
```

**Parameters**
- `tex`: GPU texture handle.
- `src_pos` / `src_size`: Sub-rectangle in source texture pixels (use negative `src_size.x` to flip horizontally).
- `dst_pos`: Destination top-left screen/world position.
- `tint`: RGBA color tint.

**Description**
Enqueues a sub-rectangle of a sprite sheet at 1:1 pixel scale in the static 2D render queue (zero `malloc`).

**Example**
```simple
draw_texture_rec(sheet, vec2(64.0, 0.0), vec2(64.0, 64.0), vec2(200.0, 300.0), color(1.0, 1.0, 1.0, 1.0))
```

---

### `draw_texture_pro`

**Declaration**
```simple
void draw_texture_pro(int tex, vec2 src_pos, vec2 src_size, vec2 dst_pos, vec2 dst_size, color tint)
```

**Parameters**
- `tex`: GPU texture handle.
- `src_pos` / `src_size`: Source region in texture pixels (negative `src_size.x` flips horizontally; negative `src_size.y` flips vertically).
- `dst_pos` / `dst_size`: Destination position and scaled width/height.
- `tint`: RGBA color tint.

**Description**
Enqueues a sub-rectangle of a texture with arbitrary scaling and horizontal/vertical flipping. Ideal for animated 2D characters and parallax backgrounds.

**Example**
```simple
# Draw frame 2 of a sprite sheet flipped horizontally at 2x scale
draw_texture_pro(sheet, vec2(128.0, 0.0), vec2(-64.0, 64.0), vec2(300.0, 400.0), vec2(128.0, 128.0), color(1.0, 1.0, 1.0, 1.0))
```

---

### `draw_line_2d`

**Declaration**
```simple
void draw_line_2d(vec2 a, vec2 b, float thickness, color col)
```

**Description**
Enqueues a 2D line segment from `a` to `b` with line width `thickness` in pixels.

**Example**
```simple
draw_line_2d(vec2(20.0, 60.0), vec2(400.0, 60.0), 2.0, color(0.3, 0.8, 1.0, 1.0))
```

---

### `draw_text`

**Declaration**
```simple
void draw_text(str text, float x, float y, int size, color col)
```

**Description**
Enqueues screen-space HUD text at pixel coordinates `(x, y)` (always fixed to the screen regardless of `camera2d_set`).

**Example**
```simple
draw_text("Score: " + score, 24.0, 24.0, 20, color(1.0, 1.0, 1.0, 1.0))
```

---

### `collide_rect_2d`

**Declaration**
```simple
bool collide_rect_2d(vec2 pos_a, vec2 size_a, vec2 pos_b, vec2 size_b)
```

**Returns**
`bool` — `true` if axis-aligned bounding boxes A and B overlap.

**Description**
Ultra-fast `O(1)` 2D AABB vs AABB intersection test (zero `malloc`).

**Example**
```simple
if collide_rect_2d(player_pos, vec2(48.0, 48.0), enemy_pos, vec2(44.0, 44.0)) {
    print("Hit!")
}
```

---

### `collide_point_rect_2d`

**Declaration**
```simple
bool collide_point_rect_2d(vec2 pt, vec2 rect_pos, vec2 rect_size)
```

**Returns**
`bool` — `true` if `pt` lies inside or on the boundary of the rectangle.

**Description**
`O(1)` point-in-rectangle test. Ideal for clickable UI buttons with `input_mouse_pos()`.

**Example**
```simple
if input_mouse_button(0) && collide_point_rect_2d(input_mouse_pos(), vec2(100.0, 100.0), vec2(200.0, 50.0)) {
    print("Play button clicked!")
}
```

---

### `collide_circle_2d`

**Declaration**
```simple
bool collide_circle_2d(vec2 center_a, float r_a, vec2 center_b, float r_b)
```

**Returns**
`bool` — `true` if the two 2D circles intersect.

**Description**
`O(1)` squared-distance circle-vs-circle overlap test (no `sqrt`, zero `malloc`).

**Example**
```simple
if collide_circle_2d(player_center, 24.0, coin_pos, 16.0) {
    print("Coin collected!")
}
```

---

### `light_set_dir`

**Declaration**
```simple
void light_set_dir(vec3 dir, color col, float intensity)
```

**Description**
Sets the 3D scene's directional light vector, color, and intensity multiplier.

**Example**
```simple
light_set_dir(vec3(0.4, 0.9, 0.5), color(1.0, 0.98, 0.92, 1.0), 1.1)
```

---

### `light_set_ambient`

**Declaration**
```simple
void light_set_ambient(color col)
```

**Description**
Sets the global 3D ambient light color applied to all lit meshes and entities.

**Example**
```simple
light_set_ambient(color(0.35, 0.35, 0.40, 1.0))
```

---

### `physics_check_sphere`

**Declaration**
```simple
bool physics_check_sphere(vec3 center, float radius)
```

**Returns**
`bool` — `true` if any active entity overlaps the sphere.

**Description**
Fast boolean sphere overlap query (equivalent to `physics_overlap_sphere(center, radius) > 0`).

**Example**
```simple
if physics_check_sphere(vec3(0.0, 1.0, 0.0), 3.0) {
    print("Zone occupied!")
}
```

---

### `physics_move_and_slide`

**Declaration**
```simple
bool physics_move_and_slide(entity target, vec3 velocity)
```

**Returns**
`bool` — `true` if a collision occurred and the entity slid along the obstacle.

**Description**
Moves `target` by `velocity * time_delta()` and resolves spherical overlaps smoothly against other active entities (zero `malloc`). Inspired by Godot's `CharacterBody3D.MoveAndSlide()`.

**Example**
```simple
entity player = entity_find("Player")
if physics_move_and_slide(player, vec3(4.0, 0.0, 0.0)) {
    print("Slid along an obstacle!")
}
```

---

### `audio_pause_music`

**Declaration**
```simple
void audio_pause_music()
```

**Description**
Pauses the currently playing background music stream without resetting its playback position.

**Example**
```simple
audio_pause_music()
```

---

### `audio_resume_music`

**Declaration**
```simple
void audio_resume_music()
```

**Description**
Resumes a paused background music stream from where it left off.

**Example**
```simple
audio_resume_music()
```

---

### `audio_set_music_volume`

**Declaration**
```simple
void audio_set_music_volume(float volume)
```

**Parameters**
- `volume`: Volume level in `[0.0, 1.0]`.

**Description**
Dynamically adjusts the volume of the active music stream.

**Example**
```simple
audio_set_music_volume(0.35)
```

---

### `audio_is_music_playing`

**Declaration**
```simple
bool audio_is_music_playing()
```

**Returns**
`bool` — `true` if a background music stream is currently playing.

**Description**
Queries whether music playback is currently active.

**Example**
```simple
if !audio_is_music_playing() {
    audio_play_music("assets/menu_theme.ogg", 0.5, true)
}
```

---

## 19. Game Feel Math, FPS Cursor & Application Lifecycle

### `math_move_towards`

**Declaration**
```simple
float math_move_towards(float current, float target, float max_delta)
```

**Description**
Moves `current` toward `target` by at most `max_delta` without overshooting.

**Example**
```simple
float speed = math_move_towards(current_speed, 10.0, 25.0 * time_delta())
```

---

### `math_smooth_damp`

**Declaration**
```simple
float math_smooth_damp(float current, float target, float smooth_time, float dt)
```

**Description**
Framerate-independent exponential smoothing from `current` toward `target` with response time `smooth_time` (in seconds). Never overshoots.

**Example**
```simple
float cam_x = math_smooth_damp(cam_x, player_x, 0.15, time_delta())
```

---

### `math_repeat`

**Declaration**
```simple
float math_repeat(float t, float length)
```

**Description**
Loops the value `t` so that it is never larger than `length` and never smaller than `0.0`.

**Example**
```simple
float wrapped_yaw = math_repeat(yaw, 360.0)
```

---

### `math_ping_pong`

**Declaration**
```simple
float math_ping_pong(float t, float length)
```

**Description**
Oscillates the value `t` back and forth between `0.0` and `length`.

**Example**
```simple
float platform_x = math_ping_pong(time_elapsed() * 2.0, 8.0)
```

---

### `math_delta_angle`

**Declaration**
```simple
float math_delta_angle(float current_deg, float target_deg)
```

**Description**
Calculates the shortest signed difference in degrees between two angles, in the range `[-180.0, 180.0]`.

**Example**
```simple
float diff = math_delta_angle(350.0, 10.0) # returns 20.0
```

---

### `math_lerp_angle`

**Declaration**
```simple
float math_lerp_angle(float a_deg, float b_deg, float t)
```

**Description**
Linearly interpolates between two angles in degrees along the shortest arc, clamping `t` to `[0.0, 1.0]`.

**Example**
```simple
float yaw = math_lerp_angle(yaw, target_yaw, 10.0 * time_delta())
```

---

### `math_inverse_lerp`

**Declaration**
```simple
float math_inverse_lerp(float a, float b, float value)
```

**Description**
Calculates the clamped `[0.0, 1.0]` interpolation factor `t` that produces `value` between `a` and `b`.

**Example**
```simple
float hp_ratio = math_inverse_lerp(0.0, 100.0, current_hp)
```

---

### `math_remap`

**Declaration**
```simple
float math_remap(float val, float in_min, float in_max, float out_min, float out_max)
```

**Description**
Linearly remaps `val` from the input range `[in_min, in_max]` to the output range `[out_min, out_max]`.

**Example**
```simple
float volume = math_remap(dist, 0.0, 30.0, 1.0, 0.0)
```

---

### `vec2_move_towards`

**Declaration**
```simple
vec2 vec2_move_towards(vec2 current, vec2 target, float max_dist)
```

**Description**
Moves a 2D point `current` in a straight line toward `target` by at most `max_dist`.

**Example**
```simple
vec2 pos = vec2_move_towards(pos, waypoint, 120.0 * time_delta())
```

---

### `vec3_move_towards`

**Declaration**
```simple
vec3 vec3_move_towards(vec3 current, vec3 target, float max_dist)
```

**Description**
SIMD-accelerated 3D equivalent of `vec2_move_towards`: moves `current` toward `target` by at most `max_dist`.

**Example**
```simple
vec3 next_pos = vec3_move_towards(cur_pos, goal_pos, 5.0 * time_delta())
```

---

### `vec3_reflect`

**Declaration**
```simple
vec3 vec3_reflect(vec3 dir, vec3 normal)
```

**Description**
Reflects a 3D direction vector `dir` off the plane defined by `normal`.

**Example**
```simple
vec3 bounce = vec3_reflect(bullet_dir, vec3(0.0, 1.0, 0.0))
```

---

### `vec3_project_on_plane`

**Declaration**
```simple
vec3 vec3_project_on_plane(vec3 vec, vec3 plane_normal)
```

**Description**
Projects a 3D vector onto a plane defined by `plane_normal` (useful for slope movement).

**Example**
```simple
vec3 slope_move = vec3_project_on_plane(move_vel, ground_normal)
```

---

### `cursor_set_visible`

**Declaration**
```simple
void cursor_set_visible(bool visible)
```

**Description**
Shows (`true`) or hides (`false`) the OS mouse cursor inside the game window.

**Example**
```simple
cursor_set_visible(false)
```

---

### `cursor_set_locked`

**Declaration**
```simple
void cursor_set_locked(bool locked)
```

**Description**
Locks and re-centers the mouse cursor inside the client area for FPS and 3rd-person mouse-look cameras. Automatically unlocked on window close.

**Example**
```simple
cursor_set_visible(false)
cursor_set_locked(true)
```

---

### `input_mouse_delta`

**Declaration**
```simple
vec2 input_mouse_delta()
```

**Description**
Returns the mouse movement delta `(dx, dy)` in pixels since the previous frame. Works in both free-cursor and locked FPS mode.

**Example**
```simple
vec2 md = input_mouse_delta()
yaw = yaw - md.x * 0.15
pitch = math_clamp(pitch - md.y * 0.15, -80.0, 80.0)
```

---

### `app_quit`

**Declaration**
```simple
void app_quit()
```

**Description**
Requests a clean shutdown of the game window and main loop.

**Example**
```simple
if quit_clicked {
    app_quit()
}
```

---

### `app_get_fps`

**Declaration**
```simple
int app_get_fps()
```

**Description**
Returns the current measured frame rate (frames per second).

**Example**
```simple
int fps = app_get_fps()
```

---

### `app_set_target_fps`

**Declaration**
```simple
void app_set_target_fps(int fps)
```

**Description**
Sets the target frame rate cap for the engine loop (`60`, `120`, `144`, or `0` for uncapped).

**Example**
```simple
app_set_target_fps(120)
```

---

## 20. Simple Persistence (`prefs_*`)

Unity `PlayerPrefs`-inspired key-value persistence stored in a static 128-entry in-memory pool (zero `malloc`) and saved to `simple_prefs.cfg` on disk when `prefs_save()` is called. Automatically loaded on first access.

### `prefs_set_int`

**Declaration**
```simple
void prefs_set_int(str key, int value)
```

**Description**
Stores an integer preference under `key` in memory. Call `prefs_save()` to flush changes to disk.

**Example**
```simple
prefs_set_int("high_score", 4250)
prefs_save()
```

---

### `prefs_get_int`

**Declaration**
```simple
int prefs_get_int(str key, int default_val)
```

**Description**
Returns the stored integer for `key`, or `default_val` if the key does not exist.

**Example**
```simple
int best = prefs_get_int("high_score", 0)
```

---

### `prefs_set_float`

**Declaration**
```simple
void prefs_set_float(str key, float value)
```

**Description**
Stores a floating-point preference under `key` in memory.

**Example**
```simple
prefs_set_float("music_volume", 0.75)
```

---

### `prefs_get_float`

**Declaration**
```simple
float prefs_get_float(str key, float default_val)
```

**Description**
Returns the stored float for `key`, or `default_val` if the key does not exist.

**Example**
```simple
float vol = prefs_get_float("music_volume", 1.0)
```

---

### `prefs_set_str`

**Declaration**
```simple
void prefs_set_str(str key, str value)
```

**Description**
Stores a string preference (up to 255 characters) under `key` in memory.

**Example**
```simple
prefs_set_str("player_name", "NinjaPro")
```

---

### `prefs_get_str`

**Declaration**
```simple
str prefs_get_str(str key, str default_val)
```

**Description**
Returns the stored string for `key`, or `default_val` if the key does not exist.

**Example**
```simple
str name = prefs_get_str("player_name", "Player 1")
```

---

### `prefs_has_key`

**Declaration**
```simple
bool prefs_has_key(str key)
```

**Description**
Returns `true` if `key` exists in the preferences store.

**Example**
```simple
if prefs_has_key("high_score") {
    print("Saved score found!")
}
```

---

### `prefs_delete`

**Declaration**
```simple
void prefs_delete(str key)
```

**Description**
Removes a single key from the preferences store.

**Example**
```simple
prefs_delete("temp_checkpoint")
```

---

### `prefs_delete_all`

**Declaration**
```simple
void prefs_delete_all()
```

**Description**
Clears all keys from the in-memory preferences store. Call `prefs_save()` to also clear the file on disk.

**Example**
```simple
prefs_delete_all()
prefs_save()
```

---

### `prefs_save`

**Declaration**
```simple
bool prefs_save()
```

**Description**
Writes all current preferences to `simple_prefs.cfg` on disk and returns `true` on success.

**Example**
```simple
prefs_set_int("level_unlocked", 3)
prefs_save()
```

---

### `debug_draw_box`

**Declaration**
```simple
void debug_draw_box(vec3 center, vec3 size, color col, float duration)
```

**Description**
Draws a 3D wireframe box (12 edges) centered at `center` with dimensions `size` in the 3D debug queue for `duration` seconds.

**Example**
```simple
debug_draw_box(vec3(0.0, 1.0, 0.0), vec3(2.0, 2.0, 2.0), color(0.0, 1.0, 0.0, 1.0), 0.1)
```

---

### `debug_draw_sphere`

**Declaration**
```simple
void debug_draw_sphere(vec3 center, float radius, color col, float duration)
```

**Description**
Draws a 3D wireframe sphere (3 orthogonal 16-segment rings) centered at `center` with `radius` for `duration` seconds. Ideal for visualizing `physics_overlap_sphere` and AI detection radii.

**Example**
```simple
debug_draw_sphere(enemy_pos, 5.0, color(0.2, 0.6, 1.0, 1.0), 0.1)
```

---

### `debug_draw_ray`

**Declaration**
```simple
void debug_draw_ray(vec3 origin, vec3 dir, color col, float duration)
```

**Description**
Draws a 3D debug line from `origin` to `origin + dir` for `duration` seconds (matching Unity's `Debug.DrawRay`).

**Example**
```simple
debug_draw_ray(pos, vec3_scale(forward, 10.0), color(1.0, 0.0, 0.0, 1.0), 0.2)
```

---

## 21. 3D Models (`.obj`/`.mtl`), Ground Raycast, Fog, Gravity & JSON

### `model_load_obj`

**Declaration**
```simple
int model_load_obj(str obj_path, str mtl_path)
```

**Parameters**
- `obj_path`: Path to a Wavefront `.obj` file (supports disk and `assets.sipak` VFS).
- `mtl_path`: Path to the `.mtl` material/texture file, or `""` to auto-load the `mtllib` referenced inside the `.obj`.

**Returns**
`int` — Generational 3D model handle (`0` on failure).

**Description**
Loads a Wavefront `.obj` + `.mtl` model in pure C23 (zero external dependencies) with diffuse colors (`Kd`), opacity (`d`/`Tr`), diffuse textures (`map_Kd`), up to 256 submeshes, GPU VBOs/EBOs, 3D Frustum Culling, Shadow Mapping, and a precomputed `64×64` walkable ground grid. `model_load("file.obj")` also routes here automatically.

**Example**
```simple
int car = model_load_obj("assets/police.obj", "assets/police.mtl")
model_draw_ex(car, vec3(4.5, 0.0, 4.0), vec3(0.0, 1.0, 0.0), 15.0, vec3(1.35, 1.35, 1.35), color(1.0, 1.0, 1.0, 1.0))
```

---

### `model_ground_height`

**Declaration**
```simple
float model_ground_height(int mdl, vec3 world_pos, vec3 model_pos, vec3 model_scale)
```

**Returns**
`float` — World-space `Y` height of the highest walkable triangle beneath `world_pos` (or `world_pos.y` if outside the mesh).

**Description**
Samples the exact walkable surface height (roads, sidewalks, curbs, ramps, bridges) of a static 3D model (`.glb`, `.gltf`, or `.obj`) using a precomputed `O(1)` `64×64` spatial triangle grid with zero `malloc` in the game loop.

**Example**
```simple
float y = model_ground_height(city_model, player_pos, city_pos, vec3(1.0, 1.0, 1.0))
```

---

### `fog_set`

**Declaration**
```simple
void fog_set(color col, float density)
```

**Description**
Enables exponential-squared atmospheric 3D fog (`GL_EXP2`) with color `col` and `density` (`0.0` disables fog).

**Example**
```simple
fog_set(color(0.62, 0.78, 0.94, 1.0), 0.00045)
```

---

### `physics_set_radius`

**Declaration**
```simple
void physics_set_radius(entity ent, float radius)
```

**Description**
Sets the solid collision sphere/capsule radius of `ent` used by `physics_move_and_slide`, raycasts, and `physics_overlap_sphere` (default `0.5`).

**Example**
```simple
physics_set_radius(player, 0.40)
```

---

### `physics_set_gravity`

**Declaration**
```simple
void physics_set_gravity(vec3 gravity)
```

**Description**
Sets the global 3D gravity vector applied to entities with gravity enabled (default `vec3(0.0, -9.81, 0.0)`).

**Example**
```simple
physics_set_gravity(vec3(0.0, -18.0, 0.0))
```

---

### `physics_get_gravity`

**Declaration**
```simple
vec3 physics_get_gravity()
```

**Returns**
`vec3` — Current global gravity vector.

**Example**
```simple
vec3 g = physics_get_gravity()
```

---

### `physics_set_use_gravity`

**Declaration**
```simple
void physics_set_use_gravity(entity ent, bool enabled)
```

**Description**
Enables or disables automatic gravity integration for `ent` (equivalent to Unity's `Rigidbody.useGravity`).

**Example**
```simple
physics_set_use_gravity(crate, true)
```

---

### `json_get_str`

**Declaration**
```simple
str json_get_str(str path, str key, str default_val)
```

**Returns**
`str` — UTF-8 string value for `key` (supports `"key"` and `"section.key"`), or `default_val` if missing.

**Description**
Lightweight static-buffer JSON string lookup (VFS/`assets.sipak` compatible, zero `malloc` in the game loop). Ideal for localization (`i18n/strings.json`) and config files.

**Example**
```simple
str title = json_get_str("assets/i18n/strings.json", "en.play", "PLAY")
```

---

## 22. ActorController (`actor_*`)

Static 64-slot pool (zero `malloc`) providing Unity/Unreal-style character capsule locomotion with solid entity sliding, 3D walkable ground/sidewalk/ramp step-up, and gravity. Slots are automatically released when `entity_destroy(ent)` removes the entity.

### `actor_attach`

**Declaration**
```simple
bool actor_attach(entity ent, float radius, float height)
```

**Description**
Attaches an `ActorController` capsule (`radius`, `height`) to `ent` and snaps it to the active 3D ground mesh if configured.

**Example**
```simple
actor_attach(player, 0.40, 1.80)
```

---

### `actor_detach`

**Declaration**
```simple
void actor_detach(entity ent)
```

**Description**
Releases the `ActorController` slot attached to `ent`.

**Example**
```simple
actor_detach(player)
```

---

### `actor_set_ground`

**Declaration**
```simple
void actor_set_ground(int model, vec3 model_pos, vec3 model_scale)
```

**Description**
Binds a static 3D model (`.glb` or `.obj`) as the walkable ground surface sampled automatically by all `ActorController`s.

**Example**
```simple
actor_set_ground(city_model, vec3(-55.0, -11.33, 4313.0), vec3(1.0, 1.0, 1.0))
```

---

### `actor_move`

**Declaration**
```simple
bool actor_move(entity ent, vec3 velocity)
```

**Returns**
`bool` — `true` if a horizontal collision occurred against another entity.

**Description**
Advances the `ActorController` horizontally with capsule slide, samples 3D ground height (`step_height = 0.55`), climbs sidewalks/ramps automatically, applies gravity when airborne, and updates the entity's transform.

**Example**
```simple
actor_move(player, vec3_scale(move_dir, 6.0))
```

---

### `actor_jump`

**Declaration**
```simple
bool actor_jump(entity ent, float force)
```

**Returns**
`bool` — `true` if the jump was triggered (only when grounded).

**Example**
```simple
if input_key_pressed(32) && actor_is_grounded(player) {
    actor_jump(player, 6.0)
}
```

---

### `actor_is_grounded`

**Declaration**
```simple
bool actor_is_grounded(entity ent)
```

**Returns**
`bool` — `true` when standing on the ground.

**Example**
```simple
if !actor_is_grounded(player) {
    animator_play(player, "jump", 0.08)
}
```

---

### `actor_set_gravity`

**Declaration**
```simple
void actor_set_gravity(entity ent, float gravity)
```

**Description**
Sets the downward gravity acceleration for this `ActorController` (default `18.0`).

**Example**
```simple
actor_set_gravity(player, 22.0)
```

---

### `actor_get_velocity`

**Declaration**
```simple
vec3 actor_get_velocity(entity ent)
```

**Returns**
`vec3` — Effective velocity vector from the last `actor_move` step.

**Example**
```simple
vec3 v = actor_get_velocity(player)
```

---

## 23. Animator (`animator_*` — SLERP Crossfade)

Static 64-slot skeletal state-machine pool (up to 12 named states per entity, zero `malloc`). Automatically advances animation frames every tick in `si_engine_update(dt)` with smooth **quaternion SLERP bone crossfading** on GPU (GLSL) or CPU.

### `animator_attach`

**Declaration**
```simple
bool animator_attach(entity ent, int model)
```

**Description**
Attaches an `Animator` slot to `ent` driving skeletal animations on `model`.

**Example**
```simple
animator_attach(player, model_hero)
```

---

### `animator_detach`

**Declaration**
```simple
void animator_detach(entity ent)
```

**Description**
Releases the `Animator` slot attached to `ent`.

**Example**
```simple
animator_detach(player)
```

---

### `animator_add_state`

**Declaration**
```simple
bool animator_add_state(entity ent, str name, int anim_set, int clip_idx, float fps, bool loop)
```

**Description**
Registers a named animation state (`"idle"`, `"walk"`, `"run"`, `"attack"`, etc.) on `ent`'s `Animator`. Frame count is auto-detected from the clip.

**Example**
```simple
animator_add_state(player, "run", anim_run, 3, 30.0, true)
```

---

### `animator_play`

**Declaration**
```simple
bool animator_play(entity ent, str name, float blend_time)
```

**Description**
Transitions the `Animator` to `name` with smooth SLERP bone crossfading over `blend_time` seconds (no-op if already playing `name`).

**Example**
```simple
animator_play(player, "run", 0.12)
```

---

### `animator_set_speed`

**Declaration**
```simple
void animator_set_speed(entity ent, float speed)
```

**Description**
Sets the playback speed multiplier for `ent`'s `Animator` (default `1.0`).

**Example**
```simple
animator_set_speed(player, 1.25)
```

---

### `animator_get_state`

**Declaration**
```simple
str animator_get_state(entity ent)
```

**Returns**
`str` — Name of the active animation state (or `""` if none).

**Example**
```simple
if animator_get_state(boss) == "attack" {
    print("Boss is attacking!")
}
```

---

## 24. Standard Library OOP Classes (`stdlib/`)

Pure `.si` object-oriented modules built with `class`, `abstract class`, inheritance (`:`), and polymorphic `override` (zero C binary bloat, zero `malloc`).

### `stdlib/state_machine.si` — `abstract class State` & `class StateMachine`

**Import**
```simple
use "../stdlib/state_machine.si"
```

**`abstract class State`**
- **Fields**: `str name`, `float elapsed`
- **Virtual callbacks** (override in subclasses):
  - `fn on_enter()` — called once when entering the state.
  - `fn on_update(float dt)` — called every tick by `StateMachine.update(dt)`.
  - `fn on_exit()` — called once before transitioning away or stopping.

**`class StateMachine`**
- **Fields**: `State current`, `bool has_state`, `str current_name`, `str previous_name`, `int transition_count`
- **Methods**:
  - `StateMachine()` — initializes an empty state machine.
  - `void change(State next_state)` — exits the current state (if any), resets `next_state.elapsed = 0.0`, switches to `next_state`, and calls `on_enter()`.
  - `void update(float dt)` — increments `elapsed` and dispatches `on_update(dt)` polymorphically.
  - `bool is_state(str state_name)` — returns `true` if the active state matches `state_name`.
  - `float get_state_time()` — returns seconds elapsed in the active state.
  - `void stop()` — calls `on_exit()` and clears the active state.

**Example**
```simple
use "../stdlib/state_machine.si"

class IdleState : State {
    fn init() { self.name = "Idle" }
    override fn on_enter() { print("Entered Idle") }
    override fn on_update(float dt) { }
    override fn on_exit() { print("Exited Idle") }
}

StateMachine fsm = StateMachine()
IdleState idle = IdleState()
fsm.change(idle)
fsm.update(time_delta())
```

---

### `stdlib/bounds.si` — `class Rect` (2D AABB) & `class Bounds` (3D AABB)

**Import**
```simple
use "../stdlib/bounds.si"
```

**`class Rect`** (2D Axis-Aligned Bounding Box)
- **Fields**: `float x`, `float y`, `float w`, `float h`
- **Constructor**: `Rect(float x, float y, float w, float h)`
- **Methods**:
  - `vec2 min_point()` / `vec2 max_point()` / `vec2 center()`
  - `bool contains(vec2 pt)` — returns `true` if `pt` is inside the rectangle.
  - `bool intersects(Rect other)` — returns `true` if two 2D rectangles overlap.
  - `vec2 closest_point(vec2 pt)` — clamps `pt` onto or inside the rectangle.
  - `void expand(float amount)` — expands width and height equally around the center.
  - `void encapsulate(vec2 pt)` — grows the rectangle to include `pt`.
  - `vec2 clamp_camera(vec2 cam_pos, float view_w, float view_h)` — clamps a 2D camera top-left position inside the map rectangle.

**`class Bounds`** (3D Axis-Aligned Bounding Box)
- **Fields**: `vec3 center`, `vec3 extents` *(half-size)*
- **Constructor**: `Bounds(vec3 center, vec3 size)`
- **Methods**:
  - `vec3 size()` / `vec3 min_point()` / `vec3 max_point()`
  - `bool contains(vec3 pt)` — returns `true` if `pt` is inside the 3D box.
  - `bool intersects(Bounds other)` — returns `true` if two 3D boxes overlap.
  - `vec3 closest_point(vec3 pt)` — clamps `pt` onto or inside the 3D box.
  - `float sqr_distance(vec3 pt)` — squared distance from `pt` to the closest point on the box (`0.0` if inside).
  - `void expand(float amount)` / `void expand_vec(vec3 amount)` — expands total size uniformly or per axis.
  - `void encapsulate(vec3 pt)` — grows the 3D box to include `pt`.

**Example**
```simple
use "../stdlib/bounds.si"

Rect map_bounds = Rect(0.0, 0.0, 3000.0, 1000.0)
vec2 cam = map_bounds.clamp_camera(cam_pos, 1280.0, 720.0)

Bounds trigger = Bounds(vec3(0.0, 1.0, 0.0), vec3(4.0, 2.0, 4.0))
if trigger.contains(player_pos) {
    print("Player entered trigger zone!")
}
```


---

## 25. 3D Scene Editor (`simple edit3d`)

`simple edit3d <path/to/script.si>` opens an interactive 3D editor (pure C23, zero external dependencies, borderless fullscreen) to adjust the **position, rotation and scale** of 3D models, the **directional light** and the **game camera** of any 3D game. It is a CLI command, not a script function.

**Usage**
```powershell
.\simple.exe edit3d examples\example3D\main.si
```

**How it works**
- Runs **only the first frame** of the script (following every `use "..."` import, so models may be loaded and drawn from any number of `.si` files).
- Captures every `model_draw` / `model_draw_ex` call (`.glb`, `.gltf` and `.obj` models), the `light_set_dir` light and the `camera_set_*` game camera.
- Freezes game logic and animations, keeping a steady 60 FPS with many static models (shared GPU buffers, `O(1)` frustum culling).

**Controls**

| Action | Keys |
|---|---|
| Exit **without** saving | `Esc` |
| Save **and** exit | `Shift + F4` |
| Save (keep editing) | `Ctrl + S` |
| Fly camera | Right mouse button + drag (look), `W A S D` (move), `Q` / `E` (down / up), `Shift` 4x faster, `Alt` fine |
| Zoom | Mouse scroll (adaptive to distance, `Shift` = 3x faster) |
| Select object | Left click (3D raycast) or `Tab` |
| Select light / game camera | `L` / `C` |
| Mode: Move / Rotate / Scale | `G` / `R` / `S` |
| Axis lock | `X` / `Y` / `Z`, `Backspace` = all axes |
| Edit values | Arrow keys; `PageUp` / `PageDown` or `U` / `J` for Y (with `Y` locked, `Up` / `Down` move Y); `Shift` = faster, `Alt` = finer |
| Snap to ground | `F` (uses `model_ground_height` on the largest walkable model) |
| Wireframe | `F2` |
| Instant views (Numpad or number row) | `0` scene center, `5` focus on selection, `4` left, `6` right, `8` top, `2` bottom |

**Saved files** (`Shift + F4` or `Ctrl + S`)

1. `<script folder>/scene_layout.si` — import it with `use "scene_layout.si"`:
```simple
vec3  SCENE_LIGHT_DIR  = vec3(0.4000, 0.9000, 0.5000)
vec3  SCENE_CAM_POS    = vec3(0.0000, 2.0000, -6.0000)
vec3  SCENE_CAM_TARGET = vec3(0.0000, 1.6000, 0.0000)
float SCENE_CAM_FOV    = 60.00

vec3  pos_police   = vec3(4.5000, 0.0000, 4.0000)
float rot_police   = 15.00
vec3  scale_police = vec3(1.3500, 1.3500, 1.3500)
```
2. `<script>.siscene` — lightweight text file with the full scene layout (`light`, `camera` and one `obj` line per model).

Object names come from the model file name (duplicates get a `_2`, `_3` suffix).
