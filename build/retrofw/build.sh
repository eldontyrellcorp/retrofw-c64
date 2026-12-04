#!/bin/sh
# Build VICE x64 for RetroFW and package it as an .ipk.
# Needs the static mipsel toolchain + SDL from the uae4all2 RetroFW port
# (retrofw/build-deps.sh there): TC=<tc/bin> DEPS=<prefix> sh build/retrofw/build.sh
# A 'flex' on PATH is only needed by configure: the lexer sources are pre-generated.
set -e
TOP=$(cd "$(dirname "$0")/../.." && pwd)
TC=${TC:?path to the mipsel toolchain wrappers}; DEPS=${DEPS:?path to the static SDL prefix}
VERSION=${VERSION:-$(date +%Y%m%d)}
cd "$TOP"
export PATH="$DEPS/bin:$PATH"
if [ ! -f src/Makefile ] || [ "$RECONFIGURE" = 1 ]; then
  CC=$TC/mipsel-cc CXX=$TC/mipsel-c++ AR=$TC/mipsel-ar RANLIB=$TC/mipsel-ranlib \
  CFLAGS="-O2 -w -DRETROFW" CXXFLAGS="-O2 -w -DRETROFW" CPPFLAGS="-I$DEPS/include" \
  LDFLAGS="-static -L$DEPS/lib" SDL_CONFIG=$DEPS/bin/sdl-config \
  ./configure --host=mipsel-linux --enable-dingux --enable-sdlui --enable-embedded --with-sdlsound \
    --without-oss --without-alsa --without-pulse --without-readline --disable-realdevice --disable-midi \
    --disable-rs232 --disable-ipv6 --disable-lame --without-jpeg --disable-nls --disable-catweasel \
    --disable-hardsid --disable-parsid --disable-ssi2001
fi
make -C src/arch/sdl && make -C src/c64 && make -C src x64
P=build/retrofw/ipk; rm -rf $P; mkdir -p $P/root/home/retrofw/emus/vice/saves $P/root/home/retrofw/emus/vice/tmp \
  $P/root/home/retrofw/apps/gmenu2x/sections/emulators $P/root/home/retrofw/apps/gmenu2x/sections/emulators.systems
cp src/x64 $P/root/home/retrofw/emus/vice/x64 && llvm-strip $P/root/home/retrofw/emus/vice/x64 2>/dev/null || strip $P/root/home/retrofw/emus/vice/x64 2>/dev/null || true
cp build/retrofw/vice/x64.dge build/retrofw/vice/sdl-vicerc build/retrofw/vice/vice.png $P/root/home/retrofw/emus/vice/
mkdir -p $P/root/home/retrofw/emus/vice/C64 && cp data/C64/sdl_sym.vkm data/C64/sdl_pos.vkm $P/root/home/retrofw/emus/vice/C64/
cp build/retrofw/vice/vice.lnk $P/root/home/retrofw/apps/gmenu2x/sections/emulators/
cp build/retrofw/vice/c64.vice.lnk $P/root/home/retrofw/apps/gmenu2x/sections/emulators.systems/
sed "s/^Version:.*/Version: $VERSION/" build/retrofw/vice/control > $P/control
cp build/retrofw/vice/conffiles $P/
tar --owner=0 --group=0 -czf $P/control.tar.gz -C $P control conffiles
tar --owner=0 --group=0 -czf $P/data.tar.gz -C $P/root .
echo 2.0 > $P/debian-binary
rm -f build/retrofw/vice-c64.ipk; (cd $P && ar r ../vice-c64.ipk debian-binary control.tar.gz data.tar.gz)
echo "built build/retrofw/vice-c64.ipk"
