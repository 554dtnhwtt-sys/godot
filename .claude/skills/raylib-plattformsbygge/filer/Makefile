# MALL från Potato Mountain. Byt "skrothogen" mot ditt programnamn. DECOR_MODELS,
# ASSET_FILES och sökvägarna till assets/ hör till det projektet: anpassa dem.
# Kräver tools/fetch_raylib.sh, tools/rglfw.c, tools/embed_assets.py och web/shell.html.

# Skrothögen - bygg för linux, windows och web.
#
#   make linux     -> dist/skrothogen-linux            (g++, X11, OpenGL 3.3)
#   make windows   -> dist/skrothogen.exe              (MinGW-w64, statiskt länkad)
#   make web       -> dist/web/index.html           (Emscripten, WebGL 2, en enda fil, ren JS)
#   make sim       -> build/sim/skrothogen-sim         (spellogik utan grafik + botar)
#   make test      -> tester med -fsanitize=address,undefined
#   make assets    -> bäddar in modeller och typsnitt (build/gen/embedded_assets.cpp)
#   make all       -> linux windows web
#
# raylib hämtas automatiskt från Go-proxyn (tools/fetch_raylib.sh).

RAYLIB_DIR  := third_party/raylib/src
RL_MODULES  := rcore rshapes rtextures rtext rmodels raudio
# Ljudet räknas fram i koden (src/app/sound.cpp), så inga ljudformat behövs.
RL_DEFS     := -DSUPPORT_MODULE_RMODELS=1 -DSUPPORT_MODULE_RAUDIO=1 \
               -DSUPPORT_FILEFORMAT_WAV=0 -DSUPPORT_FILEFORMAT_OGG=0 -DSUPPORT_FILEFORMAT_MP3=0 \
               -DSUPPORT_FILEFORMAT_QOA=0 -DSUPPORT_FILEFORMAT_XM=0 -DSUPPORT_FILEFORMAT_MOD=0 \
               -DSUPPORT_FILEFORMAT_GLTF=1 -DSUPPORT_FILEFORMAT_OBJ=0 \
               -DSUPPORT_FILEFORMAT_MTL=0 -DSUPPORT_FILEFORMAT_IQM=0 \
               -DSUPPORT_FILEFORMAT_VOX=0 -DSUPPORT_FILEFORMAT_M3D=0 \
               -DSUPPORT_FILEFORMAT_GIF=0 -DSUPPORT_FILEFORMAT_QOI=0 \
               -DSUPPORT_FILEFORMAT_DDS=0 -DSUPPORT_FILEFORMAT_JPG=1 \
               -DSUPPORT_CLIPBOARD_IMAGE=0 -DSUPPORT_SCREEN_CAPTURE=1

