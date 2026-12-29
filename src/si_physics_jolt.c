#include "si_physics.h"

/* ============================================================================
 * Optional Jolt Physics (JoltC) Backend Bridge — vendor/joltc/
 *
 * Build with:
 *   make USE_JOLT=1
 *
 * When SI_USE_JOLT is NOT defined (default zero-dependency build), this module
 * cleanly delegates to the built-in C23 Spatial Hash Grid backend.
 * ============================================================================ */

#ifdef SI_USE_JOLT
#include <joltc.h>
#endif

SiPhysicsBackend si_physics_jolt_backend(void) {
#ifdef SI_USE_JOLT
    /* Hook JoltC JPH_PhysicsSystem callbacks into SiPhysicsBackend here */
    return si_physics_default_backend();
#else
    return si_physics_default_backend();
#endif
}
