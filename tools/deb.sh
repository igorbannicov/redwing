#!/bin/bash
# Builds the Ubuntu package from build-deb (BUILD_DIR=dir changes it): tools/deb.sh -> Builds/<package>_<version>_amd64.deb
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
name=Redwing
pkg=redwing
libdirs=
build=${BUILD_DIR:-build-deb}
version=$(sed -nE 's/^set\(REDWING_VERSION "([^"]+)".*/\1/p' CMakeLists.txt | tr - '~')   # 0.9.0~alpha sorts before 0.9.0

cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release
# few jobs, low priority: the full machine load once froze the laptop (JOBS=n changes it)
nice -n 19 ionice -c3 cmake --build "$build" --parallel "${JOBS:-6}"

mkdir -p "$build"
root=$(mktemp -d "$PWD/$build/pkg.XXXXXX")
chmod 755 "$root"
doc="$root/usr/share/doc/$pkg"
mkdir -p "$root/DEBIAN" "$doc"
cp "docs/$name-Manual.pdf" "$doc/"
DESTDIR="$root" cmake --install "$build" --prefix /usr >/dev/null
libdirs="$root/usr/lib/redwing"

# Strip the binaries and find the libraries they need, as package names
mapfile -t elf < <(find "$root/usr" -type f -exec sh -c 'head -c4 "$1" | grep -q ELF' _ {} \; -print)
for f in "${elf[@]}"; do case "$f" in *onnxruntime*) ;; *) strip --strip-unneeded "$f" ;; esac; done
mkdir -p "$build"/shlibs/debian && : > "$build"/shlibs/debian/control
args=(); for f in "${elf[@]}"; do args+=("-e$f"); done
deps=$(cd "$build"/shlibs && dpkg-shlibdeps -O --ignore-missing-info ${libdirs:+"-l$libdirs"} "${args[@]}" 2>/dev/null | sed 's/^shlibs:Depends=//')

cat > "$root/DEBIAN/control" <<EOF
Package: $pkg
Version: $version
Architecture: amd64
Maintainer: DarkRooms <noreply@darkrooms.dev>
Section: sound
Priority: optional
Depends: $deps
Recommends: pipewire-jack, ffmpeg, curl, 7zip | p7zip-full
Description: Redwing multitrack recording studio with its VST3 effects and instruments
EOF
mkdir -p Builds
dpkg-deb --root-owner-group --build "$root" "Builds/${pkg}_${version}_amd64.deb"
