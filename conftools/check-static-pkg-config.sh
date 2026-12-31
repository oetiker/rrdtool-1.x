#!/bin/sh
# Run after ./bootstrap in an unconfigured native tree with GLib installed.
# Give GLib a unique link name so the system search path cannot hide a
# missing -L in librrd.pc. Keep the real headers and shared library.
set -eu

src=$(pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/rrd-static.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$work"
work=$(pwd)
mkdir -p deps/pkgconfig
glib=$(pkg-config --variable=libdir glib-2.0)/libglib-2.0
pc=$(pkg-config --variable=pcfiledir glib-2.0)/glib-2.0.pc
case $(uname -s) in
    Darwin) ext=dylib ;;
    *) ext=so ;;
esac
test -f "$glib.$ext"
ln -s "$glib.$ext" "deps/librrdtestglib.$ext"
sed "s|^Libs:.*|& -L$work/deps -lrrdtestglib|" "$pc" >deps/pkgconfig/glib-2.0.pc
export PKG_CONFIG_PATH="$work/deps/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"

configure () {
    "$src/configure" -q -C --prefix="$work/install" --disable-shared \
        --enable-static --disable-docs --disable-tcl --disable-perl \
        --disable-python --disable-ruby --disable-lua --disable-nls
    grep -E '^(CPPFLAGS|ALL_LIBS|LDFLAGS) =' src/Makefile >"$1"
}
configure cold
configure warm
diff -u cold warm
make -s -j"${JOBS:-2}" -C src
make -s -C src install-libLTLIBRARIES install-data

export PKG_CONFIG_PATH="$work/install/lib/pkgconfig:$PKG_CONFIG_PATH"
case $(pkg-config --libs librrd) in
    *"$work/deps"*|*-lrrdtestglib*) echo "Private flags leaked into shared linking" >&2; exit 1 ;;
esac
flags=$(pkg-config --static --cflags --libs librrd)
case $flags in
    *-lrrdtestglib*) ;;
    *) echo "Static link did not use the test dependency" >&2; exit 1 ;;
esac
cat >client.c <<'EOF'
#include <stdio.h>
#include <rrd.h>
int main(void)
{
    puts(rrd_strversion());
    return 0;
}
EOF
# Split compiler options into individual arguments without expanding globs.
set -f
# shellcheck disable=SC2086
${CC:-cc} client.c $flags -o client
test "$(./client)" = "$(pkg-config --modversion librrd)"
