#ifndef SI_ENGINE_INPUT_H
#define SI_ENGINE_INPUT_H

#include "si_common.h"
#include "si_stdlib.h"
#include <stdbool.h>

/* Keyboard */
bool   si_input_key_pressed(int key_code);
bool   si_input_key_down(int key_code);
bool   si_input_key_released(int key_code);

/* Mouse */
bool   si_input_mouse_pressed(int button);
bool   si_input_mouse_down(int button);
SiVec2 si_input_mouse_pos(void);
SiVec2 si_input_mouse_delta(void);
float  si_input_mouse_wheel(void);

/* Gamepad */
bool   si_input_gamepad_available(int gamepad);
bool   si_input_gamepad_button_pressed(int gamepad, int button);
float  si_input_gamepad_axis(int gamepad, int axis);

/* Synchronizes backend input state into SiEngineContext (zero malloc) */
void   si_input_sync_to_engine(SiEngineContext* engine);

#endif /* SI_ENGINE_INPUT_H */
