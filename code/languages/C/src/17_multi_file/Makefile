# -----------------------------------------------------------------------------
# Makefile - Automated, Incremental Builds for 17_multi_file
#
# Concept: Make reads RULES of the form
#              target: prerequisites
#              <TAB>recipe (shell commands)
#          and runs a recipe only when the target is missing or OLDER than
#          one of its prerequisites (it compares file modification times).
# Use Case: Rebuild only what changed. Compiling one .c file instead of the
#          whole project is the difference between seconds and minutes.
#
# Usage:
#   make                          # build build/17_multi
#   make run                      # build if needed, then run
#   make clean                    # delete everything the build created
#   make BUILD_DIR=/tmp/out       # put objects and binary somewhere else
#   make CC=clang                 # use a different compiler
#   make CFLAGS="-std=c17 -Wall -Wextra -Wpedantic -Werror -O2 -g"
#
# Industrial Note: Every recipe line MUST start with a real TAB character,
# not spaces. Spaces produce the famous error
#   Makefile:NN: *** missing separator.  Stop.
# Configure your editor to keep tabs in files named Makefile.
# -----------------------------------------------------------------------------

# -----------------------------------------------------------------------------
# STEP 1: Variables (overridable from the command line or the environment)
# `?=` assigns only if the variable is not already set, so `make CC=clang`
# or `CFLAGS=... make` win over these defaults.
# Make has a BUILT-IN default of CC=cc, so `CC ?= gcc` alone would never
# fire. The $(origin) check replaces only that built-in default.
# -----------------------------------------------------------------------------
ifeq ($(origin CC),default)
CC = gcc
endif
CC        ?= gcc
CFLAGS    ?= -std=c17 -Wall -Wextra -Wpedantic -O2 -g
# -MMD: while compiling foo.c, also write build/foo.d listing every header it
#       included (user headers only, not system ones).
# -MP:  add an empty rule for each header, so deleting a header later does
#       not break the build with "No rule to make target 'old.h'".
# Kept separate from CFLAGS so overriding CFLAGS never disables it.
DEPFLAGS  := -MMD -MP
LDFLAGS   ?=
LDLIBS    ?=

BUILD_DIR ?= build
TARGET    := $(BUILD_DIR)/17_multi

# List sources explicitly: a stray experiment.c in the folder should not
# silently become part of the program (which $(wildcard *.c) would allow).
SRCS      := main.c vector.c stats.c
# Substitution reference: main.c -> build/main.o, and so on.
OBJS      := $(SRCS:%.c=$(BUILD_DIR)/%.o)
DEPS      := $(OBJS:.o=.d)

# -----------------------------------------------------------------------------
# STEP 2: Phony targets
# These names are actions, not files. Declaring them .PHONY means make runs
# them even if a file called "clean" or "run" happens to exist.
# -----------------------------------------------------------------------------
.PHONY: all run clean

# The FIRST rule is the default goal, so plain `make` means `make all`.
all: $(TARGET)

# -----------------------------------------------------------------------------
# STEP 3: The link rule
# Automatic variables (set fresh for every rule):
#   $@  = the target being built          (build/17_multi)
#   $^  = ALL prerequisites, de-duplicated (build/main.o build/vector.o ...)
#   $<  = the FIRST prerequisite only     (used in the compile rule below)
# LDLIBS (e.g. -lm, -pthread) go AFTER the objects: the linker resolves
# symbols left to right, so a library must come after the code that uses it.
# -----------------------------------------------------------------------------
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

# -----------------------------------------------------------------------------
# STEP 4: The pattern rule (one rule for every .c -> .o)
# `%` matches any stem: build/stats.o is built from stats.c.
# The `| $(BUILD_DIR)` part is an ORDER-ONLY prerequisite: the directory must
# exist first, but its timestamp (which changes whenever a file inside it
# changes) must not trigger rebuilds.
# -----------------------------------------------------------------------------
$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $@

# -----------------------------------------------------------------------------
# STEP 5: Convenience targets
# `run` depends on the binary, so it rebuilds first if anything is stale.
# `clean` deletes exactly the files this Makefile creates. We avoid
# `rm -rf $(BUILD_DIR)`: a typo such as `make clean BUILD_DIR=/` must never
# be able to wipe a whole directory tree. A leading `@` hides the command
# echo; `|| true` makes a non-empty or missing directory harmless.
# -----------------------------------------------------------------------------
run: $(TARGET)
	$(TARGET)

clean:
	rm -f $(TARGET) $(OBJS) $(DEPS)
	@rmdir $(BUILD_DIR) 2>/dev/null || true

# -----------------------------------------------------------------------------
# STEP 6: Pull in the generated dependency files
# build/main.d contains a rule like
#   build/main.o: main.c stats.h vector.h
# so editing vector.h rebuilds every object that includes it. The leading
# `-` tells make not to complain on the very first build, when no .d files
# exist yet.
# -----------------------------------------------------------------------------
-include $(DEPS)
