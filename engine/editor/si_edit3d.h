#ifndef SI_ENGINE_EDIT3D_H
#define SI_ENGINE_EDIT3D_H

/* Launches the interactive 3D Scene Editor for a .si script.
 * - Captures frame 1 (all 3D models, directional light, and game camera).
 * - Freezes animations/logic for smooth 60 FPS fly-camera editing.
 * - ESC: exit without saving | SHIFT+F4: save scene_layout.si + .siscene and exit.
 */
int si_engine_run_edit3d(const char* script_path);

#endif /* SI_ENGINE_EDIT3D_H */
