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
deploy() {
  package
  H=${BATOCERA:-batocera.local}
  echo "copying to root@$H:/userdata/roms/ports/ (default Batocera password: linux)"
  scp -r build/pkg/* root@$H:/userdata/roms/ports/
  echo "done: on the Pi, Start > Game Settings > Update Gamelists the first time"
}

case "$1" in
  sounds) sounds;; tiles) tiles;; levels) levels;; pc) pc;; pi) pi;; package) package;; art) art;; deploy) deploy;;
  all) art; pc; package;;
  *) sed -n '2,9p' "$0";;
esac
