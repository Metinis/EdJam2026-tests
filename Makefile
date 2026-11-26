CC  = clang
CXX = clang++
CFLAGS = -std=c23 -g -O2 -Wall -Wextra -Wpedantic -Wstrict-aliasing
CFLAGS += -Iinclude/raylib/src -Iinclude/flecs/include -Iinclude/JoltC
CFLAGS += -DPROJECT_ROOT=\"$(CURDIR)\"
CFLAGS += -Isrc -Isrc/game
CFLAGS += -MMD -MP

MSYSTEM := $(shell echo $$MSYSTEM)
UNAME_S := $(shell uname -s)

ifeq ($(MSYSTEM),UCRT64)
    PLATFORM_LIBS = -lopengl32 -lgdi32 -lwinmm -lws2_32 -ldbghelp
    RAYLIB_PLATFORM = PLATFORM_DESKTOP
endif

ifeq ($(UNAME_S),Linux)
    PLATFORM_LIBS = -lX11 -lm -lpthread -ldl -lrt
    RAYLIB_PLATFORM = PLATFORM_DESKTOP
endif

ifeq ($(UNAME_S),Darwin)
    PLATFORM_LIBS = -framework OpenGL -framework Cocoa -framework IOKit \
                    -framework CoreAudio -framework CoreVideo \
                    -framework Metal -framework QuartzCore
    RAYLIB_PLATFORM = PLATFORM_DESKTOP
endif

LDFLAGS  = include/raylib/src/libraylib.a
LDFLAGS += include/flecs/libflecs_static.a
LDFLAGS += include/JoltC/build/libjoltc.a include/JoltC/build/JoltPhysics/Build/libJolt.a -lstdc++
LDFLAGS += $(PLATFORM_LIBS)

SRC = $(shell find src -name '*.c')

OBJ = $(SRC:.c=.o)
BIN = bin

# ---------------------------------------------------------------------------
# Web (Emscripten)
#   One-time: install emsdk, then in this shell: source /path/to/emsdk/emsdk_env.sh
#   make web-libs   build raylib / flecs / JoltC for wasm (once, or after updating them)
#   make web        build web/index.html (+ .js .wasm .data)
#   make web-serve  serve it on http://localhost:8080 (browsers block file:// for wasm)
# Web builds use their own folders (build-web/, web/obj/) so they never mix with native.
# ---------------------------------------------------------------------------

WEB_DIR = web
WEB_OBJ = $(SRC:%.c=$(WEB_DIR)/obj/%.o)

RAYLIB_WEB = include/raylib/build-web/raylib/libraylib.a
FLECS_WEB  = include/flecs/build-web/libflecs_static.a
JOLTC_WEB  = include/JoltC/build-web/libjoltc.a
JOLT_WEB   = include/JoltC/build-web/JoltPhysics/Build/libJolt.a

WEB_CFLAGS  = -std=c23 -Os -Wall -Wextra
WEB_CFLAGS += -Iinclude/raylib/src -Iinclude/flecs/include -Iinclude/JoltC -Isrc -Isrc/game
WEB_CFLAGS += -DPLATFORM_WEB -DPROJECT_ROOT=\"\"
WEB_CFLAGS += -MMD -MP

WEB_LDFLAGS  = $(RAYLIB_WEB) $(FLECS_WEB) $(JOLTC_WEB) $(JOLT_WEB)
WEB_LDFLAGS += -sUSE_GLFW=3 -sGL_ENABLE_GET_PROC_ADDRESS=1
WEB_LDFLAGS += -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=128MB -sSTACK_SIZE=8MB
WEB_LDFLAGS += --preload-file resources
# Assets the game never loads (source files / old maps), kept out of index.data
WEB_LDFLAGS += --exclude-file '*.DS_Store' --exclude-file '*.blend' --exclude-file '*.fbx'
WEB_LDFLAGS += --exclude-file resources/models/gm_big_city.glb
WEB_LDFLAGS += --exclude-file resources/models/courtyard.glb
WEB_LDFLAGS += --exclude-file resources/models/fps_pistol_animations.glb
WEB_LDFLAGS += --exclude-file resources/models/game-map.glb
WEB_LDFLAGS += --shell-file src/shell.html

