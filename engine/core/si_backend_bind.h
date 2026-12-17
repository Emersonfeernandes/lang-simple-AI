#ifndef SI_ENGINE_BACKEND_BIND_H
#define SI_ENGINE_BACKEND_BIND_H

#include "si_stdlib.h"

/* Connects all engine/ modules (window, input, resources, 2d, 3d) to SiEngineContext */
void si_engine_attach_gfx_backend(SiEngineContext* ctx);

#endif /* SI_ENGINE_BACKEND_BIND_H */
