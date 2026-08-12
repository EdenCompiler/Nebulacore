CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra
PKG_CONFIG ?= pkg-config

SDL_CFLAGS := $(shell $(PKG_CONFIG) --cflags sdl3)
SDL_LIBS := $(shell $(PKG_CONFIG) --libs sdl3) -lSDL3_image
ASSETGEN_CFLAGS := $(shell $(PKG_CONFIG) --cflags sdl3 sdl3-image sdl3-ttf)
ASSETGEN_LIBS := $(shell $(PKG_CONFIG) --libs sdl3 sdl3-image sdl3-ttf)
SOURCES := src/main.c src/data.c src/resources.c src/campaign.c src/gameplay.c src/render.c src/audio.c

.PHONY: all clean smoke-test runtime-layout generate-assets generate-sounds

all: build/nebulacore

build:
	mkdir -p build

runtime-layout: | build
	rm -rf build/assets
	mkdir -p build/assets
	cp -a assets/. build/assets/
	mkdir -p build/save

build/generate_assets: tools/generate_assets.c | build
	$(CC) $(CFLAGS) $(ASSETGEN_CFLAGS) -o $@ $< $(ASSETGEN_LIBS) -lm

generate-assets: build/generate_assets
	./build/generate_assets assets

build/generate_sounds: tools/generate_sounds.c | build
	$(CC) $(CFLAGS) -o $@ $< -lm

generate-sounds: build/generate_sounds
	./build/generate_sounds assets

build/nebulacore: $(SOURCES) src/nebulacore.h src/metac.h | build runtime-layout
	$(CC) $(CFLAGS) $(SDL_CFLAGS) -o $@ $(SOURCES) $(SDL_LIBS) -lm

smoke-test: build/nebulacore
	SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/nebulacore --smoke-test

clean:
	rm -f build/nebulacore build/generate_assets build/generate_sounds
