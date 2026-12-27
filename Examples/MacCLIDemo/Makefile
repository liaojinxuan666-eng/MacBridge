all: build/maccli-demo

build/maccli-demo: main.c
	mkdir -p build
	clang -arch arm64 -mmacosx-version-min=14.0 -O2 main.c -o build/maccli-demo

clean:
	rm -rf build
