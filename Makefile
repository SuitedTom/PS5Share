# make               PC build for testing: ./server serves ./test_folder
# make ps5           PS5 payload: PS5Share.elf (needs PS5_PAYLOAD_SDK)
# make send PS5_HOST=192.168.1.x
#                    builds the payload and sends it to the ELF loader
# make fix-crt1      firmware 14.2x+: rebuilds $(PS5_PAYLOAD_SDK)/target/lib/crt1.o
#                    from SDK source with clang-18, working around the
#                    release ZIP's clang-22 crt1.o crashing before main()
#                    on these firmwares (ps5-payload-dev/sdk#96).
#                    Needs clang-18/lld-18 and a writable PS5_PAYLOAD_SDK.
# make clean

PS5_HOST ?= ps5
PS5_PORT ?= 9021

ELF := PS5Share.elf
GEN := build/gen
PS5_CC = $(PS5_PAYLOAD_SDK)/bin/prospero-clang

SRC := $(wildcard src/*.c) third_party/qrcodegen/qrcodegen.c
HDR := $(wildcard src/*.h) third_party/qrcodegen/qrcodegen.h
EMBED := $(GEN)/web_index_html.h $(GEN)/web_connect_html.h $(GEN)/web_style_css.h \
         $(GEN)/web_inter_400_woff2.h $(GEN)/web_inter_600_woff2.h \
         $(GEN)/assets_icon0_png.h

# jxrlib (JPEG XR decoder, for HDR screenshots). It's built with its own
# flags and with warnings off, since it's third-party code written for Windows.
JXR := third_party/jxrlib
JXR_SRC := $(wildcard $(JXR)/image/sys/*.c $(JXR)/image/decode/*.c \
                      $(JXR)/image/encode/*.c $(JXR)/jxrgluelib/*.c)
JXR_INC := -isystem $(JXR) -isystem $(JXR)/common/include \
           -isystem $(JXR)/image/sys -isystem $(JXR)/jxrgluelib
JXR_FLAGS := $(JXR_INC) -D__ANSI__ -DDISABLE_PERF_MEASUREMENT \
             -include $(JXR)/jxr_compat.h -w -O2
PC_JXR_OBJ := $(patsubst %.c,build/pc/%.o,$(JXR_SRC))
PS5_JXR_OBJ := $(patsubst %.c,build/ps5/%.o,$(JXR_SRC))

INCLUDES := -Isrc -I$(GEN) -Ithird_party/qrcodegen -isystem third_party/stb $(JXR_INC)

all: server

# Files baked into the program as C arrays. xxd names each array after the
# path it was given, e.g. web/index.html -> web_index_html / web_index_html_len.
$(GEN)/web_index_html.h: web/index.html
$(GEN)/web_connect_html.h: web/connect.html
$(GEN)/web_style_css.h: web/style.css
$(GEN)/web_inter_400_woff2.h: web/inter-400.woff2
$(GEN)/web_inter_600_woff2.h: web/inter-600.woff2
$(GEN)/assets_icon0_png.h: assets/icon0.png
$(EMBED):
	@mkdir -p $(GEN)
	xxd -i $< > $@

build/pc/%.o: %.c
	@mkdir -p $(@D)
	cc $(JXR_FLAGS) -c $< -o $@

build/ps5/%.o: %.c
	@mkdir -p $(@D)
	$(PS5_CC) $(JXR_FLAGS) -c $< -o $@

server: $(SRC) $(HDR) $(EMBED) $(PC_JXR_OBJ)
	cc -Wall -Wextra -g -fsanitize=address $(INCLUDES) -o $@ $(SRC) $(PC_JXR_OBJ) -lpthread -lm

ps5: $(ELF)

$(ELF): $(SRC) $(HDR) $(EMBED) $(PS5_JXR_OBJ)
ifndef PS5_PAYLOAD_SDK
	$(error PS5_PAYLOAD_SDK is undefined)
endif
	$(PS5_CC) -Wall -O2 -DPS5 -DUSER_ROOT='"/user"' \
		$(INCLUDES) -o $@ $(SRC) $(PS5_JXR_OBJ) \
		-lSceUserService -lSceIpmi -lSceAppInstUtil

send: $(ELF)
	nc -q0 $(PS5_HOST) $(PS5_PORT) < $(ELF)

# Workaround for ps5-payload-dev/sdk#96 (crt1.o from the release ZIP crashes
# before main() on firmware 14.2x+). Rebuilds crt1.o from SDK source with
# clang-18 and installs it over the release ZIP's copy.
fix-crt1:
ifndef PS5_PAYLOAD_SDK
	$(error PS5_PAYLOAD_SDK is undefined)
endif
	rm -rf build/sdk-src build/sdk-out
	git clone --depth=1 https://github.com/ps5-payload-dev/sdk.git build/sdk-src
	$(MAKE) -C build/sdk-src/crt install DESTDIR=$(abspath build/sdk-out) CC=clang-18 LD=lld-18
	cp build/sdk-out/user/homebrew/lib/crt1.o $(PS5_PAYLOAD_SDK)/target/lib/crt1.o
	@echo "crt1.o replaced. Run 'make clean ps5' to relink against it."

clean:
	rm -rf build server $(ELF)

.PHONY: all ps5 send clean fix-crt1
.DELETE_ON_ERROR: