#!/bin/bash
# Runs the Xcode Debug build of the demo from the repo root (asset paths are relative to it).
# Metal API validation is enabled so Frame Debugger / validation errors surface in the log.
cd "$(dirname "$0")" || exit 1
export MTL_DEBUG_LAYER=1
exec ./bin/Debug/raygene3d-demo "$@"
