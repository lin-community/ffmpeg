UNAME_S := $(shell uname -s)
CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror -fPIC

FF_CFLAGS := $(shell pkg-config --cflags libavformat libavcodec libavutil libswscale 2>/dev/null)
FF_LIBS   := $(shell pkg-config --libs libavformat libavcodec libavutil libswscale 2>/dev/null)

ifeq ($(UNAME_S),Darwin)
  TARGET := liblin_ffmpeg_shim.dylib
  LDFLAGS := -dynamiclib -install_name @rpath/$(TARGET)
else
  TARGET := liblin_ffmpeg_shim.so
  LDFLAGS := -shared
endif

.PHONY: all clean

all: $(TARGET)

$(TARGET): lin_ffmpeg_shim.c lin_ffmpeg_shim.h
	$(CC) $(CFLAGS) $(FF_CFLAGS) $(LDFLAGS) -o $@ lin_ffmpeg_shim.c $(FF_LIBS)

clean:
	rm -f liblin_ffmpeg_shim.dylib liblin_ffmpeg_shim.so lin_ffmpeg_shim.dll
