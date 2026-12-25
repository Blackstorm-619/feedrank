#!/usr/bin/env bash
# Build FeedRank locally and run the unit tests.
# Requires: cmake >= 3.16, a C++17 compiler, libsqlite3-dev, libboost-dev.
# nlohmann/json and doctest are fetched automatically by CMake.
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$PROJECT_DIR"

missing=0
for tool in cmake c++; do
    command -v "$tool" >/dev/null 2>&1 || { echo "missing: $tool"; missing=1; }
done
if [ "$missing" -eq 1 ]; then
    echo "Install with: sudo apt-get install -y cmake g++ libsqlite3-dev libboost-dev"
    exit 1
fi

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)"
ctest --test-dir build --output-on-failure

echo
echo "Build OK. Run the server with: ./build/feedrank"
echo "Or with Docker:               docker compose up --build"
