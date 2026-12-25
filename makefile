#
# FreeDOS SYS - Make build 
# requires GNU Make 4 or newer
#
# Builds sys.com including boot sectors and utils (bin2c)
#
#   make                         CONFIG=std with Open Watcom
#   make COMPILER=gcc CONFIG=fd  ia16-gcc, the kernel's minimal SYS
#   make OEM=1 CONFIG=fd         add the OEM DOS boot sectors to fd build
#   make clean                   remove this configuration's build directory
#
# Target compilers: watcom (default), gcc (ia16-gcc), borland (Borland
# C++ with BC_BASE), turbo (Turbo C++ 1 or higher with TC_BASE), and
# msc (Visual C++ 1.5x with MSC_BASE).
# For DOS compilers optionally ran with emulator, DOSRUN=<emulator>
# Turbo C 2.01 (tc2, or turbo with TC_BASE without bin\tcc.exe)
# don't support a response file, so its options must be in
# TURBOC.CFG in the current directory, removed after each compile.
# An unsupported compiler prints a warning and builds nothing.
# CONFIG: fd std edr big oem, sys/config.<CONFIG> as config.h
# BUILDDIR: output directory (default build/<compiler>/<CONFIG>[o])
#

# =====================================================================
# Settings
# =====================================================================
COMPILER ?= watcom
CONFIG   ?= std
NASM     ?= nasm
BUILDROOT ?= build

ifeq ($(CONFIG),svardos)
  override CONFIG := edr
endif
ifeq ($(wildcard sys/config.$(CONFIG)),)
  $(error unknown CONFIG "$(CONFIG)": no sys/config.$(CONFIG))
endif

# the compiler names the kernel makefile accepts, and what it hands down
# (Turbo C and Turbo C++ as COMPILER=borland USE_TURBO=1)
ifeq ($(filter $(COMPILER),gcc-ia16 ia16gcc),$(COMPILER))
  override COMPILER := gcc
endif
ifeq ($(COMPILER),msvc)
  override COMPILER := msc
endif
ifeq ($(COMPILER),turbo)
  override COMPILER := borland
  USE_TURBO := 1
endif
ifeq ($(COMPILER),tc2)
  override COMPILER := borland
  USE_TURBO := 1
endif

# =====================================================================
# Host platform and its commands
# =====================================================================
ifeq ($(origin PLATFORM),undefined)
  ifeq ($(OS),Windows_NT)
    PLATFORM := windows
  else ifneq ($(or $(DJGPP),$(DJDIR)),)
    PLATFORM := dos
  else ifdef COMSPEC
    PLATFORM := dos
  else
    PLATFORM := linux
  endif
endif

ifeq ($(PLATFORM),windows)
  SHELL := cmd.exe
endif

ifeq ($(filter $(PLATFORM),windows dos),$(PLATFORM))
  fixpath = $(subst /,\,$1)
  ifeq ($(filter command line environment,$(origin CP)),)
    RM    := del$(if $(filter windows,$(PLATFORM)), /q)
    RMDIR := rmdir /s /q
    CP    := copy /y
    MKDIR := mkdir
  endif
else
  fixpath = $1
  ifeq ($(filter command line environment,$(origin CP)),)
    RM    := rm -f
    RMDIR := rm -rf
    CP    := cp -f
    MKDIR := mkdir -p
  endif
endif
# to support short DOS command lines, place compiler options in a response file
ifeq ($(PLATFORM),dos)
  run_rsp = $(file >$2,$3)$1 @$(call fixpath,$2)
else
  run_rsp = $1 $3
endif

EMPTY :=
SP    := $(EMPTY) $(EMPTY)
define NL


endef

# =====================================================================
# Output directory and sources
# =====================================================================
TOOL := $(if $(USE_TURBO),turbo,$(COMPILER))
BUILDDIR ?= $(BUILDROOT)/$(TOOL)/$(CONFIG)$(if $(filter 1,$(OEM)),o)
OUT  := $(BUILDDIR)
SRC  := $(OUT)/src

# what config.<CONFIG> turns on that changes the source list
SYS_NAMES := sys usage initopts cfgfiles putboot copy diskio_d prf getenv talloc
ifneq ($(filter $(CONFIG),fd std big),)
  SYS_NAMES += fdkrncfg
endif
ifeq ($(CONFIG),big)
  SYS_NAMES += bootmgr
endif

# the boot sectors putboot.c includes
# (ntfs if defined WITHNTFS and exfat if defined WITHEXFAT)
BOOT_NAMES := fat12com fat16com fat32chs fat32lba oemfat12 oemfat16 ntfs exfat
BOOT_HDRS  := $(addprefix $(OUT)/,$(addsuffix .h,$(BOOT_NAMES)))
STAGED_H   := $(addprefix $(SRC)/,config.h sys.h diskio.h)
SYS_OBJS   := $(addprefix $(OUT)/,$(addsuffix .obj,$(SYS_NAMES)))

