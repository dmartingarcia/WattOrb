#!/bin/sh
# Runs inside the test image: builds the firmware sources against the stubs and runs every test_*.cpp.
set -eu
root=$(pwd)
# Everything is built in the container's /tmp: binaries written straight to a Docker Desktop mount came out corrupt.
out=/tmp/host
shots="$root/build/sim"
vendor=build/vendor
rm -rf "$out" "$shots" && mkdir -p "$out/src" "$out/obj" "$shots" "$vendor"
cp src/*.cpp src/*.h "$out/src/"
cp tests/host/stubs/hardware.h "$out/src/hardware.h"

lgfx=.deps/LovyanGFX/src
inc="-I$out/src -Itests/host -Itests/host/stubs -I$lgfx -I.deps/ArduinoJson/src -I.deps/Unity/src"
def="-DLGFX_LINUX_FB -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=1"

# Third party: built once into build/vendor (the CJK fonts are huge), without our warnings.
for f in $lgfx/lgfx/v1/LGFXBase.cpp $lgfx/lgfx/v1/LGFX_Sprite.cpp $lgfx/lgfx/v1/lgfx_fonts.cpp \
         $lgfx/lgfx/v1/misc/*.cpp $lgfx/lgfx/v1/platforms/framebuffer/common.cpp \
         $lgfx/lgfx/v1/panel/Panel_Device.cpp $lgfx/lgfx/utility/*.c .deps/Unity/src/unity.c; do
  o="$vendor/$(basename "$f").o"
  [ -f "$o" ] && continue
  # Compiled in /tmp and then copied: writing large objects straight to a Docker Desktop mount corrupts them.
  case $f in
    *.c) gcc -O1 -w -ffunction-sections -fdata-sections -DLGFX_LINUX_FB -I$lgfx -c "$f" -o /tmp/vendor.o ;;
    *) g++ -std=c++17 -O1 -w -ffunction-sections -fdata-sections -DLGFX_LINUX_FB -I$lgfx -c "$f" -o /tmp/vendor.o ;;
  esac
  cp /tmp/vendor.o "$o.part" && mv "$o.part" "$o"
done

# --gc-sections drops the unused CJK fonts, so their (huge) sources never need building.

cxx="g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -isystem $lgfx -isystem .deps/ArduinoJson/src $inc $def"
for f in battery screens ha_client settings autobright; do
  $cxx -c "$out/src/$f.cpp" -o "$out/obj/$f.o"
done
$cxx -c tests/host/support.cpp -o "$out/obj/support.o"

for t in tests/unit/test_*.cpp; do
  name=$(basename "$t" .cpp)
  echo "== $name"
  $cxx "$t" "$out/obj"/*.o "$vendor"/*.o -Wl,--gc-sections -o "$out/$name"
  SIM_OUT="$shots" "$out/$name"
done
