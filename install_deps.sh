#!/usr/bin/env bash
# Installs the compiler, CMake and Qt needed to build the project on Ubuntu/Debian.
set -e
if ! command -v apt-get >/dev/null 2>&1; then
  echo "This script targets Ubuntu/Debian (apt). Install g++, cmake and Qt6 (or Qt5) Widgets dev packages manually."
  exit 1
fi
sudo apt-get update
# Prefer Qt6 (Ubuntu 22.04+); fall back to Qt5 on older releases.
if apt-cache show qt6-base-dev >/dev/null 2>&1; then
  sudo apt-get install -y build-essential cmake qt6-base-dev
else
  sudo apt-get install -y build-essential cmake qtbase5-dev
fi
echo "Dependencies installed. Now run ./build_and_run.sh"
