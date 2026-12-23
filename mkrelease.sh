#!/bin/sh
# Build the binary package of em from the committed files only, so that
# nothing which is not published can get into it.
#
# usage, at the root of the repository :   ./mkrelease.sh 1.0

set -e

VERSION=${1:?usage: ./mkrelease.sh version}
NAME=em-$VERSION-$(uname -s | tr A-Z a-z)-$(uname -m)
HERE=$(pwd)
WORK=$(mktemp -d)

git clone --quiet "$HERE" "$WORK/src"
make -C "$WORK/src" EMPATH="$WORK/em" install
tar -C "$WORK" -czf "$HERE/$NAME.tar.gz" em
rm -rf "$WORK"

echo "built $NAME.tar.gz"
