#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 -m unittest discover -s tests -p 'test_*.py'
mkdir -p build
c++ -std=c++17 -Wall -Wextra -Werror tests/tracker_test.cpp -o build/tracker_test
build/tracker_test
python3 -m py_compile scripts/*.py
for file in scripts/*.sh; do bash -n "$file"; done
git diff --check
