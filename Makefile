# OpenBC Makefile
# Supports native Linux/macOS builds and cross-compile to Win32 via MinGW.
# Cross-compile:  make PLATFORM=Windows
# Native:         make  (or make PLATFORM=Linux / make PLATFORM=Darwin)

PLATFORM ?= $(shell uname -s 2>/dev/null || echo Windows)

ifeq ($(PLATFORM),Windows)
    CC       := i686-w64-mingw32-gcc
    CXX      := i686-w64-mingw32-g++
    EXE      := .exe
    NET_LIBS := -lws2_32
    DL_LIBS  :=
    TIMER_LIBS := -lwinmm
    POSIX_DEFS :=
else
    CC       := cc
    CXX      := c++
    EXE      :=
    NET_LIBS :=
    TIMER_LIBS :=
    # macOS: dlopen lives in libSystem (always linked); Linux needs -ldl
    ifeq ($(PLATFORM),Darwin)
        DL_LIBS :=
    else
        DL_LIBS := -ldl
    endif
    # Expose POSIX.1-2008 + BSD extensions (getaddrinfo, usleep, opendir, DT_*)
    POSIX_DEFS := -D_DEFAULT_SOURCE
endif

# What newer compilers refuse is an error with older ones too.
REFUSED  := -Werror=implicit-function-declaration -Werror=implicit-int \
            -Werror=int-conversion -Werror=incompatible-pointer-types
# Apple's clang refuses a const handed to a pointer that may write; gcc only warns unless told.
ifeq (,$(findstring clang,$(shell $(CC) --version)))
    REFUSED += -Werror=discarded-qualifiers -Werror=discarded-array-qualifiers
endif
CFLAGS   := -std=c11 -Wall -Wextra -Wpedantic $(REFUSED) -Wframe-larger-than=1000000 -Iinclude -Isrc -g -O2 $(POSIX_DEFS)
DEPFLAGS  = -MMD -MP -MF $(@:.o=.d)
LDFLAGS  :=
LDLIBS   := -lm
ifneq ($(PLATFORM),Windows)
    LDLIBS += -pthread    # the telemetry sender
endif
# When cross-compiling (PLATFORM=Windows), use a MinGW-targeted pkg-config
# wrapper (for example, PKG_CONFIG=i686-w64-mingw32-pkg-config), or provide
# SDL3_CFLAGS/SDL3_LIBS/BGFX_LIBS manually.
PKG_CONFIG ?= pkg-config

# Build directory
BUILD    := build

# Python for the lab's tools and tests. Windows itself has no python3.
PYTHON   ?= $(if $(filter Windows_NT,$(OS)),python,python3)

