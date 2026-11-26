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

.PHONY: all clean run libs dirs fmt web web-libs web-serve web-clean web-zip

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