.PHONY: all clean run libs dirs fmt test coverage test-san test-integration mutation mutation-auto coverage-integration web web-libs web-serve web-clean web-zip

all: dirs libs game

run: all
	$(BIN)/game

libs:
	cd include/raylib/src && make -j PLATFORM=$(RAYLIB_PLATFORM) CC=clang
	cd include/flecs && \
		env -u LDFLAGS -u CFLAGS -u CPPFLAGS -u CXXFLAGS \
		cmake -G "Unix Makefiles" . -DFLECS_SHARED=OFF -DFLECS_STATIC=ON && \
		make -j
	cd include/JoltC && \
		env -u LDFLAGS -u CFLAGS -u CPPFLAGS -u CXXFLAGS \
		cmake -G "Unix Makefiles" -B build \
			-DCMAKE_BUILD_TYPE=Release \
			-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
			-DINTERPROCEDURAL_OPTIMIZATION=OFF && \
		cmake --build build -j

dirs:
	mkdir -p ./$(BIN)

game: $(OBJ)
	$(CXX) -o $(BIN)/game $^ $(LDFLAGS)

%.o: %.c
	$(CC) -c $(CFLAGS) $< -o $@

# --- web --------------------------------------------------------------------

web-libs:
	env -u LDFLAGS -u CFLAGS -u CPPFLAGS -u CXXFLAGS \
		emcmake cmake -G "Unix Makefiles" -S include/raylib -B include/raylib/build-web \
			-DPLATFORM=Web -DBUILD_EXAMPLES=OFF -DCMAKE_BUILD_TYPE=Release
	cmake --build include/raylib/build-web -j
	env -u LDFLAGS -u CFLAGS -u CPPFLAGS -u CXXFLAGS \
		emcmake cmake -G "Unix Makefiles" -S include/flecs -B include/flecs/build-web \
			-DFLECS_SHARED=OFF -DFLECS_STATIC=ON -DCMAKE_BUILD_TYPE=Release
	cmake --build include/flecs/build-web -j
	env -u LDFLAGS -u CFLAGS -u CPPFLAGS -u CXXFLAGS \
		emcmake cmake -G "Unix Makefiles" -S include/JoltC -B include/JoltC/build-web \
			-DCMAKE_BUILD_TYPE=Release -DINTERPROCEDURAL_OPTIMIZATION=OFF
	cmake --build include/JoltC/build-web -j

web: $(WEB_OBJ) src/shell.html
	em++ -o $(WEB_DIR)/index.html $(WEB_OBJ) $(WEB_LDFLAGS)

$(WEB_DIR)/obj/%.o: %.c
	@mkdir -p $(dir $@)
	emcc -c $(WEB_CFLAGS) $< -o $@

# itch.io: upload this zip as an HTML game; index.html must sit at the zip root.
WEB_ZIP = $(BIN)/friday13th-web.zip

web-zip: web
	@mkdir -p $(BIN)
	rm -f $(WEB_ZIP)
	cd $(WEB_DIR) && zip -9 ../$(WEB_ZIP) index.html index.js index.wasm index.data
	@unzip -l $(WEB_ZIP)

web-serve:
	cd $(WEB_DIR) && python3 -m http.server 8080

web-clean:
	rm -rf $(WEB_DIR)

# --- tests --------------------------------------------------------------------
#   make test       build and run the unit tests in tests/ (docs/LO1-requirements.md)
#   make coverage   rebuild the tests with gcc --coverage, run them and write a
#                   line/branch summary to bin/coverage.txt (gcov)
#   make test-san   run the tests under AddressSanitizer + UBSan (Linux/macOS/CI;
#                   MinGW does not ship the sanitizer runtimes)
# Tests link only the source files under test. flecs is compiled from its
# single-file distribution and raylib/render calls are link-time stubs
# (tests/stubs_render.c), so no window, GPU or `make libs` is needed.

TESTS = arena arena_oom health withdrawal pistol game_outcome map_layout collector enemy_fsm

