# Mirror Duel — Makefile fallback (no CMake required)
# Builds against vendored third_party/raylib (PLATFORM_DESKTOP).

CC       ?= gcc
CFLAGS   ?= -std=c11 -O2 -Wall -Wextra
# Ensure NULL is available even if a TU forgets <stddef.h>
CFLAGS   += -I./src -I./third_party/raylib/src -include stddef.h

RAYLIB_DIR := third_party/raylib
RAYLIB_SRC := $(RAYLIB_DIR)/src
RAYLIB_A   := $(RAYLIB_SRC)/libraylib.a
RAYLIB_TAG := 5.5

SRC := \
	src/main.c \
	src/core/game.c \
	src/core/profile.c \
	src/core/settings.c \
	src/audio/audio.c \
	src/arena/arena_collision.c \
	src/arena/arena_classic.c \
	src/arena/arena_cage.c \
	src/arena/arena_crown.c \
	src/arena/arena_spire.c \
	src/arena/arena_moats.c \
	src/arena/arena_garden.c \
	src/arena/arena_registry.c \
	src/facet/facet.c \
	src/trial/trial.c \
	src/riftrun/riftrun.c \
	src/parts/parts.c \
	src/loadout/loadout.c \
	src/loadout/loadout_riftrun.c \
	src/loadout/loadout_profile.c \
	src/core/mastery.c \
	src/fight/fight.c \
	src/fight/fight_loadout.c \
	src/fight/combat.c \
	src/fight/input.c \
	src/fight/aim.c \
	src/weapons/weapons.c \
	src/nn/mlp.c \
	src/rival/obs.c \
	src/rival/rival.c \
	src/render/render.c \
	src/render/mech_assembly.c \
	src/render/mech_render.c \
	src/render/arena.c \
	src/render/vfx.c \
	src/render/weapon_select.c \
	src/render/garage.c \
	src/render/present.c \
	src/render/controls.c \
	src/render/menu.c \
	src/render/pause.c \
	src/render/settings_ui.c \
	src/render/stats.c \
	src/render/arena_select.c \
	src/render/trials_ui.c \
	src/render/riftrun_ui.c \
	src/render/credits.c

OBJ := $(SRC:.c=.o)

# Linux desktop (X11) link line matching raylib PLATFORM_DESKTOP defaults
LDLIBS := -L$(RAYLIB_SRC) -lraylib -lGL -lm -lpthread -ldl -lrt -lX11

.PHONY: all raylib setup clean run test package dist windows portable

all: mirror_duel

setup:
	@mkdir -p third_party
	@if [ ! -f "$(RAYLIB_SRC)/raylib.h" ]; then \
		echo "Cloning raylib $(RAYLIB_TAG)..."; \
		git clone --depth 1 --branch $(RAYLIB_TAG) https://github.com/raysan5/raylib.git $(RAYLIB_DIR); \
	else \
		echo "raylib already present."; \
	fi

raylib: setup $(RAYLIB_A)

$(RAYLIB_A):
	$(MAKE) -C $(RAYLIB_SRC) PLATFORM=PLATFORM_DESKTOP

mirror_duel: $(OBJ) $(RAYLIB_A)
	$(CC) $(CFLAGS) -o $@ $(OBJ) $(LDLIBS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

run: mirror_duel
	./mirror_duel

# Headless MLP unit test (no raylib link needed).
test: tests/nn_selftest tests/obs_selftest tests/loadout_selftest tests/fight_selftest tests/profile_selftest tests/mech_render_selftest
	./tests/nn_selftest
	./tests/obs_selftest
	./tests/loadout_selftest
	./tests/fight_selftest
	./tests/profile_selftest
	./tests/mech_render_selftest

tests/nn_selftest: tests/nn_selftest.c src/nn/mlp.c src/nn/mlp.h
	@mkdir -p tests saves
	$(CC) -std=c11 -O2 -Wall -Wextra -I./src -o $@ tests/nn_selftest.c src/nn/mlp.c -lm

tests/obs_selftest: tests/obs_selftest.c src/rival/obs.c src/rival/obs.h src/nn/mlp.h src/weapons/weapons.c src/fight/fight_loadout.c src/loadout/loadout.c src/parts/parts.c
	@mkdir -p tests
	$(CC) -std=c11 -O2 -Wall -Wextra -I./src -I./third_party/raylib/src -include stddef.h \
		-o $@ tests/obs_selftest.c src/rival/obs.c src/weapons/weapons.c \
		src/fight/fight_loadout.c src/loadout/loadout.c src/parts/parts.c -lm

tests/loadout_selftest: tests/loadout_selftest.c src/parts/parts.c src/loadout/loadout.c src/weapons/weapons.c src/fight/fight_loadout.c
	@mkdir -p tests saves/riftrun
	$(CC) -std=c11 -O2 -Wall -Wextra -I./src -I./third_party/raylib/src -include stddef.h \
		-o $@ tests/loadout_selftest.c src/parts/parts.c src/loadout/loadout.c \
		src/weapons/weapons.c src/fight/fight_loadout.c -lm

tests/fight_selftest: tests/fight_selftest.c src/parts/parts.c src/loadout/loadout.c src/fight/fight_loadout.c src/weapons/weapons.c
	@mkdir -p tests
	$(CC) -std=c11 -O2 -Wall -Wextra -I./src -I./third_party/raylib/src -include stddef.h \
		-o $@ tests/fight_selftest.c src/parts/parts.c src/loadout/loadout.c \
		src/fight/fight_loadout.c src/weapons/weapons.c -lm

tests/profile_selftest: tests/profile_selftest.c src/parts/parts.c src/loadout/loadout.c src/loadout/loadout_profile.c
	@mkdir -p tests saves
	$(CC) -std=c11 -O2 -Wall -Wextra -I./src -I./third_party/raylib/src -include stddef.h \
		-o $@ tests/profile_selftest.c src/parts/parts.c src/loadout/loadout.c \
		src/loadout/loadout_profile.c -lm

tests/mech_render_selftest: tests/mech_render_selftest.c src/render/mech_assembly.c src/parts/parts.c
	@mkdir -p tests
	$(CC) -std=c11 -O2 -Wall -Wextra -I./src -I./third_party/raylib/src -include stddef.h \
		-o $@ tests/mech_render_selftest.c src/render/mech_assembly.c src/parts/parts.c -lm

# Release: portable Linux AppImage + Windows EXE zip under dist/
package dist:
	./scripts/package_dist.sh

# Portable Linux ELF only (glibc 2.35 via Zig) — for Fedora / older hosts
portable:
	./scripts/build_linux_portable.sh

# Cross-compile Windows EXE (requires llvm-mingw under third_party/toolchains/)
windows:
	./scripts/build_windows.sh
	./scripts/package_dist.sh

clean:
	rm -f $(OBJ) mirror_duel tests/nn_selftest tests/obs_selftest tests/loadout_selftest tests/fight_selftest tests/profile_selftest
	@if [ -d "$(RAYLIB_SRC)" ]; then $(MAKE) -C $(RAYLIB_SRC) clean; fi