SYS_CFLAGS := $(if $(filter 1,$(OEM)),-DWITHOEMCOMPATBS)
SYS_INC    := -I$(call fixpath,$(SRC)) -I$(call fixpath,$(OUT)) -Ihdr

# =====================================================================
# Compilers: compile_c SRC,OBJ  link_com OBJS,OUT  compile_host SRC,EXE
# =====================================================================
# ---- Open Watcom ----
ifeq ($(COMPILER),watcom)
  ifneq ($(strip $(WATCOM)),)
    export WATCOM
    ifeq ($(PLATFORM),linux)
      export PATH := $(WATCOM)/binl64:$(WATCOM)/binl:$(PATH)
      export INCLUDE := $(WATCOM)/h
    else ifeq ($(PLATFORM),windows)
      export PATH := $(call fixpath,$(WATCOM)/binnt64);$(call fixpath,$(WATCOM)/binnt);$(PATH)
      export INCLUDE := $(call fixpath,$(WATCOM)/h)
    else
      export PATH := $(call fixpath,$(WATCOM)/binw);$(PATH)
      export INCLUDE := $(call fixpath,$(WATCOM)/h)
    endif
  endif
  WCC_FLAGS := -zq -bt=dos -os -ms -0 -d0 -wx -fpc -zp1 -s -e3
  compile_c = $(call run_rsp,wcc,$(basename $2).rsp,$(WCC_FLAGS) $(SYS_CFLAGS) $(SYS_INC) -fo=$(call fixpath,$2) $(call fixpath,$1))
  define link_com
$(file >$(basename $2).lnk,system com)
$(file >>$(basename $2).lnk,option quiet,map=$(call fixpath,$(basename $2).map))
$(file >>$(basename $2).lnk,file $(subst $(SP),$(COMMA),$(strip $(call fixpath,$1))))
$(file >>$(basename $2).lnk,name $(call fixpath,$2))
wlink @$(call fixpath,$(basename $2).lnk)
  endef
  ifeq ($(PLATFORM),windows)
    compile_host = wcl386 -zq -bcl=nt -fo=$(call fixpath,$(patsubst %/,%,$(dir $2))) -fe=$(call fixpath,$2) $(call fixpath,$1)
  else ifeq ($(PLATFORM),dos)
    compile_host = wcl -zq -bcl=dos -fo=$(call fixpath,$(patsubst %/,%,$(dir $2))) -fe=$(call fixpath,$2) $(call fixpath,$1)
  endif
  SUPPORTED := 1
endif
COMMA := ,

# ---- ia16-gcc ----
ifeq ($(COMPILER),gcc)
  ifneq ($(strip $(GCC_BASE)),)
    export PATH := $(GCC_BASE)/bin:$(PATH)
  endif
  GCC_FLAGS := -Os -mcmodel=tiny -march=i8086 -Wall -Wextra -fpack-struct=1 -fno-strict-aliasing
  compile_c = ia16-elf-gcc $(GCC_FLAGS) $(SYS_CFLAGS) $(SYS_INC) -c $1 -o $2
  link_com  = ia16-elf-gcc -mcmodel=tiny -Wl,-Map,$(basename $2).map -o $2 $1
  SUPPORTED := 1
endif

