#!/bin/bash
# DEAD TIDE build script.
#   ./build.sh pc        build for this PC (x86_64 Linux) -> build/deadtide-pc   (quick tests, headless screenshots)
#   ./build.sh pi        cross-build for the Raspberry Pi 5 -> build/deadtidelab
#   ./build.sh package   pi build + Batocera Ports zip -> build/DeadTideLab.zip
#   ./build.sh sounds    regenerate the placeholder sounds (tools/sound_forge.py)
#   ./build.sh tiles     repaint the floor/wall tiles (tools/tile_forge.py), quick
#   ./build.sh levels    convert the Tiled maps in levels/ (pc and pi do this anyway)
#   ./build.sh art       rebuild assets/ from art-src/ with the Python tools
#   ./build.sh all       art, pc, pi and package
#   ./build.sh win       build for Windows (pads work there) and copy it to C:\Users\<you>\DeadTide
#   ./build.sh deploy    package, then copy it to the Pi over the network (BATOCERA=host, default batocera.local)
# Run ./setup_deps.sh once first.
set -e
cd "$(dirname "$0")"
D=deps
[ -d $D/ray-x64 ] || { echo "Run ./setup_deps.sh first"; exit 1; }
mkdir -p build
REV="-DGIT_REV=\"$(git rev-parse --short HEAD 2>/dev/null || echo dev)$(git diff --quiet 2>/dev/null || echo +)\""
INC="$REV -I$D/raylib/src -I$D/sdl-arm-inst/include/SDL2"
SRC="src/*.c"

levels() { python3 tools/level.py; }   # levels/*.tmj (Tiled) -> assets/levels/*.lvl
pc() {
  levels
  SDLSO=$(ls /usr/lib/x86_64-linux-gnu/libSDL2-2.0.so* 2>/dev/null | head -1)
  [ -n "$SDLSO" ] || { echo "Needs libSDL2 installed on this PC"; exit 1; }
  gcc -O2 -Wall -Wno-misleading-indentation -Wno-unused-function -Wno-parentheses -Wno-unused-but-set-variable -Wno-unused-variable \
    $SRC $INC $D/ray-x64/*.o "$SDLSO" -lm -ldl -lpthread -o build/deadtide-pc
  rm -rf build/assets && cp -r assets build/assets
  echo "built build/deadtide-pc"
}
pi() {
  levels
  $D/bin/zcc-arm -O2 -s -w $SRC $INC $D/ray-arm/*.o -L$D/sdl-arm-inst/lib -lSDL2-2.0 -lm -ldl -lpthread -o build/deadtidelab
  echo "built build/deadtidelab ($(readelf -V build/deadtidelab | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1) max)"
}
package() {
  pi
  P=build/pkg; rm -rf $P; mkdir -p $P/DeadTideLab
  cp build/deadtidelab $P/DeadTideLab/ && cp -r assets $P/DeadTideLab/assets && cp packaging/README.txt $P/DeadTideLab/
  cp packaging/*.sh packaging/*.keys $P/ && chmod +x $P/*.sh $P/DeadTideLab/deadtidelab
  (cd $P && rm -f ../DeadTideLab.zip && zip -qr ../DeadTideLab.zip .)
  echo "packaged build/DeadTideLab.zip"
}
sounds() { python3 tools/sound_forge.py; }   # regenerate the placeholder sounds in assets/sounds
tiles() { python3 tools/tile_forge.py; }   # repaint assets/tiles.png + levels/dead-tide.tsx from tools/tile_forge.py
art() { (cd tools && python3 build_assets.py); tiles; }
# Windows: zig cross-compiles, SDL2 comes from the official MinGW release (fetched the first time).
win() {
  levels
  SW=$D/sdl-win/SDL2-2.30.9/x86_64-w64-mingw32
  if [ ! -f $SW/bin/SDL2.dll ]; then
    echo "first Windows build: fetching SDL2 for Windows"; mkdir -p $D/sdl-win
    curl -sSL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-devel-2.30.9-mingw.tar.gz | tar xz -C $D/sdl-win
  fi
  if [ ! -f $D/ray-win/raudio.o ]; then
    echo "first Windows build: compiling raylib for Windows"; mkdir -p $D/ray-win
    for f in rcore rshapes rtextures rtext rmodels utils raudio; do
      python3 -m ziglang cc -target x86_64-windows-gnu -c -O2 -std=gnu99 -w -DPLATFORM_DESKTOP_SDL -DGRAPHICS_API_OPENGL_ES2 \
        -I$D/raylib/src -I$SW/include/SDL2 $D/raylib/src/$f.c -o $D/ray-win/$f.o &
    done; wait
  fi
  O=build/win; rm -rf $O; mkdir -p $O
  python3 -m ziglang cc -target x86_64-windows-gnu -O2 -s -w $SRC $REV -I$D/raylib/src -I$SW/include/SDL2 $D/ray-win/*.o \
    $SW/lib/libSDL2main.a $SW/lib/libSDL2.dll.a -lwinmm -lgdi32 -lshell32 -Wl,--subsystem,windows -o $O/DeadTide.exe
  cp $SW/bin/SDL2.dll $O/ && cp -r assets $O/assets && cp packaging/README.txt $O/
  [ -f build/tune.txt ] && cp build/tune.txt $O/
  WP=$(cmd.exe /c 'echo %USERPROFILE%' 2>/dev/null | tr -d '\r'); DEST=""
  [ -n "$WP" ] && DEST="$(wslpath "$WP" 2>/dev/null)/DeadTide"
  if [ -n "$DEST" ] && [ -d "$(dirname "$DEST")" ]; then
    mkdir -p "$DEST"; cp -r $O/* "$DEST/"
    echo "built $O/DeadTide.exe and copied it to $WP\\DeadTide"
  else echo "built $O/DeadTide.exe (copy the build/win folder to Windows to run it)"; fi
}
deploy() {
  package
  H=${BATOCERA:-batocera.local}
  echo "copying to root@$H:/userdata/roms/ports/ (default Batocera password: linux)"
  scp -r build/pkg/* root@$H:/userdata/roms/ports/
  echo "done: on the Pi, Start > Game Settings > Update Gamelists the first time"
}

case "$1" in
  sounds) sounds;; tiles) tiles;; levels) levels;; pc) pc;; pi) pi;; win) win;; package) package;; art) art;; deploy) deploy;;
  all) art; pc; package;;
  *) sed -n '2,9p' "$0";;
esac
