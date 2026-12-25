#!/usr/bin/env bash
set -e

REPO_URL="https://raw.githubusercontent.com/ramalprogamer-coder/FlexT/main/flext-v20.cpp"

pkg update -y
pkg install -y clang curl

curl -fsSL "$REPO_URL" -o "$HOME/flext-v20.cpp"
clang++ -std=c++17 -Wall -Wextra "$HOME/flext-v20.cpp" -o "$PREFIX/bin/flext"
chmod +x "$PREFIX/bin/flext"

echo "FlexT qurasdirildi! Isletmek ucun: flext"
