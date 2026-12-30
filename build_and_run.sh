#!/usr/bin/env bash
# Builds the project, runs the self-tests, then launches the application.
#   ./build_and_run.sh            build + test + run the GUI
#   ./build_and_run.sh --no-run   build + test only
set -e
cd "$(dirname "$0")"
command -v cmake >/dev/null 2>&1 || { echo "cmake not found - run ./install_deps.sh first"; exit 1; }
mkdir -p build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
echo "---- running self-tests ----"
./build/sro_tests
if [ "$1" = "--no-run" ]; then exit 0; fi
if [ ! -x build/system_resource_optimizer ]; then
  echo "Qt was not found, so the GUI was not built. Run ./install_deps.sh and try again."
  exit 1
fi
exec ./build/system_resource_optimizer