# Sources each test links against (besides tests/test_<name>.c)
test_arena_SRC        = src/memory/arena.c
test_health_SRC       = src/game/character/health.c tests/stubs_render.c
test_health_FLECS     = 1
test_withdrawal_SRC   = src/game/player/withdrawal_stage.c
test_pistol_SRC       = src/game/weapons/pistol_logic.c
test_game_outcome_SRC = src/game/core/outcome.c
test_map_layout_SRC   = src/game/core/map_spawns.c
test_collector_SRC    = src/game/player/collector_logic.c
test_enemy_fsm_SRC    = src/game/enemy/enemy_fsm.c
test_arena_oom_SRC    = src/memory/arena.c
# Per-test extra link flags: route malloc through a failing wrapper (fault injection)
test_arena_oom_LDFLAGS = -Wl,--wrap=malloc

TEST_OUT    ?= $(BIN)/tests
TEST_CC     ?= $(CC)
TEST_EXTRA  ?=
TEST_CFLAGS  = -std=c23 -g -O0 -Wall -Wextra $(TEST_EXTRA)
TEST_CFLAGS += -Iinclude/raylib/src -Iinclude/flecs/include -Isrc -Isrc/game -Itests
ifneq ($(findstring _NT,$(UNAME_S)),)
    TEST_LIBS = -lws2_32 -ldbghelp
else
    TEST_LIBS = -lm -lpthread
endif

TEST_EXES = $(TESTS:%=$(TEST_OUT)/test_%)

test: $(TEST_EXES)
	@status=0; for t in $^; do echo; ./$$t || status=1; done; exit $$status

$(TEST_OUT):
	mkdir -p $(TEST_OUT)

# flecs itself is never instrumented (coverage/sanitizers target our code only)
$(TEST_OUT)/flecs.o: include/flecs/distr/flecs.c | $(TEST_OUT)
	$(TEST_CC) -c -std=gnu99 -O1 -w $< -o $@

define TEST_RULE
$(TEST_OUT)/test_$(1): tests/test_$(1).c $$(test_$(1)_SRC) tests/test.h $$(if $$(test_$(1)_FLECS),$(TEST_OUT)/flecs.o) | $(TEST_OUT)
	$$(TEST_CC) $$(TEST_CFLAGS) $$(filter %.c %.o,$$^) $$(TEST_LIBS) $$(test_$(1)_LDFLAGS) -o $$@
endef
$(foreach t,$(TESTS),$(eval $(call TEST_RULE,$(t))))

COV_OUT = $(BIN)/tests-cov