# ---- Borland C++ 3.1/4.5, Turbo C++ 1.01/3.0 ----
ifeq ($(COMPILER),borland)
  ifeq ($(USE_TURBO),1)
    BCC := tcc
    BORLAND_BASE := $(subst \,/,$(TC_BASE))
    BCC_FLAGS := -O -Z -k- -d -mt -w -f- -a- -DFORSYS
  else
    BCC := bcc
    BORLAND_BASE := $(subst \,/,$(BC_BASE))
    BCC_FLAGS := -O1 -d -mt -1- -w -f- -a- -DFORSYS
  endif
  BORLAND_BASE := $(patsubst %/,%,$(BORLAND_BASE))
  ifeq ($(strip $(BORLAND_BASE)),)
    $(error set $(if $(USE_TURBO),TC_BASE,BC_BASE) to the compiler's directory, e.g. $(if $(USE_TURBO),TC_BASE=C:\TC30,BC_BASE=C:\BC31))
  endif
  # Turbo C 2.01 keeps tcc.exe in the base directory, not in bin
  ifeq ($(wildcard $(BORLAND_BASE)/bin/$(BCC).exe $(BORLAND_BASE)/BIN/$(BCC).EXE),)
    TC2 := 1
    BORLAND_BIN := $(BORLAND_BASE)
  else
    BORLAND_BIN := $(BORLAND_BASE)/bin
  endif
  BORLAND_LIB := $(BORLAND_BASE)/lib
  ifeq ($(strip $(DOSRUN)),)
    export PATH := $(call fixpath,$(BORLAND_BIN));$(PATH)
  endif
  BCC_INC := -I$(call fixpath,$(BORLAND_BASE)/include)
  ifeq ($(TC2),1)
    # $(call tcc2,OPTIONS,ARGS): OPTIONS in TURBOC.CFG, one per line
    define tcc2
$(file >TURBOC.CFG,$(subst $(SP),$(NL),$(strip $1)))
$(DOSRUN) $(call fixpath,$(BORLAND_BIN)/$(BCC)) $2
$(RM) TURBOC.CFG
    endef
    compile_c = $(call tcc2,$(BCC_FLAGS) $(SYS_CFLAGS) $(SYS_INC) $(BCC_INC),-c -o$(call fixpath,$2) $(call fixpath,$1))
  else
    compile_c = $(DOSRUN) $(call fixpath,$(BORLAND_BIN)/$(BCC)) @$(call fixpath,$(basename $2).rsp)$(file >$(basename $2).rsp,$(BCC_FLAGS) $(SYS_CFLAGS) $(SYS_INC) $(BCC_INC) -c -o$(call fixpath,$2) $(call fixpath,$1))
  endif
  # tlink response file: objects, output, map, libraries
  define link_com
$(file >$(basename $2).lnk,$(subst $(SP),+$(NL),$(strip $(call fixpath,$(BORLAND_LIB)/c0t.obj $1))))
$(file >>$(basename $2).lnk,$(call fixpath,$2))
$(file >>$(basename $2).lnk,$(call fixpath,$(basename $2).map))
$(file >>$(basename $2).lnk,$(call fixpath,$(BORLAND_LIB)/cs.lib))
$(DOSRUN) $(call fixpath,$(BORLAND_BIN)/tlink) /c /t /m @$(call fixpath,$(basename $2).lnk)
  endef
  # bin2c as a DOS program, on DOS or through DOSRUN
  ifneq ($(or $(filter dos,$(PLATFORM)),$(DOSRUN)),)
    define compile_host
$(if $(TC2),$(call tcc2,-ms $(BCC_INC),-c -o$(call fixpath,$(basename $2).obj) $(call fixpath,$1)),$(DOSRUN) $(call fixpath,$(BORLAND_BIN)/$(BCC)) -c -ms $(BCC_INC) -o$(call fixpath,$(basename $2).obj) $(call fixpath,$1))
$(DOSRUN) $(call fixpath,$(BORLAND_BIN)/tlink) /c $(call fixpath,$(BORLAND_LIB)/c0s.obj $(basename $2).obj),$(call fixpath,$2),,$(call fixpath,$(BORLAND_LIB)/cs.lib)
    endef
    BIN2C_RUN := $(DOSRUN)
  endif
  SUPPORTED := 1
endif

# ---- Microsoft C/C++ 8 (Visual C++ 1.5x) ----
ifeq ($(COMPILER),msc)
  override MSC_BASE := $(patsubst %/,%,$(subst \,/,$(MSC_BASE)))
  ifeq ($(strip $(MSC_BASE)),)
    $(error set MSC_BASE to the compiler's directory, e.g. MSC_BASE=C:\MSVC)
  endif
  ifeq ($(strip $(DOSRUN)),)
    export PATH := $(call fixpath,$(MSC_BASE)/bin);$(PATH)
  endif
  export INCLUDE := $(call fixpath,$(MSC_BASE)/include)
  export LIB := $(call fixpath,$(MSC_BASE)/lib)
  CL_FLAGS := /nologo /Os /AT /G0 /W4 /Zp1 /Gs
  compile_c = $(DOSRUN) $(call fixpath,$(MSC_BASE)/bin/cl) @$(call fixpath,$(basename $2).rsp)$(file >$(basename $2).rsp,$(CL_FLAGS) $(SYS_CFLAGS) $(SYS_INC) /c /Fo$(call fixpath,$2) $(call fixpath,$1))
  # link response file: crtcom.lib first, objects, output, map
  define link_com
$(file >$(basename $2).lnk,$(subst $(SP),+$(NL),$(strip crtcom.lib $(call fixpath,$1))),$(call fixpath,$2),$(call fixpath,$(basename $2).map),, /m /TINY /NOE;)
$(DOSRUN) $(call fixpath,$(MSC_BASE)/bin/link) @$(call fixpath,$(basename $2).lnk)
  endef
  # bin2c as a DOS program, on DOS or through DOSRUN
  ifneq ($(or $(filter dos,$(PLATFORM)),$(DOSRUN)),)
    compile_host = $(DOSRUN) $(call fixpath,$(MSC_BASE)/bin/cl) /nologo /Fo$(call fixpath,$(basename $2).obj) /Fe$(call fixpath,$2) $(call fixpath,$1)
    BIN2C_RUN := $(DOSRUN)
  endif
  SUPPORTED := 1
endif

ifneq ($(SUPPORTED),1)
  UNSUPPORTED := $(COMPILER)
endif

# bin2c runs on the build host: the host C compiler on Linux (HOSTCC),
# else the compile_host of the compiler above; BIN2C=<program> uses one
# that is already built
HOSTCC ?= cc
ifeq ($(PLATFORM),linux)
  compile_host = $(HOSTCC) -O2 -o $2 $1
endif
BIN2C ?= $(OUT)/bin2c.exe

# =====================================================================
# Targets
# =====================================================================
.PHONY: all sys boot clean
# a failed recipe leaves no target behind (TLINK 2.0 writes sys.com even
# with undefined symbols)
.DELETE_ON_ERROR:
ifneq ($(strip $(UNSUPPORTED)),)

all sys boot:
	$(warning SYS: unsupported compiler $(UNSUPPORTED), sys.com not built)
	@echo SYS not built
clean:
	@echo nothing to clean

else

# BINDIR (the kernel's bin/) gets a copy, UPX-compressed when XUPX is set
all: sys $(if $(strip $(BINDIR)),$(BINDIR)/sys.com)

ifneq ($(strip $(BINDIR)),)
$(BINDIR)/sys.com: $(OUT)/sys.com
	$(CP) $(call fixpath,$<) $(call fixpath,$@)
	$(if $(strip $(XUPX)),$(XUPX) -q $(call fixpath,$@))
endif

sys: $(OUT)/sys.com
boot: $(addprefix $(OUT)/,$(addsuffix .bin,$(BOOT_NAMES)))

# one directory level at a time (DOS mkdir limit)
$(BUILDROOT):
	$(MKDIR) $(call fixpath,$@)
$(BUILDROOT)/$(TOOL): | $(BUILDROOT)
	$(MKDIR) $(call fixpath,$@)
$(OUT): | $(BUILDROOT)/$(TOOL)
	$(MKDIR) $(call fixpath,$@)
$(SRC): | $(OUT)
	$(MKDIR) $(call fixpath,$@)

# boot sectors: nasm boot/<asm>.asm [-D<def>] -> <name>.bin
boot_asm_fat12com := boot -DISFAT12
boot_asm_fat16com := boot -DISFAT16
boot_asm_fat32chs := boot32
boot_asm_fat32lba := boot32lb
boot_asm_oemfat12 := oemboot -DISFAT12
boot_asm_oemfat16 := oemboot -DISFAT16
boot_asm_exfat  := exfat
boot_asm_ntfs   := ntfs
.SECONDEXPANSION:
$(OUT)/%.bin: boot/$$(firstword $$(boot_asm_$$*)).asm boot/magic.mac | $(OUT)
	$(NASM) -f bin -i boot/ $(wordlist 2,9,$(boot_asm_$*)) -o $(call fixpath,$@) $<

$(BIN2C): sys/bin2c.c | $(OUT)
	$(call compile_host,$<,$@)

# each boot sector as a C array for putboot.c
$(OUT)/%.h: $(OUT)/%.bin $(BIN2C)
	$(BIN2C_RUN) $(call fixpath,$(BIN2C)) $(call fixpath,$<) $(call fixpath,$@) $*

# sys/ copied with config.<CONFIG> as config.h: sys.h includes "config.h",
# which compilers look for beside sys.h before the -I directories
$(SRC)/config.h: sys/config.$(CONFIG) | $(SRC)
	$(CP) $(call fixpath,$<) $(call fixpath,$@)
$(SRC)/%.h: sys/%.h | $(SRC)
	$(CP) $(call fixpath,$<) $(call fixpath,$@)
$(SRC)/%.c: sys/%.c | $(SRC)
	$(CP) $(call fixpath,$<) $(call fixpath,$@)
# avoid make deleting these as intermediate files)
.SECONDARY: $(addprefix $(SRC)/,$(addsuffix .c,$(SYS_NAMES))) $(STAGED_H) $(BOOT_HDRS) \
	    $(addprefix $(OUT)/,$(addsuffix .bin,$(BOOT_NAMES)))

$(OUT)/%.obj: $(SRC)/%.c $(STAGED_H) $(BOOT_HDRS) $(wildcard hdr/*.h)
	$(call compile_c,$<,$@)

$(OUT)/sys.com: $(SYS_OBJS)
	$(call link_com,$^,$@)

clean:
	-$(RMDIR) $(call fixpath,$(OUT))
	$(if $(wildcard TURBOC.CFG),-$(RM) TURBOC.CFG)

endif
