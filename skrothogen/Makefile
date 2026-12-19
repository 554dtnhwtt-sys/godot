# Skrothögen - bygg för linux, windows och web.
#
#   make linux     -> dist/skrothogen-linux            (g++, X11, OpenGL 3.3)
#   make windows   -> dist/skrothogen.exe              (MinGW-w64, statiskt länkad)
#   make web       -> dist/web/index.html           (Emscripten, en enda fil, ren JS)
#   make sim       -> build/sim/skrothogen-sim         (spellogik utan grafik + botar)
#   make test      -> tester med -fsanitize=address,undefined
#   make assets    -> genererar src/app/assets_gen.h från assets/
#   make all       -> linux windows web
#
# raylib hämtas automatiskt från Go-proxyn (tools/fetch_raylib.sh).

RAYLIB_DIR  := third_party/raylib/src
RL_MODULES  := rcore rshapes rtextures rtext
RL_DEFS     := -DSUPPORT_MODULE_RMODELS=0 -DSUPPORT_MODULE_RAUDIO=0 \
               -DSUPPORT_FILEFORMAT_GIF=0 -DSUPPORT_FILEFORMAT_QOI=0 \
               -DSUPPORT_FILEFORMAT_DDS=0 -DSUPPORT_FILEFORMAT_JPG=0 \
               -DSUPPORT_CLIPBOARD_IMAGE=0 -DSUPPORT_SCREEN_CAPTURE=1

