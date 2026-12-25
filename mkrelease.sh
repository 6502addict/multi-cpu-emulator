#!/bin/sh
# Build the binary packages of em from the committed files only, so that
# nothing which is not published can get into them.
#
# usage, at the root of the repository :   ./mkrelease.sh 1.2
#
# The Linux package is always built.  The Windows package is built too when the
# cross compiler is there (sudo apt install mingw-w64 zip).

set -e

VERSION=${1:?usage: ./mkrelease.sh version}
NAME=em-$VERSION-$(uname -s | tr A-Z a-z)-$(uname -m)
WINNAME=em-$VERSION-windows-x86_64
WINCC=${WINCC:-x86_64-w64-mingw32-gcc}
WINAR=${WINAR:-x86_64-w64-mingw32-ar}
WINSTRIP=${WINSTRIP:-x86_64-w64-mingw32-strip}
HERE=$(pwd)
WORK=$(mktemp -d)

git clone --quiet "$HERE" "$WORK/src"

# Linux
make -C "$WORK/src" EMPATH="$WORK/em" install
tar -C "$WORK" -czf "$HERE/$NAME.tar.gz" em
echo "built $NAME.tar.gz"

# Windows : a zip with the same folder "em"
if command -v "$WINCC" > /dev/null && command -v zip > /dev/null; then
  make -C "$WORK/src" -f Makefile.win CC="$WINCC" AR="$WINAR" DIST="$WORK/win/em"
  find "$WORK/win/em" \( -name '*.exe' -o -name '*.so' \) -exec "$WINSTRIP" {} +
  rm -f "$HERE/$WINNAME.zip"
  (cd "$WORK/win" && zip -qr "$HERE/$WINNAME.zip" em)
  echo "built $WINNAME.zip"
else
  echo "no $WINCC or no zip : the Windows package is not built"
fi

rm -rf "$WORK"