CORE_SRC    := $(wildcard src/core/*.cpp)
APP_SRC     := $(wildcard src/app/*.cpp)
APP_HDR     := $(wildcard src/core/*.h src/app/*.h)

# Tillgångar som bäddas in i binären. Modeller som nämns i src/core/content.cpp
# tas med automatiskt; här listas bara dekor som appen ritar (samma lista som
# PILE_FACTORY_DECOR i src/app/pile.cpp, plus några äldre).
DECOR_MODELS := warning-traffic box-large box-long cone \
                pipe-large-long pipe-large-bend pipe-large-valve cog-b cog-c box-wide piston-square \
                screen-flat lever-double robot-arm-a
GEN_ASSETS  := build/gen/embedded_assets.cpp
ASSET_FILES := $(wildcard assets/kenney/factory-kit/*.glb) assets/kenney/factory-kit/Textures/colormap.png \
               $(wildcard assets/fonts/*.ttf) src/core/content.cpp tools/embed_assets.py Makefile \
               assets/env/models.txt $(wildcard assets/env/*/*.glb) $(wildcard assets/env/tex/*)
CXXSTD      := -std=c++17
WARN        := -Wall -Wextra
INC         := -Isrc

EMSDK_ENV   ?= $(firstword $(wildcard $(EMSDK)/emsdk_env.sh) $(wildcard $(HOME)/emsdk/emsdk_env.sh))

.PHONY: all linux windows web sim test test-quick assets clean distclean raylib balance

$(GEN_ASSETS): $(ASSET_FILES)
	python3 tools/embed_assets.py $@ $(DECOR_MODELS)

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
L_OBJS      := $(patsubst src/%.cpp,$(L_OBJ)/%.o,$(CORE_SRC) $(APP_SRC)) $(L_OBJ)/gen/embedded_assets.o

linux: dist/skrothogen-linux
dist/skrothogen-linux: $(L_RL_OBJS) $(L_OBJS)
	@mkdir -p dist
	$(L_CXX) -o $@ $^ -lGL -lm -lpthread -ldl -lrt -lX11 -s
	@echo "==> $@"

$(L_OBJ)/rl_%.o: $(RAYLIB_DIR)/%.c | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(L_CC) -c $< -o $@ $(L_RL_FLAGS)

$(L_OBJ)/%.o: src/%.cpp $(APP_HDR) | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(L_CXX) $(CXXSTD) $(WARN) -O2 $(INC) -isystem $(RAYLIB_DIR) -c $< -o $@

$(L_OBJ)/gen/embedded_assets.o: $(GEN_ASSETS)
	@mkdir -p $(dir $@)
	$(L_CXX) $(CXXSTD) -O0 $(INC) -c $< -o $@

# ---------------------------------------------------------------- windows
W_OBJ       := build/windows
W_CC        := x86_64-w64-mingw32-gcc
W_CXX       := x86_64-w64-mingw32-g++
W_RL_FLAGS  := -O2 -DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33 -D_GLFW_WIN32 \
               $(RL_DEFS) -I$(RAYLIB_DIR) -I$(RAYLIB_DIR)/external/glfw/include -w
W_RL_OBJS   := $(addprefix $(W_OBJ)/rl_,$(addsuffix .o,$(RL_MODULES) rglfw))
W_OBJS      := $(patsubst src/%.cpp,$(W_OBJ)/%.o,$(CORE_SRC) $(APP_SRC)) $(W_OBJ)/gen/embedded_assets.o

windows: dist/skrothogen.exe
dist/skrothogen.exe: $(W_RL_OBJS) $(W_OBJS)
	@mkdir -p dist
	$(W_CXX) -o $@ $^ -static -static-libgcc -static-libstdc++ -mwindows \
	    -lopengl32 -lgdi32 -lwinmm -lole32 -lshell32 -s
	@echo "==> $@"

$(W_OBJ)/rl_%.o: $(RAYLIB_DIR)/%.c | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(W_CC) -c $< -o $@ $(W_RL_FLAGS)

$(W_OBJ)/%.o: src/%.cpp $(APP_HDR) | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(W_CXX) $(CXXSTD) $(WARN) -O2 $(INC) -isystem $(RAYLIB_DIR) -c $< -o $@

$(W_OBJ)/gen/embedded_assets.o: $(GEN_ASSETS)
	@mkdir -p $(dir $@)
	$(W_CXX) $(CXXSTD) -O0 $(INC) -c $< -o $@

# ---------------------------------------------------------------- web
# Kräver Emscripten (emcc i PATH, eller EMSDK satt).
# -sWASM=0 -sSINGLE_FILE=1 -sDYNAMIC_EXECUTION=0: ren JavaScript i en fil, så
# att sidan fungerar även där en strikt CSP blockerar WebAssembly.
# -sMINIFY_HTML=0: behåll <!DOCTYPE html> som det står i web/shell.html.
E_OBJ       := build/web
EMCC        := emcc
EMXX        := em++
E_RL_FLAGS  := -Os -DPLATFORM_WEB -DGRAPHICS_API_OPENGL_ES3 $(RL_DEFS) -I$(RAYLIB_DIR) -w
E_RL_OBJS   := $(addprefix $(E_OBJ)/rl_,$(addsuffix .o,$(RL_MODULES)))
E_OBJS      := $(patsubst src/%.cpp,$(E_OBJ)/%.o,$(CORE_SRC) $(APP_SRC)) $(E_OBJ)/gen/embedded_assets.o
E_LINK      := -sUSE_GLFW=3 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sWASM=0 -sSINGLE_FILE=1 -sDYNAMIC_EXECUTION=0 \
               -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=1048576 \
               -sEXPORTED_RUNTIME_METHODS=ccall -sENVIRONMENT=web \
               -sMINIFY_HTML=0 --shell-file web/shell.html -Os

web: dist/web/index.html
dist/web/index.html: $(E_RL_OBJS) $(E_OBJS) web/shell.html
	@mkdir -p dist/web
	$(EMXX) -o $@ $(E_RL_OBJS) $(E_OBJS) $(E_LINK)
	@echo "==> $@"

$(E_OBJ)/rl_%.o: $(RAYLIB_DIR)/%.c | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(EMCC) -c $< -o $@ $(E_RL_FLAGS)

$(E_OBJ)/%.o: src/%.cpp $(APP_HDR) | $(RAYLIB_DIR)/raylib.h
	@mkdir -p $(dir $@)
	$(EMXX) $(CXXSTD) $(WARN) -Os -DPLATFORM_WEB $(INC) -isystem $(RAYLIB_DIR) -c $< -o $@

$(E_OBJ)/gen/embedded_assets.o: $(GEN_ASSETS)
	@mkdir -p $(dir $@)
	$(EMXX) $(CXXSTD) -O0 $(INC) -c $< -o $@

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
	./build/sim/skrothogen-sim
	./build/sim/skrothogen-sim --reaction 0.5
	./build/sim/skrothogen-sim --reaction 1.0
	./build/sim/skrothogen-sim --pile 2000 --minutes 120

# ---------------------------------------------------------------- assets
assets: $(GEN_ASSETS)

clean:
	rm -rf build

distclean: clean
	rm -rf dist third_party/raylib
