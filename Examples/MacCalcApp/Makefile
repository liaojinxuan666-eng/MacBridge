# Builds a real macOS ARM64 .app bundle on macOS (or Apple Silicon CI runner)
APP_BUNDLE = build/MacCalc.app

all: $(APP_BUNDLE)

$(APP_BUNDLE): main.m Info.plist
	mkdir -p $(APP_BUNDLE)/Contents/MacOS
	cp Info.plist $(APP_BUNDLE)/Contents/Info.plist
	clang -arch arm64 -mmacosx-version-min=14.0 -fobjc-arc -framework Cocoa main.m -o $(APP_BUNDLE)/Contents/MacOS/MacCalc

clean:
	rm -rf build
