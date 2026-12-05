#!/bin/bash
# One-off: fetch and build everything needed to compile DEAD TIDE (Linux x86_64 host).
#   - zig (as a cross compiler for the Pi 5: aarch64, glibc 2.28)
#   - raylib 5.5 source, built twice: for the Pi (aarch64) and for this PC (x86_64), both on the SDL2 backend, OpenGL ES 2
#   - SDL2 2.30.9 headers, plus an aarch64 libSDL2 to link against (the real one comes from Batocera at runtime)
# Everything goes into ./deps (ignored by git). Takes a few minutes.
set -e
cd "$(dirname "$0")"
mkdir -p deps && cd deps
D=$(pwd)

python3 -m pip install --break-system-packages -q ziglang 2>/dev/null || python3 -m pip install -q ziglang
mkdir -p bin
printf '#!/bin/sh\nexec python3 -m ziglang cc -target aarch64-linux-gnu.2.28 "$@"\n' > bin/zcc-arm
printf '#!/bin/sh\nexec python3 -m ziglang ar "$@"\n' > bin/zar
printf '#!/bin/sh\nexec python3 -m ziglang ranlib "$@"\n' > bin/zranlib
chmod +x bin/*

[ -d raylib ] || git clone -q --depth 1 --branch 5.5 https://github.com/raysan5/raylib.git
[ -d SDL2 ]   || git clone -q --depth 1 --branch release-2.30.9 https://github.com/libsdl-org/SDL.git SDL2

if [ ! -f sdl-arm-inst/lib/libSDL2-2.0.so ]; then
  mkdir -p sdl-arm && cd sdl-arm
  cmake ../SDL2 -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
    -DCMAKE_C_COMPILER=$D/bin/zcc-arm -DCMAKE_AR=$D/bin/zar -DCMAKE_RANLIB=$D/bin/zranlib \
    -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF \
    -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_KMSDRM=OFF -DSDL_OPENGL=OFF -DSDL_OPENGLES=ON -DSDL_VULKAN=OFF \
    -DSDL_ALSA=OFF -DSDL_PULSEAUDIO=OFF -DSDL_PIPEWIRE=OFF -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_OSS=OFF \
    -DSDL_LIBUDEV=OFF -DSDL_DBUS=OFF -DSDL_IBUS=OFF -DSDL_HIDAPI=OFF -DSDL_LIBSAMPLERATE=OFF \
    -DCMAKE_INSTALL_PREFIX=$D/sdl-arm-inst > cfg.log 2>&1
  make -j$(nproc) > build.log 2>&1 && make install > /dev/null 2>&1
  cd ..
fi

build_raylib() { # $1 out dir, $2 compiler
  mkdir -p $1
  for f in rcore rshapes rtextures rtext rmodels utils raudio; do
    $2 -c -O2 -fPIC -std=gnu99 -DPLATFORM_DESKTOP_SDL -DGRAPHICS_API_OPENGL_ES2 -D_GNU_SOURCE \
      -Iraylib/src -Isdl-arm-inst/include/SDL2 raylib/src/$f.c -o $1/$f.o &
  done
  wait
}
[ -f ray-arm/rcore.o ] || build_raylib ray-arm bin/zcc-arm
[ -f ray-x64/rcore.o ] || build_raylib ray-x64 gcc
echo "deps ready in $D"
