# ----------------------------
# Makefile Options
# ----------------------------

NAME = SHARDS
ICON = icon.png
DESCRIPTION = "A Game"
COMPRESSED = NO
ARCHIVED = NO
APPLICATION = YES

CFLAGS = -Wall -Wextra -Oz
CXXFLAGS = -Wall -Wextra -Oz

# ----------------------------

include $(shell cedev-config --makefile)
