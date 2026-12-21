#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Werror -Imain tests/test.cpp main/monitor.cpp main/configuration.cpp -o build/host-tests
build/host-tests
