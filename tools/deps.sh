#!/bin/sh
# Downloads the pinned host-test dependencies into .deps and verifies their hashes.
set -eu
cd "$(dirname "$0")/.."
mkdir -p .deps

fetch() {
  name=$1 url=$2 sha=$3
  [ -f ".deps/$name/.ok" ] && return 0
  tmp=".deps/$name.tar.gz"
  curl -sSfL -o "$tmp" "$url"
  echo "$sha  $tmp" | if command -v sha256sum >/dev/null; then sha256sum -c -; else shasum -a 256 -c -; fi >/dev/null
  rm -rf ".deps/$name" && mkdir -p ".deps/$name"
  tar -xzf "$tmp" -C ".deps/$name" --strip-components=1
  rm "$tmp" && touch ".deps/$name/.ok"
}

gh=https://github.com
fetch LovyanGFX "$gh/lovyan03/LovyanGFX/archive/refs/tags/1.1.16.tar.gz" 42e10e66cf8010e6801e66738eb5a55b4756b6ab655e75ac66307ca1f1b21dc2
fetch ArduinoJson "$gh/bblanchon/ArduinoJson/archive/refs/tags/v7.0.4.tar.gz" 98ca14d98e9f1e8978ce5ad3ca0eeda3d22419d17586c60f299f369078929917
fetch Unity "$gh/ThrowTheSwitch/Unity/archive/refs/tags/v2.6.0.tar.gz" aa4c9fb1ae5fc5242f914c65f3557e817e40cb37f04a31e5ff76d1ab89dbf674