# Source files by component
CHECKSUM_SRC := src/shared/checksum/string_hash.c src/shared/checksum/file_hash.c src/shared/checksum/hash_tables.c src/shared/checksum/manifest.c
PROTOCOL_SRC := src/shared/protocol/cipher.c src/shared/protocol/buffer.c src/shared/protocol/opcodes.c src/shared/protocol/handshake.c src/shared/protocol/game_events.c src/shared/protocol/game_builders.c src/shared/protocol/client_transport.c src/shared/protocol/client_fix.c
SERVER_NET_SRC := src/server/network/net.c src/server/network/peer.c src/server/network/transport.c src/server/network/gamespy.c src/server/network/reliable.c src/server/network/inbox.c src/server/network/master.c src/server/network/access.c
JSON_SRC     := src/shared/json/json_parse.c src/shared/text/nearest.c
GAME_SRC     := src/shared/game/ship_data.c src/shared/game/ship_state.c src/shared/game/ship_power.c src/shared/game/movement.c src/shared/game/helm.c src/shared/game/combat.c src/shared/game/hull.c src/shared/game/hull_model.c src/shared/game/collision.c src/shared/game/tractor.c src/shared/game/torpedo_tracker.c src/shared/game/track.c src/shared/game/world.c src/shared/game/viewer_update.c src/shared/game/script_order.c
MANIFEST_SRC := tools/manifest.c
TOML_SRC     := src/toml/toml.c
CONFIG_SRC   := src/server/config.c
LOG_SRC      := src/server/log.c src/shared/log/writer.c src/shared/log/flood.c
NET_SHARED_SRC := src/shared/net/token_bucket.c
EVENT_BUS_SRC := src/server/event_bus.c
TELEMETRY_SRC := src/shared/telemetry/telemetry.c src/shared/telemetry/wire.c src/shared/telemetry/zstd/zstdenc.c
LUA_SRC := src/lua/runtime.c src/server/lua_module.c
MODULE_LOADER_SRC := src/server/module_loader.c src/server/handler_config.c $(LUA_SRC)
SCRIPT_SRC   := $(wildcard src/server/script/*.c)
SERVER_SRC   := src/modules/protocol.c src/server/mode_toml.c src/server/main.c src/server/server_state.c \
                src/server/server_send.c src/server/server_handshake.c \
                src/server/server_dispatch.c src/server/server_stats.c \
                src/server/server_track.c src/server/server_door.c src/server/server_updates.c src/server/server_ships.c src/server/server_gunnery.c src/server/server_lab.c src/server/server_console.c src/server/server_tel.c src/server/server_mode.c src/server/server_captains.c src/server/server_scripts.c src/server/server_admin.c src/server/server_rcon.c src/server/server_random.c src/server/server_rotation.c src/server/server_dock.c src/server/shot_record.c src/server/server_script_game.c src/server/server_script_mission.c src/server/server_script_math.c src/server/server_script_ship.c src/server/server_script_helm.c src/server/server_script_orders.c src/server/server_script_native.c src/server/server_script_guns.c src/server/server_script_events.c src/server/server_script_parts.c src/server/server_script_story.c \
                $(MODULE_LOADER_SRC) $(SCRIPT_SRC)

BOT_LIB_SRC  := src/bot/bot_client.c src/bot/bot_ship.c src/bot/bot_mind.c src/bot/bot_orders.c src/bot/bot_warp.c
BOT_SRC      := src/bot/main.c $(BOT_LIB_SRC)
REPLAY_SRC   := src/bot/replay.c src/bot/bot_client.c

CLIENT_BACKEND ?= noop
SDL3_CFLAGS ?=
SDL3_LIBS ?=
BGFX_CFLAGS ?=
BGFX_LIBS ?=
CLIENT_CFLAGS :=
CLIENT_LDLIBS :=
CLIENT_LINK := $(CC)
CLIENT_SRC := src/client/main.c
SDL3_CFLAGS_RESOLVED :=
SDL3_LIBS_RESOLVED :=

ifeq ($(CLIENT_BACKEND),sdl3-bgfx)
CLIENT_SRC += src/client/client_backend_sdl3_bgfx.c
ifneq ($(strip $(SDL3_CFLAGS)),)
SDL3_CFLAGS_RESOLVED := $(SDL3_CFLAGS)
else
SDL3_CFLAGS_RESOLVED := $(shell $(PKG_CONFIG) --cflags sdl3 2>/dev/null)
endif
ifneq ($(strip $(SDL3_LIBS)),)
SDL3_LIBS_RESOLVED := $(SDL3_LIBS)
else
SDL3_LIBS_RESOLVED := $(shell $(PKG_CONFIG) --libs sdl3 2>/dev/null)
endif
CLIENT_CFLAGS += $(SDL3_CFLAGS_RESOLVED) $(BGFX_CFLAGS) -DOPENBC_CLIENT_SDL3_BGFX
CLIENT_LDLIBS += $(SDL3_LIBS_RESOLVED) $(BGFX_LIBS)
CLIENT_LINK := $(CXX)
else ifeq ($(CLIENT_BACKEND),noop)
CLIENT_SRC += src/client/client_backend_noop.c
else
$(error Unsupported CLIENT_BACKEND='$(CLIENT_BACKEND)'. Use 'noop' or 'sdl3-bgfx')
endif

# Object files
CHECKSUM_OBJ := $(CHECKSUM_SRC:%.c=$(BUILD)/%.o)
PROTOCOL_OBJ := $(PROTOCOL_SRC:%.c=$(BUILD)/%.o)
SERVER_NET_OBJ := $(SERVER_NET_SRC:%.c=$(BUILD)/%.o)
JSON_OBJ     := $(JSON_SRC:%.c=$(BUILD)/%.o)
GAME_OBJ     := $(GAME_SRC:%.c=$(BUILD)/%.o)
MANIFEST_OBJ := $(MANIFEST_SRC:%.c=$(BUILD)/%.o)
TOML_OBJ     := $(TOML_SRC:%.c=$(BUILD)/%.o)
CONFIG_OBJ   := $(CONFIG_SRC:%.c=$(BUILD)/%.o)
LOG_OBJ      := $(LOG_SRC:%.c=$(BUILD)/%.o)
NET_SHARED_OBJ := $(NET_SHARED_SRC:%.c=$(BUILD)/%.o)
TELEMETRY_OBJ := $(TELEMETRY_SRC:%.c=$(BUILD)/%.o)
EVENT_BUS_OBJ := $(EVENT_BUS_SRC:%.c=$(BUILD)/%.o)
MODULE_LOADER_OBJ := $(MODULE_LOADER_SRC:%.c=$(BUILD)/%.o)
SERVER_OBJ   := $(SERVER_SRC:%.c=$(BUILD)/%.o)
SCRIPT_OBJ   := $(SCRIPT_SRC:%.c=$(BUILD)/%.o)
CLIENT_OBJ   := $(CLIENT_SRC:%.c=$(BUILD)/%.o)
BOT_LIB_OBJ  := $(BOT_LIB_SRC:%.c=$(BUILD)/%.o)
BOT_OBJ      := $(BOT_SRC:%.c=$(BUILD)/%.o)
REPLAY_OBJ   := $(REPLAY_SRC:%.c=$(BUILD)/%.o)

# All library objects (everything except tools and server main)
SHARED_OBJ   := $(CHECKSUM_OBJ) $(PROTOCOL_OBJ) $(JSON_OBJ) $(GAME_OBJ) $(LOG_OBJ) $(NET_SHARED_OBJ) $(TELEMETRY_OBJ)
SERVER_LIB_OBJ := $(SHARED_OBJ) $(SERVER_NET_OBJ) $(EVENT_BUS_OBJ) $(TOML_OBJ) $(CONFIG_OBJ)
LIB_OBJ      := $(SERVER_LIB_OBJ)

# Test files
TEST_SRC     := $(wildcard tests/test_*.c)
TEST_BIN     := $(TEST_SRC:tests/%.c=$(BUILD)/tests/%$(EXE))

# Rebuild tests when a shared test header changes
$(TEST_BIN): $(wildcard tests/*.h) src/bot/world_view.h

# Targets
.DEFAULT_GOAL := all
.PHONY: all clean test tests test-fast test-lab server client bot check-client-config package test-package

all: $(BUILD)/openbc-hash$(EXE) $(BUILD)/openbc-server$(EXE) $(BUILD)/openbc-client$(EXE) $(BUILD)/openbc-bot$(EXE) $(BUILD)/openbc-replay$(EXE)

# --- Hash manifest tool ---
$(BUILD)/openbc-hash$(EXE): $(CHECKSUM_OBJ) $(PROTOCOL_OBJ) $(JSON_OBJ) $(LOG_OBJ) $(TELEMETRY_OBJ) $(MANIFEST_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS) $(NET_LIBS)

# --- Server binary ---
server: $(BUILD)/openbc-server$(EXE)

# Which build this is, for --version and the log: the commit and its date, with a + when
# files differ from it. From git in a checkout (under WSL the path a Windows worktree
# names its git folder by has to be turned into a Linux one); a source archive carries it
# in build_export.h. make BUILD_ID="..." says it by hand.
ifneq ($(wildcard .git),)
BUILD_ID ?= $(shell d=`sed -n 's/^gitdir: //p' .git 2>/dev/null`; case "$$d" in (?:*) d=`wslpath -u "$$d" 2>/dev/null`; if [ -n "$$d" ]; then export GIT_DIR="$$d" GIT_WORK_TREE=.; fi;; esac; id=`git log -1 --format="%h %cs" 2>/dev/null` && { c=`git status --porcelain -uno 2>/dev/null | head -c1`; echo "$$id$${c:++}"; })
endif

.PHONY: build-id
$(BUILD)/build_id.h: build-id
	@mkdir -p $(@D)
	@echo '#define OBC_BUILD_ID "$(BUILD_ID)"' | cmp -s - $@ || echo '#define OBC_BUILD_ID "$(BUILD_ID)"' > $@

MAIN_OBJS := $(BUILD)/src/server/main.o $(BUILD)/tests/ticks/main.o
$(MAIN_OBJS): $(BUILD)/build_id.h
$(MAIN_OBJS): CFLAGS += -I$(BUILD)

$(BUILD)/openbc-server$(EXE): $(SERVER_LIB_OBJ) $(SERVER_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS) $(NET_LIBS) $(TIMER_LIBS) $(DL_LIBS)

# --- Headless bot client ---
bot: $(BUILD)/openbc-bot$(EXE)

$(BUILD)/openbc-bot$(EXE): $(SHARED_OBJ) $(SERVER_NET_OBJ) $(BOT_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS) $(NET_LIBS)

# --- Plays the clients of a recorded game to a host ---
$(BUILD)/openbc-replay$(EXE): $(SHARED_OBJ) $(SERVER_NET_OBJ) $(REPLAY_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS) $(NET_LIBS)

# --- Why a player's phasers were silent, from their game's own trace (not in "all") ---
why-silent: $(BUILD)/openbc-why-silent$(EXE)
$(BUILD)/openbc-why-silent$(EXE): $(SHARED_OBJ) $(BUILD)/tools/why_silent.o
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS) $(NET_LIBS)
.PHONY: why-silent

# --- Launcher for the stock client (Windows only, like the client itself) ---
# Its clocks start near zero, so the game stays smooth on a PC that is up for days.
ifeq ($(PLATFORM),Windows)
PLAY_BIN := $(BUILD)/openbc-play$(EXE) $(BUILD)/openbc-clock.dll

$(BUILD)/openbc-play$(EXE): tools/steady_clock/launcher.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

CLOCK_SRC := $(addprefix tools/steady_clock/,clock_dll.c no_draw.c no_draw_device.c)

$(BUILD)/openbc-clock.dll: $(CLOCK_SRC) tools/steady_clock/no_draw.h tools/steady_clock/game_start.h
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -static-libgcc -o $@ $(CLOCK_SRC) -ldxguid -lgdi32 -lwinmm -lws2_32 -lrasapi32

all: $(PLAY_BIN)
endif

# --- Client binary ---
client: $(BUILD)/openbc-client$(EXE)

check-client-config:
ifeq ($(CLIENT_BACKEND),sdl3-bgfx)
	@if [ -z "$(strip $(SDL3_CFLAGS_RESOLVED))" ] || [ -z "$(strip $(SDL3_LIBS_RESOLVED))" ]; then \
		echo "CLIENT_BACKEND=sdl3-bgfx: SDL3 not found via pkg-config. Set both SDL3_CFLAGS and SDL3_LIBS manually."; \
		exit 1; \
	fi
	@if [ -z "$(strip $(BGFX_LIBS))" ]; then \
		echo "CLIENT_BACKEND=sdl3-bgfx: BGFX_LIBS must be set explicitly (bgfx has no pkg-config)."; \
		exit 1; \
	fi
else
	@true
endif

$(BUILD)/openbc-client$(EXE): check-client-config $(SHARED_OBJ) $(CLIENT_OBJ)
	@mkdir -p $(@D)
	$(CLIENT_LINK) $(CFLAGS) $(LDFLAGS) -o $@ $(SHARED_OBJ) $(CLIENT_OBJ) $(LDLIBS) $(NET_LIBS) $(CLIENT_LDLIBS)

# --- Test runner ---
test: $(TEST_BIN)
	@echo "=== Running tests ==="
	@pass=0; fail=0; \
	for t in $(TEST_BIN); do \
		printf "  %-40s " "$$(basename $$t)"; \
		if $$t > $(BUILD)/tests/said.txt 2>&1; then \
			echo "PASS"; pass=$$((pass+1)); \
		else \
			echo "FAIL (exit $$?), and said:"; cat $(BUILD)/tests/said.txt; \
			fail=$$((fail+1)); \
		fi; \
	done; \
	echo "=== $$pass passed, $$fail failed ===";\
	[ $$fail -eq 0 ]

# The same side by side, in a minute or two instead of ten
tests: $(TEST_BIN)

test-fast: tests
	$(PYTHON) -B tools/run_tests.py --build $(BUILD)

# One archive for this system, with its SHA-256 beside it, in $(BUILD)/package
package: server bot
	$(PYTHON) -B tools/package.py --build $(BUILD)

# Unpacks that archive into an empty folder and starts the server from there
test-package: server bot
	$(PYTHON) -B tests/test_package.py $(BUILD)

# Every Python test, and the records in docs/validation. Needs no build.
test-lab:
	$(PYTHON) -B tools/test_lab.py
	$(PYTHON) -B tools/test_shot_types.py

$(BUILD)/tests/test_mode_toml$(EXE): $(BUILD)/src/server/mode_toml.o
$(BUILD)/tests/test_handler_config$(EXE): $(BUILD)/src/server/handler_config.o
$(BUILD)/tests/test_lua_module$(EXE): $(LUA_SRC:%.c=$(BUILD)/%.o)

ifeq ($(PLATFORM),Darwin)
    MODULE_EXT := dylib
    MODULE_FLAGS := -dynamiclib -fPIC
else ifeq ($(PLATFORM),Windows)
    MODULE_EXT := dll
    MODULE_FLAGS := -shared
else
    MODULE_EXT := so
    MODULE_FLAGS := -shared -fPIC
endif

# The default server and the optional DLL use the same decoder.
$(BUILD)/src/modules/protocol.o: CFLAGS += -DOBC_BUILTIN
PROTOCOL_MODULE := $(BUILD)/modules/protocol.$(MODULE_EXT)
$(PROTOCOL_MODULE): src/modules/protocol.c src/shared/protocol/game_events.c src/shared/protocol/buffer.c $(wildcard include/openbc/*.h)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(MODULE_FLAGS) $(LDFLAGS) -o $@ $(filter %.c,$^) $(LDLIBS)

CHAT_MODULE := $(BUILD)/modules/chat.$(MODULE_EXT)
$(CHAT_MODULE): src/modules/chat.c $(wildcard include/openbc/*.h)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(MODULE_FLAGS) $(LDFLAGS) -o $@ $<

server all tests: $(PROTOCOL_MODULE) $(CHAT_MODULE)
$(BUILD)/tests/test_chat_module$(EXE): src/modules/chat.c
$(BUILD)/tests/test_join_flow$(EXE): | $(PROTOCOL_MODULE) $(CHAT_MODULE)
$(BUILD)/tests/test_protocol_module$(EXE): src/modules/protocol.c
$(BUILD)/tests/test_relay_shapes$(EXE): | $(PROTOCOL_MODULE) $(CHAT_MODULE) $(BUILD)/tests/binding.$(MODULE_EXT)

$(BUILD)/tests/binding.$(MODULE_EXT): tests/fixtures/binding.c include/openbc/module_api.h
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(MODULE_FLAGS) $(LDFLAGS) -o $@ $<

$(BUILD)/tests/test_module_loader$(EXE): | $(BUILD)/tests/binding.$(MODULE_EXT)

# test_module_loader needs module_loader.o + server_state.o (provides globals)
# in addition to LIB_OBJ. It also needs DL_LIBS for dlopen/dlclose.
$(BUILD)/tests/test_module_loader$(EXE): tests/test_module_loader.c $(LIB_OBJ) $(MODULE_LOADER_OBJ) $(BUILD)/src/server/server_state.o
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 $(LDFLAGS) -o $@ $(filter-out %.h,$^) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

# Smoke test: spawns server binary, no library linkage needed
$(BUILD)/tests/test_smoke_modules$(EXE): tests/test_smoke_modules.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 $(LDFLAGS) -o $@ $< $(LDLIBS)

# Starts itself through the launcher
$(BUILD)/tests/test_client_clock$(EXE): tests/test_client_clock.c $(PLAY_BIN)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 $(LDFLAGS) -o $@ $< $(if $(PLAY_BIN),-lddraw -ldxguid -lwinmm -lwsock32) $(LDLIBS)

# The bot test also builds spawn messages with the bot's own code
$(BUILD)/tests/test_bot$(EXE): tests/test_bot.c $(LIB_OBJ) $(BOT_LIB_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 $(LDFLAGS) -o $@ $(filter-out %.h,$^) $(LDLIBS) $(NET_LIBS)

# The bot's own program, compiled into the test
$(BUILD)/tests/test_bot_round$(EXE): tests/test_bot_round.c src/bot/main.c $(LIB_OBJ) $(BOT_LIB_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 $(LDFLAGS) -o $@ $(filter-out %.h src/bot/main.c,$^) $(LDLIBS) $(NET_LIBS)

# Runs the server's own code in the test, all but its main()
$(BUILD)/tests/test_server_door$(EXE): tests/test_server_door.c $(LIB_OBJ) $(filter-out $(BUILD)/src/server/main.o,$(SERVER_OBJ)) $(BUILD)/openbc-server$(EXE)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 $(LDFLAGS) -o $@ $(filter-out %.h %/openbc-server$(EXE),$^) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

# Starts the server program itself, on broken data
$(BUILD)/tests/test_server_start$(EXE): | $(BUILD)/openbc-server$(EXE)

# The server runs the bot program in this one
$(BUILD)/tests/test_captains$(EXE): | $(BUILD)/openbc-server$(EXE) $(BUILD)/openbc-bot$(EXE)

# The server's own code again
$(BUILD)/tests/test_late_join$(EXE) $(BUILD)/tests/test_relay_shapes$(EXE) $(BUILD)/tests/test_console$(EXE) $(BUILD)/tests/test_rcon$(EXE) $(BUILD)/tests/test_send$(EXE) $(BUILD)/tests/test_captain_secret$(EXE) $(BUILD)/tests/test_server_scripts$(EXE) $(BUILD)/tests/test_track_wrecks$(EXE) $(BUILD)/tests/test_shot_record$(EXE) $(BUILD)/tests/test_map_ships$(EXE): $(BUILD)/tests/%$(EXE): tests/%.c $(LIB_OBJ) $(filter-out $(BUILD)/src/server/main.o,$(SERVER_OBJ))
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc/server $(LDFLAGS) -o $@ $(filter-out %.h,$^) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

# The server's own main loop, on the test's clock: its waits are the test's, and so is
# the time the game goes by. Telemetry keeps the real one. Its sockets are the test's too
# (tests/memory_net.h): net.c is built with its own six renamed out of the way.
TICKS := $(BUILD)/tests/ticks
$(TICKS)/main.o: src/server/main.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(DEPFLAGS) -Dmain=server_main -DBC_LOOP_WAIT=test_loop_wait -c -o $@ $<
$(TICKS)/log.o: src/server/log.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(DEPFLAGS) -Dbc_ms_now=bc_real_ms_now -Dbc_us_now=bc_real_us_now -c -o $@ $<
$(TICKS)/telemetry.o: src/shared/telemetry/telemetry.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(DEPFLAGS) -Dbc_ms_now=bc_real_ms_now -Dbc_us_now=bc_real_us_now -c -o $@ $<
$(TICKS)/net.o: src/server/network/net.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(DEPFLAGS) $(foreach f,open open_at open_server close send recv recv_counted,-Dbc_socket_$(f)=bc_real_socket_$(f)) -c -o $@ $<
-include $(wildcard $(TICKS)/*.d)

# Which ship a hit is for is the server's own to say: the test links the server.
$(BUILD)/tests/test_hit_ship$(EXE): tests/test_hit_ship.c $(LIB_OBJ) $(filter-out $(BUILD)/src/server/main.o,$(SERVER_OBJ))
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc/server $(LDFLAGS) -o $@ $(sort $(filter-out %.h,$^)) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

# The wire's test takes the same network, and the real clock.
$(BUILD)/tests/test_telemetry_wire$(EXE): tests/test_telemetry_wire.c $(TICKS)/net.o $(filter-out %/network/net.o,$(LIB_OBJ)) $(filter-out $(BUILD)/src/server/main.o,$(SERVER_OBJ))
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc/server $(LDFLAGS) -o $@ $(sort $(filter-out %.h,$^)) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

$(BUILD)/tests/test_telemetry_ticks$(EXE) $(BUILD)/tests/test_stock_wire$(EXE): $(BUILD)/tests/%$(EXE): tests/%.c $(TICKS)/main.o $(TICKS)/log.o $(TICKS)/telemetry.o $(TICKS)/net.o $(filter-out %/src/server/log.o %/telemetry/telemetry.o %/network/net.o,$(LIB_OBJ)) $(filter-out $(BUILD)/src/server/main.o $(BUILD)/src/server/log.o,$(SERVER_OBJ))
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc/server $(LDFLAGS) -o $@ $(sort $(filter-out %.h,$^)) $(LDLIBS) $(NET_LIBS) $(DL_LIBS) $(TIMER_LIBS)

# What scripts see of the game: the test takes that file in itself, to have it compile them.
$(BUILD)/tests/test_script_game$(EXE): tests/test_script_game.c tests/script_compiler.c tests/script_compiler.h src/server/server_script_game.c $(LIB_OBJ) $(filter-out %/main.o %/server_script_game.o,$(SERVER_OBJ))
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc -Isrc/server $(LDFLAGS) -o $@ $(sort $(filter-out %.h %/server_script_game.c,$^)) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

# The same for a mission's.
$(BUILD)/tests/test_script_mission$(EXE): tests/test_script_mission.c tests/script_compiler.c tests/script_compiler.h src/server/server_script_mission.c $(LIB_OBJ) $(filter-out %/main.o %/server_script_mission.o,$(SERVER_OBJ))
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc -Isrc/server $(LDFLAGS) -o $@ $(sort $(filter-out %.h %/server_script_mission.c,$^)) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

# Compiled scripts for missions of one's own: the tool, and its test which takes it in.
$(BUILD)/compile_script$(EXE): tools/compile_script.c tests/script_compiler.c tests/script_compiler.h $(SCRIPT_OBJ) $(LIB_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc -Itests $(LDFLAGS) -o $@ $(filter-out %.h,$^) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

$(BUILD)/tests/test_compile_script$(EXE): tests/test_compile_script.c tools/compile_script.c tests/script_compiler.c tests/script_compiler.h $(SCRIPT_OBJ) $(LIB_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc -Itests $(LDFLAGS) -o $@ $(filter-out %.h tools/compile_script.c,$^) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

# And for a story mission, the made-up one in tests/fixtures/story.
$(BUILD)/tests/test_story_mission$(EXE): tests/test_story_mission.c tests/script_compiler.c tests/script_compiler.h src/server/server_script_mission.c $(LIB_OBJ) $(filter-out %/main.o %/server_script_mission.o,$(SERVER_OBJ))
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc -Isrc/server $(LDFLAGS) -o $@ $(sort $(filter-out %.h %/server_script_mission.c,$^)) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

# The sequences of a story mission, with a clock and a sender of the test's own.
$(BUILD)/tests/test_script_story$(EXE): tests/test_script_story.c tests/script_compiler.c tests/script_compiler.h $(BUILD)/src/server/server_script_story.o $(SCRIPT_OBJ) $(LIB_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc -Itests $(LDFLAGS) -o $@ $(sort $(filter-out %.h,$^)) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)


# The script runner stands by itself, and so do the orders of computer ships.
$(BUILD)/tests/test_script_math$(EXE): tests/test_script_math.c tests/script_compiler.c tests/script_compiler.h $(BUILD)/src/server/server_script_math.o $(SCRIPT_OBJ) $(LIB_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc -Isrc/server $(LDFLAGS) -o $@ $(filter-out %.h,$^) $(LDLIBS) $(NET_LIBS) $(DL_LIBS)

$(BUILD)/tests/test_orders$(EXE): tests/test_orders.c $(BUILD)/src/server/script/orders.o
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc $(LDFLAGS) -o $@ $(filter-out %.h,$^) $(LDLIBS)

$(BUILD)/tests/test_script$(EXE): tests/test_script.c tests/script_compiler.c tests/script_compiler.h tests/script_maker.c tests/script_maker.h $(SCRIPT_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 -Isrc $(LDFLAGS) -o $@ $(filter-out %.h,$^) $(LDLIBS)

# Each test binary links against all library objects.
# Tests use -O1 to avoid i686-w64-mingw32-gcc -O2 dead-store bugs that occur
# when a test .c is compiled separately from the library .o files.
$(BUILD)/tests/test_%$(EXE): tests/test_%.c $(LIB_OBJ)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -O1 $(LDFLAGS) -o $@ $(filter-out %.h,$^) $(LDLIBS) $(NET_LIBS)

# A changed test header builds the tests again (the recipes leave the headers out).
$(TEST_BIN): $(wildcard tests/*.h)

# Apply backend-specific defines/includes only to client compilation units.
$(BUILD)/src/client/%.o: CFLAGS += $(CLIENT_CFLAGS)

# zstd's compressor is not our code: its warnings are its own (-w), and of its levels only
# the one the sender uses (1, the "fast" strategy) is built.
$(BUILD)/src/shared/telemetry/zstd/zstdenc.o: CFLAGS += -w -DZSTD_DISABLE_ASM $(foreach s,DFAST GREEDY LAZY LAZY2 BTLAZY2 BTOPT BTULTRA,-DZSTD_EXCLUDE_$(s)_BLOCK_COMPRESSOR)

# --- Generic object compilation ---
$(BUILD)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c -o $@ $<

# Include auto-generated header dependencies.
# Use find(1) instead of ** globbing: GNU make wildcard does not recurse
# reliably here, which can leave stale objects when headers change.
DEP_FILES := $(shell find $(BUILD) -type f -name '*.d' 2>/dev/null)
-include $(DEP_FILES)

# --- Copy data files into build directory ---
$(BUILD)/data: data
	@mkdir -p $(BUILD)/data
	cp -ru data/. $(BUILD)/data/ 2>/dev/null || true

all: $(BUILD)/data

# --- Clean ---
# Removes build artifacts but preserves server log files (*.log) and data/
clean:
	@find $(BUILD) -path '$(BUILD)/data' -prune -o -type f ! -name '*.log' -exec rm -f {} + 2>/dev/null; \
	find $(BUILD) -path '$(BUILD)/data' -prune -o -type d -empty -exec rmdir {} + 2>/dev/null; \
	true
