#!/usr/bin/env bash
# Builds and runs the host-side unit tests (no lamp needed).
# Needs a host g++ (e.g. MSYS2 ucrt64 on Windows).
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .pio/host-tests
g++ -std=c++11 -Wall -Wextra -Werror -Iinclude \
  test/host/fsm_test.cpp src/proximity/fsm.cpp \
  -o .pio/host-tests/fsm_test
./.pio/host-tests/fsm_test
