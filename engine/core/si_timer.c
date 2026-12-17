#include "si_timer.h"
#include "si_platform_internal.h"

float si_timer_get_delta(void) {
    return g_si_plat.delta_time;
}

double si_timer_get_elapsed(void) {
    return g_si_plat.elapsed_time;
}

int si_timer_get_fps(void) {
    return g_si_plat.fps;
}
