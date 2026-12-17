#!/bin/sh
# Build the optional Scroll View companion without replacing Homebrew's borders.
set -eu
root=$(CDPATH='' cd -- "$(dirname "$0")" && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/scroll-borders.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' INT TERM HUP
archive="$work/borders.tar.gz"
if [ "$#" -eq 1 ]; then
    cp "$1" "$archive"
elif [ "$#" -eq 0 ]; then
    curl -fLsS --max-time 60 'https://github.com/FelixKratz/JankyBorders/archive/refs/tags/v1.8.4.tar.gz' -o "$archive"
else
    echo "usage: $0 [JankyBorders-1.8.4.tar.gz]" >&2
    exit 2
fi
# Same source digest as the Homebrew v1.8.4 formula.
cd "$work"
echo '6e41439f954476104532ccd9ca59f0ff05f83b3645c4985b047caa25345f23f6  borders.tar.gz' | shasum -a 256 -c -
tar -xzf "$archive"
cd JankyBorders-1.8.4
patch -p1 < "$root/jankyborders-scroll.patch"
patch -p1 < "$root/jankyborders-horizon.patch"
clang -std=c99 -Isrc "$root/../tests/src/jankyborders_horizon.c" src/animation.c \
    -framework AppKit -framework CoreVideo -F/System/Library/PrivateFrameworks \
    -framework SkyLight -o "$work/test-horizon"
"$work/test-horizon"
make
codesign -fs - bin/borders
codesign --verify bin/borders
bin/borders --version
dest="$HOME/.local/libexec/yabai"
mkdir -p "$dest"
install -m 755 bin/borders "$dest/borders.new"
mv -f "$dest/borders.new" "$dest/borders"
echo "Installed $dest/borders"
