#!/usr/bin/env bash
# Builds and runs the file format and frame tests on a PC. No board needed.
set -e
cd "$(dirname "$0")/.."
g++ -std=c++17 -Wall -Wextra -I src \
  tests/host_test.cpp \
  src/flipper_format.cpp \
  src/pn532_frame.cpp \
  src/nfc_file.cpp \
  src/nrf24_util.cpp \
  src/ir_decode.cpp \
  src/ir_encode.cpp \
  -o /tmp/flipper_test
/tmp/flipper_test
