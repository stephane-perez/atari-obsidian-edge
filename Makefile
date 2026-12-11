# Makefile for Obsidian Edge (GCC cross build for the Atari ST/TT/Falcon)
#
# Requires the m68k-atari-mint cross toolchain (GCC, binutils, mintbin,
# MiNTLib, GEMlib): see README.md and scripts/get-cross-mint.sh, and
# libcmini: scripts/get-libcmini.sh.
#
#   make              build build/EDGE.PRG, build/DMIRROR.PRG
#   make LIBC=mintlib the same, with MiNTLib instead of libcmini (bigger)
#   make CPU=68030    for a processor (68000 by default, 68020-60, 68030,
#                     68060, coldfire for the FireBee); the zip is named after it
#   make dist         folder ready to copy to the Atari: build/dist/OBSIDIAN/
#   make zip          the same, as build/obsidian-edge-<version>.zip
#   make release      the zips of the 68000, 68030, 68060 and ColdFire builds
#   make smoke-test   install and start EDGE in Hatari: EMUTOS=<path to etos512uk.img>
#   make clean
#
# Layout: src/edge (EDGE.PRG), src/dmirror (DMIRROR.PRG), src/lib (SCSIDRV,
# driver calls), src/port (the Lattice C compatibility layer for GCC),
# resource/ (EDGE.RSC, EDGE.HRD), original/ (Lattice assembler sources, not
# built: replaced by src/port/*.S).

CROSS   ?= m68k-atari-mint-
CC      := $(CROSS)gcc
FLAGS   := $(CROSS)flags

BUILD   := build
GENINC  := $(BUILD)/include

# version of the fork, from the file VERSION only: passed to the compiler
# as PROGRAM_VERSION (About box of EDGE.PRG, banner of DMIRROR.PRG).  The
# About box shows at most 5 characters (owner's rule).
VERSION := $(strip $(shell cat VERSION))
VERSION_LEN := $(shell printf '%s' '$(VERSION)' | wc -c)
ifeq ($(filter 1 2 3 4 5,$(VERSION_LEN)),)
$(error VERSION "$(VERSION)" must have 1 to 5 characters (About box))
endif

# --- target processor ----------------------------------------------------
# 68000 (default, runs on every machine), 68020-60 (one program for the
# 68020 to the 68060), 68030 (TT, Falcon), 68060 (CT60...), coldfire (FireBee).
# The 68030 and 68060 programs use the 68020-60 libraries; the ColdFire one
# uses C versions of the assembler routines that it cannot run (src/port/cfport.c).
CPU ?= 68000
ifeq ($(CPU),68000)
CPUFLAGS := -m68000
LIBDIR_CPU :=
CPUSUFFIX :=
PRGSUFFIX :=
else ifeq ($(CPU),68020-60)
CPUFLAGS := -m68020-60
LIBDIR_CPU := m68020-60
CPUSUFFIX := -020-060
PRGSUFFIX := _020
else ifeq ($(CPU),68030)
CPUFLAGS := -m68030
LIBDIR_CPU := m68020-60
CPUSUFFIX := -030
PRGSUFFIX := _030
else ifeq ($(CPU),68060)
CPUFLAGS := -m68060
LIBDIR_CPU := m68020-60
CPUSUFFIX := -060
PRGSUFFIX := _060
else ifeq ($(CPU),coldfire)
CPUFLAGS := -mcpu=5475
LIBDIR_CPU := m5475
CPUSUFFIX := -coldfire
PRGSUFFIX := _CF
else
$(error CPU must be 68000, 68020-60, 68030, 68060 or coldfire)
endif

# program names (also known by EDGE.PRG: PROGRAM_FILE, DM_PROGRAM_FILE)
EDGE_NAME := EDGE$(PRGSUFFIX).PRG
DMIRROR_NAME := $(if $(PRGSUFFIX),DMIR$(PRGSUFFIX).PRG,DMIRROR.PRG)

# Lattice C options of the original build: -m0 (68000), -cu (unsigned char)
CFLAGS   ?= -O2 -fomit-frame-pointer
CFLAGS   += $(CPUFLAGS) -funsigned-char -Wall -Wno-pointer-sign -Wno-format \
            -Wno-char-subscripts -Wno-parentheses -Wno-unused-value \
            -Wno-unused-but-set-variable -Wno-missing-braces
CPPFLAGS := -I$(GENINC) -Isrc/port/include -include lattice.h -DNDEBUG
CPPFLAGS += -DCPU_TAG='"$(CPUSUFFIX)"' -DPROGRAM_VERSION='"$(VERSION)"' -DPROGRAM_FILE='"$(EDGE_NAME)"' -DDM_PROGRAM_FILE='"$(DMIRROR_NAME)"'
ASFLAGS  := $(CPUFLAGS)