coverage:
	rm -f $(COV_OUT)/*.gcda
	$(MAKE) --no-print-directory test TEST_OUT=$(COV_OUT) TEST_CC=gcc TEST_EXTRA=--coverage
	@gcov -b -n $(COV_OUT)/*.gcno 2>/dev/null \
		| grep -A4 "^File 'src/.*\.c'" | grep -v '^--$$' > $(BIN)/coverage.txt
	@echo; echo "== coverage (src/ files linked into tests) =="; cat $(BIN)/coverage.txt

# Integration tests run against the real engine libraries, so they need
# `make libs` first. They are kept out of `make test` so the unit suite stays
# dependency-free (fast, and runnable in CI without building Jolt/raylib).
INTEG_OUT = $(BIN)/tests-integration
# LDFLAGS already carries PLATFORM_LIBS when MSYSTEM/uname is recognised;
# otherwise (e.g. a MINGW64 shell) fall back to the Windows libs.
INTEG_LIBS =
ifeq ($(strip $(PLATFORM_LIBS)),)
ifneq ($(findstring _NT,$(UNAME_S)),)
    INTEG_LIBS = -lopengl32 -lgdi32 -lwinmm -lws2_32 -ldbghelp
endif
endif

test-integration: $(INTEG_OUT)/test_physics
	@echo; ./$<

$(INTEG_OUT)/test_physics: tests/test_physics.c src/game/core/physics.c src/memory/arena.c tests/test.h
	mkdir -p $(INTEG_OUT)
	$(CC) -c $(CFLAGS) -Itests tests/test_physics.c -o $(INTEG_OUT)/test_physics.o
	$(CC) -c $(CFLAGS) src/game/core/physics.c -o $(INTEG_OUT)/physics.o
	$(CC) -c $(CFLAGS) src/memory/arena.c -o $(INTEG_OUT)/arena.o
	$(CXX) -o $@ $(INTEG_OUT)/test_physics.o $(INTEG_OUT)/physics.o $(INTEG_OUT)/arena.o \
		$(LDFLAGS) $(INTEG_LIBS)

# Coverage of real game code (physics.c) via the integration tests, using clang
# source-based coverage + llvm-cov. gcc can't compile the JoltC headers, so gcov
# isn't an option here. On MinGW this needs the compiler-rt, llvm-tools and lld
# packages (GNU ld can't place the coverage sections in a PE image).
ICOV_OUT   = $(BIN)/tests-integration-cov
ICOV_FLAGS = -std=c23 -g -O0 -w -fprofile-instr-generate -fcoverage-mapping \
             -Iinclude/raylib/src -Iinclude/flecs/include -Iinclude/JoltC -Isrc -Isrc/game -Itests
ICOV_EXE   = $(ICOV_OUT)/test_physics
ifneq ($(findstring _NT,$(UNAME_S)),)
    ICOV_LD  = -fuse-ld=lld
    ICOV_EXE := $(ICOV_EXE).exe
endif

coverage-integration:
	mkdir -p $(ICOV_OUT)
	$(CC) -c $(ICOV_FLAGS) tests/test_physics.c -o $(ICOV_OUT)/test_physics.o
	$(CC) -c $(ICOV_FLAGS) src/game/core/physics.c -o $(ICOV_OUT)/physics.o
	$(CC) -c $(ICOV_FLAGS) src/memory/arena.c -o $(ICOV_OUT)/arena.o
	$(CXX) $(ICOV_LD) -fprofile-instr-generate -o $(ICOV_EXE) \
		$(ICOV_OUT)/test_physics.o $(ICOV_OUT)/physics.o $(ICOV_OUT)/arena.o $(LDFLAGS) $(INTEG_LIBS)
	LLVM_PROFILE_FILE=$(ICOV_OUT)/physics.profraw ./$(ICOV_EXE)
	llvm-profdata merge -o $(ICOV_OUT)/physics.profdata $(ICOV_OUT)/physics.profraw
	llvm-cov report $(ICOV_EXE) -instr-profile=$(ICOV_OUT)/physics.profdata \
		-show-functions src/game/core/physics.c > $(BIN)/coverage-integration.txt
	llvm-cov report $(ICOV_EXE) -instr-profile=$(ICOV_OUT)/physics.profdata \
		src/game/core/physics.c | tee -a $(BIN)/coverage-integration.txt

# Hand-seeded mutation analysis of the unit-tested code; report in bin/mutation.txt.
# Fails below MUTATION_GATE percent (the LO4 target), so CI can use it as a gate.
MUTATION_GATE ?= 90
PYTHON ?= python
mutation: test
	$(PYTHON) tests/mutation/run_mutants.py --min-score $(MUTATION_GATE)

# Systematic relational-operator mutants over the same files; bin/mutation-auto.txt
mutation-auto: test
	$(PYTHON) tests/mutation/run_mutants.py --auto

test-san:
	$(MAKE) --no-print-directory test TEST_OUT=$(BIN)/tests-san \
		TEST_EXTRA="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"

# --- clean / tools ------------------------------------------------------------

clean: clean-raylib clean-flecs
	rm -rf $(BIN) $(OBJ) $(OBJ:.o=.d)

clean-raylib:
	-cd include/raylib/src && make clean
	rm -f include/raylib/src/libraylib.a

clean-flecs:
	-cd include/flecs && cmake --build . --target clean
	rm -rf include/flecs/CMakeFiles
	rm -f  include/flecs/CMakeCache.txt
	rm -f  include/flecs/Makefile
	rm -f  include/flecs/cmake_install.cmake
	rm -f  include/flecs/*.a
	rm -f  include/flecs/*.so
	rm -f  include/flecs/*.dylib

clean-libs: clean-raylib clean-flecs
	rm -rf include/raylib/build-web include/flecs/build-web include/JoltC/build-web

fmt:
	clang-format -i $(shell find src -name '*.c' -o -name '*.h')

-include $(OBJ:.o=.d)
-include $(WEB_OBJ:.o=.d)
