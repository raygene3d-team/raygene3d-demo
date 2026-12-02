#!/bin/bash
#!/bin/bash
# Generates (if needed), builds, and opens the Xcode project for Metal Frame Debugger capture.
# The raygene3d-demo scheme runs from the repo root with MTL_DEBUG_LAYER=1 (set in CMakeLists.txt).
# Then, in Xcode, press Run (Cmd+R) and capture with the camera icon in the debug bar.
set -e

ROOT="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$ROOT/build-frame-debug"
PROJECT="$BUILD_DIR/raygene3d.xcodeproj"

if [ ! -d "$PROJECT" ]; then
  cmake -S "$ROOT" -B "$BUILD_DIR" -G Xcode -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
fi

xcodebuild -project "$PROJECT" -scheme raygene3d-demo -configuration Debug -destination 'platform=macOS' build

open "$PROJECT"
echo "Opened $PROJECT. Press Run (Cmd+R) in Xcode, then capture a GPU frame."
