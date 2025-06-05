#!/bin/sh

find src \( -name "*.cpp" -o -name "*.hpp" \) -print0 | xargs -0 clang-format -i
