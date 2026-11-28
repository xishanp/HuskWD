# 真机 Go/No-Go 探针：surfaceless EGL + dma-buf 导入 + 回读一致性
NDK ?= $(HOME)/Library/Android/sdk/ndk/28.2.13676358
CC  := $(NDK)/toolchains/llvm/prebuilt/darwin-x86_64/bin/aarch64-linux-android28-clang

all: wd-egl-dmabuf-probe

wd-egl-dmabuf-probe: wd-egl-dmabuf-probe.c
	$(CC) -O2 -o $@ $< -lEGL -lGLESv2 -lvulkan -llog -landroid

clean:
	rm -f wd-egl-dmabuf-probe
