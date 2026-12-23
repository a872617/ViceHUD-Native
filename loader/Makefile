# GTA6 字幕增强 loader（ps5-payload-sdk，壳包裹真机 cf4c）
PS5_HOST ?= ps5
PS5_PORT ?= 9021

ifdef PS5_PAYLOAD_SDK
    include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
else
    $(error PS5_PAYLOAD_SDK is undefined)
endif

ELF    := gta6_sub_plugin.elf
SRCS   := src/main.c \
          src/process.c \
          src/notify.c \
          src/guard.c \
          src/deploy.c \
          src/log.c \
          src/webserver.c
BLOB   := data/cf4c_blob.o data/web_page_html.o
CFLAGS := -Wall -Werror -g -Isrc
LDLIBS := -lSceNet

all: $(ELF)

$(ELF): $(SRCS) $(BLOB)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(BLOB) $(LDLIBS)

clean:
	rm -f $(ELF)

test: $(ELF)
	$(PS5_DEPLOY) -h $(PS5_HOST) -p $(PS5_PORT) $^
