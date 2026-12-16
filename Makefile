CC           = gcc
CFLAGS       = -std=c11 -Wall -Wextra -Wpedantic -O3 -Iinclude
LDFLAGS      = -lm
RAYLIB_FLAGS = -lraylib -lopengl32 -lgdi32 -lwinmm -lm

SRC_DIR      = src
INC_DIR      = include
BLD_DIR      = build

CORE_SRCS    = $(SRC_DIR)/si_lexer.c $(SRC_DIR)/si_compiler.c $(SRC_DIR)/si_vm.c $(SRC_DIR)/si_stdlib.c $(SRC_DIR)/si_physics_default.c $(SRC_DIR)/si_scheduler.c $(SRC_DIR)/si_events.c $(SRC_DIR)/si_disasm.c $(SRC_DIR)/si_package.c $(SRC_DIR)/si_codegen_c.c
CORE_OBJS    = $(patsubst $(SRC_DIR)/%.c,$(BLD_DIR)/%.o,$(CORE_SRCS))
HEADERS      = $(INC_DIR)/si_common.h $(INC_DIR)/si_simd.h $(INC_DIR)/si_lexer.h $(INC_DIR)/si_compiler.h $(INC_DIR)/si_vm.h $(INC_DIR)/si_stdlib.h $(INC_DIR)/si_physics.h $(INC_DIR)/si_scheduler.h $(INC_DIR)/si_events.h $(INC_DIR)/si_disasm.h $(INC_DIR)/si_package.h $(INC_DIR)/si_codegen_c.h

all: simple motor_si

# 1. Headless CLI (compiles .si -> .sic, --disasm, simple build, and 60 FPS sim)
simple: $(CORE_OBJS) $(BLD_DIR)/main.o
	$(CC) $(CFLAGS) -o $@ $(CORE_OBJS) $(BLD_DIR)/main.o $(LDFLAGS)

# 2. 3D Engine with Raylib + Multi-Script Scheduler + Event Bus
motor_si: $(CORE_OBJS) $(BLD_DIR)/motor_raylib.o
	$(CC) $(CFLAGS) -o $@ $(CORE_OBJS) $(BLD_DIR)/motor_raylib.o $(RAYLIB_FLAGS)

$(BLD_DIR)/%.o: $(SRC_DIR)/%.c $(HEADERS)
	@mkdir -p $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

run: simple
	./simple examples/v02_demo.si

run-motor: motor_si
	./motor_si examples/missao.si

clean:
	rm -rf $(BLD_DIR)/*.o simple simple.exe motor_si motor_si.exe examples/*.sic

.PHONY: all simple motor_si run run-motor clean
