#!/usr/bin/env bash
# M0: report what this machine has. Safe/read-only. Paste the output back to Claude.
echo "== OS"; uname -srm
command -v sw_vers >/dev/null && sw_vers
echo "== Tools"
for t in git cmake ninja make c++ clang++ g++ python3; do
  if p=$(command -v "$t"); then printf '%-8s %s  (%s)\n' "$t" "$p" "$("$t" --version 2>&1 | head -1)"
  else printf '%-8s MISSING\n' "$t"; fi
done
command -v xcode-select >/dev/null && echo "xcode-select: $(xcode-select -p 2>&1)"
echo "== C++17 smoke test"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
printf '#include <optional>\n#include <cstdio>\nint main(){std::optional<int> o=1; if(auto v=o; v) std::puts("c++17 ok");}\n' > "$tmp/t.cpp"
c++ -std=c++17 "$tmp/t.cpp" -o "$tmp/t" 2>&1 && "$tmp/t" || echo "C++17 compile FAILED"
echo "== Missing pieces (macOS)"
command -v cmake >/dev/null || echo "cmake missing: 'brew install cmake' (optional: scripts/build_and_test.sh works without it)"
command -v clang++ >/dev/null || echo "compiler missing: run 'xcode-select --install'"
