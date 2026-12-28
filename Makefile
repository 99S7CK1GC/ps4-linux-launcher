TITLE      := Boot Linux
VERSION    := 01.00
TITLE_ID   := LNXL00001
CONTENT_ID := IV0000-LNXL00001_00-BOOTLINUX0000000
AUTHINFO   := 000000000000000000000000001C004000FF000000000080000000000000000000000000000000000000008000400040000000000000008000000000000000080040FFFF000000F000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000

TOOLCHAIN  := $(OO_PS4_TOOLCHAIN)
ODIR       := build
SDIR       := src
LIBS       := -lc -lkernel -lSceSysmodule -lSceSystemService
ERRORFLAGS := -Wall -Wextra -Wpedantic -Werror
CFLAGS     := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include -std=c17 -O2 -D_DEFAULT_SOURCE $(ERRORFLAGS)
LDFLAGS    := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o

CC         := clang
LD         := ld.lld
BIN        := $(TOOLCHAIN)/bin/linux
LIBSSL11   := $(wildcard $(abspath $(TOOLCHAIN)/../../libssl11))
PKGTOOL_ENV ?= DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1 $(if $(LIBSSL11),LD_LIBRARY_PATH=$(LIBSSL11))
PKGTOOL    := $(PKGTOOL_ENV) $(BIN)/PkgTool.Core

ASSETS     := $(shell find assets -type f 2>/dev/null)
SCEMODULES := $(shell find sce_module -type f 2>/dev/null)
SCESYS     := $(shell find sce_sys -type f 2>/dev/null)

.PHONY: all clean
.DEFAULT := all

all: $(CONTENT_ID).pkg

$(CONTENT_ID).pkg: pkg.gp4
	$(PKGTOOL) pkg_build $< .

pkg.gp4: eboot.bin sce_sys/param.sfo $(SCESYS) $(SCEMODULES) $(ASSETS)
	$(BIN)/create-gp4 -out $@ --content-id=$(CONTENT_ID) --files "$^"

sce_sys/param.sfo: Makefile
	$(PKGTOOL) sfo_new $@
	$(PKGTOOL) sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
	$(PKGTOOL) sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(PKGTOOL) sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gde'
	$(PKGTOOL) sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(PKGTOOL) sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(PKGTOOL) sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(PKGTOOL) sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

eboot.bin: $(ODIR)/main.o
	$(LD) $< -o $(ODIR)/eboot.elf $(LDFLAGS)
	$(BIN)/create-fself -in=$(ODIR)/eboot.elf -out=$(ODIR)/eboot.oelf --eboot "eboot.bin" --authinfo=$(AUTHINFO)

$(ODIR)/main.o: $(SDIR)/main.c | $(ODIR)
	$(CC) $(CFLAGS) -o $@ $<

$(ODIR):
	@mkdir -p $@

clean:
	rm -rf *.pkg pkg.gp4 sce_sys/param.sfo eboot.bin $(ODIR)
