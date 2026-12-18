# ----------------------------
# Makefile Options
# ----------------------------

NAME = SHARDS
ICON = art/shards-icon.png
DESCRIPTION = "Shards 1.0"
COMPRESSED = YES
ARCHIVED = YES
APPLICATION = NO
OBJDIR = obj/grid
ifeq ($(APPLICATION),YES)
TARGETOBJ = $(NAME)-app.obj
LINKER_SCRIPT = $(CEDEV_TOOLCHAIN)/meta/linker_script_app.ld
endif

CFLAGS = -Wall -Wextra -Oz
CXXFLAGS = -Wall -Wextra -Oz

# Keep generated data outside src so the first build and later builds use
# the same source list. All CE targets share this read-only sprite bank.
GFXDIR = art
SPRITE_NAMES = brewer clock desk door listener listener1 listener2 mimic mimic1 mimic2 \
               observer observer1 observer2 shadow shadow1 shadow2 shard trace \
               keypad mirror switch_red switch_gold switch_green phone \
               cabinet chair page lamplighter decoder seeker \
               maw maw1 maw2 trace_mimic decoder_mimic seeker_mimic
SPRITE_INPUTS = $(addprefix art/sprites/,$(addsuffix .png,$(SPRITE_NAMES)))
SPRITE_BASES = $(addprefix obj/gfx/,$(SPRITE_NAMES))
SPRITE_FILES = $(addsuffix .c,$(SPRITE_BASES)) $(addsuffix .h,$(SPRITE_BASES)) obj/gfx/sprites.h
EXTRA_C_SOURCES = $(addsuffix .c,$(SPRITE_BASES))
MAKE_GFX =

# ----------------------------

include $(shell cedev-config --makefile)

EZCFLAGS += -Iobj/gfx
gfx: obj/gfx/.converted
$(OBJDIR)/$(SRCDIR)/renderer.c.bc $(OBJDIR)/$(SRCDIR)/renderer.c.s: obj/gfx/sprites.h
$(SPRITE_FILES): obj/gfx/.converted ;

# A single producer prevents concurrent conversion during parallel builds.
ifneq ($(words $(wildcard $(SPRITE_FILES))),$(words $(SPRITE_FILES)))
.PHONY: obj/gfx/.converted
endif
obj/gfx/.converted: art/convimg.yaml $(SPRITE_INPUTS)
	mkdir -p obj/gfx
	cd art && $(CONVIMG)
	touch $@

.PHONY: check-art check-game benchmark package release
check-art: gfx
	python3 tests/check_art.py

check-game:
	mkdir -p obj
	cc -std=c11 -DHOST_TEST -Isrc -Itests/mock -Wall -Wextra -Werror -fsanitize=address,undefined \
		tests/game.c tests/storage.c tests/materials.c src/materials.c src/camera.c src/save.c src/level.c src/events.c src/entities.c src/player.c src/library.c src/firewall.c src/tasks.c -o obj/check-game
	./obj/check-game

benchmark:
	$(MAKE) APPLICATION=NO OBJDIR=obj/bench BINDIR=bin/bench CFLAGS="$(CFLAGS) -DBENCHMARK"

package: check-game
	$(MAKE) APPLICATION=YES OBJDIR=obj/app BINDIR=bin
	$(MAKE) APPLICATION=NO OBJDIR=obj/test BINDIR=bin/test
	zip -j -FS bin/Shards-CE-0.9.0-beta.zip bin/SHARDS.8ek bin/test/SHARDS.8xp readme.md ATTRIBUTION.md
	unzip -t bin/Shards-CE-0.9.0-beta.zip

# The calculator build, its readme and attribution, in one archive.
release:
	$(MAKE) APPLICATION=NO
	zip -j -FS bin/shards.zip bin/$(NAME).8xp readme.md ATTRIBUTION.md
	unzip -l bin/shards.zip