# --- C library -------------------------------------------------------------
# libcmini (default): small C library for TOS; MiNTLib is about 100 KB
# bigger in each program, mostly for features the programs do not use
# (floating-point printf, time zones, Unix users and groups).
LIBC     ?= cmini
LIBCMINI ?= .tools/libcmini

ifeq ($(LIBC),cmini)
# only the libcmini headers (plus GCC's own and src/port/), never MiNTLib's
GCCINC   := $(shell $(CC) -print-file-name=include)
CPPFLAGS := -nostdinc -I$(GENINC) -Isrc/port/include -Isrc/port/cmini -I$(LIBCMINI)/include \
            -isystem $(GCCINC) -include lattice.h -include cmini.h -DNDEBUG
CPPFLAGS += -DCPU_TAG='"$(CPUSUFFIX)"' -DPROGRAM_VERSION='"$(VERSION)"' -DPROGRAM_FILE='"$(EDGE_NAME)"' -DDM_PROGRAM_FILE='"$(DMIRROR_NAME)"'
STARTUP  := $(LIBCMINI)/lib/crt0.o
LDFLAGS  := -nostdlib -L$(LIBCMINI)/lib/$(LIBDIR_CPU) -L$(dir $(shell $(CC) -print-file-name=libgem.a))$(LIBDIR_CPU)
# libiiomini: printf() & co without floating point.  libcmini is named
# again after libgcc, whose __main() (constructors) needs atexit()
LDLIBS   := -lgem -liiomini -lcmini -lgcc -lcmini
LIBC_OBJS := src/port/cmini/cmini.o
ifeq ($(wildcard $(LIBCMINI)/lib/libcmini.a)$(filter clean,$(MAKECMDGOALS)),)
$(error libcmini not found in $(LIBCMINI): run scripts/get-libcmini.sh, or build with LIBC=mintlib)
endif
else ifeq ($(LIBC),mintlib)
STARTUP  :=
LDFLAGS  :=
LDLIBS   := -lgem
LIBC_OBJS :=
else
$(error LIBC must be cmini or mintlib)
endif

# program header flags of the original binaries: fastload, load into and
# malloc from TT-RAM (Lattice .L [TTMALLOC TTLOAD])
PRGFLAGS := --mfastload --mfastram --mfastalloc

PORT_OBJS := $(addprefix src/port/,lattice.o bufread.o mediach.o) $(LIBC_OBJS)

EDGE_SRCS := $(addprefix src/edge/,main.c copyd.c disk.c dmap.c fatutil.c fileio.c info.c \
             lfn.c medic1.c mirror.c misc.c opt2.c part1.c rsc.c section.c undel.c \
             valid.c viewfile.c xrsrc.c) src/lib/driver.c
ifeq ($(CPU),coldfire)
MEM_OBJS := src/port/cfport.o
DMIRROR_MEM_OBJS := src/port/cfport.o
else
MEM_OBJS := src/port/edgeasm.o src/port/compmem.o
DMIRROR_MEM_OBJS := src/port/compmem.o
endif
EDGE_OBJS := $(EDGE_SRCS:.c=.o) src/lib/scsidrv.o $(MEM_OBJS) src/port/callstack.o src/port/xhdi.o \
             $(PORT_OBJS)

DMIRROR_OBJS := src/dmirror/dmirror.o src/dmirror/section.o src/dmirror/xmode.o \
                src/edge/lfn.o src/edge/fatutil.o \
                $(DMIRROR_MEM_OBJS) $(PORT_OBJS)

PROGRAMS := $(BUILD)/EDGE.PRG $(BUILD)/DMIRROR.PRG


.PHONY: all dist zip release smoke-test clean
.SUFFIXES:

all: $(PROGRAMS)

