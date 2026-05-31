#!/bin/bash
echo "Building Tank Battle Server..."

mkdir -p build
cd build

cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .

cd ..
echo "Build complete."
