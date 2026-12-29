CC           = gcc
CFLAGS       = -std=c23 -Wall -Wextra -Wpedantic -O3 -Iinclude -I.
LDFLAGS      = -lm

SRC_DIR      = src
BLD_DIR      = build

CORE_SRCS    = $(SRC_DIR)/si_lexer.c $(SRC_DIR)/si_compiler.c $(SRC_DIR)/si_vm.c $(SRC_DIR)/si_stdlib.c $(SRC_DIR)/si_physics_default.c $(SRC_DIR)/si_scheduler.c $(SRC_DIR)/si_events.c $(SRC_DIR)/si_disasm.c $(SRC_DIR)/si_package.c $(SRC_DIR)/si_vfs.c $(SRC_DIR)/si_codegen_c.c
ifeq ($(USE_JOLT),1)
CFLAGS      += -DSI_USE_JOLT -Ivendor/joltc/include
CORE_SRCS   += $(SRC_DIR)/si_physics_jolt.c
JOLT_LIBS    = -Wno-error=maybe-uninitialized -Lvendor/joltc/lib -ljoltc -lJolt -lstdc++
else
JOLT_LIBS    =
endif
CORE_OBJS    = $(patsubst $(SRC_DIR)/%.c,$(BLD_DIR)/%.o,$(CORE_SRCS))

# On Windows, embed the full 2D/3D OpenGL + Audio + Shader engine directly into simple.exe (zero external deps!)
ifeq ($(OS),Windows_NT)
CFLAGS      += -DSI_ENABLE_ENGINE
ENGINE_OBJS  = $(BLD_DIR)/eng_window.o $(BLD_DIR)/eng_timer.o $(BLD_DIR)/eng_bind.o $(BLD_DIR)/eng_runner.o $(BLD_DIR)/eng_edit3d.o $(BLD_DIR)/eng_input.o $(BLD_DIR)/eng_gl_loader.o $(BLD_DIR)/eng_renderer.o $(BLD_DIR)/eng_shader.o $(BLD_DIR)/eng_resources.o $(BLD_DIR)/eng_renderer2d.o $(BLD_DIR)/eng_renderer3d.o $(BLD_DIR)/eng_audio.o
LDFLAGS      = $(JOLT_LIBS) -static -lopengl32 -lgdi32 -lwinmm -luser32 -lole32 -lm
else
ENGINE_OBJS  =
LDFLAGS     += $(JOLT_LIBS)
endif

all: simple

# Unified Simple CLI + VM + AOT + 2D/3D Engine (pure C11, ZERO external dependencies)
simple: $(CORE_OBJS) $(ENGINE_OBJS) $(BLD_DIR)/main.o
	$(CC) $(CFLAGS) -o $@ $(CORE_OBJS) $(ENGINE_OBJS) $(BLD_DIR)/main.o $(LDFLAGS)

$(BLD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_window.o: engine/core/si_window.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_timer.o: engine/core/si_timer.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_bind.o: engine/core/si_backend_bind.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_runner.o: engine/core/si_engine_runner.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_edit3d.o: engine/editor/si_edit3d.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_input.o: engine/input/si_input.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_gl_loader.o: engine/graphics/si_gl_loader.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_renderer.o: engine/graphics/si_renderer.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_shader.o: engine/graphics/si_shader.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_resources.o: engine/resources/si_resources.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_renderer2d.o: engine/2d/si_renderer2d.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_renderer3d.o: engine/3d/si_renderer3d.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BLD_DIR)/eng_audio.o: engine/audio/si_audio.c
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

run: simple
	./simple examples/v02_demo.si

play: simple
	./simple play examples/missao.si

clean:
	rm -rf $(BLD_DIR)/*.o simple simple.exe examples/*.sic

.PHONY: all simple run play clean