CORE_SRC    := $(wildcard src/core/*.cpp)
APP_SRC     := $(wildcard src/app/*.cpp)
CXXSTD      := -std=c++17
WARN        := -Wall -Wextra
INC         := -Isrc

EMSDK_ENV   ?= $(firstword $(wildcard $(EMSDK)/emsdk_env.sh) $(wildcard $(HOME)/emsdk/emsdk_env.sh))

.PHONY: all linux windows web sim test test-quick assets clean distclean raylib balance

all: linux windows web

raylib: $(RAYLIB_DIR)/raylib.h
$(RAYLIB_DIR)/raylib.h:
	./tools/fetch_raylib.sh

# ---------------------------------------------------------------- linux
L_OBJ       := build/linux
L_CC        := gcc
L_CXX       := g++
L_RL_FLAGS  := -O2 -DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33 -D_GLFW_X11 -D_GNU_SOURCE \
               $(RL_DEFS) -I$(RAYLIB_DIR) -I$(RAYLIB_DIR)/external/glfw/include -w
L_RL_OBJS   := $(addprefix $(L_OBJ)/rl_,$(addsuffix .o,$(RL_MODULES) rglfw))
L_OBJS      := $(patsubst src/%.cpp,$(L_OBJ)/%.o,$(CORE_SRC) $(APP_SRC))

linux: dist/skrothogen-linux
dist/skrothogen-linux: $(L_RL_OBJS) $(L_OBJS)
	@mkdir -p dist
	$(L_CXX) -o $@ $^ -lGL -lm -lpthread -ldl -lrt -lX11 -s
	@echo "==> $@"

$(L_OBJ)/rl_%.o: $(RAYLIB_DIR)/%.c | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(L_CC) -c $< -o $@ $(L_RL_FLAGS)

$(L_OBJ)/%.o: src/%.cpp $(wildcard src/core/*.h src/app/*.h) | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(L_CXX) $(CXXSTD) $(WARN) -O2 $(INC) -I$(RAYLIB_DIR) -c $< -o $@

# ---------------------------------------------------------------- windows
W_OBJ       := build/windows
W_CC        := x86_64-w64-mingw32-gcc
W_CXX       := x86_64-w64-mingw32-g++
W_RL_FLAGS  := -O2 -DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33 -D_GLFW_WIN32 \
               $(RL_DEFS) -I$(RAYLIB_DIR) -I$(RAYLIB_DIR)/external/glfw/include -w
W_RL_OBJS   := $(addprefix $(W_OBJ)/rl_,$(addsuffix .o,$(RL_MODULES) rglfw))
W_OBJS      := $(patsubst src/%.cpp,$(W_OBJ)/%.o,$(CORE_SRC) $(APP_SRC))

windows: dist/skrothogen.exe
dist/skrothogen.exe: $(W_RL_OBJS) $(W_OBJS)
	@mkdir -p dist
	$(W_CXX) -o $@ $^ -static -static-libgcc -static-libstdc++ -mwindows \
	    -lopengl32 -lgdi32 -lwinmm -lole32 -lshell32 -s
	@echo "==> $@"

$(W_OBJ)/rl_%.o: $(RAYLIB_DIR)/%.c | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(W_CC) -c $< -o $@ $(W_RL_FLAGS)

$(W_OBJ)/%.o: src/%.cpp $(wildcard src/core/*.h src/app/*.h) | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(W_CXX) $(CXXSTD) $(WARN) -O2 $(INC) -I$(RAYLIB_DIR) -c $< -o $@

# ---------------------------------------------------------------- web
# Kräver Emscripten (emcc i PATH, eller EMSDK satt).
# -sWASM=0 -sSINGLE_FILE=1 -sDYNAMIC_EXECUTION=0: ren JavaScript i en fil, så
# att sidan fungerar även där en strikt CSP blockerar WebAssembly.
E_OBJ       := build/web
EMCC        := emcc
EMXX        := em++
E_RL_FLAGS  := -Os -DPLATFORM_WEB -DGRAPHICS_API_OPENGL_ES2 $(RL_DEFS) -I$(RAYLIB_DIR) -w
E_RL_OBJS   := $(addprefix $(E_OBJ)/rl_,$(addsuffix .o,$(RL_MODULES)))
E_OBJS      := $(patsubst src/%.cpp,$(E_OBJ)/%.o,$(CORE_SRC) $(APP_SRC))
E_LINK      := -sUSE_GLFW=3 -sWASM=0 -sSINGLE_FILE=1 -sDYNAMIC_EXECUTION=0 \
               -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=1048576 \
               -sEXPORTED_RUNTIME_METHODS=ccall -sENVIRONMENT=web \
               --shell-file web/shell.html -Os

web: dist/web/index.html
dist/web/index.html: $(E_RL_OBJS) $(E_OBJS) web/shell.html
	@mkdir -p dist/web
	$(EMXX) -o $@ $(E_RL_OBJS) $(E_OBJS) $(E_LINK)
	@echo "==> $@"

$(E_OBJ)/rl_%.o: $(RAYLIB_DIR)/%.c | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(EMCC) -c $< -o $@ $(E_RL_FLAGS)

$(E_OBJ)/%.o: src/%.cpp $(wildcard src/core/*.h src/app/*.h) | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(EMXX) $(CXXSTD) $(WARN) -Os -DPLATFORM_WEB $(INC) -I$(RAYLIB_DIR) -c $< -o $@

# ---------------------------------------------------------------- headless
# Spellogiken byggs här helt utan raylib.
SAN         := -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined

sim: build/sim/skrothogen-sim
build/sim/skrothogen-sim: $(CORE_SRC) tools/sim.cpp $(wildcard src/core/*.h)
	@mkdir -p build/sim
	g++ $(CXXSTD) $(WARN) -O2 $(INC) -o $@ $(CORE_SRC) tools/sim.cpp

build/test/skrothogen-test: $(CORE_SRC) tests/test_main.cpp $(wildcard src/core/*.h)
	@mkdir -p build/test
	g++ $(CXXSTD) $(WARN) -O1 -g $(SAN) $(INC) -o $@ $(CORE_SRC) tests/test_main.cpp

test: build/test/skrothogen-test
	./build/test/skrothogen-test

balance: sim
	./build/sim/skrothogen-sim --games 200 --difficulty 0
	./build/sim/skrothogen-sim --games 200 --difficulty 2

# ---------------------------------------------------------------- assets
assets:
	python3 tools/make_assets.py

clean:
	rm -rf build

distclean: clean
	rm -rf dist third_party/raylib