# --- the patched GEMlib header -------------------------------------------
# The sources use OBJECT.ob_spec as a plain pointer (Lattice C), GEMlib
# declares it as a union (OBSPEC) of the same size.  We use a copy of
# GEMlib's <mt_gem.h> where ob_spec is a 'void *', found before the
# installed one.
HASH := \#
MT_GEM_H := $(shell echo '$(HASH)include <mt_gem.h>' | $(CC) -M -E - 2>/dev/null | tr ' \\' '\n\n' | grep 'mt_gem\.h$$')
ifeq ($(MT_GEM_H)$(filter clean,$(MAKECMDGOALS)),)
$(error cannot find GEMlib's mt_gem.h: is the m68k-atari-mint toolchain installed?)
endif

$(GENINC)/mt_gem.h: $(MT_GEM_H) $(GENINC)/gem.h
	@mkdir -p $(@D)
	sed 's/^\([[:space:]]*\)OBSPEC\([[:space:]]*\)ob_spec;/\1void *\2ob_spec;/' $< > $@.tmp
	@grep -q 'void \*[[:space:]]*ob_spec;' $@.tmp || { echo "error: cannot patch ob_spec in $<"; rm -f $@.tmp; exit 1; }
	mv $@.tmp $@

# with -nostdinc (libcmini build), GEMlib's <gem.h> must be found here too
$(GENINC)/gem.h: $(dir $(MT_GEM_H))gem.h
	@mkdir -p $(@D)
	cp $< $@

# --- compilation -----------------------------------------------------------
OBJDIR := $(BUILD)/obj-$(LIBC)-$(CPU)

# relink the programs when LIBC changes (the objects are kept apart)
LIBC_STAMP := $(BUILD)/libc.stamp
$(LIBC_STAMP): FORCE
	@mkdir -p $(@D)
	@echo $(LIBC) $(CPU) | cmp -s - $@ || echo $(LIBC) $(CPU) > $@
.PHONY: FORCE
obj = $(addprefix $(OBJDIR)/,$(1))

$(OBJDIR)/%.o: %.c $(GENINC)/mt_gem.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(OBJDIR)/%.o: %.S
	@mkdir -p $(@D)
	$(CC) $(ASFLAGS) -c $< -o $@

# the files that show PROGRAM_VERSION are compiled again when VERSION changes
$(OBJDIR)/src/edge/rsc.o $(OBJDIR)/src/dmirror/dmirror.o: VERSION

# the SCSIDRV routines take 16-bit parameters: see src/port/include/scsidefs.h
$(OBJDIR)/src/lib/scsidrv.o: CFLAGS += -mshort

# DMIRROR: Lattice's AUTO-folder startup code set _XMODE (src/port/xmode.c)
$(OBJDIR)/src/dmirror/xmode.o: src/port/xmode.c $(GENINC)/mt_gem.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

# --- link --------------------------------------------------------------
define link
	$(CC) $(CFLAGS) $(LDFLAGS) -s -o $@ $(STARTUP) $(filter %.o,$^) -Wl,--stack,$(2) $(LDLIBS)
	$(FLAGS) -q $(PRGFLAGS) $@
endef

$(BUILD)/EDGE.PRG: $(call obj,$(EDGE_OBJS)) $(LIBC_STAMP)
	$(call link,EDGE,32k)

$(BUILD)/DMIRROR.PRG: $(call obj,$(DMIRROR_OBJS)) $(LIBC_STAMP)
	$(call link,DMIRROR,16k)

-include $(shell find $(OBJDIR) -name '*.d' 2>/dev/null)

# --- distribution --------------------------------------------------------
# same layout as the original v2.57 release: everything in one folder.
# The programs are named after the processor: EDGE.PRG and DMIRROR.PRG
# (68000), EDGE_030.PRG and DMIR_030.PRG (68030), EDGE_060.PRG and
# DMIR_060.PRG (68060), EDGE_CF.PRG and DMIR_CF.PRG (ColdFire); _020 for
# the 68020-60 build.
DIST := $(BUILD)/dist/OBSIDIAN
HELP_FILES := $(wildcard HELP/*.HLP)

dist: $(PROGRAMS)
	rm -rf $(BUILD)/dist
	mkdir -p $(DIST)/HELP
	cp $(BUILD)/EDGE.PRG $(DIST)/$(EDGE_NAME)
	cp $(BUILD)/DMIRROR.PRG $(DIST)/$(DMIRROR_NAME)
	cp resource/EDGE.RSC $(DIST)/
	cp $(HELP_FILES) $(DIST)/HELP
	cp DOC/LICENSE.TXT $(DIST)/LICENSE.TXT
	sed -e 's/@VERSION@/$(VERSION)/' -e 's/@CPU@/$(CPU)/' -e 's/@EDGE@/$(EDGE_NAME)/g' \
	    -e 's/@DMIRROR@/$(DMIRROR_NAME)/g' -e 's/$$/\r/' src/port/README.TXT > $(DIST)/README.TXT

zip: dist
	rm -f $(BUILD)/obsidian-edge-$(VERSION)$(CPUSUFFIX).zip
	cd $(BUILD)/dist && zip -q -r -X ../obsidian-edge-$(VERSION)$(CPUSUFFIX).zip OBSIDIAN

# the four zips of a release (68000, 68030, 68060, ColdFire), as published
# by the CI for a tag v<VERSION>.  The programs are removed before each
# build, so that they are linked again for that processor.
RELEASE_CPUS := 68000 68030 68060 coldfire

release:
	for cpu in $(RELEASE_CPUS); do \
		rm -f $(PROGRAMS); \
		$(MAKE) CPU=$$cpu zip || exit 1; \
	done
	rm -f $(PROGRAMS)

# --- test in Hatari ------------------------------------------------------
# EMUTOS: an EmuTOS (or TOS) image; SMOKE_MACHINE=ste for TOS 1.62
EMUTOS ?=
SMOKE_MACHINE ?= st
smoke-test: dist
	python3 tools/smoke_test.py --dist $(DIST) --tos "$(EMUTOS)" --machine $(SMOKE_MACHINE) --out $(BUILD)/smoke

clean:
	rm -rf $(BUILD)
